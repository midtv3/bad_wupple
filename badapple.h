/* Bad Apple!! 1-bit delta-RLE player for libwup's 8bpp GamePad layer. */
#pragma once
#include <stdint.h>
#include <stdio.h>

#define BA_W          160
#define BA_H          120
#define BA_FRAME_BYTES (BA_W * BA_H / 8)  /* 2400 */
#define BA_FPS        30
#define BA_FRAME_US   33333
#define BA_HEADER_SIZE 24
#define BA_PARTS      3

/* The FTP server on the pad resets after ~2.5 MB, so the stream is shipped as
 * three files. Each has the same header and starts on a keyframe. */
static const char *const ba_part_paths[BA_PARTS] = {
    "frames0.bin", "frames1.bin", "frames2.bin"
};

/* A 256-entry table: one source byte -> one scaled source row (8 px * 4 = 32
 * bytes of palette indices). Filled by ba_init(), so no rodata is needed. */
typedef struct {
    FILE *f;
    uint8_t frame[BA_FRAME_BYTES];       /* reconstructed 1bpp frame */
    uint8_t lut[256][32];
    uint32_t frame_no;
    int part;
    int eof;
    int error;
} ba_player;

/* Open part 0, validate its header, build the scaling table. */
int  ba_open(ba_player *p);
/* Decode the next record. Returns 1 on success, 0 at end of part/error.
 * first/last are the changed *source* rows (0..BA_H-1). */
int  ba_decode(ba_player *p, int *first, int *last);
/* Repaint the given source rows, scaled 4x, and present just those lines. */
void ba_draw(ba_player *p, int first, int last);
/* Move to the next part seamlessly, keeping the decoded frame and timeline. */
int  ba_next_part(ba_player *p);
/* Seek back to the first frame of part 0. */
void ba_rewind(ba_player *p);
