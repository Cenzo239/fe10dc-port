#!/usr/bin/env python3
"""Compare the game's random calls of Dolphin and the port, call by call (docs/port/ORACLE.md).

usage: rngcmp.py DOLPHIN_TRACE PORT_LOG [--from TEXT] [--to TEXT] [--skip FN,...]

DOLPHIN_TRACE: written by `dolphin_gdb.py` (`trace OUT RNG`, Dolphin started with -d): one line
per call 'pc lr r3 ...'. PORT_LOG: stderr of a port run with FE10_TRACE_RNG=1 ('RNG fn(arg) from
caller+off'); --from / --to limit it to the lines between two markers (e.g. statedump labels).
--skip drops callers on both sides (default fn_800C6468, the portrait blink: it draws rnd(8)
while a face is shown, so its count depends on how fast text is advanced).
Prints the first call where function, caller or argument differ, with some context.
"""
import argparse, bisect, os, re

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
RNGF = {'fn_80089C1C', 'fn_80089C88', 'fn_80089CF4', 'fn_80089D68', 'fn_80089DE8'}


def load_syms():
    syms = []
    for l in open(os.path.join(ROOT, 'config', 'RFEE01', 'symbols.txt')):
        m = re.match(r'(\S+) = \.text:0x([0-9A-F]+); // type:function size:0x([0-9A-F]+)', l)
        if m:
            syms.append((int(m.group(2), 16), int(m.group(3), 16), m.group(1)))
    syms.sort()
    return syms, [s[0] for s in syms]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dolphin')
    ap.add_argument('port')
    ap.add_argument('--from', dest='start')
    ap.add_argument('--to', dest='stop')
    ap.add_argument('--skip', default='fn_800C6468')
    a = ap.parse_args()
    skip = set(filter(None, a.skip.split(',')))
    syms, starts = load_syms()

    def fn(addr):
        i = bisect.bisect_right(starts, addr) - 1
        return syms[i][2] if i >= 0 and addr < syms[i][0] + syms[i][1] else hex(addr)

    D = []
    for l in open(a.dolphin):
        p = l.split()
        f, c = fn(int(p[0], 16)), fn(int(p[1], 16))
        if f in RNGF and c not in skip:
            D.append((f, c, int(p[2])))
    P = []
    on = a.start is None
    for l in open(a.port, errors='replace'):
        if a.start and a.start in l:
            on = True
        if a.stop and a.stop in l and on:
            break
        m = re.match(r'RNG (\S+)\((-?\d+)\) from (\S+)\+', l)
        if on and m and m.group(3) not in skip:
            P.append((m.group(1), m.group(3), int(m.group(2))))
    print(f'dolphin {len(D)} calls, port {len(P)} calls')
    for i, (x, y) in enumerate(zip(D, P)):
        if x != y:
            print('first difference at call', i)
            for j in range(max(0, i - 4), min(max(len(D), len(P)), i + 6)):
                print(f'  {j:5d} dolphin {D[j] if j < len(D) else None}  port {P[j] if j < len(P) else None}')
            return 1
    print('identical over', min(len(D), len(P)), 'calls')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
