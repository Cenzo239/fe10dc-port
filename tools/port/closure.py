#!/usr/bin/env python3
"""Direct-call closure of game functions from one or more roots (for sizing port milestones).

Follows `bl` targets in main.dol below the library start; library targets are listed by name
(lib/map.json). Indirect calls (vtables, function pointers) are not followed.

usage: python3 -I tools/port/closure.py fn_80109B18 [more roots] [-v]
"""
import argparse, json, re, struct

LIB = 0x8028BC54


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('roots', nargs='+')
    ap.add_argument('--dol', default='../orig/RFEE01/sys/main.dol')
    ap.add_argument('--symbols', default='config/RFEE01/symbols.base.txt')
    ap.add_argument('--map', default='lib/map.json')
    ap.add_argument('-v', action='store_true', help='list the game functions')
    a = ap.parse_args()
    d = open(a.dol, 'rb').read()
    offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144])
    sizes = struct.unpack('>18I', d[144:216])
    syms, byname = {}, {}
    for line in open(a.symbols):
        m = re.match(r'(\S+) = \.\w+:0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)', line)
        if m:
            syms[int(m.group(2), 16)] = (m.group(1), int(m.group(3), 16)); byname[m.group(1)] = int(m.group(2), 16)
    libname = {}
    for src, v in json.load(open(a.map))['sources'].items():
        for fn, (addr, _s, _st) in v['functions'].items():
            libname[addr] = fn

    def word(x):
        for i in range(7):
            if sizes[i] and addrs[i] <= x < addrs[i] + sizes[i]:
                o = offs[i] + x - addrs[i]
                return struct.unpack('>I', d[o:o + 4])[0]
        return 0

    todo = [byname[r] if r in byname else int(r.replace('fn_', ''), 16) for r in a.roots]
    seen, lib, total = set(), set(), 0
    while todo:
        f = todo.pop()
        if f in seen or f not in syms: continue
        seen.add(f); total += syms[f][1]
        for x in range(f, f + syms[f][1], 4):
            w = word(x)
            if w >> 26 == 18 and w & 3 == 1:
                li = w & 0x3FFFFFC
                if li & 0x2000000: li -= 0x4000000
                t = (x + li) & 0xFFFFFFFF
                if t >= LIB: lib.add(libname.get(t, syms.get(t, ('?%08X' % t,))[0]))
                else: todo.append(t)
    print(f'{len(seen)} game functions, 0x{total:X} bytes; {len(lib)} library functions: {", ".join(sorted(lib))}')
    if a.v:
        for f in sorted(seen): print(f'  {syms[f][0]} 0x{syms[f][1]:X}')


if __name__ == '__main__':
    main()
