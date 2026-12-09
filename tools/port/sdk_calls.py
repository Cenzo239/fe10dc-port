#!/usr/bin/env python3
"""List the library functions (SDK, MSL, NW4R, HBM, runtime) that game code calls directly.

Scans every `bl` in main.dol text below the library start (0x8028BC54) whose target lies in the
library range and maps targets to names with lib/map.json. Indirect calls are not seen.

usage: python3 -I tools/port/sdk_calls.py [--dol ../orig/RFEE01/sys/main.dol] [--md]
"""
import argparse, bisect, collections, json, struct

LIB = 0x8028BC54


def dol_sections(d):
    offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144])
    sizes = struct.unpack('>18I', d[144:216])
    return [(i, offs[i], addrs[i], sizes[i]) for i in range(18) if sizes[i]]


ALIAS = {'RVL mtx': 'RVL MTX', 'RVL os': 'RVL OS', 'snd': 'NW4R snd', 'Portable': 'Debug (MetroTRK)',
         'dolphin': 'Debug (MetroTRK)', 'RVL DB': 'Debug (MetroTRK)', 'core': 'EGG'}


def group(src):
    g = _group(src)
    return ALIAS.get(g, g)


def _group(src):
    p = src.split('/')
    if 'revolution' in p: return 'RVL ' + p[p.index('revolution') + 1]
    if 'RVL_SDK' in p:
        s = p[-1]
        for k in ('GX', 'MTX', 'mtx', 'KPAD', 'WPAD', 'PAD', 'DVD', 'dvd', 'arc', 'OS', 'mem', 'MEM',
                  'VI', 'CARD', 'TPL', 'AI', 'THP', 'SC', 'NAND'):
            if s.lower().startswith(k.lower()): return 'RVL ' + k.upper()
        return 'RVL ' + p[-2]
    if 'nw4r' in p: return 'NW4R ' + p[p.index('nw4r') + 1]
    if 'MSL' in src: return 'MSL'
    if 'Runtime' in src or 'runtime' in src: return 'Runtime'
    if 'homebutton' in src.lower() or 'hbm' in src.lower(): return 'HBM'
    return p[-2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dol', default='../orig/RFEE01/sys/main.dol')
    ap.add_argument('--map', default='lib/map.json')
    ap.add_argument('--md', action='store_true', help='markdown table by group')
    a = ap.parse_args()
    d = open(a.dol, 'rb').read()
    names = {}
    for src, v in json.load(open(a.map))['sources'].items():
        for fn, (addr, size, _st) in v['functions'].items():
            names[addr] = (fn, src, size)
    starts = sorted(names)
    calls = collections.Counter()
    for i, o, base, size in dol_sections(d):
        if i >= 7: continue
        for k in range(0, size, 4):
            pc = base + k
            if pc >= LIB: break
            w = struct.unpack('>I', d[o + k:o + k + 4])[0]
            if w >> 26 != 18 or w & 3 != 1: continue
            li = w & 0x3FFFFFC
            if li & 0x2000000: li -= 0x4000000
            t = (pc + li) & 0xFFFFFFFF
            if t < LIB: continue
            j = bisect.bisect_right(starts, t) - 1
            if j >= 0 and t < starts[j] + names[starts[j]][2]:
                fn, src, _ = names[starts[j]]
            else:
                fn, src = '?%08X' % t, '?'
            calls[(fn, src)] += 1
    if not a.md:
        for (fn, src), n in calls.most_common():
            print(f'{n}\t{fn}\t{src}')
        return
    g = collections.defaultdict(list)
    for (fn, src), n in calls.items():
        g[group(src)].append((n, fn))
    print('| Group | Functions | Call sites | Functions (call sites) |\n|---|---:|---:|---|')
    for k in sorted(g, key=lambda k: -sum(n for n, _ in g[k])):
        v = sorted(g[k], reverse=True)
        print(f'| {k} | {len(v)} | {sum(n for n, _ in v)} | ' +
              ', '.join(f'`{f}` ({n})' for n, f in v) + ' |')
    print(f'\nTotal: {len(calls)} functions, {sum(calls.values())} call sites.')


if __name__ == '__main__':
    main()
