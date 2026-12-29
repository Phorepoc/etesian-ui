# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""sky_glyphs.py -- the weather symbols of the Events page as SVG-Tiny files (os/src/etesianhome/data/glyphs/sky-*.svg).

    python3 tools/sky_glyphs.py

After the symbols that the Etesian launcher draws in code (https://github.com/Etesian-design/launcher): a sun or a moon, grey-white clouds lit from above,
rain, snow, fog, lightning. The measures are parts of the symbol's side, as there. The box is 48 x 48.
"""
import math
import os

S = 48.0


def n(v):
    return ("%.2f" % (v * S)).rstrip("0").rstrip(".")


class Drawing:
    def __init__(self):
        self.defs, self.body = [], []

    def gradient(self, x1, y1, x2, y2, stops):
        name = "g%d" % len(self.defs)
        self.defs.append('<linearGradient id="%s" gradientUnits="userSpaceOnUse" x1="%s" y1="%s" x2="%s" y2="%s">%s</linearGradient>' % (
            name, n(x1), n(y1), n(x2), n(y2), "".join('<stop offset="%s" stop-color="%s"/>' % s for s in stops)))
        return "url(#%s)" % name

    def circle(self, x, y, r, fill, more=""):
        self.body.append('<circle cx="%s" cy="%s" r="%s" fill="%s"%s/>' % (n(x), n(y), n(r), fill, more))

    def sun(self, x, y, r):
        for k, o in ((1.75, 0.10), (1.5, 0.14), (1.25, 0.20)):
            self.circle(x, y, r * k, "#FFC23A", ' fill-opacity="%s"' % o)
        self.circle(x, y, r, self.gradient(x - r * 0.6, y - r * 0.8, x + r * 0.5, y + r, (("0", "#FFF3A0"), ("0.5", "#FFC21E"), ("1", "#F08A10"))))

    def moon(self, x, y, r):
        """A disc less a smaller one up on the right: the two arcs between the points where they meet, in short straight steps."""
        cx, cy, c = x + r * 0.55, y - r * 0.35, r * 0.85
        d = math.hypot(cx - x, cy - y)
        a = (d * d + r * r - c * c) / (2 * d)
        b = (d * d + c * c - r * r) / (2 * d)
        to = math.atan2(cy - y, cx - x)
        ha, hb = math.acos(a / r), math.acos(b / c)
        points = []
        steps = 40
        for i in range(steps + 1):
            t = to + ha + (2 * math.pi - 2 * ha) * i / steps
            points.append((x + r * math.cos(t), y + r * math.sin(t)))
        for i in range(1, steps):
            t = to + math.pi + hb - 2 * hb * i / steps
            points.append((cx + c * math.cos(t), cy + c * math.sin(t)))
        self.body.append('<path fill="%s" d="M%sZ"/>' % (self.gradient(x, y - r, x, y + r, (("0", "#FFFFF0"), ("1", "#D8DDE6"))),
                                                         "L".join("%s %s" % (n(px), n(py)) for px, py in points)))

    def orb(self, day, *a):
        (self.sun if day else self.moon)(*a)

    def cloud(self, s, dx, top, dark=False):
        w, base = s * 0.84, top + s * 0.5
        hi, lo = ("#D4D8DE", "#8E959F") if dark else ("#FFFFFF", "#C9CED6")
        fill = self.gradient(0, base - s * 0.44, 0, base, (("0", hi), ("1", lo)))
        for x, y, r in ((0.28, 0.14, 0.16), (0.55, 0.22, 0.22), (0.8, 0.12, 0.14)):
            self.circle(dx + w * x, base - s * y, s * r, fill)
        self.body.append('<rect x="%s" y="%s" width="%s" height="%s" rx="%s" ry="%s" fill="%s"/>' % (
            n(dx + w * 0.1), n(base - s * 0.16), n(w * 0.85), n(s * 0.16), n(s * 0.08), n(s * 0.08), fill))

    def line(self, x1, y1, x2, y2, width, colour):
        self.body.append('<line x1="%s" y1="%s" x2="%s" y2="%s" stroke="%s" stroke-width="%s" stroke-linecap="round"/>' % (n(x1), n(y1), n(x2), n(y2), colour, n(width)))

    def streaks(self, count):
        for i in range(count):
            x = 0.28 + i * 0.5 / count
            self.line(x, 0.7, x - 0.07, 0.9, 0.045, "#5FA8E8")


def clear(day):
    g = Drawing()
    g.orb(day, 0.5, 0.5, 0.26)
    return g


def few(day):
    g = Drawing()
    g.orb(day, 0.64, 0.36, 0.2)
    g.cloud(1.0, 0.08, 0.18)
    return g


def cloudy():
    g = Drawing()
    g.cloud(0.8, 0.22, 0.04, True)
    g.cloud(1.0, 0.04, 0.2)
    return g


def fog():
    g = Drawing()
    g.cloud(1.0, 0.04, 0.06)
    for i, (a, b) in enumerate(((0.16, 0.84), (0.24, 0.76), (0.32, 0.68))):
        g.line(a, 0.68 + i * 0.1, b, 0.68 + i * 0.1, 0.045, "#AEB6C1")
    return g


def drizzle():
    g = Drawing()
    g.sun(0.66, 0.3, 0.17)
    g.cloud(1.0, 0.04, 0.06)
    g.streaks(3)
    return g


def rain():
    g = Drawing()
    g.cloud(1.0, 0.04, 0.06, True)
    g.streaks(4)
    return g


def snow():
    g = Drawing()
    g.cloud(1.0, 0.04, 0.06)
    for x, y in ((0.3, 0.76), (0.5, 0.88), (0.7, 0.76), (0.4, 0.95), (0.6, 0.95)):
        g.circle(x, y, 0.045, "#FFFFFF")
    return g


def thunder():
    g = Drawing()
    g.cloud(1.0, 0.04, 0.06, True)
    g.body.append('<path fill="#FFC21E" d="M%sZ"/>' % "L".join("%s %s" % (n(x), n(y)) for x, y in (
        (0.54, 0.58), (0.36, 0.80), (0.48, 0.80), (0.42, 0.98), (0.64, 0.72), (0.51, 0.72), (0.60, 0.58))))
    return g


def main():
    folder = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "os/src/etesianhome/data/glyphs")
    for name, g in (("clear", clear(True)), ("night", clear(False)), ("few", few(True)), ("few-night", few(False)), ("cloudy", cloudy()), ("fog", fog()),
                    ("drizzle", drizzle()), ("rain", rain()), ("snow", snow()), ("thunder", thunder())):
        lines = ['<svg xmlns="http://www.w3.org/2000/svg" version="1.1" baseProfile="tiny" width="48" height="48" viewBox="0 0 48 48">',
                 "  <!-- AGPL-3.0-only (The Phorepoc Authors; after the Etesian launcher): made by tools/sky_glyphs.py -->"]
        if g.defs:
            lines.append("  <defs>" + "".join(g.defs) + "</defs>")
        lines += ["  " + b for b in g.body] + ["</svg>"]
        with open(os.path.join(folder, "sky-%s.svg" % name), "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
