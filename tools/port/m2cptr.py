#!/usr/bin/env python3
"""P3 round 2: m2c pointer fields -> 32-bit slots on the host.

m2c drafts (src/game/auto, `M2C_FIELD(expr, type_ptr, offset)`) address Wii-layout objects
by raw offset.  A field whose type is a pointer (`type_ptr` = `T**`, `T* *`, `R (**)(...)`) is
a 32-bit slot on the Wii; on the host `*(T**)` would read 8 bytes.  This tool rewrites, in a
`#if TARGET_PC / host / #else / original / #endif` whole-line hunk:

  read   M2C_FIELD(e, T**, off)          -> ((T*)fe10_p32(M2C_FIELD(e, u32 *, off)))
  write  M2C_FIELD(e, T**, off) = v;     -> M2C_FIELD(e, u32 *, off) = fe10_c32((const void*)(v));

(the write form only when the assignment is the whole rest of the statement).  Lines that are
preprocessor lines, not complete statements, or contain compound assignments to such a field
are reported and left alone.

Usage: tools/port/m2cptr.py [--write] FILE...
"""
import re, sys

PTRTYPE = re.compile(r'^\s*(.*?)\s*\*\s*$', re.S)


def load_vt0():
    """vtables of families whose MWCC vptr is at offset 0 (tools/port/vptr_census.py): their
    objects keep the clang layout (8-byte vptr at 0), so m2c vptr stores stay host-sized"""
    import os
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'build', 'port-host', 'vptr_census.tsv')
    out = set()
    if os.path.exists(p):
        for l in open(p):
            f = l.rstrip('\n').split('\t')
            if len(f) > 2 and not l.startswith('#') and f[2] in ('0x0', '?'):
                out.add(f[0])
    return out


VT0 = load_vt0()


def find_calls(line):
    """-> [(start, end, args)] of M2C_FIELD( ... ) with balanced parentheses"""
    out = []
    for m in re.finditer(r'\bM2C_FIELD\s*\(', line):
        i, d, args, cur = m.end(), 1, [], ''
        while i < len(line) and d:
            ch = line[i]
            if ch == '(':
                d += 1
            elif ch == ')':
                d -= 1
                if d == 0:
                    break
            if ch == ',' and d == 1:
                args.append(cur)
                cur = ''
            else:
                cur += ch
            i += 1
        if d:
            continue
        args.append(cur)
        out.append((m.start(), i + 1, [a.strip() for a in args]))
    return out


def is_ptr_field(ty):
    t = ty.replace(' ', '')
    return t.endswith('**') or '(**)' in t


def pointee(ty):
    """`T**` -> `T*`; `R (**)(A)` -> `R (*)(A)`"""
    t = ty.strip()
    if '(**)' in t.replace(' ', ''):
        return re.sub(r'\(\s*\*\s*\*\s*\)', '(*)', t, count=1)
    m = PTRTYPE.match(t)
    return m.group(1)


def top_calls(text):
    """top-level M2C_FIELD calls (not nested in another)"""
    cs = find_calls(text)
    return [c for c in cs if not any(o is not c and o[0] < c[0] < o[1] for o in cs)]


def xform(text):
    """rewrite every pointer-field read in text (recursively) -> (new text, changed)"""
    out, pos, ch = '', 0, False
    for s, e, args in top_calls(text):
        if len(args) != 3:
            continue
        ex, ty, off = args
        ex2, c2 = xform(ex)
        if is_ptr_field(ty):
            rep = '((%s)fe10_p32(M2C_FIELD(%s, u32 *, %s)))' % (pointee(ty), ex2, off)
            ch = True
        elif c2:
            rep = 'M2C_FIELD(%s, %s, %s)' % (ex2, ty, off)
            ch = True
        else:
            continue
        out += text[pos:s] + rep
        pos = e
    out += text[pos:]
    return out, ch


def rewrite(line):
    calls = find_calls(line)
    if not any(len(c[2]) == 3 and is_ptr_field(c[2][1]) for c in calls):
        return None, None
    for s, e, args in calls:
        rest = line[e:]
        if len(args) == 3 and is_ptr_field(args[1]):
            if re.match(r'\s*([-+*/|&^]|<<|>>)=', rest) or re.match(r'\s*(\+\+|--)', rest) or \
                    re.search(r'(\+\+|--)\s*$', line[:s]):
                return None, 'compound assignment'
    tc = top_calls(line)
    # write: the statement is `FIELD = value;`
    if tc and not line[:tc[0][0]].strip():
        s, e, args = tc[0]
        mw = re.match(r'\s*=(?!=)\s*(.*?);\s*$', line[e:])
        if mw and len(args) == 3 and mw.group(1).strip() in VT0:
            return None, 'vptr store of a vptr-at-0 (clang-layout) family %s' % mw.group(1).strip()
        if mw and len(args) == 3:
            ex, ty, off = args
            ex2, _ = xform(ex)
            v2, _ = xform(mw.group(1))
            if is_ptr_field(ty):
                return line[:s] + 'M2C_FIELD(%s, u32 *, %s) = fe10_c32((const void*)(%s));' % (ex2, off, v2), None
            return line[:s] + 'M2C_FIELD(%s, %s, %s) = %s;' % (ex2, ty, off, v2), None
    for s, e, args in calls:
        if len(args) == 3 and is_ptr_field(args[1]) and re.match(r'\s*=(?!=)', line[e:]):
            return None, 'assignment inside an expression'
    h, _ = xform(line)
    return h, None


def in_pc(lines, i):
    """line i inside an existing #if TARGET_PC / #else hunk"""
    d = 0
    for j in range(i - 1, -1, -1):
        t = lines[j].strip()
        if t.startswith('#endif'):
            d += 1
        elif t.startswith('#if'):
            if d == 0:
                return 'TARGET_PC' in t
            d -= 1
        elif t.startswith('#else') and d == 0:
            return True
    return False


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


def main():
    write = '--write' in sys.argv
    files = [a for a in sys.argv[1:] if a != '--write']
    total, skipped = 0, 0
    for path in files:
        lines = open(path).read().split('\n')
        res, n = [], 0
        for i, l in enumerate(lines):
            h, why = rewrite(l)
            prev = lines[i - 1].strip() if i else ''
            if prev == '#else' or in_pc(lines, i):
                res.append(l)
                continue
            if h is not None and h != l and not l.lstrip().startswith('#') and \
                    l.rstrip().endswith((';', '{', '}', ')')) and prev not in ('#else',):
                if l.rstrip().endswith(')') and not re.match(r'\s*(if|while|for)\b', l):
                    print('%s:%d: skip (not a statement): %s' % (path, i + 1, l.strip()))
                    skipped += 1
                    res.append(l)
                    continue
                res += hunk(h, l)
                n += 1
            else:
                if why or (h is not None and h != l):
                    print('%s:%d: skip (%s): %s' % (path, i + 1, why or 'line form', l.strip()))
                    skipped += 1
                res.append(l)
        if n:
            total += n
            if write:
                open(path, 'w').write('\n'.join(res))
    print('lines rewritten: %d, skipped: %d%s' % (total, skipped, '' if write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
