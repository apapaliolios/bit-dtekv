#!/usr/bin/env python3
"""png2c.py - convert a PNG you drew (e.g. in Piskel / Aseprite / GIMP) to a
DTEK-V sprite array in RRRGGGBB format.

    pip install pillow
    python3 tools/png2c.py hero.png spr_hero            > src/my_hero.c
    python3 tools/png2c.py sheet.png spr_hero --tile 16  > src/my_hero.c
        (--tile N cuts a sprite sheet into NxN frames: spr_hero_0, spr_hero_1 ...)

Pixels with alpha < 128 (more than half transparent) become
COLOR_TRANSPARENT (0xE3). Every other pixel is reduced from 8+8+8 bits of
colour to the board's 3+3+2 bits, so expect some colour banding: draw with
a palette close to the 256 RRRGGGBB colours for the best result.
Remember to add matching 'extern const u8 ...' lines to a header."""
import sys
from PIL import Image

TRANSPARENT = 0xE3   # magenta (111 000 11), the colour key vga_draw_sprite skips;
                     # must match COLOR_TRANSPARENT in vga.h

def to_rgb8(r, g, b, a):
    """Convert one 8-bit-per-channel RGBA pixel to an RRRGGGBB byte."""
    if a < 128:                          # alpha 0..255; below half = see-through
        return TRANSPARENT
    # Scale 0..255 down to 0..7 (or 0..3 for blue): x * 7 / 255. Integer
    # division rounds down; adding half the divisor first (127 = 255 // 2)
    # makes it round to the NEAREST value instead, e.g. r = 240:
    # 240 * 7 / 255 = 6.59 -> (1680 + 127) // 255 = 7, while plain
    # 1680 // 255 would give 6.
    # Then shift each field into place: red bits 7..5, green 4..2, blue 1..0.
    c = ((r * 7 + 127) // 255) << 5 | ((g * 7 + 127) // 255) << 2 | ((b * 3 + 127) // 255)
    # A real pixel that happens to come out as 0xE3 would become invisible:
    # flip the lowest blue bit (^ 0x01) -> 0xE2, an almost identical colour.
    return c ^ 0x01 if c == TRANSPARENT else c

def emit(img, name, x0, y0, w, h):
    """Print the w x h area at (x0, y0) as a C array, one row per line.

    aligned(4) puts the array at an address divisible by 4, which the fast
    32-bit copy in vga_draw_tile16 needs."""
    print(f"const u8 {name}[{w*h}] __attribute__((aligned(4))) = {{")
    for y in range(y0, y0 + h):
        row = [to_rgb8(*img.getpixel((x, y))) for x in range(x0, x0 + w)]
        print("    " + ",".join(f"0x{c:02X}" for c in row) + ",")
    print("};\n")

def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)                # too few arguments: show the usage text
    # convert("RGBA"): whatever the PNG's format (palette, grey, RGB), get
    # every pixel as an (r, g, b, a) tuple with values 0..255
    img = Image.open(sys.argv[1]).convert("RGBA")
    name = sys.argv[2]
    print('#include "hw.h"\n')
    if "--tile" in sys.argv:
        n = int(sys.argv[sys.argv.index("--tile") + 1])
        k = 0                            # frame number for the array name
        # Step n pixels at a time, left to right, top to bottom. The last
        # start position must leave room for a whole tile: range stops
        # before height - n + 1, so a partial tile at the edge is skipped.
        for ty in range(0, img.height - n + 1, n):
            for tx in range(0, img.width - n + 1, n):
                emit(img, f"{name}_{k}", tx, ty, n, n)
                k += 1
    else:                                # whole image = one sprite
        emit(img, name, 0, 0, img.width, img.height)

if __name__ == "__main__":
    main()
