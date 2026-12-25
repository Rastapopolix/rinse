#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The maker's mark (app/mark.h): the herdboy riding the ox home, playing his flute, from a temple painting of the sixth of the
Ten Oxherding Pictures, in Rinse's own style (docs/img/mark-120.png: 120 x 120, a dot a cell of the screen's grid).

  python3 tools/gen_mark.py          write app/mark.h
  python3 tools/gen_mark.py --check  exit 1 if it is out of date"""
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "app/mark.h"
INK = "000000 FFD020 AA8A15 FF58B0 AA3A75 88C0FF 5A80AA F0F0F0".split()          # what each colour is: 0 the ground, 1-2 the break's ink and its dim, 3-4 the bass's, 5-6 the pad's, 7 white
BITS = 4

im = Image.open(ROOT / "docs/img/mark-120.png").convert("RGB")
assert im.size == (120, 120)
v = [INK.index("%02X%02X%02X" % im.getpixel((x, y))) for y in range(120) for x in range(120)]
n = 8 // BITS
b = [sum(v[i + k] << BITS * k for k in range(n)) for i in range(0, len(v), n)]
text = "/* made by tools/gen_mark.py from docs/img/mark-120.png: the maker's mark. %d bits a cell, the left one low:\n * 0 the ground, 1-2 the break's ink and its dim, 3-4 the bass's, 5-6 the pad's, 7 white */\n" % BITS
text += "static const uint8_t MARK[%d] = {\n" % len(b) + "".join("    " + ", ".join("0x%02X" % x for x in b[i:i + 60]) + ",\n" for i in range(0, len(b), 60)) + "};\n"
if "--check" in sys.argv:
    if not OUT.exists() or OUT.read_text() != text: sys.exit("app/mark.h is out of date: python3 tools/gen_mark.py")
else: OUT.write_text(text)
