# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""gen_wallpapers.py -- the Etesian wallpapers (lock screen), drawn from code: soft glows of the Etesian palette over a near-black
ground, so they are original works of this repository (no third-party images). Python standard library only.

    python3 tools/gen_wallpapers.py [outdir]      (default: os/src/etesianhome/data/wallpapers)

Each wallpaper is a few radial glows (centre, radius, colour, strength) summed over a dark vertical gradient, with a little ordered dither
against banding. Deterministic: the same script makes the same PNG bytes, so the committed PNGs can be checked against it.
"""
import os
import struct
import sys
import zlib

W, H = 720, 1280

# name: (top colour, bottom colour, [(cx, cy, radius, (r, g, b), strength)]) -- positions and radii as fractions of the width/height
WALLPAPERS = {
    "etesian-blue": ((10, 14, 24), (2, 3, 6), [
        (0.15, 0.20, 0.75, (0x45, 0x91, 0xFF), 0.80),
        (0.95, 0.55, 0.70, (0x1C, 0x51, 0xAF), 0.85),
        (0.30, 0.95, 0.60, (0x2A, 0x86, 0xD8), 0.45),
    ]),
    "etesian-green": ((8, 14, 8), (2, 4, 2), [
        (0.85, 0.15, 0.70, (0x62, 0xB7, 0x00), 0.65),
        (0.10, 0.70, 0.80, (0x1E, 0x6B, 0x3A), 0.80),
        (0.70, 1.00, 0.55, (0x45, 0x91, 0xFF), 0.30),
    ]),
    "etesian-dusk": ((18, 8, 22), (4, 2, 6), [
        (0.20, 0.10, 0.70, (0x8A, 0x3F, 0xC8), 0.70),
        (0.90, 0.60, 0.75, (0xE0, 0x5A, 0x2B), 0.55),
        (0.25, 1.00, 0.70, (0x1C, 0x51, 0xAF), 0.55),
    ]),
    "etesian-aurora": ((4, 12, 16), (1, 3, 5), [
        (0.50, 0.05, 0.80, (0x12, 0xB8, 0xA6), 0.60),
        (0.05, 0.45, 0.65, (0x45, 0x91, 0xFF), 0.55),
        (1.00, 0.85, 0.75, (0x62, 0xB7, 0x00), 0.35),
    ]),
}

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def render(top, bottom, glows):
    rows = []
    gl = [(cx * W, cy * H, (r * W) ** 2, col, s) for cx, cy, r, col, s in glows]
    for y in range(H):
        t = y / (H - 1)
        base = [top[i] + (bottom[i] - top[i]) * t for i in range(3)]
        dy = [(y - g[1]) ** 2 for g in gl]
        row = bytearray(b"\x00")   # PNG filter: none
        brow = BAYER[y & 3]
        for x in range(W):
            c0, c1, c2 = base
            for k, (gx, _gy, r2, col, s) in enumerate(gl):
                d = ((x - gx) ** 2 + dy[k]) / r2
                if d < 1.0:
                    f = (1.0 - d) ** 2 * s          # smooth fall-off to 0 at the radius
                    c0 += col[0] * f
                    c1 += col[1] * f
                    c2 += col[2] * f
            dith = (brow[x & 3] - 7.5) / 16.0
            row += bytes((min(255, max(0, int(c0 + dith + 0.5))), min(255, max(0, int(c1 + dith + 0.5))),
                          min(255, max(0, int(c2 + dith + 0.5)))))
        rows.append(bytes(row))
    return b"".join(rows)


def png(raw):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    z = zlib.compress(raw, 9)   # IDAT in 8 KB chunks, as common encoders write it
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
            + b"".join(chunk(b"IDAT", z[i:i + 8192]) for i in range(0, len(z), 8192)) + chunk(b"IEND", b""))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "os", "src", "etesianhome", "data", "wallpapers")
    os.makedirs(out, exist_ok=True)
    for name, (top, bottom, glows) in WALLPAPERS.items():
        path = os.path.join(out, name + ".png")
        with open(path, "wb") as f:
            f.write(png(render(top, bottom, glows)))
        print(path)


if __name__ == "__main__":
    main()
