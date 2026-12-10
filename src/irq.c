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

/* Interrupt is used only for timer interrupts. The hardware timer
 * interrupts 60 times per second; each interrupt triggers the timer ISR
 * adding 1 to g_ticks. 60 ticks = 1sec.
 * check_death in game.c checks 60 times per second to see if player is dead. */