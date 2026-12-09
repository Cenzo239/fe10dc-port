#!/usr/bin/env python3
"""Wii layout for the structs layoutdiff.py reports (P4 struct-layout sweep).

layoutdiff.py lists every record whose host layout differs from the Wii layout. This tool
takes those rows, finds each record's definition (the file itself or a header under src/),
and rewrites it like wstruct.py: a `#if TARGET_PC` copy whose pointer members are
`FE10_P32(T)` 4-byte slots (`#if TARGET_PC && defined(__cplusplus)` in headers). Unlike
wstruct.py it also converts pointer members inside nested unions/structs and works from the
clang-verified list instead of parsing every struct in the tree.

Selection (what is a Wii object view): records whose Wii field list has pad/unk/xNN/pNN
style names (hand-written views onto objects defined elsewhere), or names given with
--records. Skipped: polymorphic records, hand-written vptr-at-0 families (first member
vt/vtbl/...), records embedding a window base `w` (clang-layout window families), records
already inside a preprocessor conditional, plain C files (reported: they need cxxfix.py
first, ptr32 is C++ only).

Usage: tools/port/wslot.py [--report build/port-gfx/layoutdiff/report.tsv] [--write]
                           [--records A,B] [--files F1,F2] [--exclude-files F,...]
"""
import argparse, ast, glob, json, os, re, sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wstruct import conv_member  # noqa: E402
from host_sources import CXX_C  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
VIEWNAME = re.compile(r'^(pad|_pad|unk|p[0-9a-fA-F]|x[0-9a-fA-F]|a[0-9a-fA-F]{2}|b[0-9a-fA-F]{2}|m[0-9a-fA-F]{2}|f[0-9a-fA-F]{2}|s[0-9a-fA-F]{2}|w[0-9a-fA-F]{2})')
VTNAME = re.compile(r'^(vt|vtbl|vptr|_vt|vt0|__vt|vtable)$')


PRIM = {'u8', 'u16', 'u32', 'u64', 's8', 's16', 's32', 's64', 'int', 'char', 'short', 'f32',
        'f64', 'float', 'double', 'BOOL', 'bool', 'unsigned', 'signed', 'long'}


def wii_sigs(cache):
    out = defaultdict(set)
    for f in glob.glob(os.path.join(cache, '*.json')):
        for r in json.load(open(f))['rows']:
            if not r['same']:
                try:
                    t = ast.literal_eval(r['wsig'])
                except Exception:
                    continue
                out[(r['rec'], r['wsize'])].add(tuple(n for n, _o in t[1]))
    return out


def includes(path, seen=None):
    """local headers a source includes (recursively), src/-relative includes only"""
    seen = seen if seen is not None else []
    try:
        text = open(path, errors='replace').read()
    except OSError:
        return seen
    for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', text, re.M):
        inc = m.group(1)
        for base in (os.path.dirname(path), os.path.join(ROOT, 'src')):
            p = os.path.normpath(os.path.join(base, inc))
            if os.path.exists(p) and p.startswith(os.path.join(ROOT, 'src')):
                if p not in seen:
                    seen.append(p)
                    includes(p, seen)
                break
    return seen


def find_body(text, start):
    """index of '{' at/after start -> (open, close) of the balanced body"""
    i = text.index('{', start)
    d = 0
    for j in range(i, len(text)):
        c = text[j]
        if c == '{':
            d += 1
        elif c == '}':
            d -= 1
            if d == 0:
                return i, j
    raise ValueError('unbalanced')


def cond_depth(text, pos):
    """preprocessor #if depth at pos, ignoring an include guard"""
    depth, guard = 0, None
    lines = text[:pos].split('\n')
    for k, l in enumerate(lines):
        s = l.strip()
        m = re.match(r'#\s*ifndef\s+(\w+)\s*$', s)
        if guard is None and m and k + 1 < len(lines) and re.match(r'#\s*define\s+%s\b' % m.group(1), lines[k + 1].strip()):
            guard = m.group(1)
            continue
        if re.match(r'#\s*if', s):
            depth += 1
        elif re.match(r'#\s*endif', s):
            depth = max(0, depth - 1)
    return depth


def locate(name, paths):
    """-> (path, line_start, line_end, body_open, body_close) of `struct NAME {` definitions"""
    hits = []
    pat = re.compile(r'(?:typedef\s+)?(?:struct|union|class)\s+%s\s*(?::[^{;]*)?\{' % re.escape(name))
    pat2 = re.compile(r'typedef\s+(?:struct|union)\s*\{')
    for p in paths:
        text = open(p, errors='replace').read()
        for m in pat.finditer(text):
            hits.append((p, text, m.start()))
        for m in pat2.finditer(text):   # typedef struct { ... } NAME;
            try:
                o, c = find_body(text, m.start())
            except ValueError:
                continue
            if re.match(r'\s*%s\s*;' % re.escape(name), text[c + 1:]):
                hits.append((p, text, m.start()))
    return hits


def strip_comments(s):
    return re.sub(r'/\*.*?\*/|//[^\n]*', lambda m: ' ' * len(m.group(0)), s, flags=re.S)


def hoist_anon(block, rec):
    """`struct { ... } *name;` members -> `struct rec_name_t { ... }; *name` (a ptr32 needs a
    named type; a nested named struct is fine in C++)"""
    clean = strip_comments(block)
    first = clean.index('{')
    k = first + 1
    while True:
        m = re.compile(r'\b(struct|union)\s*\{').search(clean, k)
        if not m:
            return block
        o, c = find_body(clean, m.start())
        t = re.match(r'\s*(\*+)\s*(\w+)\s*((?:\[[^\]]*\]\s*)*);', clean[c + 1:])
        if not t:
            k = c + 1
            continue
        nm = '%s_%s_t' % (re.sub(r'\W', '_', rec), t.group(2))
        e = c + 1 + t.end()
        rep = '%s %s %s; %s %s%s%s;' % (m.group(1), nm, block[o:c + 1], nm, t.group(1), t.group(2), t.group(3))
        block = block[:m.start()] + rep + block[e:]
        clean = strip_comments(block)
        k = m.start() + len(rep)


TDEF_FN = re.compile(r'typedef[^;{}]*\(\s*\*\s*(\w+)\s*\)\s*\([^;]*\)\s*;')
TDEF_PTR = re.compile(r'typedef\s+(?:const\s+)?(?:struct\s+|union\s+|unsigned\s+)?\w+\s*\*+\s*(\w+)\s*;')


def ptr_typedefs(paths):
    out = set()
    for p in paths:
        t = strip_comments(open(p, errors='replace').read())
        out |= set(TDEF_FN.findall(t)) | set(TDEF_PTR.findall(t))
    return out


def convert_block(block, rec='', ptdefs=(), only_tdefs=False):
    """struct text -> converted text, number of members changed, error"""
    if not only_tdefs:
        block = hoist_anon(block, rec)
    out, n, pos = [], 0, 0
    clean = strip_comments(block)
    # statements = text between ';', '{' or '}' at any depth (members of nested bodies too)
    for m in re.finditer(r'[^;{}]*;', clean):
        a, b = m.start(), m.end()
        stmt = ' '.join(clean[a:b].split())
        tm = re.match(r'^(?:const\s+)?(\w+)\s+(\w+)\s*((?:\[[^\]]*\]\s*)*);$', stmt)
        a = a + len(clean[a:b]) - len(clean[a:b].lstrip())   # keep comments/blank lines before it
        if tm and tm.group(1) in ptdefs:
            out.append(block[pos:a] + 'fe10_field_t<%s> %s%s;' % (tm.group(1), tm.group(2), tm.group(3)))
            pos = b
            n += 1
            continue
        if only_tdefs or '*' not in re.sub(r'\[[^\]]*\]', '', stmt) or stmt.startswith('typedef'):
            continue
        if '(' in stmt and not re.search(r'\(\s*\*\s*\w+\s*\)', stmt):
            return None, 0, 'member %r' % stmt   # method declaration
        if re.search(r':\s*\d+\s*;$', stmt):
            return None, 0, 'bit-field %r' % stmt
        if ',' in stmt and '(' not in stmt:
            stmt = re.sub(r'^((?:const\s+|struct\s+|union\s+|unsigned\s+)?\w+)\s*\*', r'\1 *', stmt)
        r = conv_member(stmt)
        if r is False:
            return None, 0, 'member %r' % stmt
        if r:
            out.append(block[pos:a] + r)
            pos = b
            n += 1
    out.append(block[pos:])
    return ''.join(out), n, None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--build', default=os.path.join(ROOT, 'build', 'port-gfx'))
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--records', default='')
    ap.add_argument('--files', default='')
    ap.add_argument('--exclude-files', default='')
    ap.add_argument('--all-views', action='store_true', help='select by view-style field names')
    a = ap.parse_args()
    ld = os.path.join(a.build, 'layoutdiff')
    sigs = wii_sigs(os.path.join(ld, 'cache'))
    want = set(x for x in a.records.split(',') if x)
    only = set(x for x in a.files.split(',') if x)
    excl = set(x for x in a.exclude_files.split(',') if x)
    rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(ld, 'report.tsv'))][1:]
    todo = defaultdict(set)   # (defining path, start) -> record names
    report = []
    for fl, rec, kind, cause, ws, hs, pr in rows:
        if kind == 'poly' or '(unnamed' in rec or '::' in rec:
            continue
        if only and fl not in only:
            continue
        names = set()
        for t in sigs.get((rec, int(ws, 16)), ()):
            names |= set(t)
        first_vt = any(VTNAME.match(n) for n in names)
        if rec in want:
            pass
        elif not a.all_views:
            continue
        elif first_vt or any(n.startswith('<base>') for n in names):
            continue
        elif not any(VIEWNAME.match(n) for n in names):
            continue
        src = os.path.join(ROOT, fl)
        hits = locate(rec, [src] + includes(src))
        if not hits:
            report.append((fl, rec, 'skip', 'definition not found'))
            continue
        for p, text, st in hits:
            todo[(p, st)].add((rec, fl))
    edits = defaultdict(list)
    for (p, st), recs in sorted(todo.items()):
        rel = os.path.relpath(p, ROOT)
        users = sorted(set(f for _r, f in recs))
        rec = sorted(set(r for r, _f in recs))[0]
        if rel in excl:
            report.append((rel, rec, 'skip', 'excluded file'))
            continue
        text = open(p, errors='replace').read()
        ptdefs = ptr_typedefs([p] + includes(p) + [os.path.join(ROOT, u) for u in users])
        in_pc = False
        if cond_depth(text, st) > 0:
            # the TARGET_PC branch of an existing split: convert what is still host-sized in place
            back = text[:st].split('\n')
            for l in reversed(back):
                ls_ = l.strip()
                if re.match(r'#\s*(else|elif|endif)', ls_):
                    break
                if re.match(r'#\s*if(def)?\s+TARGET_PC\b', ls_):
                    in_pc = True
                    break
                if re.match(r'#\s*if', ls_):
                    break
            if not in_pc:
                report.append((rel, rec, 'skip', 'inside a preprocessor conditional (not a TARGET_PC branch)'))
                continue
        is_hdr = p.endswith(('.h', '.hpp'))
        if not is_hdr and p.endswith('.c') and rel not in CXX_C:
            report.append((rel, rec, 'skip', 'plain C file (cxxfix.py first)'))
            continue
        if is_hdr:
            cusers = [u for u in users if u.endswith('.c') and u not in CXX_C]
            if cusers:
                report.append((rel, rec, 'note', 'plain C includers keep host layout: ' + ' '.join(cusers)))
        o, c = find_body(text, st)
        fm = re.match(r'\s*(?:struct\s+|class\s+)?(\w+)\s+w\s*;', strip_comments(text[o + 1:c]))
        if fm and fm.group(1) not in PRIM and rec not in want:
            report.append((rel, rec, 'skip', 'embeds a window base `%s w` (clang-layout family)' % fm.group(1)))
            continue
        ls = text.rfind('\n', 0, st) + 1
        le = text.find('\n', c)
        le = len(text) if le < 0 else le + 1
        if text[ls:st].strip() not in ('', 'typedef'):
            report.append((rel, rec, 'skip', 'code before the struct on its line'))
            continue
        tail = text[c + 1:le].strip()
        if not re.match(r'^(\w+\s*)?;?\s*(/\*.*\*/|//.*)?$', tail):
            report.append((rel, rec, 'skip', 'code after the struct on its line: %r' % tail))
            continue
        block = text[ls:le]
        new, n, err = convert_block(block, rec, ptdefs, in_pc)
        if err:
            report.append((rel, rec, 'skip', err))
            continue
        if not n:
            report.append((rel, rec, 'skip', 'no pointer members'))
            continue
        if in_pc:
            edits[p].append((ls, le, new))
            report.append((rel, rec, 'convert', '%d members in its TARGET_PC branch' % n))
            continue
        guard = '#if TARGET_PC && defined(__cplusplus)   /* C includers keep the original */\n' if is_hdr \
            else '#if TARGET_PC   /* Wii layout: 32-bit pointer slots */\n'
        edits[p].append((ls, le, guard + new + '#else\n' + block + '#endif\n'))
        report.append((rel, rec, 'convert', '%d members; users %s' % (n, ' '.join(users[:4]) + (' ...' if len(users) > 4 else ''))))
    for p, es in edits.items():
        text = open(p, errors='replace').read()
        seen = set()
        for ls, le, rep in sorted(es, reverse=True):
            if ls in seen:
                continue
            seen.add(ls)
            text = text[:ls] + rep + text[le:]
        if a.write:
            open(p, 'w').write(text)
    for r in report:
        print('\t'.join(r))
    print('converted %d records in %d files%s' % (sum(1 for r in report if r[2] == 'convert'), len(edits),
                                                 '' if a.write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
