# Part of KTH's IS1200 Course Material

# interrupts.S - void enable_interrupt(unsigned int mie_mask)
# Sets the given bits in mie, then the global MIE bit in mstatus.
.text
.align 2

.globl enable_interrupt
enable_interrupt:
    mv    t0, a0
    csrs  mie, t0           # enable the requested sources
    li    t0, 8             # mstatus.MIE (bit 3)
    csrs  mstatus, t0       # global interrupt enable
    jr    ra
