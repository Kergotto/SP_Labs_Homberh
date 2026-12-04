#!/usr/bin/env python3
"""Часові параметри з VCD Wokwi (1 нс): частота SCL/SCK, тривалість транзакцій, PWM, мітка MARK, біт UART."""
import statistics as st
import sys


def load(path):
    ids, ev, t = {}, {}, 0
    for line in open(path):
        s = line.split()
        if not s:
            continue
        if s[0] == "$var":
            ids[s[3]] = s[4]
            ev[s[4]] = []
        elif s[0].startswith("#"):
            t = int(s[0][1:])
        elif len(s[0]) == 2 and s[0][0] in "01" and s[0][1] in ids:
            ev[ids[s[0][1]]].append((t, int(s[0][0])))
    return ev, t


def pulses(e, level):
    """(початок, тривалість) імпульсів заданого рівня."""
    out = []
    for (t0, v0), (t1, _) in zip(e, e[1:]):
        if v0 == level and t1 > t0:
            out.append((t0, t1 - t0))
    return out


def rises(e):
    return [t for (t, v), (_, pv) in zip(e[1:], e) if v == 1 and pv == 0]


def us(ns):
    return f"{ns / 1000:.2f} мкс"


def clock(name, e):
    r = rises(e)
    per = [b - a for a, b in zip(r, r[1:]) if b - a < 20000]
    if per:
        p = st.median(per)
        hi = st.median([d for _, d in pulses(e, 1) if d < 20000])
        print(f"{name}: {len(r)} фронтів, період (медіана) {us(p)} → {1e6 / p:.1f} кГц, high {us(hi)}")
        if name == "SCK" and len(r) >= 16:
            b = r[::8]
            gap = st.median([y - x for x, y in zip(b, b[1:])])
            print(f"SCK: байт (8 тактів) {us(7 * p)}, початок наступного байта через {us(gap)} (медіана)")


def i2c(ev):
    scl, sda = dict(ev["SCL"]), ev["SDA"]
    lv = {"SCL": 1, "SDA": 1}
    merged = sorted([(t, "SCL", v) for t, v in ev["SCL"]] + [(t, "SDA", v) for t, v in sda])
    starts, stops = [], []
    for t, ch, v in merged:
        if ch == "SDA" and lv["SCL"] == 1 and t not in scl:
            (starts if v == 0 else stops).append(t)
        lv[ch] = v
    tx = []
    for a in starts:
        b = next((x for x in stops if x > a), None)
        if b is not None and (not tx or a > tx[-1][1]):
            tx.append((a, b))
    for i, (a, b) in enumerate(tx):
        gap = f", пауза до наступної {us(tx[i + 1][0] - b)}" if i + 1 < len(tx) else ""
        print(f"транзакція {i + 1}: START {us(a)}, тривалість {us(b - a)}{gap}")


def main():
    ev, end = load(sys.argv[1])
    print(f"файл {sys.argv[1]}, тривалість {us(end)}")
    for name in ("SCL", "SCK"):
        if name in ev and len(ev[name]) > 4:
            clock(name, ev[name])
    if "SCL" in ev and len(ev["SCL"]) > 4:
        i2c(ev)
    if "SD_CS" in ev:
        for t, d in pulses(ev["SD_CS"], 0):
            print(f"SD_CS = 0: від {us(t)}, {us(d)}")
    for name in ("PWM_PAN", "PWM_TILT", "MARK"):
        if name in ev and len(ev[name]) > 2:
            r = rises(ev[name])
            hi = pulses(ev[name], 1)
            for (t, d), nxt in zip(hi, r[1:] + [None]):
                per = f", період {us(nxt - t)}" if nxt else ""
                print(f"{name}: high від {us(t)} шириною {us(d)}{per}")
    if "uart" in sys.argv[1] and len(ev["UART_TX"]) > 10:
        p = sorted(pulses(ev["UART_TX"], 0)[1:-1] + pulses(ev["UART_TX"], 1)[1:-1])
        m = min(d for _, d in p)
        print(f"UART_TX: найкоротший імпульс {us(m)} → {1e9 / m:.0f} біт/с")


if __name__ == "__main__":
    main()
