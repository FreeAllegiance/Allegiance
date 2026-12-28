"""Makes the test pictures in this folder, for picture_tests.cpp. Each run gives the same files.

    python make-pictures.py        (odd.jpg needs Pillow; without it that file is left alone)

Every scene has smooth slopes, noise, exact black, colors that are almost black, and see-through pixels.
"""
import os
import random
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
NEAR_BLACK = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (1, 1, 1), (2, 2, 2), (4, 4, 4), (7, 3, 7), (8, 8, 8)]


def scene(w, h, seed):
    """Rows of (red, green, blue, alpha)."""
    r = random.Random(seed)
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            part = x * 4 // w + y * 3 // h * 4
            if part in (0, 7):
                color = NEAR_BLACK[r.randrange(9)]
            elif part in (1, 6):
                color = (x * 255 // max(1, w - 1), y * 255 // max(1, h - 1), (x + y) * 255 // max(1, w + h - 2))
            elif part in (2, 9):
                color = (0, 0, 0) if (x // 2 + y // 2) & 1 else (255, 240, 30)
            elif part == 3:
                color = (0, 0, 0)
            else:
                color = (r.randrange(256), r.randrange(256), r.randrange(256))
            row.append(color + ((255, 255, 0, 128, r.randrange(256))[r.randrange(5)],))
        rows.append(row)
    return rows


def rgb(rows):
    return [b''.join(bytes(p[:3]) for p in row) for row in rows]


def rgba(rows):
    return [b''.join(bytes(p) for p in row) for row in rows]


def to565(p):
    return struct.pack('<H', p[0] >> 3 << 11 | p[1] >> 2 << 5 | p[2] >> 3)


def to1555(p):
    return struct.pack('<H', p[3] >> 7 << 15 | p[0] >> 3 << 10 | p[1] >> 3 << 5 | p[2] >> 3)


def bgr(p):
    return bytes((p[2], p[1], p[0]))


def bgra(p):
    return bytes((p[2], p[1], p[0], p[3]))


def pack(rows, pixel):
    return b''.join(pixel(p) for row in rows for p in row)


def block(name, data):
    return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))


def png(w, h, colortype, rows, bits=8, extra=b'', interlaced=False):
    if interlaced:      # seven passes, 3 bytes a pixel
        passes = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]
        lines = [b''.join(rows[y][3 * x:3 * x + 3] for x in range(x0, w, dx))
                 for x0, y0, dx, dy in passes for y in range(y0, h, dy) if x0 < w]
    else:
        lines = rows
    return (b'\x89PNG\r\n\x1a\n' + block(b'IHDR', struct.pack('>IIBBBBB', w, h, bits, colortype, 0, 0, int(interlaced))) + extra
            + block(b'IDAT', zlib.compress(b''.join(b'\0' + line for line in lines), 9)) + block(b'IEND', b''))


def bmp(w, h, rows, bits, pixel, palette=b'', topdown=False):
    pitch = (w * bits + 31) // 32 * 4
    data = b''.join(b''.join(pixel(p) for p in row).ljust(pitch, b'\0') for row in (rows if topdown else reversed(rows)))
    offset = 54 + len(palette)
    return (b'BM' + struct.pack('<IHHI', offset + len(data), 0, 0, offset)
            + struct.pack('<IiiHHIIiiII', 40, w, -h if topdown else h, 1, bits, 0, len(data), 2835, 2835, len(palette) // 4, 0)
            + palette + data)


def dds(w, h, data, flags, bits, masks, mips=1):
    return (b'DDS ' + struct.pack('<7I44x', 124, 0x100F | (0x20000 if mips > 1 else 0), h, w, w * bits // 8, 0, mips)
            + struct.pack('<8I', 32, flags, 0, bits, *masks) + struct.pack('<5I', 0x1000 | (0x400008 if mips > 1 else 0), 0, 0, 0, 0)
            + data)


def main():
    def write(name, data):
        with open(os.path.join(HERE, name), 'wb') as f:
            f.write(data)

    square, odd, uneven = scene(64, 64, 1), scene(37, 23, 2), scene(100, 60, 3)
    argb, xrgb = (0xFF0000, 0xFF00, 0xFF, 0xFF000000), (0xFF0000, 0xFF00, 0xFF, 0)
    r5g6b5, a1rgb5 = (0xF800, 0x7E0, 0x1F, 0), (0x7C00, 0x3E0, 0x1F, 0x8000)

    write('square24.png', png(64, 64, 2, rgb(square)))
    write('square32.png', png(64, 64, 6, rgba(square)))
    write('odd24.png', png(37, 23, 2, rgb(odd)))
    write('odd32.png', png(37, 23, 6, rgba(odd)))
    write('odd-interlaced.png', png(37, 23, 2, rgb(odd), interlaced=True))
    write('uneven24.png', png(100, 60, 2, rgb(uneven)))
    write('uneven32.png', png(100, 60, 6, rgba(uneven)))
    write('onerow.png', png(9, 1, 2, rgb(scene(9, 1, 5))))
    write('gamma45.png', png(37, 23, 2, rgb(odd), extra=block(b'gAMA', struct.pack('>I', 45000))))
    write('gamma100.png', png(37, 23, 2, rgb(odd), extra=block(b'gAMA', struct.pack('>I', 100000))))
    write('gamma45-alpha.png', png(37, 23, 6, rgba(odd), extra=block(b'gAMA', struct.pack('>I', 45000))))
    write('gamma100-alpha.png', png(37, 23, 6, rgba(odd), extra=block(b'gAMA', struct.pack('>I', 100000))))
    write('clearcolor.png', png(37, 23, 2, rgb(odd), extra=block(b'tRNS', struct.pack('>HHH', 255, 240, 30))))

    palette = [(0, 0, 0), (1, 1, 1), (8, 0, 0)] + [(i * 16, 255 - i * 16, i * 7) for i in range(3, 16)]
    colors = block(b'PLTE', b''.join(bytes(c) for c in palette))
    index = [bytes((x + y) % 16 for x in range(32)) for y in range(32)]
    write('palette.png', png(32, 32, 3, index, extra=colors))
    write('gamma45-palette.png', png(32, 32, 3, index, extra=block(b'gAMA', struct.pack('>I', 45000)) + colors))
    write('gamma100-palette.png', png(32, 32, 3, [bytes(p[0] >> 4 for p in row) for row in scene(32, 32, 6)],
                                      extra=block(b'gAMA', struct.pack('>I', 100000)) + colors))
    write('gamma45-palette-clear.png', png(32, 32, 3, index, extra=block(b'gAMA', struct.pack('>I', 45000)) + colors
                                           + block(b'tRNS', bytes((0, 128, 255)))))
    write('gamma45-gray-alpha.png', png(32, 32, 4, [bytes(v for x in range(32) for v in ((x * 8 + y) % 256, x * y % 256)) for y in range(32)],
                                        extra=block(b'gAMA', struct.pack('>I', 45000))))
    write('gamma45-clearcolor.png', png(37, 23, 2, rgb(odd), extra=block(b'gAMA', struct.pack('>I', 45000))
                                        + block(b'tRNS', struct.pack('>HHH', 255, 240, 30))))
    write('palette-clear.png', png(32, 32, 3, index, extra=colors + block(b'tRNS', bytes((0, 128, 255)))))
    write('palette16.png', png(32, 32, 3, [bytes(r[i] << 4 | r[i + 1] for i in range(0, 32, 2)) for r in index], bits=4, extra=colors))
    write('gray.png', png(32, 32, 0, [bytes((x * 8 + y) % 256 for x in range(32)) for y in range(32)]))
    write('gray-alpha.png', png(32, 32, 4, [bytes(v for x in range(32) for v in ((x * 8 + y) % 256, x * y % 256)) for y in range(32)]))

    write('odd24.bmp', bmp(37, 23, odd, 24, bgr))
    write('odd24-topdown.bmp', bmp(37, 23, odd, 24, bgr, topdown=True))
    write('odd32.bmp', bmp(37, 23, odd, 32, bgra))
    write('odd16.bmp', bmp(37, 23, odd, 16, to1555))
    write('palette.bmp', bmp(37, 23, odd, 8, lambda p: bytes((p[0] >> 4,)), palette=b''.join(bgr(c) + b'\0' for c in palette)))

    write('oddA8R8G8B8.dds', dds(37, 23, pack(odd, bgra), 0x41, 32, argb))
    write('oddX8R8G8B8.dds', dds(37, 23, pack(odd, bgra), 0x40, 32, xrgb))
    write('oddR8G8B8.dds', dds(37, 23, pack(odd, bgr), 0x40, 24, xrgb))
    write('oddR5G6B5.dds', dds(37, 23, pack(odd, to565), 0x40, 16, r5g6b5))
    write('oddA1R5G5B5.dds', dds(37, 23, pack(odd, to1555), 0x41, 16, a1rgb5))
    write('squareR5G6B5.dds', dds(64, 64, pack(square, to565), 0x40, 16, r5g6b5))
    # four small versions of its own, each another scene, so it shows which ones are used
    levels = b''.join(pack(scene(32 >> i, 32 >> i, 20 + i), bgra) for i in range(4))
    write('levels.dds', dds(32, 32, levels, 0x41, 32, argb, mips=4))

    try:
        from PIL import Image
    except ImportError:
        print('odd.jpg was left alone: it needs Pillow')
    else:
        Image.frombytes('RGB', (37, 23), b''.join(rgb(odd))).save(os.path.join(HERE, 'odd.jpg'), quality=92)


if __name__ == '__main__':
    main()
