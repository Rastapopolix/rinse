#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Rinse: the biggest objects in the FM-1's RAM (.data and .bss: the 96 KB the build checks), read straight from the
device build's ELF symbol table (no toolchain tools needed). CI prints it after each build.

  python3 tools/ram_top.py tessera/build/melodee.elf [N]
"""
import struct
import sys


def main(path, n):
    b = open(path, "rb").read()
    if b[:4] != b"\x7fELF" or b[4] != 1:
        sys.exit("not a 32-bit ELF")
    e = "<" if b[5] == 1 else ">"
    shoff, = struct.unpack_from(e + "I", b, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from(e + "HHH", b, 0x2E)
    secs = [struct.unpack_from(e + "IIIIIIIIII", b, shoff + i * shentsize) for i in range(shnum)]
    shstr = secs[shstrndx]

    def name_at(table_off, off):
        end = b.index(b"\0", table_off + off)
        return b[table_off + off:end].decode("latin-1")

    names = [name_at(shstr[4], s[0]) for s in secs]
    symtab = next((s for s in secs if s[1] == 2), None)   # SHT_SYMTAB
    if not symtab:
        sys.exit("no symbol table")
    strtab = secs[symtab[6]]
    ram = {i for i, nm in enumerate(names) if nm.startswith((".data", ".bss", ".sdata", ".sbss"))}
    rows, total = [], {}
    for k in range(symtab[5] // 16):
        st_name, value, size, info, other, shndx = struct.unpack_from(e + "IIIBBH", b, symtab[4] + 16 * k)
        if shndx in ram and size and (info & 15) == 1:   # STT_OBJECT
            rows.append((size, names[shndx], name_at(strtab[4], st_name)))
    for i in ram:
        total[names[i]] = secs[i][5]
    print("RAM sections:", ", ".join(f"{k} {v} B" for k, v in sorted(total.items())), f"(total {sum(total.values())} B)")
    for size, sec, nm in sorted(rows, reverse=True)[:n]:
        print(f"{size:7d}  {sec:8s}  {nm}")


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 40)
