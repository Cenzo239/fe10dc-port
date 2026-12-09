#!/usr/bin/env python3
"""P3 round 3: raw pointer slots in hand-written C++ -> 32-bit slots on the host.

Hand-written C++ (and C) in src/game addresses Wii-layout objects by raw offset:
`*(T**)((u8*)p + 0x1C)`, `*(void**)(n + 4)`, `*(u8***)(g + 8)`.  The slot is 4 bytes on the
Wii; on the host the cast reads/writes 8.  Same idea as m2cptr.py (m2c's M2C_FIELD), for the
cast form.  Whole-line `#if TARGET_PC / host / #else / original / #endif` hunks:

  read   *(T**)(E)          -> ((T*)fe10_p32(*(u32*)(E)))
  read   *(T**)name         -> ((T*)fe10_p32(*(u32*)(name)))       (identifier operand)
  write  *(T**)(E) = v;     -> *(u32*)(E) = fe10_c32((const void*)(v));

`T` may itself be a pointer (`u8***` reads a `u8**`).  Function-pointer casts `*(R (**)(A))(E)`
are handled like m2cptr (pointee `R (*)(A)`).  Lines are left alone (reported) when the slot
is the target of a compound assignment / ++ / --, its address is taken (`&*(T**)`), the
assignment sits inside an expression, or the line is not a complete statement.

Files of the memory-stream family keep the host layout (vconv.py --exclude-labels) and are
skipped, as are lines already inside a TARGET_PC hunk.

Usage: tools/port/cptr.py [--write] [--linked] [--wide] FILE...
  --linked  only files the host link uses (build/port-host/sources.tsv, status ok)
  --wide    (Wii->Mac sweep) also rewrite slot reads in lines that are not complete statements
            (conditions spread over lines, `if (...)` heads) and in macro definitions (the whole
            #define is duplicated into the hunk); reads only, writes stay hand work
"""
import os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m2cptr import in_pc, hunk, VT0  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
EXCLUDE_LABELS = ('lbl_80380928', 'lbl_80380940')

# `*(` TYPE `)` with at least two stars, or a function-pointer slot `R (**)(A)`
CAST = re.compile(r'\*\s*\(\s*((?:const\s+|volatile\s+|unsigned\s+|signed\s+|struct\s+)*'
                  r'[A-Za-z_]\w*(?:\s*\*){2,}|[A-Za-z_][\w\s\*]*\(\s*\*\s*\*\s*\)\s*\([^()]*\))\s*\)')
IDENT = re.compile(r'[A-Za-z_]\w*')


def pointee(ty):
    t = ty.strip()
    if re.search(r'\(\s*\*\s*\*\s*\)', t):
        return re.sub(r'\(\s*\*\s*\*\s*\)', '(*)', t, count=1)
    return re.sub(r'\*\s*$', '', t).rstrip()


def operand(text, i):
    """operand of the cast starting at text[i] -> (end, operand text) or None.  A balanced
    parenthesised expression, or a plain identifier not followed by a postfix operator"""
    while i < len(text) and text[i] == ' ':
        i += 1
    if i < len(text) and text[i] == '(':
        d, j = 0, i
        while j < len(text):
            if text[j] == '(':
                d += 1
            elif text[j] == ')':
                d -= 1
                if d == 0:
                    return j + 1, text[i + 1:j]
            j += 1
        return None
    m = IDENT.match(text, i)
    if not m:
        return None
    rest = text[m.end():].lstrip()
    if rest[:1] in ('[', '(', '.') or rest.startswith('->'):
        return None  # postfix binds tighter than the cast: `*(T**)p->x`, leave it
    return m.end(), m.group(0)


def find_casts(text):
    """-> [(start, end, type, operand)] of top-level cast derefs"""
    out = []
    for m in CAST.finditer(text):
        s = m.start()
        # `(T**)` must be preceded by a unary `*` (the regex includes it); reject `a * (T**)x`
        # (multiplication) by requiring an operator / paren / start before the star
        before = text[:s].rstrip()
        if before and (before[-1].isalnum() or before[-1] in ('_', ')', ']')) and \
                not re.search(r'\b(return|case|else|do|sizeof)$', before):
            continue
        r = operand(text, m.end())
        if r is None:
            continue
        out.append((s, r[0], m.group(1), r[1]))
    return [c for c in out if not any(o is not c and o[0] < c[0] < o[1] for o in out)]


def xform(text):
    """rewrite every slot read in text (recursively) -> (new text, changed)"""
    out, pos, ch = '', 0, False
    for s, e, ty, op in find_casts(text):
        op2, _ = xform(op)
        out += text[pos:s] + '((%s)fe10_p32(*(uint32_t*)(%s)))' % (pointee(ty), op2)
        pos, ch = e, True
    out += text[pos:]
    return out, ch


def rewrite(line):
    cs = find_casts(line)
    if not cs:
        return None, None
    for s, e, ty, op in cs:
        rest = line[e:]
        if re.match(r'\s*([-+*/|&^%]|<<|>>)=', rest) or re.match(r'\s*(\+\+|--)', rest) or \
                re.search(r'(\+\+|--|(?<!&)&)\s*$', line[:s]):
            return None, 'compound assignment / address taken'
    s, e, ty, op = cs[0]
    head = line[:s]
    mw = re.match(r'\s*=(?!=)\s*(.*?);\s*$', line[e:])
    if mw and re.sub(r'^\(void\s*\*\)\s*&?', '', mw.group(1).strip()) in VT0:
        return None, 'vptr store of a vptr-at-0 (clang-layout) family'
    if mw and (not head.strip() or re.match(r'^\s*(else\s+)?$', head) or head.rstrip().endswith(('{', ')'))) \
            and not re.search(r'\b(if|while|for|return)\b', head):
        op2, _ = xform(op)
        v2, _ = xform(mw.group(1))
        return head + '*(uint32_t*)(%s) = fe10_c32((const void*)(%s));' % (op2, v2), None
    for s, e, ty, op in cs:
        if re.match(r'\s*=(?!=)', line[e:]):
            return None, 'assignment inside an expression'
    h, _ = xform(line)
    return h, None


def linked_files():
    p = os.environ.get('FE10_SOURCES_TSV', os.path.join(ROOT, 'build', 'port-host', 'sources.tsv'))
    out = set()
    for l in open(p):
        f = l.rstrip('\n').split('\t')
        if len(f) > 2 and not l.startswith('#') and f[2] == 'ok':
            out.add(os.path.normpath(os.path.join(ROOT, f[0])))
    return out


def macro_block(lines, i):
    """#define starting at line i (with continuation lines) -> end index (exclusive)"""
    j = i
    while j < len(lines) and lines[j].rstrip().endswith('\\'):
        j += 1
    return j + 1


def main():
    write = '--write' in sys.argv
    wide = '--wide' in sys.argv
    files = [a for a in sys.argv[1:] if not a.startswith('--')]
    if '--linked' in sys.argv:
        lk = linked_files()
        files = [f for f in files if os.path.normpath(os.path.abspath(f)) in lk]
    total, skipped, nfiles = 0, 0, 0
    for path in files:
        src = open(path).read()
        if any(l in src for l in EXCLUDE_LABELS):
            print('%s: skip file (memory-stream family, host layout)' % path)
            continue
        lines = src.split('\n')
        res, n, inmacro = [], 0, False
        i = -1
        while i + 1 < len(lines):
            i += 1
            l = lines[i]
            prev = lines[i - 1] if i else ''
            cont = prev.rstrip().endswith('\\')
            if wide and re.match(r'\s*#\s*define\b', l) and not cont and not in_pc(lines, i):
                j = macro_block(lines, i)
                blk = lines[i:j]
                if any(find_casts(b) for b in blk) and not any('FE10_SL' in b for b in blk):
                    new, ok = [], True
                    for b in blk:
                        cs = find_casts(b)
                        if cs and any(re.match(r'\s*(=(?!=)|[-+*/|&^%]=|<<=|>>=|\+\+|--)', b[e:])
                                      or re.search(r'(\+\+|--|(?<!&)&)\s*$', b[:s0])
                                      for s0, e, ty, op in cs):
                            ok = False
                            break
                        new.append(xform(b)[0])
                    if ok:
                        res += ['#if TARGET_PC'] + new + ['#else'] + blk + ['#endif']
                        n += 1
                        i = j - 1
                        continue
                    print('%s:%d: skip (macro with a slot write): %s' % (path, i + 1, l.strip()))
                    skipped += 1
                res += blk
                i = j - 1
                continue
            if l.lstrip().startswith('#') or cont or prev.strip() == '#else' or in_pc(lines, i):
                if find_casts(l) and not in_pc(lines, i) and prev.strip() != '#else':
                    print('%s:%d: skip (macro / preprocessor): %s' % (path, i + 1, l.strip()))
                    skipped += 1
                res.append(l)
                continue
            h, why = rewrite(l)
            if h is not None and h != l and l.rstrip().endswith((';', '{', '}', ')')):
                if l.rstrip().endswith(')') and not re.match(r'\s*(\}\s*)?(else\s+)?(if|while|for)\b', l) \
                        and not (wide and not why):
                    print('%s:%d: skip (not a statement): %s' % (path, i + 1, l.strip()))
                    skipped += 1
                    res.append(l)
                    continue
                res += hunk(h, l)
                n += 1
            elif wide and h is not None and h != l and not why and '=' not in \
                    re.sub(r'[=!<>]=', '', l):
                res += hunk(h, l)       # read-only fragment of a longer statement
                n += 1
            else:
                if why or (h is not None and h != l):
                    print('%s:%d: skip (%s): %s' % (path, i + 1, why or 'line form', l.strip()))
                    skipped += 1
                res.append(l)
        if n:
            total += n
            nfiles += 1
            if write:
                open(path, 'w').write('\n'.join(res))
    print('lines rewritten: %d in %d files, skipped: %d%s' % (total, nfiles, skipped, '' if write else ' (dry run)'),
          file=sys.stderr)


if __name__ == '__main__':
    main()
