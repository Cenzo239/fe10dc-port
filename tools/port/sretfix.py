#!/usr/bin/env python3
"""P4: callers that declare a struct-returning function in the MWCC form `void f(T* out, ...)`.

MWCC returns every struct through a pointer in r3, so drafts sometimes spell a call to a
function defined as `Vec f(...)` as `f(&v, ...)`. On arm64 a small struct (Vec: a homogeneous
float aggregate) comes back in s0-s2 and larger ones through x8, so the out-pointer form
passes the wrong arguments and never writes the result. This tool rewrites such a prototype
line into a `#if TARGET_PC` hunk with the by-value declaration and a same-name function-like
macro `f(o, ...)` -> `*(o) = f(...)`, so the call sites stay as they are.

Usage: tools/port/sretfix.py [--write] CALLEE:RT FILE...   (e.g. fn_800076E8:Vec)
"""
import re, sys

def main():
    write = '--write' in sys.argv
    args = [a for a in sys.argv[1:] if a != '--write']
    callee, rt = args[0].split(':')
    for path in args[1:]:
        lines = open(path).read().split('\n')
        out, n = [], 0
        for i, l in enumerate(lines):
            m = re.match(r'^(\s*)(extern\s+)?void\s+%s\s*\(\s*(?:struct\s+)?%s\s*\*\s*\w*\s*(,\s*(.*))?\)\s*;\s*$' % (callee, rt), l)
            prev = lines[i - 1].strip() if i else ''
            if not m or prev in ('#else', '#if TARGET_PC'):
                out.append(l)
                continue
            ind, ext, rest = m.group(1), m.group(2) or '', (m.group(4) or 'void').strip()
            out += ['#if TARGET_PC',
                    '%s%s%s %s(%s);  /* by value on the host (tools/port/sretfix.py) */' % (ind, ext, rt, callee, rest),
                    '#define %s(o, ...) ((void)(*(o) = %s(__VA_ARGS__)))' % (callee, callee),
                    '#else', l, '#endif']
            n += 1
        print('%s: %d prototype(s)' % (path, n))
        if n and write:
            open(path, 'w').write('\n'.join(out))

if __name__ == '__main__':
    main()
