import sys
src, dst, t0, t1 = sys.argv[1], sys.argv[2], int(float(sys.argv[3])*1e6), int(float(sys.argv[4])*1e6)
hdr, state, ev, t = [], {}, [], 0
for line in open(src):
    s = line.strip()
    if not ev and not s.startswith('#') and not (len(s) == 2 and s[0] in '01') and t == 0 and '$' in s:
        hdr.append(line); continue
    if s.startswith('#'): t = int(s[1:]); continue
    if len(s) == 2 and s[0] in '01':
        if t < t0: state[s[1]] = s[0]
        elif t <= t1: ev.append((t - t0, s))
with open(dst, 'w') as f:
    f.writelines(hdr)
    f.write('#0\n' + ''.join(f'{v}{k}\n' for k, v in state.items()))
    for tt, s in ev: f.write(f'#{tt}\n{s}\n')
    f.write(f'#{t1 - t0}\n')
