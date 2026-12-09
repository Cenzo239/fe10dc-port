#!/usr/bin/env python3
"""P3 round 2: host fix for casts of 32-bit words to pointers in game code.

Rewrites `(T*)EXPR` / `(FnType)EXPR` where EXPR is a 32-bit word that holds a Wii address
(given by --expr regex, e.g. `\\w+->cur\\[\\d\\]`) into `(T*)fe10_p32(EXPR)`, as a whole-line
`#if TARGET_PC / host / #else / original / #endif` hunk.  Only lines that are complete
statements (end with ';', '{' or '}') and are not preprocessor lines are rewritten.
Usage: tools/port/u32ptr.py --expr REGEX [--types T1,T2] [--write] FILE...
"""
import argparse, re, sys

ap = argparse.ArgumentParser()
ap.add_argument('--expr', required=True)
ap.add_argument('--write', action='store_true')
ap.add_argument('files', nargs='+')
a = ap.parse_args()
CAST = re.compile(r'\((\s*(?:const\s+)?[A-Za-z_]\w*\s*\**\s*)\)\s*(%s)' % a.expr)
SCALAR = {'u8', 'u16', 'u32', 's8', 's16', 's32', 'int', 'char', 'short', 'long', 'unsigned', 'BOOL', 'bool', 'f32'}
def hunk(host, orig):
    """#if TARGET_PC hunk lines; a leading '}' / trailing '{' stay outside (gen_tu.py's chunker
    counts braces in both branches)"""
    import re as _re
    ind = _re.match(r'\s*', orig).group(0)
    pre, post = [], []
    h, o = host, orig
    if h.lstrip().startswith('}') and o.lstrip().startswith('}') and len(o.strip()) > 1:
        pre = [ind + '}']
        h, o = ind + h.lstrip()[1:].lstrip(), ind + o.lstrip()[1:].lstrip()
    if h.rstrip().endswith('{') and o.rstrip().endswith('{') and not _re.search(r'=\s*\{$', o.rstrip()):
        post = [ind + '{']
        h, o = h.rstrip()[:-1].rstrip(), o.rstrip()[:-1].rstrip()
    return pre + ['#if TARGET_PC', h, '#else', o, '#endif'] + post

total = 0
for path in a.files:
    lines = open(path).read().split('\n')
    out, n, depth = [], 0, 0
    i = 0
    while i < len(lines):
        l = lines[i]
        def rep(m):
            ty = m.group(1).strip()
            if ty in SCALAR:
                return m.group(0)
            return '(%s)fe10_p32(%s)' % (m.group(1), m.group(2))
        h = CAST.sub(rep, l)
        if h != l and not l.lstrip().startswith('#') and l.rstrip().endswith((';', '{', '}')) and \
                not (i > 0 and lines[i - 1].strip() == '#else'):
            out += hunk(h, l)
            n += 1
        else:
            out.append(l)
        i += 1
    if n:
        total += n
        print('%s: %d line(s)' % (path, n))
        if a.write:
            open(path, 'w').write('\n'.join(out))
print('lines: %d%s' % (total, '' if a.write else ' (dry run)'), file=sys.stderr)
