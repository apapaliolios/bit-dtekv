// Author: Angelos Papaliolios

/* timer.h - the 60 Hz timer interrupt that paces the game (code in timer.c) */
#ifndef TIMER_H
#define TIMER_H
#include "hw.h"

#define FRAME_HZ 60                   /* frames per second */

extern volatile u32 g_ticks;          /* counts timer interrupts */

void timer_init(u32 hz);              /* start the timer at hz interrupts per second */
void timer_isr(void);                 /* timer interrupt handler */
void timer_wait_frame(void);          /* wait for the next tick */

#endif
