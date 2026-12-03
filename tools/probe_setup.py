#!/usr/bin/env python3
"""Другий варіант підключення щупів (часові вимірювання): той самий diagram.json, інші канали аналізатора."""
import json
import sys

TIMING = ["PB8", "PB9", "PA1", "PA6", "PA7", "PA2", "PA5", "PB0.1"]
NAMES = "SCL,SDA,MARK,PWM_PAN,PWM_TILT,UART_TX,LED,SD_CS"

src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
d["connections"] = [c for c in d["connections"] if not c[0].startswith("logic:D")]
d["connections"] += [[f"logic:D{i}", f"nucleo:{p}", "", []] for i, p in enumerate(TIMING)]
for part in d["parts"]:
    if part["id"] == "logic":
        part["attrs"]["channelNames"] = NAMES
json.dump(d, open(dst, "w", encoding="utf-8"), indent=1)
