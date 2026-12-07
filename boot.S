/* boot.S - course start-up file: reset entry point, stack set-up and the
 * common trap handler for interrupts and exceptions.
 *
 * Because the linker script lists boot.o as the STARTUP object, this
 * file's .text comes first in memory, at address 0:
 *     address 0: j _isr_routine   <- every trap (interrupt or exception)
 *                                    jumps here (the trap vector, mtvec)
 *     address 4: j _start         <- the reset address
 *
 * RISC-V register names used below (ilp32 calling convention):
 *   x1 = ra (return address)   x2 = sp (stack pointer)   x3 = gp (global pointer)
 *   x5..x7, x28..x31 = t0..t6 (temporaries)
 *   x10..x17 = a0..a7 (function arguments / return values)
 * CSRs (control and status registers):
 *   mcause = why the trap happened; bit 31 = 1 for an interrupt
 *   mepc   = address of the instruction that was interrupted / faulted
 *   mie    = per-source interrupt enable bits
 */
.data
.align 2                        // 2^2 = 4-byte alignment
welcome_msg: .asciz "================================================\n===== RISC-V Boot-Up Process Now Complete ======\n================================================\n"

.section .text
.align 2                        // instructions must be 4-byte aligned
.globl _start                   // exported: the linker's ENTRY(_start)

_isr_handler:
	j _isr_routine	   /* address 0: trap vector -> the handler below */
	j _start  	   /* address 4: where a "hard reset" starts execution */

_isr_routine:
	// Make room on the stack for 32 registers of 4 bytes = 128 bytes.
	// The stack grows towards lower addresses, so subtract.
	addi sp, sp, -4*32

	// Save every register the C code might change, so the interrupted
	// program can continue as if nothing happened. Register xN goes to
	// offset 4*(N-1): x1 at 0, x3 at 8, ..., x31 at 120. x2 (sp, offset 4)
	// is not stored: it is the pointer we store through, and it is
	// restored by adding 128 back. x0 is always 0 and needs no saving.
	sw x1, 0(sp)
	sw x3, 8(sp)
	sw x4, 12(sp)
	sw x5, 16(sp)
	sw x6, 20(sp)
	sw x7, 24(sp)
	sw x8, 28(sp)
	sw x9, 32(sp)
	sw x10, 36(sp)
	sw x11, 40(sp)
	sw x12, 44(sp)
	sw x13, 48(sp)
	sw x14, 52(sp)
	sw x15, 56(sp)
	sw x16, 60(sp)
	sw x17, 64(sp)
	sw x18, 68(sp)
	sw x19, 72(sp)
	sw x20, 76(sp)
	sw x21, 80(sp)
	sw x22, 84(sp)
	sw x23, 88(sp)
	sw x24, 92(sp)
	sw x25, 96(sp)
	sw x26, 100(sp)
	sw x27, 104(sp)
	sw x28, 108(sp)
	sw x29, 112(sp)
	sw x30, 116(sp)
	sw x31, 120(sp)

	// t0 = mcause: what caused this trap
	csrr t0, mcause
	// Interrupts have bit 31 (the most significant bit) set, so as an
	// unsigned number mcause is above 0x80000000 for every interrupt
	// number >= 1 (the timer is 0x80000010).
	li t1, 0x80000000
	// If so, it is an interrupt: go to the interrupt path
	bgtu t0,t1, external_irq
	// Otherwise it is an exception (an error, or an ecall). Call
	// handle_exception(a0..a5, a6 = mcause, a7 = syscall number):
	// a6 is the 7th C argument, so copy mcause into it. a1..a5 and a7
	// still hold whatever the program put there before the ecall.
	add a6, t0, zero
	// Cause 11 = "environment call (ecall) from machine mode", used as a
	// system call for printing. Then a0 must keep the caller's argument
	// (e.g. the string address), so skip the next instruction.
	addi t1, zero, 11
	beq t0, t1, skip_init_args
	// Any other exception: a0 = mepc, the address of the faulting
	// instruction, which handle_exception prints
	csrr a0, mepc
	// Debug help (game project): also pass the program's ra and sp at
	// the time of the error, so handle_exception can print them.
	lw   a1, 0(sp)              // ra, saved at 0(sp) above
	addi a2, sp, 4*32           // sp before this handler reserved its 128 bytes
skip_init_args:
	jal handle_exception
	// Back from an ecall (real errors never return). mepc still points
	// AT the ecall instruction; returning there would run it again, an
	// endless loop. Every RV32I instruction is 4 bytes, so mepc + 4 is
	// the next instruction.
	csrr t0, mepc
	addi t0,t0,4
	csrw mepc, t0
	// Restore the registers and return
	j restore

external_irq:
	// a0 = mcause with bit 31 cleared: 0x7fffffff has every bit set
	// except bit 31, so the AND keeps only the interrupt number
	// (0x80000010 & 0x7fffffff = 16 = timer). a0 is the first C argument.
	li t0, 0x7fffffff
	csrr t1, mcause
	and a0, t0, t1
	jal handle_interrupt            // irq.c

restore:
	/* Restore registers from the stack, same offsets as above */
	lw x1, 0(sp)
	lw x3, 8(sp)
	lw x4, 12(sp)
	lw x5, 16(sp)
	lw x6, 20(sp)
	lw x7, 24(sp)
	lw x8, 28(sp)
	lw x9, 32(sp)
	lw x10, 36(sp)
	lw x11, 40(sp)
	lw x12, 44(sp)
	lw x13, 48(sp)
	lw x14, 52(sp)
	lw x15, 56(sp)
	lw x16, 60(sp)
	lw x17, 64(sp)
	lw x18, 68(sp)
	lw x19, 72(sp)
	lw x20, 76(sp)
	lw x21, 80(sp)
	lw x22, 84(sp)
	lw x23, 88(sp)
	lw x24, 92(sp)
	lw x25, 96(sp)
	lw x26, 100(sp)
	lw x27, 104(sp)
	lw x28, 108(sp)
	lw x29, 112(sp)
	lw x30, 116(sp)
	lw x31, 120(sp)
	// Free the 128 bytes: sp is back to its value before the trap
	addi sp, sp, 4*32

	// mret = return from trap: jump to the address in mepc and re-enable
	// interrupts the way they were before the trap
	mret

	/* This is where the application starts after reset */
_start:
	// mie = 0: no interrupt source enabled until main() asks for one
	csrw mie, x0
	// Stack pointer = END of the stack area reserved by the linker
	// script (the stack grows down from there)
	la sp, _stack_end
	// Global pointer: lets the compiler reach small global variables
	// with one instruction (gp +- 2 KB, see the linker script)
	la gp, __global_pointer
	// Print the welcome text with system call 4 (print string):
	// a0 = string address, a7 = 4, then ecall -> handle_exception
	la a0, welcome_msg
	li a7,4
	ecall
	// Jump to main (C code)
	jal main

	// main() should never return; if it does, stop here forever
loop:	j loop
