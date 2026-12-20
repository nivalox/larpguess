#!/usr/bin/env python3
"""Regenerate the PNG fixtures used by embed_extract_png.sh.

Needs only the standard library. The files are written by hand (instead of by
an image library) so that every PNG feature the reader supports is covered:
all five filter types, Adam7 interlacing, palette + tRNS, alpha, 1-8 bit gray
and a 16-bit image that must be rejected.

This file is under the same license as larpguess.
"""
import struct
import sys
import zlib


def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    # P6 header with optional comment lines
    pos, toks = 2, []
    while len(toks) < 3:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos)
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        toks.append(int(data[pos:end]))
        pos = end
    pos += 1
    w, h, _ = toks
    return w, h, data[pos:pos + w * h * 3]


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def filter_row(ft, row, prev, bpp):
    out = bytearray(len(row))
    for i, x in enumerate(row):
        a = row[i - bpp] if i >= bpp else 0
        b = prev[i]
        c = prev[i - bpp] if i >= bpp else 0
        pred = (0, a, b, (a + b) >> 1, paeth(a, b, c))[ft]
        out[i] = (x - pred) & 255
    return bytes(out)


def encode_rows(rows, bpp, cycle=True):
    raw = bytearray()
    prev = bytes(len(rows[0]))
    for n, row in enumerate(rows):
        ft = n % 5 if cycle else 0
        raw.append(ft)
        raw += filter_row(ft, row, prev, bpp)
        prev = row
    return bytes(raw)


def pack_samples(samples, depth):
    if depth == 8:
        return bytes(samples)
    out, acc, nb = bytearray(), 0, 0
    for s in samples:
        acc = (acc << depth) | s
        nb += depth
        if nb == 8:
            out.append(acc)
            acc, nb = 0, 0
    if nb:
        out.append(acc << (8 - nb))
    return bytes(out)


ADAM7 = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
         (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]


def png(path, w, h, ctype, depth, pixels, chans, interlace=False,
        extra=b"", plte=None, trns=None):
    """pixels[y][x] is a tuple of `chans` sample values."""
    bpp = max(1, chans * depth // 8)
    if interlace:
        raw = bytearray()
        for x0, y0, dx, dy in ADAM7:
            ys = range(y0, h, dy)
            xs = range(x0, w, dx)
            if not len(ys) or not len(xs):
                continue
            rows = [pack_samples([s for x in xs for s in pixels[y][x]], depth)
                    for y in ys]
            raw += encode_rows(rows, bpp)
    else:
        rows = [pack_samples([s for px in pixels[y] for s in px], depth)
                for y in range(h)]
        raw = encode_rows(rows, bpp)
    out = b"\x89PNG\r\n\x1a\n"
    out += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, depth, ctype, 0, 0,
                                      1 if interlace else 0))
    out += extra
    if plte:
        out += chunk(b"PLTE", plte)
    if trns:
        out += chunk(b"tRNS", trns)
    out += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    out += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(out)


def main():
    w, h, rgb = read_ppm("test.ppm")
    px = [[tuple(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3]) for x in range(w)]
          for y in range(h)]
    gray = [[((r * 30 + g * 59 + b * 11) // 100,) for (r, g, b) in row]
            for row in px]

    # colour space + density chunks that must survive a round trip
    meta = chunk(b"gAMA", struct.pack(">I", 45455)) + \
        chunk(b"pHYs", struct.pack(">IIB", 2835, 2835, 1))

    png("test.png", w, h, 2, 8, px, 3, extra=meta)
    png("test-adam7.png", w, h, 2, 8, px, 3, interlace=True)
    png("test-gray.png", w, h, 0, 8, gray, 1)
    alpha = [[p + ((x * 255) // (w - 1),) for x, p in enumerate(row)]
             for row in px]
    png("test-alpha.png", w, h, 6, 8, alpha, 4)
    ga = [[g + ((y * 255) // (h - 1),) for g in row] for y, row in enumerate(gray)]
    png("test-graya.png", w, h, 4, 8, ga, 2, interlace=True)

    # palette: 64 colours (6x6x6-ish quantisation), half of them translucent
    pal = [(r * 85, g * 85, b * 85) for r in range(4) for g in range(4)
           for b in range(4)]

    def idx(p):
        return ((p[0] // 64) * 16 + (p[1] // 64) * 4 + (p[2] // 64),)

    ipx = [[idx(p) for p in row] for row in px]
    png("test-palette.png", w, h, 3, 8, ipx, 1,
        plte=b"".join(bytes(c) for c in pal),
        trns=bytes([255, 128] * 32))
    gray4 = [[(g[0] >> 4,) for g in row] for row in gray]
    png("test-gray4.png", w, h, 0, 4, gray4, 1)

    # must be rejected: 16 bits per channel
    w2, h2 = 8, 8
    p16 = [[(x * 1000, y * 1000, 7) for x in range(w2)] for y in range(h2)]
    out = b"\x89PNG\r\n\x1a\n"
    out += chunk(b"IHDR", struct.pack(">IIBBBBB", w2, h2, 16, 2, 0, 0, 0))
    raw = b"".join(b"\x00" + b"".join(struct.pack(">HHH", *p) for p in row)
                   for row in p16)
    out += chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")
    with open("test-16bit.png", "wb") as f:
        f.write(out)


if __name__ == "__main__":
    sys.exit(main())
