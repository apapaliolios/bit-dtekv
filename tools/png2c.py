# Generated using Claude Opus 5.5

"""Converts a PNG into a C sprite array in the board's RRRGGGBB format.

usage: python3 tools/png2c.py image.png name [--tile N] > src/file.c
"""
import sys
from PIL import Image

TRANSPARENT = 0xE3   # same as COLOR_TRANSPARENT in vga.h

def to_rgb8(r, g, b, a):
    """Turns one RGBA pixel into an RRRGGGBB byte."""
    if a < 128:
        return TRANSPARENT
    # scale each channel down to 3/3/2 bits, rounding to nearest
    c = ((r * 7 + 127) // 255) << 5 | ((g * 7 + 127) // 255) << 2 | ((b * 3 + 127) // 255)
    # nudge real colours away from the transparent key
    return c ^ 0x01 if c == TRANSPARENT else c

def emit(img, name, x0, y0, w, h):
    """Prints a w x h area of the image as a C array."""
    print(f"const u8 {name}[{w*h}] __attribute__((aligned(4))) = {{")
    for y in range(y0, y0 + h):
        row = [to_rgb8(*img.getpixel((x, y))) for x in range(x0, x0 + w)]
        print("    " + ",".join(f"0x{c:02X}" for c in row) + ",")
    print("};\n")

def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    img = Image.open(sys.argv[1]).convert("RGBA")
    name = sys.argv[2]
    print('#include "hw.h"\n')
    if "--tile" in sys.argv:
        # cut a sprite sheet into N x N frames: name_0, name_1, ...
        n = int(sys.argv[sys.argv.index("--tile") + 1])
        k = 0
        for ty in range(0, img.height - n + 1, n):
            for tx in range(0, img.width - n + 1, n):
                emit(img, f"{name}_{k}", tx, ty, n, n)
                k += 1
    else:
        emit(img, name, 0, 0, img.width, img.height)

if __name__ == "__main__":
    main()
