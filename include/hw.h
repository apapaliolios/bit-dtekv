// Generated using Claude Opus 5.5

/* hw.h - DTEK-V memory map, integer types and register helpers */
#ifndef HW_H
#define HW_H

/* fixed-size integer types (no <stdint.h> with -nostdlib) */
typedef unsigned int   u32;
typedef signed int     s32;
typedef signed short   s16;
typedef signed char    s8;
typedef unsigned short u16;
typedef unsigned char  u8;

/* use an address as a 32-bit device register; volatile so every access happens */
#define REG32(addr) (*(volatile u32 *)(unsigned long)(addr))

/* clock: 30 MHz */
#define CPU_HZ              30000000u

/* LEDs: 10 LEDs, bit n = LED n */
#define LEDS_BASE           0x04000000u
#define LEDS                REG32(LEDS_BASE)

/* switches SW9..SW0: bit n = 1 while SWn is on */
#define SW_BASE             0x04000010u
#define SW_DATA             REG32(SW_BASE + 0x0)

/* interval timer (interrupt 16) */
#define TIMER_BASE          0x04000020u
#define TIMER_STATUS        REG32(TIMER_BASE + 0x0)   /* bit 0 TO, any write clears it */
#define TIMER_CONTROL       REG32(TIMER_BASE + 0x4)
#define TIMER_PERIODL       REG32(TIMER_BASE + 0x8)   /* period - 1, low 16 bits */
#define TIMER_PERIODH       REG32(TIMER_BASE + 0xC)   /* period - 1, high 16 bits */
#define TIMER_CTRL_ITO      0x1u    /* interrupt on timeout */
#define TIMER_CTRL_CONT     0x2u    /* restart automatically */
#define TIMER_CTRL_START    0x4u
#define TIMER_CTRL_STOP     0x8u

/* JTAG UART: terminal output, used by dtekv-lib.c */
#define UART_BASE           0x04000040u

/* 7-segment displays HEX0..HEX5, 0x10 apart, active low (0 = segment on) */
#define HEX_BASE            0x04000050u
#define HEX(n)              REG32(HEX_BASE + 0x10u * (u32)(n))
#define HEX_COUNT           6

/* push button KEY1 (interrupt 18) */
#define BTN_BASE            0x040000d0u
#define BTN_DATA            REG32(BTN_BASE + 0x0)     /* bit 0 = KEY1 held */
#define BTN_IRQMASK         REG32(BTN_BASE + 0x8)     /* 1 = may interrupt */
#define BTN_EDGE            REG32(BTN_BASE + 0xC)     /* latched press, write to clear */

/* GPIO expansion headers (not used) */
#define GPIO0_BASE          0x040000e0u
#define GPIO1_BASE          0x040000f0u

/* VGA pixel buffer DMA controller */
#define VGA_DMA_BASE        0x04000100u
#define VGA_DMA_BUFFER      REG32(VGA_DMA_BASE + 0x0) /* front buffer, write = swap at vsync */
#define VGA_DMA_BACKBUFFER  REG32(VGA_DMA_BASE + 0x4) /* back buffer address */
#define VGA_DMA_RESOLUTION  REG32(VGA_DMA_BASE + 0x8)
#define VGA_DMA_STATUS      REG32(VGA_DMA_BASE + 0xC) /* bit 0 = 1 while a swap is pending */

/* VGA memory: two 320x240 frames, 1 byte per pixel (RRRGGGBB) */
#define VGA_FB_BASE         0x08000000u
#define SCREEN_W            320
#define SCREEN_H            240
#define VGA_FRAME_BYTES     (SCREEN_W * SCREEN_H)            /* 76 800 */
#define VGA_FB0             (VGA_FB_BASE)                    /* 0x08000000 */
#define VGA_FB1             (VGA_FB_BASE + VGA_FRAME_BYTES)  /* 0x08012C00 */

/* interrupt numbers (mcause without bit 31) and their mie bits */
#define IRQ_TIMER           16
#define IRQ_SWITCHES        17
#define IRQ_BUTTON          18
#define MIE_BIT(irq)        (1u << (irq))

#endif
