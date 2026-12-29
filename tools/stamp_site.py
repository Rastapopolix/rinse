#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis
"""Every script and style the site's pages load, asked for by this build's own address (rinsebreak.js?v=1a2b3c4).

GitHub Pages lets a browser keep a file for ten minutes. A new page beside a kept, older script then stops dead (the
install page did, 2026-12-29: "Looking for the build..." for ever). Run on the laid-out site, never on docs/.

    python3 tools/stamp_site.py site 1a2b3c4
"""
import pathlib
import re
import sys

REF = r'(\.{0,2}/?(?:[\w.-]+/)*[\w.-]+\.(?:js|mjs|css))'
HTML = [re.compile(r'(<script\b[^>]*?\bsrc=")' + REF + '(")'), re.compile(r'(<link\b[^>]*?\bhref=")' + REF + '(")')]
JS = [re.compile(r'''(\bfrom\s*["'])''' + REF + r'''(["'])'''), re.compile(r'''(\bimport\s*\(?\s*["'])''' + REF + r'''(["'])''')]


def stamp(text, version, html):
    for r in (HTML if html else []) + JS:
        text = r.sub(lambda m: f"{m[1]}{m[2]}?v={version}{m[3]}", text)
    return text


def main(root, version):
    n = 0
    for p in sorted(pathlib.Path(root).rglob("*")):
        if p.suffix not in (".html", ".js", ".mjs"):
            continue
        was = p.read_text(encoding="utf-8")
        now = stamp(was, version, p.suffix == ".html")
        if now != was:
            p.write_text(now, encoding="utf-8")
            n += 1
    print(f"{n} files stamped ?v={version}")
    if not n:
        sys.exit("nothing stamped: have the pages changed how they load their scripts?")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
