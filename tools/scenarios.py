#!/usr/bin/env python3
"""Генерує сценарії Wokwi ЛР3 і ЛР4 (o_* – сценарії ОС, розділ 7.2) у tools/scenarios/*.yaml."""
import math
import os
import random

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scenarios")


class S:
    def __init__(self, name, boot=True):
        self.name, self.steps, self.t = name, [], 0
        if boot:
            self.until("REC scan")
            self.wait(300)

    def ser(self, text):
        self.steps.append(f"  - write-serial: [{', '.join(str(b) for b in text.encode())}]")

    def ctl(self, part, name, value):
        self.steps.append(f"  - set-control:\n      part-id: {part}\n      name: {name}\n      value: {value}")

    def wait(self, ms):
        if ms > 0:
            self.steps.append(f"  - delay: {int(ms)}ms")
            self.t += ms

    def until(self, text):
        self.steps.append(f"  - wait-serial: '{text}'")

    def press(self, part="btn", hold=150):
        self.ctl(part, "pressed", 1)
        self.wait(hold)
        self.ctl(part, "pressed", 0)

    # мітка FR-05: порожній рядок (\n) в UART RX, одразу за ним – обертання IMU
    def motion(self, sign, pulse=200):
        self.ser("\n")
        self.ctl("imu", "rotationX", 250 * sign)
        self.wait(pulse)
        self.ctl("imu", "rotationX", 0)

    # \r\n спершу (не мітка FR-05): після переповнення кільця RX у буфері рядка може лишитися обрізок команди
    def report(self):
        self.ser("\r\n")
        self.wait(100)
        self.ser("stats\n")
        self.until("STATS END")
        self.ser("evt\n")
        self.until("EVT END")
        self.tasks()
        self.wait(100)

    def tasks(self):
        self.ser("tasks\n")
        self.until("TASKS END")

    def save(self):
        with open(os.path.join(OUT, self.name + ".yaml"), "w", newline="\n") as f:
            f.write(f"name: {self.name}\nversion: 1\nauthor: lab3\nsteps:\n" + "\n".join(self.steps) + "\n")
        return self.t


def idle():
    s = S("s1_idle")
    s.ser("evt\n")
    s.until("EVT END")
    s.ser("reset\n")
    s.wait(10000)
    s.report()
    return s


def nominal():
    s = S("s2_nominal")
    s.ser("reset\n")
    s.wait(300)
    for i in range(20):
        s.motion(1 if i % 2 == 0 else -1)
        s.wait(800)
        if i % 5 == 4:
            s.ser("status\n")
    s.ser("mode rec\n")
    for i in range(6):
        s.wait(800)
        s.motion(1 if i % 2 == 0 else -1)
    s.wait(500)
    s.ser("mode play\n")
    s.wait(6000)
    s.ser("mode live\n")
    s.wait(300)
    s.report()
    return s


def worst(seed=3, name="s3_worst"):
    r = random.Random(seed)
    s = S(name)
    s.ser("reset\n")
    s.wait(300)
    for i in range(10):
        s.motion(1 if i % 2 == 0 else -1)
        s.wait(r.randint(400, 1000))
        s.press()
        # P2 – під час запису першого блоку (≈2.51 с після переходу в REC), P3 – під час читання другого блоку в PLAY
        s.wait(r.randint(2375, 2405))
        s.ser("status\n" * 30)
        s.press()
        s.wait(r.randint(2470, 2500))
        s.press()
    s.wait(300)
    s.report()
    return s


def flood():
    s = S("s_flood")
    s.ser("reset\n")
    s.wait(300)
    for _ in range(10):
        s.ser("status\n" * 30)
        s.wait(500)
    s.ser("x" * 40 + "\n")
    s.wait(300)
    s.report()
    return s


def fail():
    s = S("s_fail")
    s.ser("reset\n")
    s.wait(300)
    for _ in range(3):
        s.ctl("sdafault", "pressed", 1)
        s.wait(600)
        s.ser("status\n")
        s.wait(100)
        s.ctl("sdafault", "pressed", 0)
        s.wait(500)
        s.ser("status\n")
        s.wait(400)
    s.report()
    return s


def breaking():
    s = S("s_break")
    s.ser("mode rec\n")
    s.wait(300)
    for p in (10, 8, 6, 4, 3, 2):
        s.ser(f"period imu {p}\n")
        s.ser("reset\n")
        s.wait(3000)
        s.ser("stats\n")
        s.until("STATS END")
    s.ser("period imu 10\n")
    s.wait(100)
    return s


def power():
    s = S("s_power")
    s.ser("mode rec\n")
    s.wait(3000)
    s.ser("fault sdreset\n")
    s.until("REC scan")
    s.wait(300)
    s.ser("mode play\n")
    s.wait(1500)
    s.ser("status\n")
    s.wait(200)
    return s


# кут через вектор g: pitch = atan2(ax, az), roll = atan2(ay, az)
def tilt(s, axis, deg):
    s.ctl("imu", "accel" + axis, round(math.sin(math.radians(deg)), 4))
    s.ctl("imu", "accelZ", round(math.cos(math.radians(deg)), 4))


def fr():
    s = S("s_fr")
    for deg in (30, -30, 0):
        tilt(s, "X", deg)
        s.wait(2000)
        s.ser("status\n")
    for deg in (90, -90, 0):
        tilt(s, "Y", deg)
        s.wait(2000)
        s.ser("status\n")
    s.ctl("pot", "position", 0.5)
    s.wait(300)
    for deg in (2, 4, 6, 8, 0):
        tilt(s, "Y", deg)
        s.wait(1500)
        s.ser("status\n")
    for c in ("mode rec", "mode live", "zero", "foo", "mode xyz"):
        s.ser(c + "\n")
        s.wait(300)
    s.report()
    return s


def rec60():
    s = S("s_rec60")
    s.ser("mode rec\n")
    for k in range(31):
        tilt(s, "Y", (20, -20, 0)[k % 3])
        s.wait(2000)
    s.ser("status\n")
    tilt(s, "Y", 0)
    s.ser("mode play\n")
    s.wait(2000)
    for _ in range(2):
        s.ser("status\n")
        s.wait(2000)
    s.report()
    return s


# сенсор не готовий на старті: SDA притиснута до землі під час самотесту
def boot():
    s = S("s_boot", boot=False)
    s.ctl("sdafault", "pressed", 1)
    s.until("REC scan")
    s.wait(500)
    s.ctl("sdafault", "pressed", 0)
    s.wait(1500)
    s.ser("status\n")
    tilt(s, "Y", 30)
    s.wait(2000)
    s.ser("status\n")
    s.report()
    return s


# 7.2.1: ui (1) тримає шину 30 мс, cmd (3) крутиться 200 мс, imu (5) чекає на шину
def inv(lock):
    s = S("o_inv_" + lock)
    s.ser(f"lock {lock}\n")
    s.wait(200)
    s.ser("reset\n")
    s.wait(300)
    for _ in range(5):
        s.ser("fault inv\n")
        s.wait(600)
    s.report()
    return s


# 7.2.2: задача зі стеком 48 слів і буфером 256 Б; o_stack_nochk – збірка OS_STACK_CHECK=0
def stack(name):
    s = S(name)
    s.tasks()
    s.ser("fault stack\n")
    s.wait(1500)
    s.ser("status\n")
    s.wait(200)
    s.tasks()
    return s


# 7.2.3: cmd (3) не блокується 3 с, кнопка (6) – посередині
def starve():
    s = S("o_starve")
    s.ser("reset\n")
    s.wait(300)
    s.tasks()
    s.ser("fault spin 3000\n")
    s.wait(1000)
    s.press()
    s.wait(2300)
    s.tasks()
    s.report()
    return s


# 7.2.5: черги до вичерпання heap; o_heap_boot – збірка OS_HEAP=4600, задачі не вміщаються на старті
def heap():
    s = S("o_heap")
    s.tasks()
    s.ser("fault heap\n")
    s.wait(300)
    s.ser("status\n")
    s.wait(300)
    s.tasks()
    return s


def heap_boot():
    s = S("o_heap_boot")
    s.wait(1000)
    s.ser("status\n")
    s.wait(200)
    s.tasks()
    return s


# 6.5: 100 × xTaskNotifyGive із cmd (3) у btn (6) – від виклику до першої інструкції btn
def bench():
    s = S("o_bench")
    for _ in range(3):
        s.ser("bench\n")
        s.until("ctx_switch")
        s.wait(100)
    s.tasks()
    return s


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for f in (idle, nominal, worst, lambda: worst(4, "s3_worst2"), flood, fail, breaking, power, fr, rec60, boot,
              lambda: worst(3, "s3_100hz"), lambda: inv("sem"), lambda: inv("mutex"), lambda: stack("o_stack"),
              lambda: stack("o_stack_nochk"), starve, heap, heap_boot, bench):
        sc = f()
        print(f"{sc.name}: {sc.save() / 1000:.1f} s")
