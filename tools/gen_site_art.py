#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The site's pictures, from the firmware's own: the built-in break's slices (dsp/break_data.h's ring) as the strip
across each page and as the icon, and the card for links (og.png) with the CHOP screen and Tessera's 5 x 7 letters.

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

# the icon: the ring of 16 slices, each as loud as its first bar
seg = []
for s in range(16):
    a0, a1 = (s * 22.5 + 2 - 90) * math.pi / 180, ((s + 1) * 22.5 - 2 - 90) * math.pi / 180
    r0, r1 = 5.5, 7 + 8.5 * ring[s * 6] / 255
    p = [(16 + r * math.cos(a), 16 + r * math.sin(a)) for r, a in ((r0, a0), (r1, a0), (r1, a1), (r0, a1))]
    col = PINK if cls[s] == 1 else YEL
    seg.append(f'<path fill="{col}" d="M{p[0][0]:.2f} {p[0][1]:.2f}L{p[1][0]:.2f} {p[1][1]:.2f}A{r1:.2f} {r1:.2f} 0 0 1 {p[2][0]:.2f} {p[2][1]:.2f}L{p[3][0]:.2f} {p[3][1]:.2f}A{r0} {r0} 0 0 0 {p[0][0]:.2f} {p[0][1]:.2f}Z"/>')
(IMG / "icon.svg").write_text(f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32">
<!-- Made by tools/gen_site_art.py: Rinse's ring, the snares pink -->
<rect width="32" height="32" rx="4" fill="#000"/>{"".join(seg)}</svg>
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

# the icon as pictures too (a phone's home screen, browsers without SVG icons): drawn large, the ring's 16 slices
for size, name in ((180, "icon-180.png"), (32, "favicon-32.png")):
    k = 8
    big = Image.new("RGB", (size * k, size * k), "#000000")
    from PIL import ImageDraw
    d = ImageDraw.Draw(big)
    c, R = size * k / 2, size * k / 2
    for s in range(16):
        a0, a1 = s * 22.5 + 2 - 90, (s + 1) * 22.5 - 2 - 90
        r1 = R * (7 + 8.5 * ring[s * 6] / 255) / 16
        d.pieslice([c - r1, c - r1, c + r1, c + r1], a0, a1, fill=PINK if cls[s] == 1 else YEL)
    r0 = R * 5.5 / 16
    d.ellipse([c - r0, c - r0, c + r0, c + r0], fill="#000000")
    big.resize((size, size), Image.LANCZOS).save(IMG / name)
print("slices.svg, icon.svg, og.png, icon-180.png, favicon-32.png")
