/* vga.h - 320x240 pixels, 8-bit colour (RRRGGGBB), double-buffered drawing.
 * All drawing goes into the BACK buffer; vga_present() makes it visible.
 * Coordinates are screen pixels, (0, 0) = top-left. Everything is clipped
 * to the screen, so drawing partly (or fully) off screen is safe.
 */
#ifndef VGA_H
#define VGA_H

#include "hw.h"

/* RGB8(r, g, b) - build a 1-byte colour.
 * The byte is split into three fields:   bit  7 6 5 | 4 3 2 | 1 0
 *                                             R R R | G G G | B B
 * Red and green get 3 bits (values 0-7), blue only 2 (0-3), because the
 * eye is least sensitive to blue and 3+3+2 = 8 bits fills one byte.
 * & 7 / & 3 keep each value inside its field, << 5 moves red to bits
 * 7..5, << 2 moves green to bits 4..2, and | combines them.
 * Example: RGB8(7, 7, 3) = 111 111 11 = 0xFF = white.                 */
#define RGB8(r, g, b)  ((u8)((((r) & 7) << 5) | (((g) & 7) << 2) | ((b) & 3)))

/* "Colour key" for transparency: pixels with this value are NOT drawn by
 * vga_draw_sprite, so the background shows through.
 * 0xE3 = 111 000 11 = full red + full blue = bright magenta, a colour
 * the art never needs. The asset tools refuse/alter any real colour that
 * would equal it.                                                        */
#define COLOR_TRANSPARENT  0xE3

/* Named colours used by the HUD and menus (r 0-7, g 0-7, b 0-3). */
#define COLOR_BLACK   RGB8(0, 0, 0)     /* 0x00 */
#define COLOR_WHITE   RGB8(7, 7, 3)     /* 0xFF */
#define COLOR_RED     RGB8(7, 0, 0)     /* 0xE0 */
#define COLOR_GREEN   RGB8(0, 7, 0)     /* 0x1C */
#define COLOR_BLUE    RGB8(0, 0, 3)     /* 0x03 */
#define COLOR_YELLOW  RGB8(7, 7, 0)     /* 0xFC */
#define COLOR_SKY     RGB8(3, 5, 3)     /* 0x77, light blue */
#define COLOR_GRAY    RGB8(3, 3, 1)     /* 0x6D */

/* Set to 1 (e.g. with -DVGA_SINGLE_BUFFER=1) if double buffering
 * misbehaves on your board: everything is then drawn straight into the
 * visible buffer. Expect flicker, because the monitor can show a frame
 * that is only half drawn, but it works. vga.c also falls back to this
 * mode by itself if the controller does not swap buffers. #ifndef lets
 * the compiler command line override the default of 0.                 */
#ifndef VGA_SINGLE_BUFFER
#define VGA_SINGLE_BUFFER 0
#endif

void vga_selftest(void);                /* make VGATEST=1: colour bars, no game */
void vga_init(void);                    /* set up both buffers, clear to black */
void vga_present(void);                 /* request swap at next vsync and wait */
void vga_clear(u8 color);               /* fill the whole back buffer          */
void vga_fill_rect(int x, int y, int w, int h, u8 color);      /* solid, clipped */
void vga_draw_tile16(int x, int y, const u8 *pixels);          /* 16x16, opaque  */
void vga_draw_sprite(int x, int y, int w, int h,
                     const u8 *pixels, int flip_x);            /* w x h, skips
                                                                  COLOR_TRANSPARENT */
/* Text in the 3x5 font (font.c); every font pixel becomes a scale x scale
 * square, so one character is 3*scale wide and 5*scale tall. */
void vga_draw_char(int x, int y, char c, u8 color, int scale);
void vga_draw_text(int x, int y, const char *s, u8 color, int scale);
void vga_draw_number(int x, int y, u32 value, int min_digits,
                     u8 color, int scale);       /* decimal, zero-padded */
int  vga_text_width(const char *s, int scale);   /* width of s in pixels */

#endif
