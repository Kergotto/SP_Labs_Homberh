#!/usr/bin/env python3
"""Фрагмент VCD як SVG-осцилограма з анотаціями.
python3 tools/vcd_svg.py in.vcd out.svg t0_ms t1_ms CH1,CH2,... ["span:канал:a_ms:b_ms:текст" ...]
span з каналом "*" – стрілка затримки під усіма каналами."""
import sys

from vcd_measure import load

INK, MUTED, GRID, ACCENT = "#1f2328", "#6e7781", "#d0d7de", "#cf222e"
W, LEFT, RIGHT, LANE, TOP = 1400, 90, 20, 68, 30


def main(src, dst, t0, t1, chans, notes):
    ev, _ = load(src)
    a, b = float(t0) * 1e6, float(t1) * 1e6
    x = lambda t: LEFT + (t - a) / (b - a) * (W - LEFT - RIGHT)
    chans = chans.split(",")
    h = TOP + LANE * len(chans) + 90
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{h}" font-family="DejaVu Sans" font-size="14">',
         f'<rect width="{W}" height="{h}" fill="#ffffff"/>']
    step = 10 if b - a <= 200e6 else 50
    ms = int(float(t0)) // step * step + step
    while ms < float(t1):
        xx = x(ms * 1e6)
        o.append(f'<line x1="{xx:.1f}" y1="{TOP - 8}" x2="{xx:.1f}" y2="{TOP + LANE * len(chans)}" stroke="{GRID}"/>')
        o.append(f'<text x="{xx:.1f}" y="{TOP - 12}" fill="{MUTED}" font-size="12" text-anchor="middle">'
                 f'{(ms - float(t0)):.0f} мс</text>')
        ms += step
    lane_y = {}
    for i, c in enumerate(chans):
        hi, lo = TOP + LANE * i + 12, TOP + LANE * i + 40
        lane_y[c] = (hi, lo)
        o.append(f'<text x="{LEFT - 10}" y="{lo - 6}" fill="{INK}" text-anchor="end" font-weight="bold">{c}</text>')
        e = ev.get(c, [])
        v = next((val for t, val in reversed(e) if t <= a), 1 if c == "BTN" else 0)
        pts, px = [], LEFT
        pts.append((px, lo if v == 0 else hi))
        for t, val in e:
            if t <= a or t >= b:
                continue
            xx = x(t)
            pts.append((xx, lo if v == 0 else hi))
            v = val
            pts.append((xx, lo if v == 0 else hi))
        pts.append((W - RIGHT, lo if v == 0 else hi))
        o.append(f'<polyline fill="none" stroke="{INK}" stroke-width="1.6" points="'
                 + " ".join(f"{p:.1f},{q}" for p, q in pts) + '"/>')
    base = TOP + LANE * len(chans)
    k = 0
    for n in notes:
        _, ch, sa, sb, text = n.split(":", 4)
        xa, xb = x(float(sa) * 1e6), x(float(sb) * 1e6)
        if ch == "*":
            y = base + 22 + 26 * k
            k += 1
            col = ACCENT
        else:
            y = lane_y[ch][1] + 13
            col = MUTED
        o.append(f'<line x1="{xa:.1f}" y1="{y}" x2="{xb:.1f}" y2="{y}" stroke="{col}" stroke-width="2"/>')
        for xx in (xa, xb):
            o.append(f'<line x1="{xx:.1f}" y1="{y - 6}" x2="{xx:.1f}" y2="{y + 6}" stroke="{col}" stroke-width="2"/>')
        if ch == "*":
            o.append(f'<line x1="{xa:.1f}" y1="{TOP}" x2="{xa:.1f}" y2="{y}" stroke="{col}" stroke-dasharray="4 3"/>')
            o.append(f'<line x1="{xb:.1f}" y1="{TOP}" x2="{xb:.1f}" y2="{y}" stroke="{col}" stroke-dasharray="4 3"/>')
        o.append(f'<text x="{(xa + xb) / 2:.1f}" y="{y + (20 if ch == "*" else 16)}" fill="{INK if ch == "*" else MUTED}" '
                 f'text-anchor="middle" font-size="{14 if ch == "*" else 12}">{text}</text>')
    o.append("</svg>")
    open(dst, "w", encoding="utf-8").write("\n".join(o))


if __name__ == "__main__":
    main(*sys.argv[1:6], sys.argv[6:])
