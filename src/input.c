/* input.c - read the switches and KEY1 once per frame
 *
 * A KEY1 press is detected two ways and OR-ed: the PIO's edgecapture
 * register (catches taps shorter than a frame) and a software level
 * compare against the previous frame. */
#include "input.h"

/* set to 1 if KEY1 reads 0 while pressed */
#define BTN_ACTIVE_LOW 0

static u8 s_prev_jump = 0;

void input_init(void) {
    BTN_IRQMASK = 0;          /* polled, no interrupt */
    BTN_EDGE = 0xFFFFFFFFu;   /* drop presses from before reset */
    s_prev_jump = 0;
}

void input_poll(InputState *in) {
    u32 sw   = SW_DATA;
    u32 btn  = BTN_DATA & 1u;
    u32 edge = BTN_EDGE & 1u;
    u8 held;

    if (BTN_ACTIVE_LOW) btn ^= 1u;
    held = (u8)btn;
    if (edge) BTN_EDGE = 0xFFFFFFFFu;     /* acknowledge */

    in->raw_switches = sw;
    in->right = (u8)((sw >> 0) & 1u);     /* SW0 */
    in->left  = (u8)((sw >> 1) & 1u);     /* SW1 */
    in->run   = (u8)((sw >> 2) & 1u);     /* SW2 */
    in->pause = (u8)((sw >> 8) & 1u);     /* SW8 */
    in->jump_held    = held;
    /* assumes edgecapture latches presses only; capturing both edges
     * would also report releases */
    in->jump_pressed = (u8)((held && !s_prev_jump) || edge);
    s_prev_jump = held;
}
