#!/usr/bin/env python3
"""P4: process-script callbacks whose draft declares the Proc* argument as an integer.

Functions that process scripts (rJ proc.h) call with the running Proc* as first argument
(script command words 0x200F/0x2010/..., loop/idle/end slots) are found as function
relocations inside generated `script` data (build/<dir>/hostgen/host_data.c). m2c drafts
declare that argument `s32 arg0`; on the host the pointer is 64-bit, so the draft truncates
it. This tool rewrites the definition line in a `#if TARGET_PC` hunk to `s8 *arg0`
(`T *name` for other integer spellings), leaving the `{` outside the conditional.

Usage: tools/port/procarg.py [--write] [--hostgen DIR]
"""
import argparse, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))


def script_functions(hostgen):
    t = open(os.path.join(hostgen, 'host_data.c')).read()
    out = set()
    for m in re.finditer(r'process script[^\n]*\n[^\n]*= \{ ([^}]*) \}', t):
        for v in m.group(1).split(','):
            x = int(v.strip(), 0)
            if 0x80004000 <= x < 0x8035C9A0:
                out.add('fn_%08X' % x)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--hostgen', default=os.path.join(ROOT, 'build', 'port-host', 'hostgen'))
    a = ap.parse_args()
    fns = script_functions(a.hostgen)
    sel = {}
    for l in open(os.path.join(a.hostgen, 'selection.tsv')):
        f = l.rstrip('\n').split('\t')
        if len(f) > 2 and f[1] != '-':
            sel[f[0]] = f[1]
    n = 0
    for fn in sorted(fns):
        src = sel.get(fn)
        if not src:
            continue
        path = os.path.join(ROOT, src)
        lines = open(path).read().split('\n')
        for i, l in enumerate(lines):
            m = re.match(r'^(\w[\w\s\*]*?\b%s\s*\(\s*)(s32|u32|int)\s+(\w+)(\s*[,)].*?)\s*\{\s*$' % fn, l)
            if not m or (i and lines[i - 1].strip() == '#else'):
                continue
            host = '%ss8 *%s%s /* host: the running Proc* (process-script callback) */' % (m.group(1), m.group(3), m.group(4))
            orig = l.rstrip()[:-1].rstrip()
            lines[i:i + 1] = ['#if TARGET_PC', host, '#else', orig, '#endif', '{']
            print('%s: %s' % (src, fn))
            n += 1
            break
        if a.write:
            open(path, 'w').write('\n'.join(lines))
    print('definitions rewritten: %d%s' % (n, '' if a.write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
