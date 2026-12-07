/* vga.c - pixel drawing on the DTEK-V VGA Pixel Buffer DMA controller.
 *
 * Pixel memory
 *   One frame is 320 x 240 bytes, 1 byte per pixel in RRRGGGBB format
 *   (see RGB8 in vga.h). Rows are stored one after another, top row
 *   first, so pixel (x, y) is at byte offset y * 320 + x from the start
 *   of the frame, and moving one row down = +320 bytes.
 *
 * Double buffering
 *   Two frames live in VGA memory: FB0 at 0x08000000 and FB1 right after
 *   it. The DMA controller continuously sends the FRONT buffer to the
 *   monitor; the program draws only into the BACK buffer. When a frame is
 *   complete, vga_present() asks the controller to swap the two at the
 *   end of the current screen refresh (vertical sync). The monitor
 *   therefore only ever shows complete frames: no flicker from seeing the
 *   sky cleared before the tiles are drawn, and no "tearing".
 *
 * Single-buffer fallback
 *   If the controller does not keep the BackBuffer address or never
 *   completes a swap (some emulators), vga_init() / vga_present() switch to
 *   drawing straight into FB0, the visible frame. The game still works,
 *   but half-drawn frames can flicker. VGA_SINGLE_BUFFER (vga.h) forces
 *   this mode from the start.
 *
 * Every drawing function clips to the screen: pixels outside
 * 0 <= x < 320, 0 <= y < 240 are skipped, because writing them would
 * land in the wrong row or outside the frame buffer.
 */
#include "vga.h"
#include "font.h"
/* terminal output, from the course dtekv-lib.c (same style as main.c) */
extern void print(const char *);
extern void print_hex32(unsigned int);

/* Address of the buffer we are currently drawing into. volatile because
 * it points at device memory that the DMA controller also reads. */
static volatile u8 *g_back;
static int s_single = VGA_SINGLE_BUFFER;  /* 1 = draw straight into shown frame */

/* Address of the frame the controller is showing right now (its Buffer
 * register). Single-buffer mode must draw HERE, not blindly into FB0:
 * after a swap the visible frame can be FB1. Anything outside the two
 * frames (e.g. an emulator that does not model the register) -> FB0. */
static u32 front_buffer(void) {
    u32 f = VGA_DMA_BUFFER;
    return (f == VGA_FB0 || f == VGA_FB1) ? f : VGA_FB0;
}

/* Called when double buffering does not work: from now on draw straight
 * into the visible frame, and say so on the terminal. */
static void fall_back_to_single(const char *why) {
    s_single = 1;
    g_back = (volatile u8 *)(unsigned long)front_buffer();
    print("VGA: single-buffer mode (");
    print(why);
    print("), drawing into ");
    print_hex32((u32)(unsigned long)g_back);
    print("\n");
}

/* Choose the buffers and start with a black screen (both buffers when
 * double buffering). */
void vga_init(void) {
    if (!s_single) {
        VGA_DMA_BACKBUFFER = VGA_FB1;
        /* a VGA controller (or emulator) that does not keep the value
         * cannot double-buffer: draw directly into the visible frame */
        if (VGA_DMA_BACKBUFFER != VGA_FB1) {
            fall_back_to_single("BackBuffer not writable");
        }
    }
    g_back = (volatile u8 *)(unsigned long)(s_single ? front_buffer() : VGA_FB1);
    vga_clear(COLOR_BLACK);
    vga_present();
    vga_clear(COLOR_BLACK);
}

/* Show the frame just drawn and continue in the other buffer.
 *
 * We tell the controller explicitly WHICH frame to show: BackBuffer = the
 * frame we just finished, then a write to Buffer swaps it to the front at
 * the next vsync. We then draw into the other frame, which we know is no
 * longer on screen. This does not depend on what BackBuffer reads back
 * after a swap. On our board it kept its old value after a swap (test
 * output: "swap had no effect"), while the web emulator exchanges the
 * two, so reading it back to find the next buffer only worked in the
 * emulator.
 *
 * In single-buffer mode there is nothing to swap and it returns at once;
 * the frame rate itself comes from the 60 Hz timer (see main.c). */
void vga_present(void) {
    u32 done = (u32)(unsigned long)g_back;    /* the frame just finished   */
    u32 timeout = 2000000;                    /* well over one 60 Hz frame */

    if (s_single) return;                     /* nothing to swap           */

    VGA_DMA_BACKBUFFER = done;                /* this frame should be shown ... */
    VGA_DMA_BUFFER = 1;                       /* ... swap it in at next vsync   */
    while ((VGA_DMA_STATUS & 1u) && --timeout)
        ;                                     /* S = 1 until the swap is done   */

    if (timeout == 0) {                       /* controller never swapped */
        fall_back_to_single("swap timed out");
        return;
    }
    /* draw the next frame into the buffer that is not on screen */
    g_back = (volatile u8 *)(unsigned long)(done == VGA_FB0 ? VGA_FB1 : VGA_FB0);
}

/* Fill the whole back buffer with one colour (used to draw the sky). */
void vga_clear(u8 color) {
#ifdef VGA_BYTE_CLEAR
    /* Experiment (make BYTECLEAR=1): one byte per store (sb), i.e. 76 800
     * stores per frame instead of 19 200 word stores. Compare the D$ stall
     * and memory-instruction counters with the normal build. */
    volatile u8 *b = g_back;
    int k;
    for (k = 0; k < VGA_FRAME_BYTES; k++) b[k] = color;
#else
    /* Write 4 pixels per store instruction (sw = 32 bits = 4 bytes)
     * instead of 1 (sb): a quarter of the memory operations. Frame
     * buffers start at word-aligned addresses, so word stores are legal. */
    volatile u32 *p = (volatile u32 *)g_back;
    /* color * 0x01010101 copies the byte into all 4 bytes of the word:
     * 0xAB * 0x01010101 = 0xAB000000 + 0xAB0000 + 0xAB00 + 0xAB = 0xABABABAB */
    u32 word = color * 0x01010101u;
    int i;
    /* 76 800 bytes / 4 = 19 200 words. The loop is unrolled 4 times (4
     * stores per pass, i += 4), so the loop counter and branch run only
     * 4 800 times instead of 19 200. 19 200 is divisible by 4, so no
     * words are left over. */
    for (i = 0; i < VGA_FRAME_BYTES / 4; i += 4) {
        p[i] = word; p[i + 1] = word; p[i + 2] = word; p[i + 3] = word;
    }
#endif
}

/* Solid rectangle, top-left (x, y), w x h pixels, clipped to the screen. */
void vga_fill_rect(int x, int y, int w, int h, u8 color) {
    int row, col;
    /* Clip: cut off the parts outside the screen.
     * Left edge: if x is negative, the first -x columns are off screen;
     * w += x shrinks the width by that much (x is negative) and the
     * rectangle starts at column 0. Same for the top. Right/bottom: if
     * the rectangle would end past 320/240, shorten it to end there. */
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;           /* nothing left on screen */

    for (row = 0; row < h; row++) {
        /* start of this row of the rectangle: offset (y + row) * 320 + x */
        volatile u8 *dst = g_back + (y + row) * SCREEN_W + x;
        for (col = 0; col < w; col++)
            dst[col] = color;
    }
}

/* Draw a 16x16 tile with no transparency (every pixel is copied). Used
 * for the solid level blocks (TF_OPAQUE tiles), which are the bulk of the
 * drawing work, so it has a fast path. 'pixels' = 256 bytes, row by row. */
void vga_draw_tile16(int x, int y, const u8 *pixels) {
    int row, col;

    /* Completely off screen: a tile at x <= -16 ends at x + 15 <= -1. */
    if (x <= -16 || x >= SCREEN_W || y <= -16 || y >= SCREEN_H) return;

    /* Completely on screen: no per-pixel clipping needed. */
    if (x >= 0 && y >= 0 && x + 16 <= SCREEN_W && y + 16 <= SCREEN_H) {
        /* Fast path: copy 4 pixels per load/store (32-bit words). RV32
         * requires a word access to use an address divisible by 4
         * ("aligned"); x & 3 is the remainder of x / 4, so (x & 3) == 0
         * means x is a multiple of 4. Each screen row starts at y * 320,
         * and 320 is a multiple of 4, so only x decides the alignment of
         * the destination. The source must be aligned too; the sprite
         * arrays are declared __attribute__((aligned(4))) for this. With
         * the camera scrolling pixel by pixel, x is a multiple of 4 only
         * part of the time; otherwise the byte loop below is used. */
        if ((x & 3) == 0 && (((unsigned long)pixels) & 3) == 0) {
            const u32 *src = (const u32 *)pixels;
            for (row = 0; row < 16; row++) {
                volatile u32 *dst =
                    (volatile u32 *)(g_back + (y + row) * SCREEN_W + x);
                dst[0] = src[0]; dst[1] = src[1];   /* 4 words = 16 pixels */
                dst[2] = src[2]; dst[3] = src[3];
                src += 4;                           /* next row of the tile:
                                                       4 words = 16 bytes */
            }
        } else {
            /* not aligned: copy byte by byte (16 stores per row) */
            for (row = 0; row < 16; row++) {
                volatile u8 *dst = g_back + (y + row) * SCREEN_W + x;
                const u8 *src = pixels + row * 16;  /* tile row = 16 bytes */
                for (col = 0; col < 16; col++) dst[col] = src[col];
            }
        }
        return;
    }

    /* Partly visible (at a screen edge): test every pixel. sy / sx are
     * the screen coordinates of the tile pixel (row, col). */
    for (row = 0; row < 16; row++) {
        int sy = y + row;
        if (sy < 0 || sy >= SCREEN_H) continue;
        for (col = 0; col < 16; col++) {
            int sx = x + col;
            if (sx < 0 || sx >= SCREEN_W) continue;
            g_back[sy * SCREEN_W + sx] = pixels[row * 16 + col];
        }
    }
}

/* Draw a w x h image with transparency: pixels equal to
 * COLOR_TRANSPARENT are skipped so the background shows through. With
 * flip_x != 0 the image is mirrored left-right, so one picture serves
 * for facing both directions. Clipped per pixel. */
void vga_draw_sprite(int x, int y, int w, int h, const u8 *pixels, int flip_x) {
    int row, col;
    for (row = 0; row < h; row++) {
        int sy = y + row;                               /* screen row */
        if (sy < 0 || sy >= SCREEN_H) continue;
        volatile u8 *dst_row = g_back + sy * SCREEN_W;  /* start of screen row */
        const u8 *src_row = pixels + row * w;           /* start of image row  */
        for (col = 0; col < w; col++) {
            int sx = x + col;                           /* screen column */
            u8 c;
            if (sx < 0 || sx >= SCREEN_W) continue;
            /* mirrored: read the image row from the other end, so the
             * leftmost drawn column (x) gets image column w-1, x + 1 gets
             * w-2, ... */
            c = flip_x ? src_row[w - 1 - col] : src_row[col];
            if (c != COLOR_TRANSPARENT) dst_row[sx] = c;
        }
    }
}

/* ---------------- Text (3x5 font, scaled) ---------------- */

/* Draw one character with its top-left corner at (x, y). Each of the 3x5
 * font pixels becomes a scale x scale filled square, so the character is
 * 3*scale wide and 5*scale tall. */
void vga_draw_char(int x, int y, char c, u8 color, int scale) {
    u16 bits;
    int row, col;
    /* The font only has upper-case letters. In ASCII, 'a'..'z' are
     * 'A'..'Z' + 32, so c - 'a' + 'A' converts lower to upper case. */
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c < FONT_FIRST || c > FONT_LAST) return;          /* no glyph: draw nothing */
    bits = font3x5[c - FONT_FIRST];       /* the table starts at FONT_FIRST (' ' = 32),
                                             so character c is entry c - 32 */
    /* A glyph is 15 bits: 5 rows of 3 pixels, packed row by row with the
     * top-left pixel in bit 14 and the bottom-right in bit 0. Pixel
     * (row, col) is number row*3 + col when counting from the top-left,
     * so its bit is 14 - (row*3 + col). 1u << that bit makes a mask with
     * just that bit set; & tests it. Example: row 0, col 0 -> bit 14;
     * row 4, col 2 -> bit 14 - 14 = 0. */
    for (row = 0; row < 5; row++)
        for (col = 0; col < 3; col++)
            if (bits & (1u << (14 - (row * 3 + col))))
                vga_fill_rect(x + col * scale, y + row * scale,
                              scale, scale, color);
}

/* Draw a '\0'-terminated string left to right. */
void vga_draw_text(int x, int y, const char *s, u8 color, int scale) {
    while (*s) {
        vga_draw_char(x, y, *s++, color, scale);
        x += 4 * scale;                  /* advance 4 font pixels: 3 for the
                                            glyph + 1 blank column of spacing */
    }
}

/* Width of s in pixels: n characters of 4 font pixels each (3 + 1
 * space), minus the trailing space after the last character, all times
 * scale. E.g. "AB" at scale 1 = 2*4 - 1 = 7 px. Used to centre text. */
int vga_text_width(const char *s, int scale) {
    int n = 0;
    while (s[n]) n++;                     /* string length */
    return n > 0 ? n * 4 * scale - scale : 0;
}

/* Draw value in decimal, padded with leading zeros to at least min_digits
 * digits (e.g. score 1200 with min_digits 6 -> "001200"). */
void vga_draw_number(int x, int y, u32 value, int min_digits,
                     u8 color, int scale) {
    char buf[11];                         /* a u32 has at most 10 decimal digits
                                             (4 294 967 295); 11 leaves a spare */
    int n = 0, i;
    /* Collect the digits lowest first: value % 10 is the last digit,
     * value / 10 removes it. '0' + d turns digit d (0-9) into its ASCII
     * character. do-while so that value 0 still gives one digit "0". */
    do {
        buf[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value && n < 10);
    while (n < min_digits && n < 10) buf[n++] = '0';    /* zero padding (stored
                                                           at the "high" end) */
    /* buf holds the digits in reverse order, so draw it back to front */
    for (i = n - 1; i >= 0; i--) {
        vga_draw_char(x, y, buf[i], color, scale);
        x += 4 * scale;
    }
}

/* ---------------- VGA self-test (make VGATEST=1) ----------------
 * Hardware check for "the monitor shows nothing". Writes 8 vertical colour
 * bars straight into BOTH frame buffers, so they are visible whichever
 * buffer the DMA controller is showing, without any swap. Then prints the
 * controller's registers on the terminal and stops.
 *   Bars on screen   -> monitor, cable and adapter work; look at the game code.
 *   Nothing / "no signal" -> the problem is the adapter, cable or monitor input. */
void vga_selftest(void) {
    static const u8 bars[8] = { 0xFF, 0xFC, 0x1F, 0x1C,    /* white yellow cyan green */
                                0xE3, 0xE0, 0x03, 0x00 };  /* magenta red blue black  */
    volatile u8 *fb0 = (volatile u8 *)(unsigned long)VGA_FB0;
    volatile u8 *fb1 = (volatile u8 *)(unsigned long)VGA_FB1;
    int x, y;
    for (y = 0; y < SCREEN_H; y++)
        for (x = 0; x < SCREEN_W; x++) {
            u8 c = bars[x / (SCREEN_W / 8)];
            fb0[y * SCREEN_W + x] = c;
            fb1[y * SCREEN_W + x] = c;
        }
    /* One swap: harmless on the board (both buffers hold the same bars),
     * but needed in the web emulator, which only redraws on a swap. */
    {
        u32 timeout = 2000000;
        VGA_DMA_BUFFER = 1;
        while ((VGA_DMA_STATUS & 1u) && --timeout)
            ;
    }
    print("VGA self-test: colour bars written to both buffers\n");
    print("  Buffer (front) = "); print_hex32(VGA_DMA_BUFFER);     print("\n");
    print("  BackBuffer     = "); print_hex32(VGA_DMA_BACKBUFFER); print("\n");
    print("  Resolution     = "); print_hex32(VGA_DMA_RESOLUTION); print("  (expect 0x00f00140 = 240 x 320)\n");
    print("  Status         = "); print_hex32(VGA_DMA_STATUS);     print("\n");
    for (;;) { }
}
