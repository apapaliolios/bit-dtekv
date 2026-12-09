// Author: Angelos Papaliolios

/* input.c - reads the controls once per frame
   stores them in an InputState struct for the game to use. */
#include "input.h"

/* set to 1 if KEY1 reads 0 while pressed (if it is active low) 
   our board is active high. */
#define BTN_ACTIVE_LOW 0

static u8 s_prev_jump = 0;    /* was KEY1 down in the previous frame? */

void input_init(void) {       // called once at startup
    BTN_IRQMASK = 0;          /* polled, the button may not raise an interrupt |
                                 polling (read once per frame) */
    BTN_EDGE = 0xFFFFFFFFu;   /* clears every captured edge, 
                                 like a press before the program started. */
    s_prev_jump = 0;          // reset
}

void input_poll(InputState *in) { // called once per frame
    u32 sw   = SW_DATA;
    u32 btn  = BTN_DATA & 1u; // KEY1 now: 1 = down, 0 = up
    u32 edge = BTN_EDGE & 1u; // 1 = KEY1 was pressed since last cleared
    u8 held;
    // & 1u keeps only bit 0, which is KEY1. The rest of the bits are ignored.

    if (BTN_ACTIVE_LOW) btn ^= 1u;
    held = (u8)btn;
    if (edge) BTN_EDGE = 0xFFFFFFFFu;     /* acknowledge the edge */

    in->raw_switches = sw;
    // shift bit n down to position 0 and mask off all other bits. The result is 0 or 1.
    in->right = (u8)((sw >> 0) & 1u);     /* SW0 */
    in->left  = (u8)((sw >> 1) & 1u);     /* SW1 */
    in->run   = (u8)((sw >> 2) & 1u);     /* SW2 */
    in->pause = (u8)((sw >> 8) & 1u);     /* SW8 */
    
    in->jump_held = held; // KEY1 is down now
    /* Check if KEY1 was just pressed this frame. It is pressed if it's 
    down now and was not down last frame, or if the edge capture bit is set. */
    in->jump_pressed = (u8)((held && !s_prev_jump) || edge);
    s_prev_jump = held; // store this frame's KEY1 state for the next frame
}