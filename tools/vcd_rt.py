#!/usr/bin/env python3
"""Вимірювання ЛР3 за VCD набору rt: період IMU, довгі операції, реакція на кнопку, FR-05, FR-12."""
import bisect
import sys

from vcd_measure import load, pulses, rises

BIT = 1e9 / 115200
QUIET = 30_000_000


def falls(e):
    return [t for (t, v), (_, pv) in zip(e[1:], e) if v == 0 and pv == 1]


def level(e, times, t):
    i = bisect.bisect_right(times, t) - 1
    return e[i][1] if i >= 0 else 1


def uart(e):
    """(початок, кінець, байт) кадрів 8N1."""
    times, out, t_free = [t for t, _ in e], [], 0
    for t0 in falls(e):
        if t0 < t_free:
            continue
        b = sum(level(e, times, t0 + (1.5 + k) * BIT) << k for k in range(8))
        out.append((t0, t0 + 10 * BIT, b))
        t_free = t0 + 9.5 * BIT
    return out


def inside(pl, t):
    """тривалість імпульсу з pl (початок, ширина), що накриває t, або 0."""
    i = bisect.bisect_right([s for s, _ in pl], t) - 1
    return pl[i][1] if i >= 0 and pl[i][0] <= t < pl[i][0] + pl[i][1] else 0


def stat(name, v, unit=1000):
    if not v:
        print(f"{name} n=0")
        return
    v = [x / unit for x in v]
    print(f"{name} n={len(v)} min={min(v):.1f} avg={sum(v) / len(v):.1f} max={max(v):.1f}")


def main(path):
    ev, end = load(path)
    for k in ("BTN", "SDA", "LED"):
        ev.setdefault(k, [])
    print(f"# {path} тривалість {end / 1e9:.2f} с, величини в мкс")

    imu = rises(ev["P_IMU"])
    per = [b - a for a, b in zip(imu, imu[1:])]
    stat("IMU_PERIOD", per)
    stat("IMU_TASK", [d for _, d in pulses(ev["P_IMU"], 1)])
    if per:
        p = sorted(per)[len(per) // 2]
        print(f"IMU_JITTER nominal={p / 1000:.0f} over_1ms={sum(abs(x - p) > 1e6 for x in per)} "
              f"over_10ms={sum(abs(x - p) > 1e7 for x in per)}")

    pl = [x for x in pulses(ev["P_LONG"], 1)]
    stat("LONG_SD", [d for _, d in pl if d >= 30e6])
    stat("LONG_OLED", [d for _, d in pl if d < 30e6])

    btn, react = ev["BTN"], rises(ev["REACT"])
    edges = [t for t, _ in btn[1:]]
    acc = []
    for t in falls(btn):
        i = edges.index(t)
        if i == 0 or t - edges[i - 1] >= QUIET:
            acc.append(t)
    lat, during = [], []
    for t in acc:
        j = bisect.bisect_left(react, t)
        if j < len(react) and react[j] - t < 500e6:
            d = react[j] - t
            lat.append(d)
            lng = inside(pl, t)
            if lng:
                during.append((t, d, lng))
    stat("BTN_LATENCY", lat)
    stat("BTN_LATENCY_DURING_LONG", [d for _, d, _ in during])
    print(f"BTN presses={len(acc)} reacted={len(lat)} during_sd={sum(w >= 30e6 for *_, w in during)} "
          f"during_oled={sum(w < 30e6 for *_, w in during)}")
    stat("REACT_HANDLER", [d for _, d in pulses(ev["REACT"], 1)])

    pan = [x for x in pulses(ev["PWM_PAN"], 1) if 500e3 < x[1] < 3e6]
    stat("PWM_PAN_PERIOD", [b[0] - a[0] for a, b in zip(pan, pan[1:])])
    near = {us: [w / 1000 for _, w in pan if abs(w / 1000 - us) <= 10] for us in (1000, 1500, 2000)}
    print("PWM_PAN_WIDTH " + " ".join(f"{us}:n={len(v)},min={min(v):.1f},max={max(v):.1f}" if v else f"{us}:n=0"
                                      for us, v in near.items()))
    st = [s for s, _ in pan]
    rx = uart(ev["UART_RX"])
    marks = [s for k, (s, _, b) in enumerate(rx) if b == 10 and (k == 0 or s - rx[k - 1][1] > 1e6)]
    fr05, none = [], 0
    for m in marks:
        i = bisect.bisect_left(st, m)
        if i == 0:
            continue
        base = pan[i - 1][1]
        hit = next((s for s, w in pan[i:] if abs(w - base) >= 5000 and s - m < 300e6), None)
        if hit is None:
            none += 1
        else:
            fr05.append(hit - m)
    stat("FR05_LATENCY", fr05)
    print(f"FR05 markers={len(marks)} no_change={none} over_50ms={sum(x > 50e6 for x in fr05)}")

    led = [b - a for a, b in zip([t for t, _ in ev["LED"][1:]], [t for t, _ in ev["LED"][2:]])]
    print(f"LED half_periods={len(led)} near_100ms={sum(abs(x - 1e8) < 2e7 for x in led)} "
          f"near_500ms={sum(abs(x - 5e8) < 5e7 for x in led)}")

    sda = [x for x in pulses(ev["SDA"], 0) if x[1] > 1e6]
    for s, w in sda:
        k = next((t for t, wd in pan if t > s and abs(wd - 1.5e6) < 3e3), None)
        k2 = next((t for t, wd in pan if t > s + w and abs(wd - 1.5e6) >= 3e3), None)
        print(f"SDA_FAULT start_ms={s / 1e6:.1f} low_ms={w / 1e6:.1f} "
              f"pan_center_after_ms={(k - s) / 1e6 if k else -1:.1f} "
              f"pan_back_after_release_ms={(k2 - s - w) / 1e6 if k2 else -1:.1f}")


if __name__ == "__main__":
    main(sys.argv[1])
