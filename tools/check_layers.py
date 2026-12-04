#!/usr/bin/env python3
"""Перевірка напрямку залежностей: App -> Devices + board.h (без ОС), Devices -> лише Devices, Platform -/-> App, Os."""
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "firmware")
hdr = {d: {p.name for p in (root / d).glob("*.h")} for d in ("App", "Devices", "Platform", "Os")}
std_ok = {"stdint.h", "stddef.h", "stdbool.h", "stdarg.h", "stdio.h", "string.h", "stdlib.h"}
rules = {
    "App": (hdr["App"] | hdr["Devices"] | {"board.h"}, std_ok),
    "Devices": (hdr["Devices"], std_ok),
    "Platform": (None, None),
}
inc = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]')
bad, n_files = [], 0
for layer, (local_ok, sys_ok) in rules.items():
    for f in sorted((root / layer).glob("*.[ch]")):
        n_files += 1
        for n, line in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            m = inc.match(line)
            if not m:
                continue
            kind, name = m.groups()
            if layer == "Platform":
                ok = name not in hdr["App"] | hdr["Os"]
            else:
                ok = name in (local_ok if kind == '"' else sys_ok)
            if not ok:
                bad.append(f"{f}:{n}: шар {layer} не може включати {kind}{name}")
print("\n".join(bad) if bad else f"layers OK ({n_files} files)")
sys.exit(1 if bad else 0)
