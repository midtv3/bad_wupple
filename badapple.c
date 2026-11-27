/* 1-bit delta-RLE decoder and 4x scaler for the GamePad's 8bpp layer.
 *
 * framesN.bin is produced by tools/make_frames.py + tools/split_frames.py.
 * Each record starts with a flags byte (bit 0 = full keyframe). Keyframes
 * carry 2400 raw bytes; delta frames carry RLE tokens that are XORed into the
 * persistent 1bpp frame:
 *
 *   token & 0x80 : literal run of (token & 0x7f) + 1 raw bytes
 *   else         : repeat run of (token & 0x7f) + 1 of the following byte
 *
 * Only the source rows touched by a delta are repainted, so quiet frames are
 * cheap. The 640x480 image is centred in the 854x480 paletted screen.
 * Parts are switched transparently when a file runs out, since every part
 * begins with a keyframe.
 */
#include "wup.h"
#include "badapple.h"

#include <string.h>

#define SCALE 4
#define ROW_BYTES (BA_W / 8)
#define OUT_W (BA_W * SCALE)
#define XOFF ((854 - OUT_W) / 2)

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static int open_part(ba_player *p, int part)
{
    uint8_t hdr[BA_HEADER_SIZE];
    int v, bit;

    if (p->f) fclose(p->f);
    p->f = NULL;
    p->eof = 0;
    p->error = 0;
    p->part = part;

    p->f = fopen(ba_part_paths[part], "rb");
    if (!p->f) return 0;
    if (fread(hdr, 1, sizeof hdr, p->f) != sizeof hdr ||
        memcmp(hdr, "BADA", 4) ||
        rd16(hdr + 4) != BA_W || rd16(hdr + 6) != BA_H ||
        rd16(hdr + 8) != BA_FPS || rd32(hdr + 20) != BA_FRAME_BYTES) {
        fclose(p->f);
        p->f = NULL;
        return 0;
    }

    /* One source byte -> 8 pixels, each expanded to 4 identical bytes. */
    for (v = 0; v < 256; ++v) {
        for (bit = 0; bit < 8; ++bit) {
            memset(p->lut[v] + bit * SCALE, (v >> (7 - bit)) & 1, SCALE);
        }
    }
    return 1;
}

int ba_open(ba_player *p)
{
    memset(p, 0, sizeof(*p));
    return open_part(p, 0);
}

int ba_next_part(ba_player *p)
{
    return open_part(p, (p->part + 1) % BA_PARTS);
}

void ba_rewind(ba_player *p)
{
    if (!open_part(p, 0)) return;
    memset(p->frame, 0, sizeof p->frame);
    p->frame_no = 0;
}

int ba_decode(ba_player *p, int *first, int *last)
{
    int flags, idx = 0;
    int lo = BA_H, hi = -1;

    if (!p->f || p->eof || p->error) return 0;
    flags = fgetc(p->f);
    if (flags == EOF) {
        p->eof = 1;
        return 0;
    }

    if (flags & 1) {                       /* keyframe: replace everything */
        if (fread(p->frame, 1, BA_FRAME_BYTES, p->f) != BA_FRAME_BYTES) {
            p->eof = 1;
            return 0;
        }
        lo = 0;
        hi = BA_H - 1;
    } else {                               /* delta: RLE into the old frame */
        uint8_t literal[128];
        while (idx < BA_FRAME_BYTES) {
            int tok = fgetc(p->f);
            int run;
            int row;
            int j;

            if (tok == EOF) {
                p->eof = 1;
                return 0;
            }
            run = (tok & 0x7f) + 1;
            if (idx + run > BA_FRAME_BYTES) {
                p->error = 1;
                return 0;
            }
            if (tok & 0x80) {
                if (fread(literal, 1, (size_t)run, p->f) != (size_t)run) {
                    p->eof = 1;
                    return 0;
                }
                for (j = 0; j < run; ++j)
                    p->frame[idx + j] ^= literal[j];
            } else {
                int val = fgetc(p->f);
                if (val == EOF) {
                    p->eof = 1;
                    return 0;
                }
                for (j = 0; j < run; ++j)
                    p->frame[idx + j] ^= (uint8_t)val;
            }
            row = idx / ROW_BYTES;
            if (row < lo) lo = row;
            if (row > hi) hi = row;
            idx += run;
        }
    }

    ++p->frame_no;
    *first = lo;
    *last = hi;
    return 1;
}

void ba_draw(ba_player *p, int first, int last)
{
    uint8_t *fb = wup_screen8();
    uint32_t stride = wup_stride8();
    int r;

    for (r = first; r <= last; ++r) {
        const uint8_t *src = p->frame + (size_t)r * ROW_BYTES;
        uint8_t *dst = fb + (uint32_t)(r * SCALE) * stride + XOFF;
        int b;

        for (b = 0; b < ROW_BYTES; ++b)
            memcpy(dst + b * (8 * SCALE), p->lut[src[b]], 8 * SCALE);
        memcpy(dst + stride, dst, OUT_W);
        memcpy(dst + 2 * stride, dst, OUT_W);
        memcpy(dst + 3 * stride, dst, OUT_W);
    }
    wup_present8(first * SCALE, (last - first + 1) * SCALE);
}
