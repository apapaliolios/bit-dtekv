/* vga.c - drawing on the VGA pixel buffer, double buffered
 *
 * We draw into the back buffer and vga_present() swaps it in at vsync.
 * If the controller can't double-buffer (some emulators), we fall back
 * to drawing straight into the visible frame. All drawing is clipped.
 */
#include "vga.h"
#include "font.h"
extern void print(const char *);           /* dtekv-lib.c */
extern void print_hex32(unsigned int);

static volatile u8 *g_back;
static int s_single = VGA_SINGLE_BUFFER;

/* the frame on screen; after a swap it may be FB1, so don't assume FB0 */
static u32 front_buffer(void) {
    u32 f = VGA_DMA_BUFFER;
    return (f == VGA_FB0 || f == VGA_FB1) ? f : VGA_FB0;
}

static void fall_back_to_single(const char *why) {
    s_single = 1;
    g_back = (volatile u8 *)(unsigned long)front_buffer();
    print("VGA: single-buffer mode (");
    print(why);
    print("), drawing into ");
    print_hex32((u32)(unsigned long)g_back);
    print("\n");
}

void vga_init(void) {
    if (!s_single) {
        VGA_DMA_BACKBUFFER = VGA_FB1;
        if (VGA_DMA_BACKBUFFER != VGA_FB1) {
            fall_back_to_single("BackBuffer not writable");
        }
    }
    g_back = (volatile u8 *)(unsigned long)(s_single ? front_buffer() : VGA_FB1);
    vga_clear(COLOR_BLACK);
    vga_present();
    vga_clear(COLOR_BLACK);
}

/* Set BackBuffer explicitly to the finished frame instead of reading it
 * back after a swap: the board keeps the old value while the emulator
 * exchanges the two, so only this works on both. */
void vga_present(void) {
    u32 done = (u32)(unsigned long)g_back;
    u32 timeout = 2000000;                    /* well over one frame */

    if (s_single) return;

    VGA_DMA_BACKBUFFER = done;
    VGA_DMA_BUFFER = 1;                       /* swap at next vsync */
    while ((VGA_DMA_STATUS & 1u) && --timeout)
        ;

    if (timeout == 0) {
        fall_back_to_single("swap timed out");
        return;
    }
    g_back = (volatile u8 *)(unsigned long)(done == VGA_FB0 ? VGA_FB1 : VGA_FB0);
}

void vga_clear(u8 color) {
    /* word stores, unrolled 4x */
    volatile u32 *p = (volatile u32 *)g_back;
    u32 word = color * 0x01010101u;           /* byte repeated 4 times */
    int i;
    for (i = 0; i < VGA_FRAME_BYTES / 4; i += 4) {
        p[i] = word; p[i + 1] = word; p[i + 2] = word; p[i + 3] = word;
    }
}

void vga_fill_rect(int x, int y, int w, int h, u8 color) {
    int row, col;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;

    for (row = 0; row < h; row++) {
        volatile u8 *dst = g_back + (y + row) * SCREEN_W + x;
        for (col = 0; col < w; col++)
            dst[col] = color;
    }
}

/* opaque 16x16 tile */
void vga_draw_tile16(int x, int y, const u8 *pixels) {
    int row, col;

    if (x <= -16 || x >= SCREEN_W || y <= -16 || y >= SCREEN_H) return;

    if (x >= 0 && y >= 0 && x + 16 <= SCREEN_W && y + 16 <= SCREEN_H) {
        /* word copy when both ends are 4-byte aligned (rows are 320 bytes,
         * so only x matters for the destination; sprites are aligned(4)) */
        if ((x & 3) == 0 && (((unsigned long)pixels) & 3) == 0) {
            const u32 *src = (const u32 *)pixels;
            for (row = 0; row < 16; row++) {
                volatile u32 *dst =
                    (volatile u32 *)(g_back + (y + row) * SCREEN_W + x);
                dst[0] = src[0]; dst[1] = src[1];
                dst[2] = src[2]; dst[3] = src[3];
                src += 4;
            }
        } else {
            for (row = 0; row < 16; row++) {
                volatile u8 *dst = g_back + (y + row) * SCREEN_W + x;
                const u8 *src = pixels + row * 16;
                for (col = 0; col < 16; col++) dst[col] = src[col];
            }
        }
        return;
    }

    /* partly off screen: clip per pixel */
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

/* skips COLOR_TRANSPARENT pixels; flip_x mirrors horizontally */
void vga_draw_sprite(int x, int y, int w, int h, const u8 *pixels, int flip_x) {
    int row, col;
    for (row = 0; row < h; row++) {
        int sy = y + row;
        if (sy < 0 || sy >= SCREEN_H) continue;
        volatile u8 *dst_row = g_back + sy * SCREEN_W;
        const u8 *src_row = pixels + row * w;
        for (col = 0; col < w; col++) {
            int sx = x + col;
            u8 c;
            if (sx < 0 || sx >= SCREEN_W) continue;
            c = flip_x ? src_row[w - 1 - col] : src_row[col];
            if (c != COLOR_TRANSPARENT) dst_row[sx] = c;
        }
    }
}

/* ---------------- text (3x5 font, scaled) ---------------- */

void vga_draw_char(int x, int y, char c, u8 color, int scale) {
    u16 bits;
    int row, col;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');   /* font is upper case only */
    if (c < FONT_FIRST || c > FONT_LAST) return;
    bits = font3x5[c - FONT_FIRST];
    /* bit 14 = top-left pixel, bit 0 = bottom-right */
    for (row = 0; row < 5; row++)
        for (col = 0; col < 3; col++)
            if (bits & (1u << (14 - (row * 3 + col))))
                vga_fill_rect(x + col * scale, y + row * scale,
                              scale, scale, color);
}

void vga_draw_text(int x, int y, const char *s, u8 color, int scale) {
    while (*s) {
        vga_draw_char(x, y, *s++, color, scale);
        x += 4 * scale;                  /* 3 px glyph + 1 px gap */
    }
}

/* no gap after the last character */
int vga_text_width(const char *s, int scale) {
    int n = 0;
    while (s[n]) n++;
    return n > 0 ? n * 4 * scale - scale : 0;
}

/* decimal, zero-padded to min_digits */
void vga_draw_number(int x, int y, u32 value, int min_digits,
                     u8 color, int scale) {
    char buf[11];
    int n = 0, i;
    do {                                  /* digits in reverse order */
        buf[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value && n < 10);
    while (n < min_digits && n < 10) buf[n++] = '0';
    for (i = n - 1; i >= 0; i--) {
        vga_draw_char(x, y, buf[i], color, scale);
        x += 4 * scale;
    }
}

/* ---------------- self-test (make VGATEST=1) ----------------
 * Colour bars in both buffers, then dumps the controller registers.
 * Bars visible = display path works; nothing = adapter/cable/monitor. */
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
    /* the web emulator only redraws on a swap */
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
