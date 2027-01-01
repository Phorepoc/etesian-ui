# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""glyphs.py -- the status menu's glyphs as SVG-Tiny files (os/src/etesianhome/data/glyphs/*.svg).

    python3 tools/glyphs.py

The shapes are those of the Etesian launcher (https://github.com/Etesian-design/launcher), written there as path data with elliptical arcs. SVG-Tiny
has no arcs, so each one becomes cubic curves of at most 90 degrees. recipes/sis.sh turns the files into .mif icons: the glyphs stay vectors and are
sharp at any size. White on nothing; the menu draws the tile under them.
"""
import math
import os
import re

RING = 1.9          # the weight of the outlined shapes

# name: [(kind, path data)], in a 24 x 24 box
GLYPHS = {
    "internet": [("stroke", "M8.02,15.86A5.2,5.2 0,0 1,15.98,15.86M4.80,13.16A9.4,9.4 0,0 1,19.20,13.16M1.58,10.46A13.6,13.6 0,0 1,22.42,10.46"),
                 ("fill", "M12,17.2a1.9,1.9 0,1 1,0 3.8a1.9,1.9 0,1 1,0 -3.8z")],
    "bluetooth": [("fill", "M11,2h1l5.5,5.5L13.4,11.6l4.1,4.1L12,21.2h-1v-7.3l-4.1,4.1L5.5,16.6l5,-5l-5,-5l1.4,-1.4l4.1,4.1zM13,5.8v3.9l2,-2z"
                           "M13,13.5v3.9l2,-2z")],
    "flight": [("fill", "M21,16v-2l-8,-5V3.5a1.5,1.5 0,0 0,-3 0V9l-8,5v2l8,-2.5V19l-2,1.5V22l3.5,-1l3.5,1v-1.5L13,19v-5.5z")],
    "battery": [("stroke", "M8.5,4.5h7a1.5,1.5 0,0 1,1.5 1.5v14a1.5,1.5 0,0 1,-1.5 1.5h-7a1.5,1.5 0,0 1,-1.5 -1.5v-14a1.5,1.5 0,0 1,1.5 -1.5z"),
                ("fill", "M10,2h4v2h-4zM9.5,11h5v8h-5z")],
    # the player's buttons, and the sign beside the track
    "previous": [("fill", "M6,6h2v12H6zM9.5,12l8.5,6V6z")],
    "play": [("fill", "M8,5v14l11,-7z")],
    "pause": [("fill", "M6,19h4V5H6v14zM14,5v14h4V5h-4z")],
    "next": [("fill", "M6,18l8.5,-6L6,6v12zM16,6v12h2V6h-2z")],
    "music": [("fill", "M12,3v10.55c-0.59,-0.34 -1.27,-0.55 -2,-0.55 -2.21,0 -4,1.79 -4,4c0,2.21 1.79,4 4,4 2.21,0 4,-1.79 4,-4V7h4V3h-6z")],
    # mobile data: up and down
    "data": [("stroke", "M8,20V6M3.5,10.5L8,6l4.5,4.5M16,4v14M11.5,13.5L16,18l4.5,-4.5")],
    # a phone and the small screen in its lower corner
    "hand": [("stroke", "M7.5,2.5h9a1.5,1.5 0,0 1,1.5 1.5v16a1.5,1.5 0,0 1,-1.5 1.5h-9a1.5,1.5 0,0 1,-1.5 -1.5v-16a1.5,1.5 0,0 1,1.5 -1.5z"),
             ("fill", "M10.5,11h5.5v8.5h-5.5z")],
    "message": [("fill", "M4.5,4h15a2,2 0,0 1,2 2v9.5a2,2 0,0 1,-2 2h-8.5l-4.5,4v-4h-2a2,2 0,0 1,-2 -2V6a2,2 0,0 1,2 -2z")],
    "mail": [("stroke", "M4,5.5h16a1.5,1.5 0,0 1,1.5 1.5v10a1.5,1.5 0,0 1,-1.5 1.5H4a1.5,1.5 0,0 1,-1.5 -1.5V7a1.5,1.5 0,0 1,1.5 -1.5zM3.2,6.6l8.8,7l8.8,-7")],
    "missed": [("stroke", "M4,5.5l8,7.5l8,-7.5M4,5.5h5M4,5.5v5"), ("fill", "M12,16c-3.6,0 -7,1 -9.3,2.6v1.9a1.1,1.1 0,0 0,1.1 1.1h3.4a1.1,1.1 0,0 0,1.1 -1.1v-1.7c1.1,-0.4 2.4,-0.6 3.7,-0.6c1.3,0 2.6,0.2 3.7,0.6v1.7a1.1,1.1 0,0 0,1.1 1.1h3.4a1.1,1.1 0,0 0,1.1 -1.1v-1.9C19,17 15.6,16 12,16z")],
    "torch": [("fill", "M6,2h12v3H6zM6,7v1l2,3v11h8V11l2,-3V7H6zM12,15.5a1.5,1.5 0,0 1,0 -3a1.5,1.5 0,0 1,0 3z")],
    "location": [("fill", "M12,2C8.13,2 5,5.13 5,9c0,5.25 7,13 7,13c0,0 7,-7.75 7,-13c0,-3.87 -3.13,-7 -7,-7z"
                          "M12,11.5c-1.38,0 -2.5,-1.12 -2.5,-2.5c0,-1.38 1.12,-2.5 2.5,-2.5c1.38,0 2.5,1.12 2.5,2.5c0,1.38 -1.12,2.5 -2.5,2.5z")],
    # the status bar's own: an alarm clock, and a bell struck through
    "alarm": [("stroke", "M12,6.5a7,7 0,1 1,0 14a7,7 0,1 1,0 -14zM12,9.6v4.1l2.6,1.6M3,6.6l3.6,-3.1M21,6.6l-3.6,-3.1")],
    "silent": [("stroke", "M5.5,17c1.7,-1.4 2,-2.8 2,-6c0,-2.9 1.8,-5 4.5,-5c2.7,0 4.5,2.1 4.5,5c0,3.2 0.3,4.6 2,6zM10.6,20.2h2.8M4,3.5l16,17")],
    # a screen and the arrow round its corner
    "rotate": [("stroke", "M4.5,9.5h7a1.5,1.5 0,0 1,1.5 1.5v9a1.5,1.5 0,0 1,-1.5 1.5h-7a1.5,1.5 0,0 1,-1.5 -1.5v-9a1.5,1.5 0,0 1,1.5 -1.5z"
                          "M11.5,4.5A8,8 0,0 1,19.5,12.5"),
               ("fill", "M15.8,11.8h7.4l-3.7,4.8z")],
}


def arc(x1, y1, rx, ry, rot, large, sweep, x2, y2):
    """An elliptical arc as cubic curves (SVG 1.1, appendix F.6)."""
    if (x1, y1) == (x2, y2):
        return []
    p = math.radians(rot)
    c, s = math.cos(p), math.sin(p)
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    a, b = c * dx + s * dy, -s * dx + c * dy
    k = a * a / rx ** 2 + b * b / ry ** 2
    if k > 1:
        rx, ry = rx * math.sqrt(k), ry * math.sqrt(k)
    q = max(0.0, (rx * ry) ** 2 - (rx * b) ** 2 - (ry * a) ** 2) / ((rx * b) ** 2 + (ry * a) ** 2)
    q = math.sqrt(q) * (-1 if large == sweep else 1)
    cx1, cy1 = q * rx * b / ry, -q * ry * a / rx
    cx, cy = c * cx1 - s * cy1 + (x1 + x2) / 2, s * cx1 + c * cy1 + (y1 + y2) / 2
    t1 = math.atan2((b - cy1) / ry, (a - cx1) / rx)
    t2 = math.atan2((-b - cy1) / ry, (-a - cx1) / rx)
    d = t2 - t1
    if sweep and d < 0:
        d += 2 * math.pi
    if not sweep and d > 0:
        d -= 2 * math.pi
    n = max(1, math.ceil(abs(d) / (math.pi / 2) - 1e-9))
    e = d / n
    h = 4 / 3 * math.tan(e / 4)
    out = []

    def at(t, u, v):
        x, y = rx * (math.cos(t) - u * math.sin(t)), ry * (math.sin(t) + v * math.cos(t))
        return c * x - s * y + cx, s * x + c * y + cy
    for i in range(n):
        a0, a1 = t1 + i * e, t1 + (i + 1) * e
        out.append(at(a0, h, h) + at(a1, -h, -h) + at(a1, 0, 0))
    return out


def tiny(data):
    """Path data with absolute M, L, C and Z only."""
    words = re.findall(r"[MmLlHhVvAaCcSsZz]|-?(?:\d+\.\d*|\.\d+|\d+)", data)
    need = {"M": 2, "L": 2, "H": 1, "V": 1, "A": 7, "C": 6}
    out, i, cmd = [], 0, ""
    x = y = sx = sy = 0.0
    while i < len(words):
        if words[i].isalpha():
            cmd = words[i]
            i += 1
        up = cmd.upper()
        if up == "Z":
            out.append("Z")
            x, y = sx, sy
            continue
        v = [float(w) for w in words[i:i + need[up]]]
        i += need[up]
        ox, oy = (x, y) if cmd.islower() else (0.0, 0.0)
        if up == "H":
            x = ox + v[0]
        elif up == "V":
            y = oy + v[0]
        elif up == "A":
            for q in arc(x, y, v[0], v[1], v[2], int(v[3]), int(v[4]), ox + v[5], oy + v[6]):
                out.append("C" + " ".join("%.3f" % w for w in q))
            x, y = ox + v[5], oy + v[6]
            continue
        elif up == "C":
            q = [w + (ox, oy)[n % 2] for n, w in enumerate(v)]
            out.append("C" + " ".join("%.3f" % w for w in q))
            x, y = q[4], q[5]
            continue
        else:
            x, y = ox + v[0], oy + v[1]
            if up == "M":
                out.append("M%.3f %.3f" % (x, y))
                sx, sy = x, y
                cmd = "l" if cmd == "m" else "L"
                continue
        out.append("L%.3f %.3f" % (x, y))
    return "".join(out)


def main():
    folder = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "os/src/etesianhome/data/glyphs")
    os.makedirs(folder, exist_ok=True)
    for name, parts in GLYPHS.items():
        lines = ['<svg xmlns="http://www.w3.org/2000/svg" version="1.1" baseProfile="tiny" width="24" height="24" viewBox="0 0 24 24">',
                 "  <!-- AGPL-3.0-only (The Phorepoc Authors; after the Etesian launcher): made by tools/glyphs.py -->"]
        for kind, data in parts:
            look = 'fill="#FFFFFF"' if kind == "fill" else 'fill="none" stroke="#FFFFFF" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round"' % RING
            lines.append('  <path %s d="%s"/>' % (look, tiny(data)))
        lines.append("</svg>")
        with open(os.path.join(folder, name + ".svg"), "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
