#!/usr/bin/env python3
"""Тривала робота (ЛР3, 6.2 п.6): режим S2 протягом години в симуляторі Wokwi у VS Code.

Хвилини Wokwi CI не витрачаються: скрипт підключається до UART симулятора через RFC2217
(rfc2217ServerPort у wokwi.toml) і подає команди за часом прошивки (t_ms), а не за годинником ПК.

  py -3 tools/long_run.py             лог → docs/metrics/s_long.log, наприкінці – підсумок
  py -3 tools/long_run.py --summary   лише підсумок → docs/metrics/s_long.md
"""
import argparse
import re
import socket
import sys
import time

IAC, SB, SE, WILL, WONT, DO, DONT = 255, 250, 240, 251, 252, 253, 254
CYCLE = 300_000


# цикл 5 хв: LIVE зі status, REC 40 с, PLAY 45 с, stats; evt перед REC і PLAY очищає кільце (48 подій)
def plan(cycles):
    p = [(0, "reset")]
    for c in range(cycles):
        b = c * CYCLE + 1000
        p += [(b, "status"), (b + 30_000, "status"), (b + 60_000, "status"), (b + 90_000, "status"),
              (b + 118_000, "evt"), (b + 120_000, "mode rec"), (b + 160_000, "mode live"),
              (b + 161_000, "evt"), (b + 163_000, "mode play"), (b + 208_000, "mode live"),
              (b + 209_000, "evt"), (b + 211_000, "stats")]
    return p + [(cycles * CYCLE + 1000, "stats")]


class Telnet:
    def __init__(self, s):
        self.s, self.st, self.cmd, self.seen = s, 0, 0, set()

    def feed(self, data):
        out = bytearray()
        for b in data:
            if self.st == 0:
                if b == IAC:
                    self.st = 1
                else:
                    out.append(b)
            elif self.st == 1:
                if b == IAC:
                    out.append(b)
                    self.st = 0
                elif b in (WILL, WONT, DO, DONT):
                    self.cmd, self.st = b, 2
                else:
                    self.st = 3 if b == SB else 0
            elif self.st == 2:
                self.reply(self.cmd, b)
                self.st = 0
            elif self.st == 3:
                self.st = 4 if b == IAC else 3
            else:
                self.st = 0 if b == SE else 3
        return bytes(out)

    # BINARY, SGA, COM-PORT погоджуємо, решту відхиляємо
    def reply(self, cmd, opt):
        if (cmd, opt) in self.seen or cmd in (WONT, DONT):
            return
        self.seen.add((cmd, opt))
        ok = opt in (0, 3, 44)
        r = (WILL if ok else WONT) if cmd == DO else (DO if ok else DONT)
        self.s.sendall(bytes([IAC, r, opt]))


def connect(port):
    print(f"Чекаю симулятор на localhost:{port} (F1 → Wokwi: Start Simulator) ...", flush=True)
    while True:
        try:
            s = socket.create_connection(("localhost", port), timeout=2)
            s.settimeout(0.5)
            return s
        except OSError:
            time.sleep(1)


def run(a):
    steps = plan(a.cycles)
    total = steps[-1][0] // 60_000
    s = connect(a.port)
    tn = Telnet(s)
    print("Підключено. Вкладка симулятора має лишатися видимою, ПК не має засинати.", flush=True)
    t0, now, i, boots, shown, buf, quiet = None, 0, 0, 0, -1, b"", time.time()
    with open(a.log, "w", encoding="utf-8", newline="\n") as f:
        while True:
            try:
                d = s.recv(4096)
            except socket.timeout:
                if time.time() - quiet > 15:
                    print("15 с без даних: перевір, що вкладка симулятора відкрита і симуляція йде.", flush=True)
                    quiet = time.time()
                d = None
            except OSError:
                d = b""
            if d == b"":
                print("Симулятор закрив з'єднання, лог збережено не повністю.")
                return 1
            if d:
                buf += tn.feed(d)
                quiet = time.time()
            *lines, buf = buf.split(b"\n")
            for raw in lines:
                line = raw.decode("utf-8", "replace").rstrip("\r")
                f.write(line + "\n")
                f.flush()
                if line.startswith("Motion-Mirroring"):
                    boots += 1
                    if boots > 1:
                        print("УВАГА: плата перезапустилася:", line, flush=True)
                m = re.match(r"(T|STATS fw=\S+) t_ms=(\d+)", line)
                if m:
                    now = int(m.group(2))
                    if t0 is None and m.group(1) == "T":
                        t0 = now
                if i == len(steps) and line.startswith("STATS END"):
                    print("Готово.", flush=True)
                    return 0
            while t0 is not None and i < len(steps) and now - t0 >= steps[i][0]:
                s.sendall(steps[i][1].encode() + b"\n")
                i += 1
            if t0 is not None and (now - t0) // 60_000 != shown:
                shown = (now - t0) // 60_000
                print(f"{shown}/{total} хв симуляції", flush=True)


def field(line, key):
    m = re.search(rf"\b{key}=(-?\d+)", line)
    return int(m.group(1)) if m else 0


def summary(log, out):
    lines = open(log, encoding="utf-8", errors="replace").read().splitlines()
    fw = next((l.split("fw=")[1].split()[0] for l in lines if l.startswith(("Motion-Mirroring", "STATS fw="))), "?")
    boots = sum(l.startswith("Motion-Mirroring") for l in lines)
    ts = [field(l, "t_ms") for l in lines if l.startswith("T t_ms=")]
    gaps = [b - a for a, b in zip(ts, ts[1:])]
    status = [l for l in lines if l.startswith("STATUS ")]
    bad_status = [l for l in status if "imu=OK" not in l or "sd=OK" not in l]

    snaps, dumps, cur, ev = [], [], None, None
    for l in lines:
        if l.startswith("STATS fw="):
            cur = {"t": field(l, "t_ms"), "max_any": 0}
        elif cur is not None and l.startswith("STATS END"):
            snaps.append(cur)
            cur = None
        elif cur is not None:
            if re.match(r"(STAT|OP|LAT) ", l) and "name=telemetry" not in l:
                cur["max_any"] = max(cur["max_any"], field(l, "max_us"))
            if l.startswith("JIT name=imu "):
                cur["imu_max"], cur["imu_missed"] = field(l, "max_us"), field(l, "missed")
            elif l.startswith("JIT name=rec_play "):
                cur["rec_missed"] = field(l, "missed")
            elif l.startswith("STAT name=loop "):
                cur["loop_max"] = field(l, "max_us")
            elif l.startswith("OP name=sd_write_block "):
                cur["sd_w"], cur["sd_w_max"] = field(l, "n"), field(l, "max_us")
            elif l.startswith("LOAD "):
                cur["load"] = field(l, "max")
            elif l.startswith("RX "):
                cur["rx_drop"] = field(l, "dropped")
            elif l.startswith("MEM "):
                cur["stack"], cur["heap"] = field(l, "stack_used"), field(l, "heap_used")
        if l.startswith("EVT t_us="):
            ev = ev if ev is not None else []
            ev.append((re.search(r"name=(\w+)", l).group(1), field(l, "arg")))
        elif l.startswith("EVT END"):
            dumps.append((ev or [], field(l, "n")))
            ev = None

    # журнал: цикли ділимо за подіями mode (у ЛР 4 задача sd дописує останній блок уже після mode=0 і дампу evt);
    # PLAY читає 0..N-1, далі або одразу 0, або один блок N – перевірка кінця журналу (чужий rec_id), потім 0
    allev = [x for e, _ in dumps for x in e]
    over = sum(n > 48 for _, n in dumps)
    cyc = []
    for name, x in allev:
        if name == "mode" and x == 1:
            cyc.append({"w": [], "r": [], "err": 0})
        elif not cyc:
            continue
        elif name == "sd_w":
            cyc[-1]["w"].append(x)
        elif name == "sd_r":
            cyc[-1]["r"].append(x)
        elif name in ("sd_w_done", "sd_r_done") and x:
            cyc[-1]["err"] += 1
    journal = []
    for c in cyc[:-1] if cyc and not cyc[-1]["r"] else cyc:
        w, r, n = c["w"], c["r"], len(c["w"])
        seq = r[:n] == list(range(n)) and len(r) > n and (r[n] == 0 or (r[n] == n and len(r) > n + 1 and r[n + 1] == 0))
        journal.append((n, len(r), c["err"], True, not c["err"] and w == list(range(n)) and seq))
    o = [f"# Тривала робота (s_long): підсумок `{log}`", "",
         f"Прошивка fw={fw}, перезапусків плати: {max(boots - 1, 0)}, тривалість {(ts[-1] - ts[0]) / 60000:.1f} хв симуляції "
         f"(t_ms {ts[0]}…{ts[-1]}), переповнень `cycles()` (2^32 тактів = 89.48 с): {ts[-1] // 89478 - ts[0] // 89478}.", "",
         f"- Рядки `T`: {len(ts)}, інтервал {min(gaps)}…{max(gaps)} мс, кроків назад: {sum(g <= 0 for g in gaps)}",
         f"- Рядки `STATUS`: {len(status)}, з imu≠OK або sd≠OK: {len(bad_status)}",
         f"- Цикли REC→PLAY: {len(journal)}, журнал цілий: {sum(j[4] for j in journal)}, "
         f"помилок SD: {sum(j[2] for j in journal)}, переповнень кільця подій: {over}", "",
         "| t, хв | IMU джитер max, мс | IMU missed | REC missed | цикл max, мс | max тривалість задачі/операції, мс "
         "| запис SD n / max, мс | LOAD max, % | стек, Б | heap, Б | RX dropped |",
         "|---|---|---|---|---|---|---|---|---|---|---|"]
    for sn in snaps:
        g = sn.get
        o.append(f"| {(sn['t'] - ts[0]) / 60000:.1f} | {g('imu_max', 0) / 1000:.1f} | {g('imu_missed', 0)} | {g('rec_missed', 0)} "
                 f"| {g('loop_max', 0) / 1000:.1f} | {sn['max_any'] / 1000:.1f} | {g('sd_w', 0)} / {g('sd_w_max', 0) / 1000:.1f} "
                 f"| {g('load', 0)} | {g('stack', 0)} | {g('heap', 0)} | {g('rx_drop', 0)} |")
    o += ["", "| Цикл | блоків записано | блоків прочитано | помилок SD | журнал цілий |", "|---|---|---|---|---|"]
    o += [f"| {k + 1} | {j[0]} | {j[1]} | {j[2]} | {'так' if j[4] else 'НІ'} |" for k, j in enumerate(journal)]
    text = "\n".join(o) + "\n"
    open(out, "w", encoding="utf-8", newline="\n").write(text)
    print(text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--log", default="docs/metrics/s_long.log")
    ap.add_argument("--out", default="docs/metrics/s_long.md")
    ap.add_argument("--port", type=int, default=4000)
    ap.add_argument("--cycles", type=int, default=12)
    ap.add_argument("--summary", action="store_true")
    a = ap.parse_args()
    if sys.stdout.encoding and sys.stdout.encoding.lower() != "utf-8":
        sys.stdout.reconfigure(encoding="utf-8")
    if not a.summary:
        rc = run(a)
        if rc:
            return rc
    summary(a.log, a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
