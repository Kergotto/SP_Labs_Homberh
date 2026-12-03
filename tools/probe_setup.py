#!/usr/bin/env python3
"""Інші варіанти підключення щупів: той самий diagram.json, інші канали аналізатора.
timing – ЛР2 (шини і мітка АЦП), rt – ЛР3 (кнопка, службові GPIO, ШІМ, UART, LED), rtf – rt з SDA замість кнопки."""
import json
import sys

SETS = {
    "timing": (["PB8", "PB9", "PA1", "PA6", "PA7", "PA2", "PA5", "PB0.1"],
               "SCL,SDA,MARK,PWM_PAN,PWM_TILT,UART_TX,LED,SD_CS"),
    "rt": (["PA10", "PA8", "PA4", "PB1", "PA6", "PA2", "PA3", "PA5"],
           "BTN,REACT,P_IMU,P_LONG,PWM_PAN,UART_TX,UART_RX,LED"),
    "rtf": (["PB9", "PA8", "PA4", "PB1", "PA6", "PA2", "PA3", "PA5"],
            "SDA,REACT,P_IMU,P_LONG,PWM_PAN,UART_TX,UART_RX,LED"),
}

src, dst = sys.argv[1], sys.argv[2]
pins, names = SETS[sys.argv[3] if len(sys.argv) > 3 else "timing"]
d = json.load(open(src, encoding="utf-8"))
d["connections"] = [c for c in d["connections"] if not c[0].startswith("logic:D")]
d["connections"] += [[f"logic:D{i}", f"nucleo:{p}", "", []] for i, p in enumerate(pins)]
for part in d["parts"]:
    if part["id"] == "logic":
        part["attrs"]["channelNames"] = names
json.dump(d, open(dst, "w", encoding="utf-8"), indent=1)
