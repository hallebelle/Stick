#!/usr/bin/env python3
"""Generate the Onion app icons (no dependencies). Usage: make_icon.py OUTDIR"""
import math, struct, sys, zlib, os

S = 80
def seg(px, py, x0, y0, x1, y1):
    dx, dy = x1 - x0, y1 - y0
    t = max(0, min(1, ((px - x0) * dx + (py - y0) * dy) / (dx * dx + dy * dy or 1)))
    return math.hypot(px - (x0 + dx * t), py - (y0 + dy * t))

def figure(fg, bg_a, bg_b):
    segs = [(40, 32, 40, 54), (40, 36, 56, 30), (56, 30, 66, 32), (40, 36, 30, 46), (30, 46, 24, 40),
            (40, 54, 32, 68), (32, 68, 26, 70), (40, 54, 52, 64), (52, 64, 62, 62)]
    rows = []
    for y in range(S):
        row = bytearray([0])
        for x in range(S):
            t = y / S
            col = [int(bg_a[i] + (bg_b[i] - bg_a[i]) * t) for i in range(3)]
            d = min(seg(x, y, *s) for s in segs)
            h = abs(math.hypot(x - 40, y - 22) - 8)
            if d <= 2.2 or h <= 1.6:
                col = list(fg)
            row += bytes(col + [255])
        rows.append(bytes(row))
    raw = b"".join(rows)
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", S, S, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

out = sys.argv[1] if len(sys.argv) > 1 else "."
open(os.path.join(out, "icon.png"), "wb").write(figure((255, 255, 255), (30, 20, 60), (170, 80, 100)))
open(os.path.join(out, "icon_sel.png"), "wb").write(figure((255, 230, 90), (30, 20, 60), (200, 90, 90)))
