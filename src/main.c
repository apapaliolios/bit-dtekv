/* main.c - start-up and the frame loop.
 *
 * One loop iteration = one frame. The loop runs 60 times per second
 * because each iteration first waits for the next 60 Hz timer tick:
 *     wait for tick -> read input -> update game -> draw into back
 *     buffer -> swap at vsync
 * The same timer interrupt also drives the level clock (g_ticks).
 *
 * Performance measurement: the hardware counters are read before and
 * after game_update() and game_render(), and the differences are summed
 * separately for UPDATE and RENDER, so the report shows which part costs
 * what. The time spent waiting in timer_wait_frame() and vga_present()
 * is deliberately NOT measured. With SW9 on, a report is printed over the JTAG UART every
 * 300 frames (5 s).
 */
#include "hw.h"
#include "vga.h"
#include "timer.h"
#include "input.h"
#include "hud.h"
#include "perf.h"
#include "game.h"

extern void enable_interrupt(unsigned int mie_mask);   /* interrupts.S */
extern void print(const char *);                       /* dtekv-lib.c  */

#define PERF_REPORT_FRAMES 300      /* report period: 300 frames / 60 fps = 5 s.
                                       Long enough to average out frame-to-frame
                                       variation, short enough that the 32-bit
                                       cycle counter (wraps after ~143 s) is safe */

/* The whole game state, sizeof(Game) = 2532 bytes. Global (in .bss)
 * instead of a local in main(), so it does not occupy the stack and its
 * address is fixed. static = visible only in this file; other modules
 * receive a pointer to it. */
static Game g_game;

int main(void) {
    InputState in;                              /* this frame's controls        */
    PerfSnap t0, t1, t2;                        /* counter snapshots: t0 before
                                                   update, t1 between update and
                                                   render, t2 after render      */
    PerfSnap upd_total, rnd_total;              /* sums over the report window  */
    u32 perf_frames = 0;                        /* frames in the current window */

    print("Platformer starting\n");             /* sign of life on the terminal */

    /* Set up the hardware, then the game (it starts on the title screen). */
    vga_init();                     /* both frame buffers black          */
    input_init();                   /* no stale button presses           */
    hex_show_number(0);             /* 7-segment: "0" on HEX0            */
    leds_set(0);                    /* all LEDs off                      */
    game_init(&g_game);

    /* Start the 60 Hz timer first, then enable its interrupt: the order
     * guarantees that the first interrupt comes from a correctly
     * configured timer. MIE_BIT(16) = 0x10000 is the timer's bit in mie. */
    timer_init(FRAME_HZ);
    enable_interrupt(MIE_BIT(IRQ_TIMER));

    /* Zero the hardware counters and the software totals. */
    perf_reset();
    perf_clear(&upd_total);
    perf_clear(&rnd_total);

    for (;;) {                                  /* runs forever: no OS to return to */
        /* Pace the loop with the 60 Hz timer interrupt. vga_present()
         * alone is not enough: on the web emulator a buffer swap happens
         * immediately (there is no real vsync), so the game would run far
         * too fast. On the board the timer and vsync are both 60 Hz, so
         * the loop still runs at 60 frames per second. */
        timer_wait_frame();
        input_poll(&in);                        /* exactly once per frame */

        perf_read(&t0);
        game_update(&g_game, &in);
        perf_read(&t1);
        game_render(&g_game);
        perf_read(&t2);
        vga_present();                          /* show the frame (swap at vsync) */

        /* t1 - t0 = cost of update, t2 - t1 = cost of render (the reads
         * themselves add a few instructions, which is negligible). */
        perf_accumulate(&upd_total, &t0, &t1);
        perf_accumulate(&rnd_total, &t1, &t2);
        if (++perf_frames == PERF_REPORT_FRAMES) {
            if (in.debug) {                     /* print only while SW9 is on */
                perf_print("update", &upd_total, perf_frames);
                perf_print("render", &rnd_total, perf_frames);
            }
            /* start the next 5 s window from zero, whether printed or not */
            perf_clear(&upd_total);
            perf_clear(&rnd_total);
            perf_frames = 0;
        }
    }
    return 0;                                   /* never reached; keeps the
                                                   compiler happy about int main */
}
