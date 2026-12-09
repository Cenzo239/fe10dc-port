#!/usr/bin/env python3
"""P3 round 3: Wii layout for plain structs with pointer members (hand-written C++).

Every object of the game lives in the 32-bit window and is shared between translation units
by Wii offsets, so a non-polymorphic struct with pointer members must keep the Wii layout on
the host: pointer members become `FE10_P32(T)` (ptr32, a 4-byte slot).  Writes a whole-struct
`#if TARGET_PC / Wii-layout copy / #else / original / #endif` (vconv.py's vt-struct rule,
without its "has a vt member" condition).

Converted member forms: `T* a;`, `T** a;`, `T* a[N];` (-> `FE10_P32(T) a[N];`), function
pointers `R (*f)(A);` (-> `FE10_P32(R(A)) f;`), several declarators `T *a, *b;`.
Skipped (reported): structs whose first member is a hand-written vptr (`void* vt;`: vptr-at-0
families keep the clang layout), structs with bases, virtuals, constructors, preprocessor lines in the
body, nested struct definitions, bit-fields, code before the struct on its line, structs
inside an existing preprocessor conditional, files of the memory-stream family, names in
--exclude (host-layout structs).

Usage: tools/port/wstruct.py [--write] [--linked] [--exclude A,B] [--report TSV] FILE...
"""
import argparse, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vconv  # noqa: E402
from vconv import parse_classes, macros_of, strip_comments, Cls  # noqa: E402

ROOT = vconv.ROOT
from host_sources import CXX_C  # noqa: E402  (C files compiled as C++ on the host)
EXCLUDE_LABELS = ('lbl_80380928', 'lbl_80380940')
SIMPLE = re.compile(r'^((?:const\s+|volatile\s+)?(?:struct\s+|union\s+|unsigned\s+|signed\s+)?\w+(?:\s+const)?)\s*(\*+)\s*(\w+)\s*((?:\[[^\]]*\]\s*)*);$')
MULTI = re.compile(r'^((?:const\s+)?(?:struct\s+|union\s+|unsigned\s+)?\w+)\s+(\*+\s*\w+\s*(?:,\s*\**\s*\w+\s*)+);$')
FPTR = re.compile(r'^(.+?)\(\s*\*\s*(\w+)\s*\)\s*(\([^()]*\))\s*;$')


def conv_member(t):
    """data member text -> Wii-layout text, None when unchanged, False when unsupported"""
    if '*' not in t:
        return None
    m = SIMPLE.match(t)
    if m:
        return 'FE10_P32(%s%s) %s%s;' % (m.group(1), m.group(2)[:-1], m.group(3), m.group(4) or '')
    m = MULTI.match(t)
    if m:
        out = []
        for d in m.group(2).split(','):
            d = d.strip()
            st = len(d) - len(d.lstrip('*'))
            nm = d.lstrip('* ').strip()
            out.append('%s %s;' % ('FE10_P32(%s%s)' % (m.group(1), '*' * (st - 1)) if st else m.group(1), nm))
        return ' '.join(out)
    m = FPTR.match(t)
    if m and '[' not in t:
        return 'FE10_P32(%s%s) %s;' % (m.group(1).strip(), m.group(3), m.group(2))
    return False


def convert(path, text, exclude, rows):
    rel = os.path.relpath(path, ROOT)
    macros = macros_of([text])
    classes = parse_classes(text, macros)
    lines = text.split('\n')
    cond, depth = [], 0
    guard = None   # include guard (`#ifndef X` + `#define X`): not a conditional for this purpose
    for k, l in enumerate(lines):
        s = l.strip()
        m = re.match(r'#ifndef\s+(\w+)\s*$', s)
        if guard is None and m and k + 1 < len(lines) and re.match(r'#define\s+%s\b' % m.group(1), lines[k + 1].strip()):
            guard = m.group(1)
            cond.append(depth)
            continue
        if s.startswith('#if'):
            depth += 1
        elif s.startswith('#endif'):
            if depth == 0 and guard:
                cond.append(depth)
                continue
            depth = max(0, depth - 1)
        cond.append(depth)
    edits = []
    for c in classes:
        tag = '%s:%d %s' % (rel, text.count('\n', 0, c.start) + 1, c.name)
        if any(e[0] <= c.start < e[1] for e in edits):
            continue
        datas = [(k, ' '.join(c.cbody[a:b].split())) for k, (a, b) in enumerate(c.items)]
        datas = [(k, t) for k, t in datas if Cls.is_data(t)]
        if not any('*' in t for _k, t in datas):
            continue
        why = None
        if c.name in exclude or c.name.endswith(('Vt', 'Vtbl', 'VTable')):
            why = 'excluded (host layout)'
        elif c.virtuals or c.inline_virtual or c.conv is not None or 'fe10_vt' in c.cbody:
            why = 'polymorphic'
        elif c.bases:
            why = 'has bases'
        elif c.ctor:
            why = 'constructor'
        elif re.search(r'^\s*#', c.cbody, re.M) or c.expanded:
            why = 'preprocessor lines in body'
        elif re.search(r'\b(struct|union|class)\s+\w*\s*\{', c.cbody):
            why = 'nested type definition'
        elif cond[text.count('\n', 0, c.start)] > 0:
            why = 'inside a preprocessor conditional'
        elif 'FE10_P32' in c.cbody or 'ptr32' in c.cbody:
            why = 'already Wii layout'
        elif datas and re.match(r'^(const\s+)?(void|u8|u32)\s*\*+\s*(const\s+)?(vt|vtbl|vtable|vptr|__vt|vt0)\s*;', datas[0][1]):
            why = 'hand-written vptr at 0 (clang-layout family, vconv.py)'
        if why:
            rows.append((tag, 'skip', why))
            continue
        new, bad = {}, None
        for k, t in datas:
            if re.search(r':\s*\d+\s*;$', t):
                bad = 'bit-field'
                break
            r = conv_member(t)
            if r is False:
                bad = 'member %r' % t
                break
            if r:
                new[k] = r
        if bad:
            rows.append((tag, 'skip', bad))
            continue
        ls = text.rfind('\n', 0, c.start) + 1
        le = text.find('\n', c.end)
        le = len(text) if le < 0 else le + 1
        before = text[ls:c.start].strip()
        if before not in ('', 'typedef') or text[c.end:le].strip() not in ('', ';') and \
                not re.match(r'^\s*\w+\s*;\s*(/\*.*\*/)?\s*$', text[c.end:le]):
            rows.append((tag, 'skip', 'code before/after the struct on its lines'))
            continue
        if text[:ls].rstrip(' \t\n').endswith('\\'):
            rows.append((tag, 'skip', 'inside a macro'))
            continue
        out, pos = [], 0
        for k, (a, b) in enumerate(c.items):
            if k in new:
                seg = c.body[a:b]
                lead = seg[:len(seg) - len(seg.lstrip())]
                out.append(c.body[pos:a] + lead + new[k])
                pos = b
        out.append(c.body[pos:])
        orig = text[ls:le]
        host = text[ls:c.bstart] + ''.join(out) + text[c.bend:le]
        if not orig.endswith('\n'):
            orig += '\n'
            host += '\n'
        rows.append((tag, 'convert', '%d pointer members -> FE10_P32' % len(new)))
        guard = '#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */\n' if path.endswith('.h') else '#if TARGET_PC\n'
        edits.append((ls, le, guard + host + '#else\n' + orig + '#endif\n'))
    for ls, le, rep in sorted(edits, reverse=True):
        text = text[:ls] + rep + text[le:]
    return text


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('files', nargs='+')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--linked', action='store_true')
    ap.add_argument('--exclude', default='')
    ap.add_argument('--report')
    a = ap.parse_args()
    files = a.files
    if a.linked:
        from cptr import linked_files
        lk = linked_files()
        files = [f for f in files if f.endswith('.h') or os.path.normpath(os.path.abspath(f)) in lk]
    exclude = set(x for x in a.exclude.split(',') if x)
    rows, nchg = [], 0
    for p in files:
        path = os.path.abspath(p)
        if not path.endswith(('.cpp', '.h', '.hpp', '.cc')) and os.path.relpath(path, ROOT) not in CXX_C:
            continue
        text = open(path, errors='replace').read()
        if any(re.search(r'\b%s\b' % l, text) for l in EXCLUDE_LABELS):
            rows.append((os.path.relpath(path, ROOT), 'skip', 'memory-stream family file'))
            continue
        new = convert(path, text, exclude, rows)
        if new != text:
            nchg += 1
            if a.write:
                open(path, 'w').write(new)
    for r in rows:
        print('\t'.join(r))
    if a.report:
        with open(a.report, 'w') as f:
            f.write('# where\taction\tdetail\n')
            for r in rows:
                f.write('\t'.join(r) + '\n')
    nconv = sum(1 for r in rows if r[1] == 'convert')
    print('structs converted: %d in %d files, skipped: %d%s' % (
        nconv, nchg, sum(1 for r in rows if r[1] == 'skip'), '' if a.write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
