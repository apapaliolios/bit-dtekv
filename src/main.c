/* main.c - start-up and the 60 Hz frame loop */
#include "hw.h"
#include "vga.h"
#include "timer.h"
#include "input.h"
#include "hud.h"
#include "game.h"

extern void enable_interrupt(unsigned int mie_mask);   /* interrupts.S */
extern void print(const char *);                       /* dtekv-lib.c  */

/* global so the ~2.5 KB struct stays off the stack */
static Game g_game;

int main(void) {
    InputState in;

    print("Platformer starting\n");
#ifdef VGATEST
    vga_selftest();                 /* never returns */
#endif

    vga_init();
    input_init();
    hex_show_number(0);
    leds_set(0);
    game_init(&g_game);

    /* configure the timer before enabling its interrupt */
    timer_init(FRAME_HZ);
    enable_interrupt(MIE_BIT(IRQ_TIMER));

    for (;;) {
        /* pace with the timer: the web emulator swaps buffers instantly,
         * so vga_present() alone would not limit the frame rate */
        timer_wait_frame();
        input_poll(&in);

        game_update(&g_game, &in);
        game_render(&g_game);
        vga_present();
    }
    return 0;
}
