#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The site's pictures: the built-in break's slices (dsp/break_data.h's ring) as the strip across each page, the card for
links (og.png) with the CHOP screen and Tessera's 5 x 7 letters, and the icon, Rinse's logo.

  python3 tools/gen_site_art.py      (Pillow; after tests/app_test has written build/chopped.ppm)"""
import math
import re
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
IMG = ROOT / "docs/img"
YEL, PINK, BLUE, GREEN, DIM = "#FFD020", "#FF58B0", "#88C0FF", "#60FF80", "#5A4A10"
h = (ROOT / "dsp/break_data.h").read_text()
body = h[h.index("RINSE_BREAK = {"):]
groups = [[int(v) for v in g.split(",") if v.strip()] for g in re.findall(r"\{([\d,\s]+)\}", body)]
cls, ring = groups[0], groups[1]

# the strip: 16 slices, 6 bars each, a gap between slices; 2 px cells (Tessera's grid), the snares in pink
cells = []
W, H = 16 * 8, 12
for s in range(16):
    for b in range(6):
        v = ring[s * 6 + b] / 255
        hgt = max(1, round(v * H))
        cells.append(f'<rect x="{s * 8 + b}" y="{H - hgt}" width="1" height="{hgt}"/>')
(IMG / "slices.svg").write_text(f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" preserveAspectRatio="none" shape-rendering="crispEdges">
<!-- Made by tools/gen_site_art.py: the built-in break's sixteen slices, their loudness as the FM-1's ring draws it -->
<g fill="{YEL}">{"".join(cells)}</g></svg>
''')

# the icon: Rinse's logo, hot pink on black (one of Tessera's inks; the family's logos have one each). A bar of sixteen
# slices: kicks solid, snares in three bands, hats short, and one kick jumped out of line
def wedges():                                            # (from, to, inner, outer, pushed out by), degrees, 32 x 32
    for s in range(16):
        a0 = -90 + s * 22.5 + 2.5 - 11.25
        if s in (4, 7, 9, 12):
            for r0, r1 in ((4.6, 6.6), (8.1, 10.1), (11.6, 13.6)):
                yield a0, a0 + 17.5, r0, r1, 0
        elif s in (0, 2, 10, 11):
            yield a0, a0 + 17.5, 4.6, 13.6, 2 if s == 2 else 0
        else:
            yield a0, a0 + 17.5, 9.4, 13.6, 0


def at(r, a, mid, out):
    return (16 + r * math.cos(math.radians(a)) + out * math.cos(math.radians(mid)),
            16 + r * math.sin(math.radians(a)) + out * math.sin(math.radians(mid)))


seg = []
for a0, a1, r0, r1, out in wedges():
    p = [at(r, a, (a0 + a1) / 2, out) for r, a in ((r1, a0), (r1, a1), (r0, a1), (r0, a0))]
    q = [f"{x:.2f} {y:.2f}" for x, y in p]
    seg.append(f"M{q[0]}A{r1} {r1} 0 0 1 {q[1]}L{q[2]}A{r0} {r0} 0 0 0 {q[3]}z")
(IMG / "icon.svg").write_text(f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">
<!-- Made by tools/gen_site_art.py: Rinse's logo -->
<rect width="32" height="32" fill="#000"/><path fill="{PINK}" d="{"".join(seg)}"/></svg>
''')

# the card: the CHOP screen, and the name in the FM-1's letters
font = {}
src = (ROOT / "tessera/firmware/src/mo_font.h").read_text()
rows = re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\}", src)
for i, r in enumerate(rows):
    font[chr(32 + i)] = [int(v) for v in r]


def text(im, s, x, y, k, col):
    from PIL import ImageDraw
    d = ImageDraw.Draw(im)
    for n, ch in enumerate(s):
        g = font.get(ch, font["?"])
        for ry in range(7):
            for cx in range(5):
                if g[ry] >> (4 - cx) & 1:
                    d.rectangle([x + (n * 6 + cx) * k, y + ry * k, x + (n * 6 + cx) * k + k - 1, y + ry * k + k - 1], fill=col)


og = Image.new("RGB", (1200, 630), "#000000")
shot = ROOT / "build/chopped.ppm"
if shot.exists():
    # the project page's picture and the card's: the ring alone, its corners' knobs off (past the slices only the pink arcs stay) and the ground see-through (Theo 2026-12-25)
    hero = Image.open(shot).convert("RGBA")
    g = hero.getpixel((120, 1))
    hero.putdata([(0, 0, 0, 0) if p == g or (p[2] < 100 or p[1] > 200) and (i % 240 - 121) ** 2 + (i // 240 - 121) ** 2 > 102 ** 2 else p for i, p in enumerate(hero.getdata())])
    hero.paste((0, 0, 0, 0), (96, 138, 146, 156))        # (and the load in the middle: the PC has none to show)
    hero.save(IMG / "hero.png")
    deck = hero.resize((480, 480), Image.NEAREST)
    og.paste(deck, (75, 75), deck)
text(og, "RINSE", 636, 190, 18, YEL)
text(og, "BREAKS, CHOPPED", 640, 360, 6, "#E6E6E6")
text(og, "FOR THE FM-1", 640, 420, 6, "#E6E6E6")
for s in range(16):
    for b in range(6):
        v = ring[s * 6 + b] / 255
        hh = max(4, round(v * 60))
        og.paste(PINK if cls[s] == 1 else YEL, (640 + s * 30 + b * 4, 540 - hh, 640 + s * 30 + b * 4 + 3, 540))
og.save(IMG / "og.png")

# the icon as pictures too (a phone's home screen, browsers without SVG icons): drawn eight times as large, then reduced
for size, name in ((180, "icon-180.png"), (32, "favicon-32.png")):
    from PIL import ImageDraw
    k = size * 8 / 32
    big = Image.new("RGB", (size * 8, size * 8), "#000000")
    d = ImageDraw.Draw(big)
    for a0, a1, r0, r1, out in wedges():
        arc = [a0 + (a1 - a0) * n / 24 for n in range(25)]
        d.polygon([(x * k, y * k) for x, y in [at(r1, a, (a0 + a1) / 2, out) for a in arc] + [at(r0, a, (a0 + a1) / 2, out) for a in reversed(arc)]], fill=PINK)
    big.resize((size, size), Image.LANCZOS).save(IMG / name)
print("slices.svg, icon.svg, og.png, icon-180.png, favicon-32.png")
