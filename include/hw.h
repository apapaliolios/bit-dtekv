/* hw.h - DTEK-V memory map, basic integer types and register helpers.
 *
 * Every hardware address the game touches is defined here, so no other
 * file contains a "magic number" address. If the board's memory map ever
 * changes, this is the only file to edit.
 *
 * How the CPU talks to devices (memory-mapped I/O)
 *   The DTEK-V RISC-V core has no special I/O instructions. Instead, each
 *   device (LEDs, switches, timer, VGA controller ...) answers to a small
 *   range of ADDRESSES. A normal load (lw) from such an address reads a
 *   device register, a normal store (sw) writes one. All devices sit in the
 *   0x04000000 region; the VGA pixel memory sits at 0x08000000.
 *
 * Sources for the values: the DTEK-V processor information sheet and the
 * Intel (Altera) IP core user guides for the Interval Timer, the PIO
 * (parallel I/O) core and the VGA Pixel Buffer DMA controller.
 */
#ifndef HW_H
#define HW_H

/* Fixed-size integer types. The C standard only promises minimum sizes for
 * int/short/char, so short names with the size in them make the intent
 * clear. On RV32 (the -mabi=ilp32 ABI in the Makefile): char = 8 bits,
 * short = 16 bits, int = 32 bits. "u" = unsigned, "s" = signed.
 * We cannot use <stdint.h> because the project is built -nostdlib /
 * -ffreestanding (no C library headers beyond the bare minimum).        */
typedef unsigned int   u32;     /* 0 .. 4 294 967 295                    */
typedef signed int     s32;     /* -2 147 483 648 .. 2 147 483 647       */
typedef signed short   s16;     /* -32 768 .. 32 767                     */
typedef signed char    s8;      /* -128 .. 127                           */
typedef unsigned short u16;     /* 0 .. 65 535                           */
typedef unsigned char  u8;      /* 0 .. 255 (one pixel, one tile id)     */

/* REG32(addr) - use a numeric address as a 32-bit device register.
 *
 *   (volatile u32 *)(addr)   turn the number into a pointer to a 32-bit
 *                            word, then
 *   *( ... )                 dereference it, so REG32(x) can be read
 *                            (v = REG32(x)) or written (REG32(x) = v)
 *                            like an ordinary variable.
 *
 * volatile is essential: it tells the compiler the value can change "by
 * itself" (the hardware changes it) and that every write has a side effect
 * (it controls the hardware). Without it, -O3 could keep the value in a
 * register, merge two writes into one, or delete a "useless" read-loop.
 *
 * The cast through (unsigned long) first converts the integer to an
 * integer type that is as wide as a pointer. On the 32-bit board this is
 * a no-op; on the 64-bit Linux simulator (tools/sim) it avoids the
 * "cast to pointer from integer of different size" warning.            */
#define REG32(addr) (*(volatile u32 *)(unsigned long)(addr))

/* ---------------- Clock ----------------
 * The DTEK-V core runs at 30 MHz: 30 000 000 clock cycles per second.
 * Used by timer.c to turn "interrupts per second" into a cycle count.  */
#define CPU_HZ              30000000u

/* ---------------- LEDs ----------------
 * 10 red LEDs, LEDR9..LEDR0. Writing a word turns LED n on when bit n is 1
 * (active high). Bits 31..10 are ignored by the hardware.               */
#define LEDS_BASE           0x04000000u
#define LEDS                REG32(LEDS_BASE)

/* ---------------- Slide switches SW9..SW0 ----------------
 * Intel PIO core, input only. Reading the data register (+0x0) gives the
 * CURRENT position of all switches: bit n = 1 while switch SWn is up (on).
 * The switch PIO can raise interrupt 17, but the game polls it instead.  */
#define SW_BASE             0x04000010u
#define SW_DATA             REG32(SW_BASE + 0x0)

/* ---------------- Interval timer (interrupt 16) ----------------
 * Intel Interval Timer core. Registers are 16 bits wide but sit at
 * 32-bit (4-byte) spacing, hence the offsets 0x0, 0x4, 0x8, 0xC.
 *
 *  +0x0 status  : bit0 TO  = 1 when the counter has reached 0 ("timeout").
 *                            It stays 1 until software writes to the
 *                            status register, which clears it. While TO=1
 *                            (and ITO=1) the interrupt line stays active.
 *                 bit1 RUN = 1 while the counter is counting (read only).
 *  +0x4 control : bit0 ITO   = 1: raise an interrupt on every timeout
 *                 bit1 CONT  = 1: after reaching 0, reload the period and
 *                                 keep going (periodic); 0 = stop (one-shot)
 *                 bit2 START = writing 1 starts the counter
 *                 bit3 STOP  = writing 1 stops the counter
 *  +0x8 periodl : bits 15..0  of the start value (period - 1)
 *  +0xC periodh : bits 31..16 of the start value (period - 1)
 *
 * The counter counts DOWN from the start value to 0 and the timeout
 * happens on the step after 0, so a start value of N gives a period of
 * N + 1 cycles. That is why timer.c writes period - 1.                    */
#define TIMER_BASE          0x04000020u
#define TIMER_STATUS        REG32(TIMER_BASE + 0x0)
#define TIMER_CONTROL       REG32(TIMER_BASE + 0x4)
#define TIMER_PERIODL       REG32(TIMER_BASE + 0x8)
#define TIMER_PERIODH       REG32(TIMER_BASE + 0xC)
#define TIMER_CTRL_ITO      0x1u    /* bit 0 = 1 << 0 */
#define TIMER_CTRL_CONT     0x2u    /* bit 1 = 1 << 1 */
#define TIMER_CTRL_START    0x4u    /* bit 2 = 1 << 2 */
#define TIMER_CTRL_STOP     0x8u    /* bit 3 = 1 << 3 */

/* ---------------- JTAG UART ----------------
 * Text output to the terminal on the PC (over the USB-Blaster cable).
 * Used only by print() / print_dec() in dtekv-lib.c, which has its own
 * copy of the address; listed here to complete the memory map.        */
#define UART_BASE           0x04000040u

/* ---------------- 7-segment displays HEX0..HEX5 ----------------
 * Six displays, one register each, 0x10 (16) bytes apart:
 *     HEX0 = 0x04000050, HEX1 = 0x04000060, ..., HEX5 = 0x040000A0.
 * HEX(n) computes that address: base + 16 * n. The (u32) cast keeps the
 * multiplication unsigned whatever type n has.
 * Bits 6..0 of the register drive segments g..a (bit 0 = a, the top bar).
 * The segments are ACTIVE LOW: a 0 bit turns the segment ON, a 1 turns it
 * off, so 0xFF (or 0x7F) is a blank display. See hud.c.                 */
#define HEX_BASE            0x04000050u
#define HEX(n)              REG32(HEX_BASE + 0x10u * (u32)(n))
#define HEX_COUNT           6

/* ---------------- Push button KEY1 (interrupt 18) ----------------
 * Intel PIO core, input only, with edge capture. Register layout:
 *  +0x0 data          : current level of the button, bit 0 = KEY1
 *  +0x8 interruptmask : bit n = 1 lets input n raise the interrupt
 *  +0xC edgecapture   : bit n becomes 1 when input n CHANGES (an "edge")
 *                       and STAYS 1 until software writes to the register.
 *                       Depending on how the PIO core was configured, a
 *                       write clears either all bits or only the bits
 *                       written as 1; writing all 1s works for both. This
 *                       remembers a press even if the program was busy
 *                       and missed the moment it happened.
 * (+0x4 is the direction register, unused for an input-only PIO.)        */
#define BTN_BASE            0x040000d0u
#define BTN_DATA            REG32(BTN_BASE + 0x0)
#define BTN_IRQMASK         REG32(BTN_BASE + 0x8)
#define BTN_EDGE            REG32(BTN_BASE + 0xC)

/* ---------------- GPIO expansion headers ----------------
 * Two 32-bit general purpose I/O ports on the board's pin headers. Not
 * used by the game; reserved for an optional external controller.      */
#define GPIO0_BASE          0x040000e0u
#define GPIO1_BASE          0x040000f0u

/* ---------------- VGA Pixel Buffer DMA controller ----------------
 * This controller reads ("DMA" = direct memory access, no CPU needed) one
 * frame of pixels from memory 60 times per second and sends it to the VGA
 * monitor. It knows two buffer addresses, which is what makes double
 * buffering possible (see vga.c):
 *  +0x0 Buffer     : address of the FRONT buffer (the one shown now).
 *                    WRITING any value here does not set the address: it
 *                    requests a SWAP of front and back buffer, which the
 *                    controller performs at the end of the current frame
 *                    (vertical sync), so the picture never tears.
 *  +0x4 BackBuffer : address of the BACK buffer (the one we draw into).
 *                    Readable and writable; after a swap it holds the old
 *                    front buffer's address.
 *  +0x8 Resolution : Y size in bits 31..16, X size in bits 15..0 (read
 *                    only; 240 and 320 here).
 *  +0xC Status     : bit0 S = 1 from the swap request until the swap has
 *                    actually happened at vsync, then 0 again.            */
#define VGA_DMA_BASE        0x04000100u
#define VGA_DMA_BUFFER      REG32(VGA_DMA_BASE + 0x0)
#define VGA_DMA_BACKBUFFER  REG32(VGA_DMA_BASE + 0x4)
#define VGA_DMA_RESOLUTION  REG32(VGA_DMA_BASE + 0x8)
#define VGA_DMA_STATUS      REG32(VGA_DMA_BASE + 0xC)

/* ---------------- VGA pixel memory ----------------
 * 0x08000000 .. 0x080257FF = 0x25800 = 153 600 bytes, exactly two frames
 * of 320 x 240 pixels at 1 byte per pixel (RRRGGGBB, see vga.h):
 *     one frame = 320 * 240 = 76 800 bytes, two frames = 153 600 bytes.
 * Frame 0 starts at the base, frame 1 directly after it (+76 800 =
 * 0x08012C00). Inside a frame, pixel (x, y) is at byte y * 320 + x:
 * rows are stored one after the other, top row first.                    */
#define VGA_FB_BASE         0x08000000u
#define SCREEN_W            320         /* pixels per row                  */
#define SCREEN_H            240         /* rows                            */
#define VGA_FRAME_BYTES     (SCREEN_W * SCREEN_H)       /* 76 800          */
#define VGA_FB0             (VGA_FB_BASE)                   /* 0x08000000 */
#define VGA_FB1             (VGA_FB_BASE + VGA_FRAME_BYTES) /* 0x08012C00 */

/* ---------------- Interrupt numbers ----------------
 * When an external interrupt happens, the RISC-V CSR mcause holds
 * 0x80000000 | number: bit 31 = 1 means "interrupt" (not exception), and
 * bits 30..0 identify the source. boot.S removes bit 31 and passes the
 * number to handle_interrupt() in irq.c.
 * The same number is the bit position of that source's enable bit in the
 * mie CSR (machine interrupt enable), so MIE_BIT(n) = 1 << n is the mask
 * to pass to enable_interrupt(); e.g. MIE_BIT(16) = 0x10000.             */
#define IRQ_TIMER           16
#define IRQ_SWITCHES        17
#define IRQ_BUTTON          18
#define MIE_BIT(irq)        (1u << (irq))

#endif /* HW_H */
