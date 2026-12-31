#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The browser's Rinse: one page with the firmware in it, build/sim/index.html (needs clang with wasm32, wasm-ld).
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/sim
python3 tests/app_host.py --wasm web/sim/sim.c build/sim/rinse.wasm
python3 - <<'P'
import base64
h = open('web/sim/page.html').read()
font = base64.b64encode(open('web/sim/tessera-mono.woff', 'rb').read()).decode()
wasm = base64.b64encode(open('build/sim/rinse.wasm', 'rb').read()).decode()
import urllib.parse
slices = urllib.parse.quote(open('docs/img/slices.svg').read().strip())
open('build/sim/index.html', 'w').write(h.replace('@@FONT@@', font).replace('@@WASM@@', wasm).replace('@@SLICES@@', slices).replace('@@SHELL@@', open('web/sim/shell.js').read()).replace('@@RECORD@@', open('web/sim/record.js').read()))
P
ls -l build/sim
