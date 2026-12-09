// Author: Angelos Papaliolios & Yonatan Hadgu

/* main.c - start-up and the 60 Hz frame loop */
#include "hw.h"
#include "vga.h"
#include "timer.h"
#include "input.h"
#include "hud.h"
#include "game.h"

extern void enable_interrupt(unsigned int mie_mask);   /* from interrupts.S */
extern void print(const char *);                       /* from dtekv-lib.c  */

/* global, off the stack to avoid overflow */
static Game g_game;

int main(void) {
    InputState in; // controls for the current frame
    print("Loading...\n");

    vga_init(); 
    input_init();           /* button: no interrupt, clear old presses */
    hex_show_number(0);     
    leds_set(0);            /* turn off all LEDs */
    game_init(&g_game);

    /* configure the timer before enabling its interrupt */
    timer_init(FRAME_HZ);
    enable_interrupt(MIE_BIT(IRQ_TIMER)); /* MIE_BIT(IRQ_TIMER) = 1 << 16 = 0x10000: only timer interrupt */

    for (;;) { // infinite loop (1 iteration per frame)
        timer_wait_frame();     /* wait for the next frame (after 1/60s timer tick)*/
        input_poll(&in);        /* read switches and KEY1 once per frame */

        game_update(&g_game, &in); /* move player, enemies, collisions, coins, etc.*/
        game_render(&g_game);   /* draw the game state */
        vga_present();
    }
    return 0;
}
