/* Bad Apple!! shadow animation, running directly on the Wii U GamePad.
 *
 * Requires frames.bin next to bad_apple.wup in /apps/bad_apple/.
 * Build it with tools/make_frames.py (see README.md).
 *
 * Controls: A pause/resume, + restart, HOME (or B) back to the Homebrew Menu.
 */
#include "wup.h"
#include "badapple.h"

#include <stdio.h>
#include <string.h>

WUP_APP("Bad Apple");

/* Errors are shown on the RGB565 screen; playback itself uses only the
 * firmware's 8bpp layer so no extra framebuffer is allocated. */
static void notice(const char *title, const char *line1, const char *line2)
{
    wup_screen();
    gfx_fill(0, 0, GFX_W, GFX_H, RGB(6, 8, 16));
    gfx_vgrad(0, 0, GFX_W, 150, RGB(120, 24, 28), RGB(8, 10, 24));
    gfx_text_c(&font_big, GFX_W / 2, 96, title, RGB(255, 246, 232));
    gfx_text_c(&font_body, GFX_W / 2, 250, line1, RGB(226, 230, 242));
    gfx_text_c(&font_body, GFX_W / 2, 292, line2, RGB(158, 168, 196));
    gfx_present_all();

    while (!(wup_buttons() & (WUP_HOME | WUP_B))) wup_sleep(16);
}

int main(void)
{
    static ba_player player;
    uint32_t t0, target;
    unsigned prev_buttons;
    int paused = 0;
    int first = 0, last = BA_H - 1;
    int drew;

    if (!wup_fs_ok()) {
        notice("Bad Apple!!", "The GamePad filesystem is not mounted.",
               "Press HOME to return to the menu.");
        return 0;
    }

    if (!ba_open(&player)) {
        notice("Bad Apple!!", "frames0/1/2.bin are missing or invalid.",
               "Copy them to /apps/bad_apple and try again.");
        return 0;
    }

    /* Two colours are enough for the whole animation. */
    wup_screen8();
    wup_palette(0, 0x000000);   /* background */
    wup_palette(1, 0xffffff);   /* silhouettes */

    t0 = wup_us();
    prev_buttons = wup_buttons();
    drew = ba_decode(&player, &first, &last);
    if (drew) ba_draw(&player, first, last);

    for (;;) {
        unsigned b = wup_buttons();
        unsigned pressed = b & ~prev_buttons;
        prev_buttons = b;

        if (b & (WUP_HOME | WUP_B)) break;
        if (pressed & WUP_A) {
            paused = !paused;
            wup_palette(1, paused ? 0x707070 : 0xffffff);
        }
        if (pressed & WUP_PLUS) {
            ba_rewind(&player);
            t0 = wup_us();
            paused = 0;
            wup_palette(1, 0xffffff);
            drew = ba_decode(&player, &first, &last);
            if (drew) ba_draw(&player, first, last);
        }
        if (paused) {
            wup_sleep(16);          /* the firmware needs a turn every loop */
            continue;
        }

        target = (wup_us() - t0) / BA_FRAME_US;
        /* Recover from a long stall or the ~71-minute clock wrap. */
        if (target > player.frame_no + 600) {
            t0 = wup_us();
            target = player.frame_no;
        }

        drew = 0;
        while (player.frame_no < target) {
            if (!ba_decode(&player, &first, &last)) {
                /* End of a part: continue with the next one. Each part starts
                 * with a keyframe, so the image stays continuous. */
                if (ba_next_part(&player)) continue;
                /* End of the video: loop from the top. */
                ba_rewind(&player);
                t0 = wup_us();
                break;
            }
            drew = 1;
        }
        if (drew) ba_draw(&player, first, last);
        wup_sleep(2);
    }

    fclose(player.f);
    return 0;
}
