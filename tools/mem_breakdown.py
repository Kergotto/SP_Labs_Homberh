#!/usr/bin/env python3
"""Flash і RAM за складовими з map-файла: python3 tools/mem_breakdown.py firmware/build/firmware.map"""
import collections
import re
import sys

PAT = re.compile(r"^ (\.[^\s]+)[ \t]*\n?[ \t]+0x([0-9a-f]+)[ \t]+0x([0-9a-f]+)[ \t]+(\S+\.o)", re.M)
FLASH, RAM = (0x08000000, 0x08008000), (0x20000000, 0x20003000)


def group(obj):
    for key, name in (("FreeRTOS", "ядро FreeRTOS"), ("/Os/", "Os (задачі, обгортки)"), ("/App/", "App"),
                      ("/Devices/", "Devices"), ("Platform", "Platform"), ("HAL_Driver", "HAL"),
                      ("Core/", "Core, startup"), ("startup", "Core, startup")):
        if key in obj:
            return name
    return "libc, libgcc"


def main(path):
    body = open(path, encoding="utf-8", errors="replace").read().split("Linker script and memory map", 1)[1]
    per = collections.defaultdict(lambda: [0, 0])
    for _, addr, size, obj in PAT.findall(body):
        a, n = int(addr, 16), int(size, 16)
        if FLASH[0] <= a < FLASH[1]:
            per[(group(obj), obj.split("/")[-1])][0] += n
        elif RAM[0] <= a < RAM[1]:
            per[(group(obj), obj.split("/")[-1])][1] += n
    tot = collections.defaultdict(lambda: [0, 0])
    print(f"# {path}\n{'складова':24} {'об’єкт':22} {'flash':>7} {'ram':>7}")
    for (g, o), (f, r) in sorted(per.items()):
        tot[g][0] += f
        tot[g][1] += r
        if g in ("ядро FreeRTOS", "Os (задачі, обгортки)") or f + r >= 512:
            print(f"{g:24} {o:22} {f:7} {r:7}")
    print()
    for g, (f, r) in sorted(tot.items(), key=lambda x: -sum(x[1])):
        print(f"{'РАЗОМ ' + g:30} {f:7} {r:7}")
    print(f"{'РАЗОМ за об’єктами':30} {sum(v[0] for v in tot.values()):7} {sum(v[1] for v in tot.values()):7}")
    m = re.search(r"\._user_heap_stack\s+0x[0-9a-f]+\s+0x([0-9a-f]+)", body)
    if m:
        print(f"{'резерв стека MSP і heap libc':30} {0:7} {int(m.group(1), 16):7}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "firmware/build/firmware.map")
