#!/usr/bin/env python3
"""Порівняльна таблиця ЛР3 / ЛР4 з логів docs/metrics/lab3 і docs/metrics/lab4 (Markdown у stdout)."""
import os
import re
import sys

ROOT = os.environ.get("METRICS") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "metrics")
KV = re.compile(r"(\w+)=(-?[\d.]+)")


def blocks(path):
    """Блоки STATS…STATS END і рядки tasks; ключ – (тип, name)."""
    out, cur = [], None
    if not os.path.exists(path):
        return out, {}
    tasks = {}
    for raw in open(path, encoding="utf-8", errors="replace"):
        for line in raw.replace("STATS END", "STATS END\n").splitlines():
            line = line.strip()
            if line.startswith("STATS fw="):
                cur = {}
            elif line.startswith("STATS END"):
                if cur is not None:
                    out.append(cur)
                cur = None
            elif cur is not None and " " in line:
                kind, rest = line.split(" ", 1)
                m = re.search(r"name=(\S+)", rest)
                cur[(kind, m.group(1) if m else "")] = {k: float(v) for k, v in KV.findall(rest)}
            m = re.match(r"(TASK|HEAP|OSOP)\b(.*)", line)
            if m:
                n = re.search(r"name=(\S+)", m.group(2))
                tasks[(m.group(1), n.group(1) if n else "")] = {k: float(v) for k, v in KV.findall(m.group(2))}
    return out, tasks


def vcd(path):
    d = {}
    if os.path.exists(path):
        for line in open(path, encoding="utf-8"):
            p = line.split()
            if p and p[0].isupper():
                d[p[0]] = {k: float(v) for k, v in KV.findall(line)}
    return d


class Run:
    def __init__(self, lab, sc):
        base = os.path.join(ROOT, lab, sc)
        self.stats, self.tasks = blocks(base + ".log")
        self.vcd = vcd(base + ".vcd.txt")

    def s(self, kind, name, key, i=-1):
        try:
            return self.stats[i][(kind, name)][key]
        except (IndexError, KeyError):
            return None

    def v(self, tag, key):
        return self.vcd.get(tag, {}).get(key)


def ms(x):
    return None if x is None else x / 1000


# (метрика, сценарій, функція від Run, одиниця, вимога)
ROWS = [
    ("Джитер IMU, max", "s1_idle", lambda r: ms(r.s("JIT", "imu", "max_us")), "мс", "±1 мс"),
    ("Джитер IMU, max", "s2_nominal", lambda r: ms(r.s("JIT", "imu", "max_us")), "мс", "±1 мс"),
    ("Джитер IMU, max", "s3_worst", lambda r: ms(r.s("JIT", "imu", "max_us")), "мс", "±1 мс"),
    ("Джитер IMU, max", "s3_worst2", lambda r: ms(r.s("JIT", "imu", "max_us")), "мс", "±1 мс"),
    ("Пропущені періоди IMU", "s2_nominal", lambda r: r.s("JIT", "imu", "missed"), "", "0"),
    ("Пропущені періоди IMU", "s3_worst", lambda r: r.s("JIT", "imu", "missed"), "", "0"),
    ("Пропущені періоди IMU", "s3_worst2", lambda r: r.s("JIT", "imu", "missed"), "", "0"),
    ("Періоди IMU > 1 мс від номіналу (VCD)", "s1_idle", lambda r: r.v("IMU_JITTER", "over_1ms"), "", "0"),
    ("Періоди IMU > 1 мс від номіналу (VCD)", "s3_worst", lambda r: r.v("IMU_JITTER", "over_1ms"), "", "0"),
    ("Період IMU, max (VCD)", "s3_worst", lambda r: ms(r.v("IMU_PERIOD", "max")), "мс", "11 мс"),
    ("Час кроку IMU, max (VCD)", "s3_worst", lambda r: ms(r.v("IMU_TASK", "max")), "мс", "–"),
    ("Рух → PWM (FR-05), max", "s2_nominal", lambda r: ms(r.v("FR05_LATENCY", "max")), "мс", "< 50 мс"),
    ("Рух → PWM (FR-05), max", "s3_worst", lambda r: ms(r.v("FR05_LATENCY", "max")), "мс", "< 50 мс"),
    ("Рух → PWM (FR-05), max", "s3_worst2", lambda r: ms(r.v("FR05_LATENCY", "max")), "мс", "< 50 мс"),
    ("Кнопка → реакція, max", "s3_worst", lambda r: ms(r.s("LAT", "btn_latency", "max_us")), "мс", "50 мс"),
    ("Кнопка → реакція, max", "s3_worst2", lambda r: ms(r.s("LAT", "btn_latency", "max_us")), "мс", "50 мс"),
    ("Кнопка → реакція, avg", "s3_worst", lambda r: ms(r.s("LAT", "btn_latency", "avg_us")), "мс", "–"),
    ("Команда → відповідь, max", "s2_nominal", lambda r: ms(r.s("LAT", "cmd_latency", "max_us")), "мс", "300 мс"),
    ("Команда → відповідь, max", "s3_worst", lambda r: ms(r.s("LAT", "cmd_latency", "max_us")), "мс", "300 мс"),
    ("Команда → відповідь, max", "s_flood", lambda r: ms(r.s("LAT", "cmd_latency", "max_us")), "мс", "300 мс"),
    ("Втрачені байти RX", "s3_worst", lambda r: r.s("RX", "", "dropped"), "Б", "0"),
    ("Втрачені байти RX", "s_flood", lambda r: r.s("RX", "", "dropped"), "Б", "0"),
    ("Джитер IMU під час потоку команд, max", "s_flood", lambda r: ms(r.s("JIT", "imu", "max_us")), "мс", "±1 мс"),
    ("Завантаження CPU, max", "s1_idle", lambda r: r.s("LOAD", "", "max"), "%", "–"),
    ("Завантаження CPU, max", "s3_worst", lambda r: r.s("LOAD", "", "max"), "%", "–"),
    ("Завантаження CPU, max", "s_fail", lambda r: r.s("LOAD", "", "max"), "%", "–"),
    ("Крок IMU під час відмови I²C, max", "s_fail", lambda r: ms(r.s("STAT", "imu", "max_us")), "мс", "–"),
    ("Пропущені періоди запису", "s_rec60", lambda r: r.s("JIT", "rec_play", "missed"), "", "0"),
    ("Джитер запису / відтворення, max", "s_rec60", lambda r: ms(r.s("JIT", "rec_play", "max_us")), "мс", "–"),
    ("Пропущені періоди IMU при періоді 2 мс", "s_break", lambda r: r.s("JIT", "imu", "missed", 5), "", "–"),
    ("Завантаження CPU при періоді IMU 2 мс", "s_break", lambda r: r.s("LOAD", "", "max", 5), "%", "–"),
    ("Від скидання до першого IMU (VCD)", "s_power", lambda r: ms(r.v("IMU_PERIOD", "max")), "мс", "–"),
    ("Операція SD, max (VCD)", "s3_worst", lambda r: ms(r.v("LONG_SD", "max")), "мс", "–"),
]


def fmt(x, unit):
    if x is None:
        return "–"
    if unit == "мс" and x != int(x):
        s = f"{x:.2f}" if abs(x) < 10 else f"{x:.1f}"
    else:
        s = f"{x:.0f}"
    return s.replace(".", ",") + (" " + unit if unit else "")


def rel(a, b):
    if a is None or b is None:
        return "–"
    if a == b:
        return "без змін"
    if a > 0 and b > 0 and max(a, b) / min(a, b) >= 2:
        k = max(a, b) / min(a, b)
        return f"у {k:.0f} разів {'менше' if b < a else 'більше'}".replace(".", ",")
    if a == 0:
        return "з 0"
    return f"{(b - a) / a * 100:+.0f} %"


def main():
    print("| Метрика | Сценарій | ЛР3 (super loop) | ЛР4 (FreeRTOS) | Абс. різниця | Відн. різниця | Вимога |")
    print("|---|---|---|---|---|---|---|")
    cache = {}
    for name, sc, f, unit, req in ROWS:
        a, b = (f(cache.setdefault((lab, sc), Run(lab, sc))) for lab in ("lab3", "lab4"))
        d = "–" if a is None or b is None else "0" if a == b else fmt(b - a, unit)
        if d not in ("–", "0") and not d.startswith("-"):
            d = "+" + d
        print(f"| {name} | {sc} | {fmt(a, unit)} | {fmt(b, unit)} | {d.replace('-', '−')} | {rel(a, b)} | {req} |")


if __name__ == "__main__":
    sys.exit(main())
