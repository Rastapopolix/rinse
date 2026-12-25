#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The guide's and the site's screens, night and day, as the firmware draws them: docs/img/screen-*.png, and the lines of
docs/rinse.css that swap them by day.

  make test && build/app_test day; python3 tools/gen_screens.py      (Pillow)"""
import re
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
IMG, CSS = ROOT / "docs/img", ROOT / "docs/rinse.css"
names = sorted(p.stem for p in IMG.glob("screen-*.png") if not p.stem.endswith("-day"))
for n in names:
    for d in ("", "-day"):
        im = Image.open(ROOT / f"build/{n[7:]}{d}.ppm").convert("RGB")
        im.quantize(len(im.getcolors())).save(IMG / f"{n}{d}.png")
A, B = "/* the screens by day: tools/gen_screens.py */\n", "/* (end of the screens by day) */\n"
s = CSS.read_text()
s = re.sub(re.escape(A) + ".*?" + re.escape(B), "", s, flags=re.S)
at = s.index(':root.day img[src$="/mark.png"]')
s = s[:at] + A + "@media screen {\n" + "".join(f':root.day img[src$="/{n}.png"] {{ content: url("img/{n}-day.png"); }}\n' for n in names) + "}\n" + B + s[at:]
CSS.write_text(s)
print(len(names), "screens, night and day")
