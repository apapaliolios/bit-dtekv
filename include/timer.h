/* timer.h - the interval timer as a 60 Hz "tick" (interrupt driven).
 * The tick paces the frame loop (timer_wait_frame() in main.c) and drives
 * the level clock (g_ticks in game.c). */
#ifndef TIMER_H
#define TIMER_H
#include "hw.h"

#define FRAME_HZ 60     /* ticks (and frames) per second; matches the
                           monitor's 60 Hz refresh rate                */

extern volatile u32 g_ticks;          /* +1 on every timer interrupt; volatile
                                         because the ISR changes it      */

void timer_init(u32 hz);              /* start periodic interrupts, hz per second */
void timer_isr(void);                 /* the interrupt handler, called from
                                         handle_interrupt() in irq.c      */
void timer_wait_frame(void);          /* busy-wait until the next tick
                                         (once per frame, main.c)         */

#endif
