#!/usr/bin/env python3
"""Статична оцінка стека з -fstack-usage і -fcallgraph-info=su: найглибший ланцюжок від кореня.
Непрямі виклики (вказівники board_t) замінюються найглибшим ланцюжком серед функцій Platform/."""
import glob
import re
import sys

NODE = re.compile(r'node: \{ title: "([^"]+)" label: "([^"]*)"')
EDGE = re.compile(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"')


def load(build):
    frame, calls, files = {}, {}, {}
    for ci in glob.glob(f"{build}/**/*.ci", recursive=True):
        txt = open(ci, encoding="utf-8", errors="replace").read()
        for name, label in NODE.findall(txt):
            m = re.search(r"\\n(\d+) bytes", label)
            if m:
                frame[name] = int(m.group(1))
                files[name] = ci
        for a, b in EDGE.findall(txt):
            calls.setdefault(a, set()).add(b)
    return frame, calls, files


def main(build, roots):
    frame, calls, files = load(build)
    # цілі непрямих викликів: функції board_t (Platform без ISR) і обгортки ОС, що їх підміняють
    os_ind = {"i2c_w", "i2c_r", "tx", "rx_take", "sd_kick", "ext"}
    platform = [f for f in frame if ("/Platform/" in files[f].replace("\\", "/") and not f.endswith("_irq"))
                or ("/Os/" in files[f].replace("\\", "/") and f.split(":")[-1] in os_ind)]
    memo, unknown = {}, set()

    def depth(f, seen=()):
        if f in memo:
            return memo[f]
        if f in seen:
            return 0, [f + " (рекурсія)"]
        best = (0, [])
        targets = set(calls.get(f, ()))
        if "__indirect_call" in targets:
            targets.discard("__indirect_call")
            targets |= {"[indirect]" + p for p in platform}
        for t in targets:
            name = t.replace("[indirect]", "")
            if name not in frame:
                unknown.add(name)
                continue
            d, path = depth(name, seen + (f,))
            if d > best[0]:
                best = (d, [t] + path)
        r = (frame.get(f, 0) + best[0], best[1])
        memo[f] = r
        return r

    for root in roots:
        d, path = depth(root)
        chain = " → ".join([f"{root}({frame.get(root, 0)})"] + [f"{p}({frame[p.replace('[indirect]', '')]})" for p in path])
        print(f"STACK_STATIC root={root} bytes={d}\n  {chain}")
    print("NO_INFO " + " ".join(sorted(u for u in unknown if not u.startswith("__"))[:40]))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:] or ["main"])
