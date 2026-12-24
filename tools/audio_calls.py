#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The calls from the audio's RAM code (.audio_text, 0x1Cxxxxxx) out to flash (XIP, 0x02xxxxxx), from the build's
disassembly: each one costs a flash fetch, so one in a per-sample loop slows the audio badly (Soft Wax 2026-12-17:
saw, fm_fabsf, clampf left out of line, AUDIO LOAD over 100 %). A few per block are fine (coefficients, events).
  audio_calls.py tessera/build/melodee.dis"""
import re
import sys
from collections import Counter

LINE = re.compile(r"^\s*(1c[0-9a-f]{5}):.*\t(?:call|goto)\s+-?\d+\s+<\s*([^ :>]+)[^:>]*:\s*(2[0-9a-f]{6})\s*>")
seen = Counter()
for line in open(sys.argv[1]):
    m = LINE.match(line)
    if m:
        seen[m.group(2)] += 1
for name, n in seen.most_common():
    print(f"RAM code calls flash: {name} ({n} call sites)")
if not seen:
    print("RAM code calls nothing in flash")
