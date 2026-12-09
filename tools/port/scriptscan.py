#!/usr/bin/env python3
"""Round 6 sweep, indirect part: every reference to a data object (pointer words in other
objects, lis/addi[+off] in code) whose target offset starts something that parses as a process
script, while hostgen emits that offset as big-endian bytes (kind bytes / Wii layout outside
the native script prefix). Those would read as command 0 (= end) through the interpreter.
    python3 tools/port/scriptscan.py [build/port-gfx]"""
import collections, glob, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_data import parse_asm_objects  # noqa
B = sys.argv[1] if len(sys.argv) > 1 else 'build/port-gfx'
objs = parse_asm_objects('build/RFEE01/asm', typed=True)
blob, rel = {}, {}
for n, o in objs.items():
    b, r = bytearray(), {}
    for k, v in o['items']:
        if k == 'reloc':
            r[len(b)] = v; b += b'\0\0\0\0'
        elif k in ('bytes', 'float', 'double'):
            b += v
    blob[n], rel[n] = b, r
kind, prefix = {}, {}
for l in open(os.path.join(B, 'hostgen', 'host_data.c'), errors='replace'):
    m = re.match(r'/\* (\S+): (.*?) \*/', l)
    if m:
        kind[m.group(1)] = m.group(2)
        pm = re.search(r'leading process script: (\d+) word', m.group(2))
        prefix[m.group(1)] = int(pm.group(1)) * 4 if pm else 0
def native_at(n, off):
    d = kind.get(n, '')
    if 'process script' in d and 'leading' not in d:
        return True
    return off < prefix.get(n, 0)
def script_at(b, r, off):
    pos, ncmd, nrel = off, 0, 0
    while pos + 4 <= len(b):
        if pos in r:
            return 0
        w = struct.unpack('>I', bytes(b[pos:pos + 4]))[0]
        if w == 0:
            return ncmd if (ncmd >= 2 or nrel) else 0
        n = (w >> 12) & 0xF
        if n == 0 or (w & 0xFF) > 0x40 or (w >> 16) > 0xFF:
            return 0
        nrel += sum(1 for q in range(pos + 4, pos + 4 * n, 4) if q in r)
        pos += 4 * n
        ncmd += 1
    return 0
refs = collections.defaultdict(set)
for n, r in rel.items():
    for off, (t, a) in r.items():
        if isinstance(a, int):
            refs[(t, a)].add('data:' + n)
for f in glob.glob('build/RFEE01/asm/**/*.s', recursive=True):
    cur, regs = None, {}
    for line in open(f, errors='replace'):
        m = re.match(r'\.fn (\w+)', line)
        if m:
            cur, regs = m.group(1), {}
            continue
        ins = line.split('*/', 1)[-1].strip()
        m = re.match(r'addi (r\d+), (r\d+), (lbl_\w+)@l', ins)
        if m:
            regs[m.group(1)] = (m.group(3), 0); refs[(m.group(3), 0)].add(cur); continue
        m = re.match(r'addi (r\d+), (r\d+), (-?0x[0-9a-fA-F]+|-?\d+)$', ins)
        if m and m.group(2) in regs:
            t, o = regs[m.group(2)]
            refs[(t, o + int(m.group(3), 0))].add(cur)
            continue
bad = 0
for (t, off), who in sorted(refs.items()):
    if t not in blob or native_at(t, off) or off < 0 or off >= len(blob[t]):
        continue
    if objs[t]['section'] not in ('.data', '.rodata'):
        continue
    nc = script_at(blob[t], rel[t], off)
    if nc:
        bad += 1
        print('%-14s +0x%-4x cmds %-3d %-60s %s' % (t, off, nc, kind.get(t, '?')[:60], ' '.join(sorted(who))[:90]))
print('candidates:', bad)
