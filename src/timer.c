/* timer.c - periodic timer interrupt that paces the game */
#include "timer.h"

volatile u32 g_ticks = 0;               /* incremented by the ISR */
static volatile u32 s_frame_ready = 0;  /* set by the ISR, cleared by timer_wait_frame */

void timer_init(u32 hz) {
    /* the counter runs N..0 inclusive, so N + 1 cycles per period */
    u32 period = CPU_HZ / hz - 1;

    TIMER_CONTROL = TIMER_CTRL_STOP;
    TIMER_PERIODL = period & 0xFFFFu;   /* period registers are 16 bits wide */
    TIMER_PERIODH = period >> 16;
    TIMER_STATUS  = 0;                  /* clear any stale timeout */
    TIMER_CONTROL = TIMER_CTRL_ITO | TIMER_CTRL_CONT | TIMER_CTRL_START;
}

void timer_isr(void) {
    TIMER_STATUS = 0;      /* acknowledge, or the interrupt fires again right after mret */
    g_ticks++;
    s_frame_ready = 1;
}

/* spin until the next tick, then consume it */
void timer_wait_frame(void) {
    while (!s_frame_ready)
        ;
    s_frame_ready = 0;
}
