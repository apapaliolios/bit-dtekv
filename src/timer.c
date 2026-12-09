// Author: Angelos Papaliolios

/* timer.c - periodic timer interrupt that paces the game */
#include "timer.h"

volatile u32 g_ticks = 0;               /* interrupt counter: 60 ticks = 1sec*/
static volatile u32 s_frame_ready = 0;  /* set to 1 by the interrupt, cleared by timer_wait_frame */

void timer_init(u32 hz) {
    /* the counter runs N..0 inclusive, so N + 1 cycles per period */
    u32 period = CPU_HZ / hz - 1; /* = 500k - 1 cycles per tick, 
                                     -1 because of 0 inclusive */
    TIMER_CONTROL = TIMER_CTRL_STOP;
    TIMER_PERIODL = period & 0xFFFFu;   /* timer registers are 16 bits wide */
    TIMER_PERIODH = period >> 16;
    TIMER_STATUS  = 0;                  /* clear any old timeout bit */
    TIMER_CONTROL = TIMER_CTRL_ITO | TIMER_CTRL_CONT | TIMER_CTRL_START;
}

void timer_isr(void) { // runs 60 times per second
    TIMER_STATUS = 0;      /* acknowledge, or the interrupt fires again right after mret */
    g_ticks++;             /* count the ticks*/
    s_frame_ready = 1;     /* a new frame may start */
}

void timer_wait_frame(void) {
    while (!s_frame_ready)
        ;
    s_frame_ready = 0;
}
