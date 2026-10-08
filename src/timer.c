/* timer.c - interval timer configured for periodic interrupts.
 *
 * The timer counts down once per CPU clock cycle (30 MHz). To get hz
 * interrupts per second it must count CPU_HZ / hz cycles per period. At
 * 60 Hz: 30 000 000 / 60 = 500 000 cycles. That is also the CPU's budget
 * per frame: update + draw must finish in fewer than 500 000 cycles
 * (16.7 ms) to keep 60 frames per second. */
#include "timer.h"

/* Tick counter, +1 per interrupt. game.c reads it to run the level clock.
 * volatile: it is changed by the interrupt handler, behind the back of
 * the code that reads it, so the compiler must load it from memory on
 * every read instead of keeping an old copy in a register. At 60 Hz a u32
 * wraps only after 2^32 / 60 s = ~2.3 years. */
volatile u32 g_ticks = 0;

/* 1 = a tick has happened since the last timer_wait_frame() returned.
 * static = private to this file. */
static volatile u32 s_frame_ready = 0;

/* Start the timer so it interrupts hz times per second. */
void timer_init(u32 hz) {
    /* The counter goes start value -> 0 and the timeout happens on the
     * following cycle, so a start value of N gives N + 1 cycles per
     * period: write period - 1. At 60 Hz: 499 999 = 0x0007A11F. */
    u32 period = CPU_HZ / hz - 1;

    TIMER_CONTROL = TIMER_CTRL_STOP;       /* stop it while changing the period */
    /* The period registers are only 16 bits wide, so the 32-bit value is
     * split into two halves:
     *   period & 0xFFFF  keeps bits 15..0  (0xA11F at 60 Hz)
     *   period >> 16     moves bits 31..16 down to 15..0 (0x0007)        */
    TIMER_PERIODL = period & 0xFFFFu;
    TIMER_PERIODH = period >> 16;
    TIMER_STATUS  = 0;                     /* writing clears TO: forget any old
                                              timeout so no interrupt fires at once */
    /* ITO (0x1)   = interrupt on every timeout
     * CONT (0x2)  = reload and keep counting (periodic, not one-shot)
     * START (0x4) = start counting now
     * Combined: 0x1 | 0x2 | 0x4 = 0x7.                                    */
    TIMER_CONTROL = TIMER_CTRL_ITO | TIMER_CTRL_CONT | TIMER_CTRL_START;
}

/* The interrupt handler: runs FRAME_HZ times per second, called from
 * handle_interrupt() in irq.c. */
void timer_isr(void) {
    TIMER_STATUS = 0;      /* acknowledge: clear TO. The timer keeps its
                              interrupt line active while TO = 1, so without
                              this the CPU would re-enter the handler right
                              after mret, forever                          */
    g_ticks++;             /* one more 1/60 s has passed                   */
    s_frame_ready = 1;     /* wake up timer_wait_frame()                   */
}

/* Busy-wait (spin) until the next timer tick, then consume it. Called
 * once per frame by the main loop (main.c), which is how the game is
 * held at 60 frames per second. */
void timer_wait_frame(void) {
    while (!s_frame_ready)
        ;                  /* empty loop: volatile forces s_frame_ready to
                              be re-read from memory on every pass         */
    s_frame_ready = 0;     /* consume the tick so the next call waits again */
}
