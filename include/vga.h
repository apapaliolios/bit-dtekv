/* vga.h - drawing to the 320x240 screen with double buffering (code in vga.c) */
#ifndef VGA_H
#define VGA_H

#include "hw.h"

/* pack r (0-7), g (0-7), b (0-3) into one RRRGGGBB byte */
#define RGB8(r, g, b)  ((u8)((((r) & 7) << 5) | (((g) & 7) << 2) | ((b) & 3)))

/* magenta, sprite pixels with this colour are skipped */
#define COLOR_TRANSPARENT  0xE3

/* common colours */
#define COLOR_BLACK   RGB8(0, 0, 0)
#define COLOR_WHITE   RGB8(7, 7, 3)
#define COLOR_RED     RGB8(7, 0, 0)
#define COLOR_GREEN   RGB8(0, 7, 0)
#define COLOR_BLUE    RGB8(0, 0, 3)
#define COLOR_YELLOW  RGB8(7, 7, 0)
#define COLOR_SKY     RGB8(3, 5, 3)
#define COLOR_GRAY    RGB8(3, 3, 1)

/* set to 1 to draw straight to the screen if double buffering breaks */
#ifndef VGA_SINGLE_BUFFER
#define VGA_SINGLE_BUFFER 0
#endif

void vga_selftest(void);                /* colour bar test (make VGATEST=1) */
void vga_init(void);                    /* set up the buffers */
void vga_present(void);                 /* show the finished frame */
void vga_clear(u8 color);               /* fill the screen with one colour */
void vga_fill_rect(int x, int y, int w, int h, u8 color);      /* filled rectangle */
void vga_draw_tile16(int x, int y, const u8 *pixels);          /* 16x16 tile, no transparency */
void vga_draw_sprite(int x, int y, int w, int h,
                     const u8 *pixels, int flip_x);            /* sprite with transparency */
/* text drawing with the small 3x5 font */
void vga_draw_char(int x, int y, char c, u8 color, int scale);
void vga_draw_text(int x, int y, const char *s, u8 color, int scale);
void vga_draw_number(int x, int y, u32 value, int min_digits,
                     u8 color, int scale);       /* number with leading zeros */
int  vga_text_width(const char *s, int scale);   /* text width in pixels */

#endif
