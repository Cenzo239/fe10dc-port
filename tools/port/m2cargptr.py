#!/usr/bin/env python3
"""P4: m2c drafts that pass a 32-bit slot read (`M2C_FIELD(p, s32 *, off)`) to a pointer parameter.

On the Wii the slot holds the address; m2c typed the load `s32`, and the host prototype (sigfix,
FE10_PROTO) takes `void *`, so the int is converted to a raw pointer without the window base. For
calls to functions whose host prototype in the same file has a pointer parameter at that
position, the argument becomes `fe10_p32((u32)(...))` in a `#if TARGET_PC` line hunk.

Usage: tools/port/m2cargptr.py [--write] FILE...
"""
import re, sys

sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from m2cptr import hunk  # noqa: E402

PROTO = re.compile(r'^FE10_PROTO\s+(?:extern\s+)?[\w\s\*]+?\b(fn_[0-9A-F]{8})\s*\(([^()]*)\)\s*;', re.M)
SLOT = re.compile(r'^M2C_FIELD\((.*), (?:s32|u32) \*, (0x[0-9A-Fa-f]+|\d+)\)$')


def split_args(s):
    out, d, cur = [], 0, ''
    for ch in s:
        if ch == '(':
            d += 1
        elif ch == ')':
            d -= 1
        if ch == ',' and d == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def main():
    write = '--write' in sys.argv
    total = 0
    for path in [a for a in sys.argv[1:] if not a.startswith('--')]:
        text = open(path).read()
        protos = {}
        for m in PROTO.finditer(text):
            protos[m.group(1)] = ['*' in p for p in m.group(2).split(',')]
        if not protos:
            continue
        lines = text.split('\n')
        out, n, depth = [], 0, 0
        for i, l in enumerate(lines):
            s = l.strip()
            if s.startswith('#if'):
                depth += 1
            elif s.startswith('#endif'):
                depth = max(0, depth - 1)
            new = l
            if not depth and not s.startswith('#') and l.rstrip().endswith(';'):
                for f, ptrs in protos.items():
                    for m in re.finditer(r'\b%s\(' % f, new):
                        start = m.end()
                        d, j = 1, start
                        while j < len(new) and d:
                            d += {'(': 1, ')': -1}.get(new[j], 0)
                            j += 1
                        args = split_args(new[start:j - 1])
                        if len(args) != len(ptrs):
                            continue
                        ch = False
                        for k, a in enumerate(args):
                            if ptrs[k] and SLOT.match(a):
                                args[k] = 'fe10_p32((u32)%s)' % a
                                ch = True
                        if ch:
                            new = new[:start] + ', '.join(args) + new[j - 1:]
                            break
            if new != l:
                out += hunk(new, l)
                n += 1
                print('%s:%d: %s' % (path, i + 1, new.strip()))
            else:
                out.append(l)
        if n:
            total += n
            if write:
                open(path, 'w').write('\n'.join(out))
    print('lines rewritten: %d%s' % (total, '' if write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
