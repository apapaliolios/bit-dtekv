/* input.c - read the switches and KEY1 into an InputState, once per frame.
 *
 * Switches are simple: their current position is all we need.
 *
 * KEY1 needs "pressed this frame" (an edge) as well as "held" (a level).
 * The edge is computed in two independent ways and the results are OR-ed:
 *   1) the PIO's edgecapture register latches a press in hardware, even
 *      if the button went down AND up again between two polls (a tap
 *      shorter than one frame, 16.7 ms), so quick taps are never lost;
 *   2) software: compare this frame's level with last frame's level
 *      (0 then 1 = just pressed). This works even if edgecapture is
 *      configured differently on a board, e.g. to capture only falling
 *      edges.
 * If both see the same press it still counts as one press (1 | 1 = 1).
 */
#include "input.h"
 
/* Button polarity. On the DTEK-V board KEY1 reads 1 while pressed. If
 * your board reads 0 when pressed (active low), set this to 1. It is a
 * compile-time constant, so the unused branch costs nothing at -O3. */
#define BTN_ACTIVE_LOW 0
 
/* KEY1 level in the previous frame (0/1), for the software edge test.
 * static = keeps its value between calls and is private to this file. */
static u8 s_prev_jump = 0;
 
void input_init(void) {
    BTN_IRQMASK = 0;          /* mask = 0: KEY1 never raises an interrupt;
                                 the game polls it instead                   */
    BTN_EDGE = 0xFFFFFFFFu;   /* write all 1s: clear every captured edge, so
                                 a press from before reset is not a "jump"   */
    s_prev_jump = 0;
}
 
#ifdef BENCH
/* Benchmark build (make BENCH=1): the switches and KEY1 are ignored and
 * the SAME scripted input is played every run, so the -O0 and -O3 builds
 * (and any other variant) are measured on exactly the same frames:
 *   frame 30        press KEY1 (leave the title screen)
 *   frame 60 on     hold right + run, jump every 45 frames (held 12)   */
static u32 s_bench_frame = 0;

void input_poll(InputState *in) {
    u32 f = s_bench_frame++;
    in->raw_switches = 0;
    in->left  = 0;
    in->right = (u8)(f >= 60);
    in->run   = (u8)(f >= 60);
    in->pause = 0;
    in->debug = 1;
    in->jump_pressed = (u8)(f == 30 || (f >= 60 && f % 45 == 0));
    in->jump_held    = (u8)(f == 30 || (f >= 60 && f % 45 < 12));
}
#else
/* Read all controls once and store them in *in. */
void input_poll(InputState *in) {
    u32 sw   = SW_DATA;           /* one bit per switch, bit n = SWn            */
    u32 btn  = BTN_DATA & 1u;     /* & 1 keeps only bit 0, which is KEY1        */
    u32 edge = BTN_EDGE & 1u;     /* 1 if KEY1 changed since the last clear     */
    u8 held;
 
    if (BTN_ACTIVE_LOW) btn ^= 1u;        /* XOR with 1 flips 0 <-> 1, making
                                             "pressed" = 1 in both polarities */
    held = (u8)btn;
    if (edge) BTN_EDGE = 0xFFFFFFFFu;     /* acknowledge: clear the captured edge
                                             so it is reported only once         */
 
    /* (sw >> n) & 1 moves bit n down to bit 0 and masks off the rest,
     * giving 0 or 1 for switch SWn. */
    in->raw_switches = sw;
    in->right = (u8)((sw >> 0) & 1u);     /* SW0 */
    in->left  = (u8)((sw >> 1) & 1u);     /* SW1 */
    in->run   = (u8)((sw >> 2) & 1u);     /* SW2 */
    in->pause = (u8)((sw >> 8) & 1u);     /* SW8 */
    in->debug = (u8)((sw >> 9) & 1u);     /* SW9 */
    in->jump_held    = held;
    /* pressed = (down now AND up last frame) OR a hardware-captured edge.
     * This assumes edgecapture latches presses. A PIO configured to
     * capture BOTH edges would also report the release as a press. */
    in->jump_pressed = (u8)((held && !s_prev_jump) || edge);
    s_prev_jump = held;                   /* remember for the next frame */
}
#endif /* BENCH */
