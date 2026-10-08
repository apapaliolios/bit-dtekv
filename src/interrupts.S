# interrupts.S - enable machine-mode interrupts (same idea as Lab 3).
#
#   void enable_interrupt(unsigned int mie_mask);
#
# A RISC-V interrupt is only taken when BOTH of these allow it:
#   1. its own bit in the mie CSR (machine interrupt enable), one bit per
#      source: bit 16 = timer, bit 17 = switches, bit 18 = KEY1;
#   2. the global MIE bit, bit 3 of the mstatus CSR (machine status).
# This function turns on the bits in mie_mask, then the global switch.
#
# Calling convention (RISC-V ilp32): the first argument arrives in a0,
# the return address in ra; t0 is a temporary the function may overwrite.
.text
.align 2                    # 2^2 = 4-byte alignment, required for instructions

.globl enable_interrupt     # make the label visible to the C code (main.c)
enable_interrupt:
    mv    t0, a0            # t0 = mie_mask
    csrs  mie, t0           # csrs = "CSR set": mie = mie | t0. Only the bits that
                            # are 1 in t0 change, other sources keep their setting
    li    t0, 8             # 8 = 0b1000 = 1 << 3 = the MIE bit of mstatus
    csrs  mstatus, t0       # mstatus |= 8: global interrupt enable. From here on
                            # an enabled, pending interrupt jumps to the handler
                            # in boot.S
    jr    ra                # return to the caller
