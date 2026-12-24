#!/usr/bin/env python3
"""One silhouette ink per creature sheet, and no creature cut off at its frame edge.

    python3 tools/check_outline.py            # the gate: report + non-zero on a fault
    python3 tools/check_outline.py --fix      # sweep every SPR_PET_ sheet to its ink
    python3 tools/check_outline.py --fix SPR_PET_CLICKBAIT --out DIR

A sheet passes when every pixel on its silhouette is one colour, the ink, and when every
opaque pixel on a frame's left, right or top edge is that ink too. The second rule is the
one that catches a cut: a creature that fits its frame meets the edge on its outline, and
one that runs past it shows body colour there. The bottom edge is the floor a creature
stands on, so it is exempt.

THE FRAME EDGE IS NOT TRANSPARENCY. The silhouette is measured per frame, and a pixel's
neighbour past the frame's edge counts as opaque. Counting it as transparent would make
the sweep paint ink along a cut, which hides the cut from the second rule and turns a
creature running off its frame into one that looks deliberately sliced.

THE INK IS THE SHEET'S DOMINANT DARK EDGE TONE, not its darkest pixel. Several sheets
carry a handful of near-black strays on their edge, and "darkest" picks those.

A STRAND IS NOT AN OUTLINE. A line one or two pixels wide (a lure's filament, a whisker)
is all silhouette and no body, so inking it would erase it. Only a silhouette pixel that
borders the creature's interior counts; a strand keeps its own colour.

A DARK PIXEL ON THE FRAME EDGE IS AN OUTLINE CLOSING THE DRAWING there, in whichever dark
tone the artist reached for, so the sweep inks it. A body-coloured one is a cut, and stays
for the gate to report.

Soft-alpha edge pixels keep their coverage; only the colour moves.
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_assets as ga
from png_io import decode_png_rgba, encode_png

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPRITES = os.path.join(REPO, "assets", "sprites")
VISIBLE = 8
DARK_LUMA = 64


def luma(c):
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


class Sheet:
    def __init__(self, name):
        self.name = name
        self.path = os.path.join(SPRITES, name + ".png")
        self.w, self.h, self.px = decode_png_rgba(self.path)
        self.fw = ga.frame_width(name, self.w)
        self.rh = self.h // ga.frame_rows(name, self.h)

    def alpha(self, x, y):
        return self.px[(y * self.w + x) * 4 + 3]

    def rgb(self, x, y):
        i = (y * self.w + x) * 4
        return tuple(self.px[i:i + 3])

    def opaque(self):
        for y in range(self.h):
            for x in range(self.w):
                if self.alpha(x, y) > VISIBLE:
                    yield x, y

    def on_silhouette(self, x, y):
        fx, fy = x % self.fw, y % self.rh
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if 0 <= fx + dx < self.fw and 0 <= fy + dy < self.rh \
                    and self.alpha(x + dx, y + dy) <= VISIBLE:
                return True
        return False

    def on_frame_edge(self, x, y):
        fx, fy = x % self.fw, y % self.rh
        return fx == 0 or fx == self.fw - 1 or fy == 0

    def wraps_a_body(self, x, y):
        fx, fy = x % self.fw, y % self.rh
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if 0 <= fx + dx < self.fw and 0 <= fy + dy < self.rh \
                    and self.alpha(x + dx, y + dy) > VISIBLE \
                    and not self.on_silhouette(x + dx, y + dy):
                return True
        return False

    def outline(self):
        for x, y in self.opaque():
            if self.on_silhouette(x, y) and self.wraps_a_body(x, y):
                yield x, y

    def silhouette_tones(self):
        tones = {}
        for x, y in self.outline():
            c = self.rgb(x, y)
            tones[c] = tones.get(c, 0) + 1
        return tones

    def ink(self):
        tones = self.silhouette_tones()
        dark = {c: n for c, n in tones.items() if luma(c) <= DARK_LUMA} or tones
        return max(dark, key=lambda c: (dark[c], -luma(c))) if dark else None

    def faults(self):
        tones = self.silhouette_tones()
        ink = self.ink()
        out = []
        if len(tones) > 1:
            stray = sum(n for c, n in tones.items() if c != ink)
            out.append(f"{len(tones)} silhouette tones ({stray} px off ink "
                       f"#{ink[0]:02X}{ink[1]:02X}{ink[2]:02X})")
        cuts = {}
        for x, y in self.opaque():
            if self.on_frame_edge(x, y) and self.rgb(x, y) != ink:
                key = (x // self.fw, y // self.rh)
                cuts[key] = cuts.get(key, 0) + 1
        if cuts:
            where = ", ".join(f"row {r} col {c} ({n})" for (c, r), n in sorted(cuts.items()))
            out.append(f"cut at the frame edge: {where}")
        return out

    def sweep(self):
        ink = self.ink()
        hits = {(x, y) for x, y in self.outline() if self.rgb(x, y) != ink}
        hits |= {(x, y) for x, y in self.opaque()
                 if self.on_frame_edge(x, y) and self.rgb(x, y) != ink
                 and luma(self.rgb(x, y)) <= DARK_LUMA}
        for x, y in hits:
            i = (y * self.w + x) * 4
            self.px[i:i + 3] = bytes(ink)
        return len(hits)


def pet_sheets():
    return sorted(f[:-4] for f in os.listdir(SPRITES)
                  if f.startswith(ga.PET_PREFIX) and f.endswith(".png"))


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--fix", action="store_true")
    ap.add_argument("--out", help="write swept sheets here instead of in place")
    a = ap.parse_args()

    names = a.names or pet_sheets()
    if a.fix:
        for name in names:
            s = Sheet(name)
            n = s.sweep()
            dest = os.path.join(a.out, name + ".png") if a.out else s.path
            if n or a.out:
                with open(dest, "wb") as f:
                    f.write(encode_png(s.w, s.h, s.px))
            print(f"{name}: {n} px to ink")
        return 0

    bad = 0
    for name in names:
        for f in Sheet(name).faults():
            print(f"{name}: {f}")
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
