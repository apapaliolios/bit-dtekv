/* irq.c - C side of the interrupt system.
 *
 * On any interrupt, the CPU jumps to the handler in boot.S (course file),
 * which saves all registers, reads mcause, and - if bit 31 is set, i.e.
 * it was an interrupt and not an exception - clears bit 31
 * (mcause & 0x7FFFFFFF) and calls this function with the result, the
 * interrupt number, in a0 (the first argument). When this function
 * returns, boot.S restores the registers and executes mret, which resumes
 * the interrupted code exactly where it was.
 *
 * Keep handlers short: while one runs, the main loop is frozen. */
#include "hw.h"
#include "timer.h"

/* Send each interrupt to the module that owns the device. cause is the
 * interrupt number: 16 = timer, 17 = switches, 18 = KEY1 (see hw.h). */
void handle_interrupt(unsigned cause) {
    switch (cause) {
    case IRQ_TIMER:             /* 60 Hz tick */
        timer_isr();
        break;
    default:                    /* only the timer's interrupt is enabled
                                   (main.c), so nothing else should come here */
        break;
    }
}
