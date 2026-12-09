// Author: Angelos Papaliolios

/* irq.c - interrupt dispatch, called from boot.S with mcause & 0x7FFFFFFF */
#include "hw.h"
#include "timer.h"

void handle_interrupt(unsigned cause) {
    switch (cause) {
    case IRQ_TIMER:
        timer_isr();
        break;
    default: // any other interrupt is unexpected, ignore it
        break;
    }
}