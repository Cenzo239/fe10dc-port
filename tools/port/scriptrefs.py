#!/usr/bin/env python3
"""Proc-script references vs. how gen_data emits the data (round 6 sweep).

For every call to a process-start function (fn_80081050, fn_80081194, fn_800811E4 and the
proc 'goto/call' helpers given below) the asm is scanned backwards for the r3 value
(lis/addi of a data label + offset, or addi rX, rBase, off with rBase = label). Each
(label, offset) is checked against hostgen/host_data.c: the script must be emitted
native-endian (kind 'process script', or a 'leading process script' prefix covering the
offset). Prints the references that are not.
    python3 tools/port/scriptrefs.py [build/port-gfx]"""
import glob, os, re, sys, collections
B = sys.argv[1] if len(sys.argv) > 1 else 'build/port-gfx'
STARTERS = {'fn_80081050', 'fn_80081194', 'fn_800811E4'}
# kinds from host_data.c comments
kind = {}
prefix = {}
for l in open(os.path.join(B, 'hostgen', 'host_data.c'), errors='replace'):
    m = re.match(r'/\* (\S+): (.*?) \*/', l)
    if not m:
        continue
    name, desc = m.group(1), m.group(2)
    kind[name] = desc
    pm = re.search(r'leading process script: (\d+) word', desc)
    if pm:
        prefix[name] = int(pm.group(1)) * 4
refs = collections.defaultdict(set)
for f in glob.glob('build/RFEE01/asm/**/*.s', recursive=True):
    cur = None
    regs = {}
    for line in open(f, errors='replace'):
        m = re.match(r'\.fn (\w+)', line)
        if m:
            cur, regs = m.group(1), {}
            continue
        ins = line.split('*/', 1)[-1].strip()
        m = re.match(r'lis (r\d+), (lbl_\w+)@ha', ins)
        if m:
            regs[m.group(1)] = (m.group(2), 0, 'ha'); continue
        m = re.match(r'addi (r\d+), (r\d+), (lbl_\w+)@l', ins)
        if m:
            regs[m.group(1)] = (m.group(3), 0, 'full'); continue
        m = re.match(r'addi (r\d+), (r\d+), (-?0x[0-9a-fA-F]+|-?\d+)$', ins)
        if m and m.group(2) in regs and regs[m.group(2)][2] == 'full':
            lb, off, _ = regs[m.group(2)]
            regs[m.group(1)] = (lb, off + int(m.group(3), 0), 'full'); continue
        m = re.match(r'mr (r\d+), (r\d+)', ins)
        if m and m.group(2) in regs:
            regs[m.group(1)] = regs[m.group(2)]; continue
        m = re.match(r'bl (\w+)', ins)
        if m:
            if m.group(1) in STARTERS and 'r3' in regs and regs['r3'][2] == 'full':
                lb, off, _ = regs['r3']
                refs[(lb, off)].add(cur)
            for r in ('r3', 'r4', 'r5', 'r6', 'r7', 'r8', 'r9', 'r10', 'r11', 'r12', 'r0'):
                regs.pop(r, None)
            continue
        m = re.match(r'(\w+)\.? (r\d+),', ins)   # any other write to a register kills it
        if m and not ins.startswith(('stw', 'stb', 'sth', 'cmp', 'b')):
            regs.pop(m.group(2), None)
bad = 0
for (lb, off), fns in sorted(refs.items()):
    d = kind.get(lb, '?')
    ok = 'process script' in d and 'leading' not in d
    if 'leading process script' in d:
        ok = off < prefix.get(lb, 0)
    if not ok:
        bad += 1
        print('%-14s +0x%-4x %-70s %s' % (lb, off, d[:70], ' '.join(sorted(fns))[:80]))
print('references: %d, not emitted as native script: %d' % (len(refs), bad))
