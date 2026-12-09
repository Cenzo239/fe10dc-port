#!/usr/bin/env python3
"""P3 round 2: convert MWCC "vptr after data" classes to the explicit 32-bit vptr scheme.

MWCC places the vtable pointer of the class that introduces virtual functions after the data
of its (non-polymorphic) bases and after the data members declared before the first virtual
function; clang always puts an 8-byte vptr at offset 0.  For every such class with a non-zero
MWCC vptr offset, this tool writes a TARGET_PC branch of the class:

    #if TARGET_PC
    class DV : public DB {
    public:
        u32 fe10_vt; /* MWCC vptr (fe10/vcall.h) */
        int v18(int a0, int a1, int a2) { return fe10_vcall_vt<int>(this, fe10_vt, 0x18, a0, a1, a2); }
        ...
    };
    #else
    <original class, unchanged>
    #endif

`fe10_vt` sits where MWCC puts the vptr (first virtual declaration, after base data), virtual
methods become inline dispatchers through the generated host vtable (slot = MWCC byte offset,
0x08 + 4 * declaration index; a virtual destructor takes one slot as in MWCC).  Derived classes
of a converted class (single inheritance) keep the base's `fe10_vt`: overrides reuse the base
slot (by name), new virtuals continue the numbering.  Virtuals with an out-of-line definition
in the same file (`X::name(`) stay plain member declarations (the definition is the vtable
target; calls in that file become direct).  Classes are skipped (reported) when they define a
virtual inline, have several polymorphic bases, a base whose declaration is not visible,
variadic or function-pointer parameters, or preprocessor lines in the body.

Also (--vt-members): data members `void* vt;` / `void** vt;` (hand-written vptr slots of
non-class structs) that are not the first member become `FE10_P32(void) vt;` (4-byte slot,
ptr32: assignments of vtable labels store the 32-bit window address).

Usage: tools/port/vconv.py [--write] [--vt-members] [--all] [--report TSV] FILE...
  default: dry run, prints what would change.  --all also converts classes whose MWCC vptr is
  at offset 0 (not needed: clang-compatible).
"""
import argparse, os, re, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
CLASS = re.compile(r'(?<![\w>])(class|struct)\s+(\w+)\s*(?::\s*([^{;()]+?))?\s*\{')
BUILTIN = {'int', 'char', 'short', 'long', 'float', 'double', 'void', 'bool', 'BOOL', 'u8', 'u16', 'u32',
           'u64', 's8', 's16', 's32', 's64', 'f32', 'f64', 'size_t', 'wchar_t', 'uint8_t', 'uint16_t',
           'uint32_t', 'int32_t', 'int16_t', 'int8_t', 'uintptr_t', 'vu8', 'vu16', 'vu32'}
QUAL = {'const', 'volatile', 'struct', 'class', 'unsigned', 'signed', 'enum', 'union'}
MARK = 'fe10_vt'


def strip_comments(s):
    """same length, comments and string contents blanked (offsets stay valid)"""
    out = list(s)
    i, n = 0, len(s)
    while i < n:
        if s.startswith('/*', i):
            j = s.find('*/', i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != '\n':
                    out[k] = ' '
            i = j
        elif s.startswith('//', i):
            j = s.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif s[i] in '"\'':
            q = s[i]
            j = i + 1
            while j < n and s[j] != q:
                j += 2 if s[j] == '\\' else 1
            for k in range(i + 1, min(j, n)):
                if out[k] != '\n':
                    out[k] = ' '
            i = j + 1
        else:
            i += 1
    return ''.join(out)


def match_brace(c, i):
    d = 0
    while i < len(c):
        if c[i] == '{':
            d += 1
        elif c[i] == '}':
            d -= 1
            if d == 0:
                return i
        i += 1
    return -1


def split_items(body_c):
    """class body (comment-stripped) -> [(start, end, text)] items: members ending with ';',
    inline function definitions ending with '}', access labels ending with ':'"""
    items, start, d, par, i = [], 0, 0, 0, 0
    n = len(body_c)
    while i < n:
        ch = body_c[i]
        if ch == '(':
            par += 1
        elif ch == ')':
            par -= 1
        elif ch == '{':
            d += 1
        elif ch == '}':
            d -= 1
            if d == 0 and par == 0:
                head = body_c[start:i]
                head = head[:head.find('{')]
                if ')' in head:          # function body
                    items.append((start, i + 1))
                    start = i + 1
        elif ch == ';' and d == 0 and par == 0:
            items.append((start, i + 1))
            start = i + 1
        elif ch == ':' and d == 0 and par == 0:
            t = body_c[start:i].strip()
            if t in ('public', 'private', 'protected') and body_c[i + 1:i + 2] != ':':
                items.append((start, i + 1))
                start = i + 1
        i += 1
    if body_c[start:].strip():
        items.append((start, n))
    return items


def split_params(p):
    out, d, cur = [], 0, ''
    for ch in p:
        if ch in '(<[':
            d += 1
        elif ch in ')>]':
            d -= 1
        if ch == ',' and d == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur)
    return [x.strip() for x in out]


VDECL = re.compile(r'^virtual\s+(.*?)(~?\b\w+)\s*\((.*)\)\s*(const)?\s*(=\s*0)?\s*;$', re.S)


class Cls:
    def __init__(self, kind, name, bases, start, bstart, bend, end, body, cbody, expanded=False):
        self.kind, self.name, self.bases = kind, name, bases
        self.start, self.bstart, self.bend, self.end = start, bstart, bend, end
        self.body, self.cbody, self.expanded = body, cbody, expanded
        ctext, text, bstart = cbody, body, 0
        self.items = split_items(cbody)
        self.virtuals = []       # (item index, ret, name, params, const)
        self.has_data_before = False
        self.inline_virtual = False
        self.ctor = False
        first_v = None
        for k, (a, b) in enumerate(self.items):
            t = ' '.join(ctext[bstart + a:bstart + b].split())
            if t.startswith('virtual'):
                m = VDECL.match(t)
                if not m:
                    self.inline_virtual = True
                    continue
                if first_v is None:
                    first_v = k
                self.virtuals.append((k, m.group(1).strip(), m.group(2), m.group(3).strip(), bool(m.group(4))))
            elif first_v is None and self.is_data(t):
                self.has_data_before = True
            if re.match(r'^(explicit\s+)?%s\s*\(' % re.escape(name), t):
                self.ctor = True
        self.first_v = first_v
        self.data_after = first_v is not None and any(
            self.is_data(' '.join(ctext[bstart + a:bstart + b].split())) for a, b in self.items[first_v:])
        self.conv = None
        if 'fe10_vcall_vt' in cbody or MARK in cbody:
            self.conv = {m.group(1): int(m.group(2), 16) for m in re.finditer(
                r'(~?\w+)\s*\([^()]*\)\s*(?:const)?\s*\{\s*return fe10_vcall_vt<[^;]*?this->%s, (0x[0-9A-Fa-f]+)' % MARK,
                body)}
        self.has_data = any(self.is_data(' '.join(ctext[bstart + a:bstart + b].split())) for a, b in self.items)

    @staticmethod
    def is_data(t):
        if not t.endswith(';') or t in (';',):
            return False
        if re.match(r'^(typedef|enum|friend|static|using|template|virtual)\b', t):
            return False
        if re.match(r'^(struct|class|union)\s+\w+\s*\{.*\}\s*;$', t, re.S):   # nested type only
            return False
        head = re.sub(r'\{.*\}', '{}', t, flags=re.S)
        if '(' in head and not re.search(r'\(\s*\*', head):    # function declaration
            return False
        return True


def macros_of(texts):
    """single-line function-like macros that expand to virtual declarations"""
    out = {}
    for t in texts:
        for m in re.finditer(r'^[ \t]*#[ \t]*define[ \t]+(\w+)\(([^)]*)\)[ \t]+([^\n]*\bvirtual\b[^\n]*)$', t, re.M):
            out[m.group(1)] = ([x.strip() for x in m.group(2).split(',') if x.strip()], m.group(3).strip())
    return out


def expand(body, macros):
    if not macros:
        return body
    pat = re.compile(r'\b(%s)\s*\(([^()]*)\)' % '|'.join(map(re.escape, macros)))

    def sub(m):
        params, rep = macros[m.group(1)]
        args = [x.strip() for x in m.group(2).split(',')]
        for p_, a_ in zip(params, args):
            rep = re.sub(r'\b%s\b' % re.escape(p_), a_, rep)
        return re.sub(r'\s*##\s*', '', rep)
    return pat.sub(sub, body)


def parse_classes(text, macros=None):
    c = strip_comments(text)
    out = []
    for m in CLASS.finditer(c):
        # skip `struct X {` inside an expression / typedef struct: handled the same
        lb = m.end() - 1
        rb = match_brace(c, lb)
        if rb < 0:
            continue
        semi = rb + 1
        while semi < len(c) and c[semi] in ' \t\n':
            semi += 1
        bases = []
        if m.group(3):
            for b in m.group(3).split(','):
                b = b.split()
                b = [x for x in b if x not in ('public', 'private', 'protected', 'virtual')]
                if b:
                    bases.append(b[-1])
        body, cbody = text[lb + 1:rb], c[lb + 1:rb]
        eb = expand(cbody, macros)
        if eb != cbody:
            out.append(Cls(m.group(1), m.group(2), bases, m.start(), lb + 1, rb, semi, eb, eb, True))
        else:
            out.append(Cls(m.group(1), m.group(2), bases, m.start(), lb + 1, rb, semi, body, cbody))
    return out


def includes(path, text, seen):
    res = []
    for m in re.finditer(r'#include\s+"([^"]+)"', text):
        for cand in (os.path.join(ROOT, 'src', m.group(1)), os.path.join(os.path.dirname(path), m.group(1))):
            if os.path.exists(cand) and cand not in seen:
                seen.add(cand)
                t = open(cand, errors='replace').read()
                res.append((cand, t))
                res += includes(cand, t, seen)
                break
    return res


def pname(p, i):
    """parameter text -> (declaration with a name, name) or None when unsupported"""
    p = re.sub(r'\s*=.*$', '', p)
    if '(' in p or p == '...':
        return None
    ids = [x for x in re.findall(r'\w+', p) if x not in QUAL]
    last = re.search(r'(\w+)\s*(\[[^\]]*\])?\s*$', p)
    named = last and len(ids) >= 2 and last.group(1) not in BUILTIN and not p.rstrip().endswith(('*', '&'))
    if named:
        return p, last.group(1)
    nm = 'a%d' % i
    if '[' in p:
        return re.sub(r'(\[)', ' %s[' % nm, p, count=1), nm
    return '%s %s' % (p, nm), nm


PTRMEM = re.compile(r'^((?:const\s+)?(?:struct\s+|union\s+)?\w+(?:\s+const)?)\s*(\*+)\s*(\w+)\s*;$')


def vt_struct(path, text, c, rows):
    """non-polymorphic struct with a hand-written vptr member `vt` that is not the first member:
    Wii layout (every pointer member -> FE10_P32).  -> edit or None"""
    datas = []
    for k, (a, b) in enumerate(c.items):
        t = ' '.join(c.cbody[a:b].split())
        if Cls.is_data(t):
            datas.append((k, t))
    names = [re.sub(r'\[.*$', '', t.rstrip(';')).split()[-1].lstrip('*') if t else '' for _k, t in datas]
    if 'vt' not in names or names.index('vt') == 0:
        return None
    tag = '%s:%d %s' % (os.path.relpath(path, ROOT), text.count('\n', 0, c.start) + 1, c.name)
    if re.search(r'^\s*#', c.cbody, re.M) or c.expanded:
        rows.append((tag, 'skip', 'vt struct: preprocessor lines in body'))
        return None
    new = {}
    for k, t in datas:
        if '*' not in t:
            continue
        m = PTRMEM.match(t)
        if not m:
            rows.append((tag, 'skip', 'vt struct: pointer member %r' % t))
            return None
        stars = m.group(2)[:-1]
        new[k] = 'FE10_P32(%s%s) %s;' % (m.group(1), stars, m.group(3))
    out, pos = [], 0
    for k, (a, b) in enumerate(c.items):
        if k in new:
            seg = c.body[a:b]
            lead = seg[:len(seg) - len(seg.lstrip())]
            out.append(c.body[pos:a] + lead + new[k])
            pos = b
    out.append(c.body[pos:])
    ls = text.rfind('\n', 0, c.start) + 1
    le = text.find('\n', c.end)
    le = len(text) if le < 0 else le + 1
    if text[ls:c.start].strip() not in ('', 'typedef', 'extern "C" {') and not text[ls:c.start].strip().startswith('typedef'):
        rows.append((tag, 'skip', 'vt struct: code before the struct on its line'))
        return None
    orig = text[ls:le]
    host = text[ls:c.bstart] + ''.join(out) + text[c.bend:le]
    if not orig.endswith('\n'):
        orig += '\n'
        host += '\n'
    rows.append((tag, 'vt-struct', 'Wii layout: %d pointer members -> FE10_P32' % len(new)))
    return (ls, le, '#if TARGET_PC\n' + host + '#else\n' + orig + '#endif\n')


def convert(path, text, registry, all_offsets=False, vt_structs=False, force=()):
    """-> (new text, [report rows])"""
    rows = []
    incs = includes(path, text, set())
    macros = macros_of([text] + [t for _p, t in incs])
    classes = parse_classes(text, macros)
    ext = {}
    for _p, t in incs:
        for c in parse_classes(t, macros):
            if c.name not in ext or c.conv is not None:
                ext[c.name] = c
    local = {}
    edits = []
    # preprocessor conditional depth per line (an include guard does not count)
    cond, depth, lines_ = [], 0, text.split('\n')
    guard = None
    for i, l in enumerate(lines_):
        st = l.strip()
        if re.match(r'#\s*if', st):
            if guard is None and re.match(r'#\s*ifndef\s+\w+_H\w*\s*$', st) and depth == 0 and \
                    not any(x.strip() for x in lines_[:i] if not x.strip().startswith(('/*', '*', '//'))):
                guard = i
            else:
                depth += 1
        elif re.match(r'#\s*endif', st):
            depth = max(0, depth - 1) if depth else 0
        cond.append(depth)

    def in_cond(pos):
        return cond[text.count('\n', 0, pos)] > 0

    def is_poly(k, depth=0):
        if k.virtuals or k.inline_virtual or k.conv is not None or depth > 8:
            return True
        for b in k.bases:
            bk = local.get(b) or registry.get(b) or ext.get(b)
            if bk is not None and is_poly(bk, depth + 1):
                return True
        return False
    c_all = strip_comments(text)
    for c in classes:
        if c.start in [e[0] for e in edits]:
            continue
        if any(e[0] < c.start < e[1] for e in edits):
            continue      # nested in a class we rewrite
        local[c.name] = c
        if in_cond(c.start):
            if c.virtuals or c.inline_virtual:
                rows.append(('%s:%d %s' % (os.path.relpath(path, ROOT), text.count('\n', 0, c.start) + 1, c.name),
                             'skip', 'inside a preprocessor conditional'))
            continue
        if not c.virtuals and not c.inline_virtual:
            if vt_structs and not c.bases:
                e = vt_struct(path, text, c, rows)
                if e:
                    edits.append(e)
            continue
        body = c.body
        tag = '%s:%d %s' % (os.path.relpath(path, ROOT), text.count('\n', 0, c.start) + 1, c.name)
        if re.search(r'^\s*#', c.cbody, re.M):
            rows.append((tag, 'skip', 'preprocessor lines in body'))
            continue
        ls0 = text.rfind('\n', 0, c.start) + 1
        if text[:ls0].rstrip(' \t\n').endswith('\\') or re.match(r'\s*#', text[ls0:c.start]):
            rows.append((tag, 'skip', 'inside a macro'))
            continue
        if c.inline_virtual:
            rows.append((tag, 'skip', 'inline virtual definition'))
            continue
        # base: polymorphic (converted / unconverted) or data-only
        pbase, base_data = None, False
        bad = None
        for b in c.bases:
            bc = local.get(b) or registry.get(b) or ext.get(b)
            if bc is None:
                bad = 'base %s not visible' % b
                break
            if is_poly(bc):
                if pbase:
                    bad = 'several polymorphic bases'
                    break
                pbase = bc
            elif bc.has_data or bc.bases:
                base_data = True
        if bad:
            rows.append((tag, 'skip', bad))
            continue
        if pbase is not None and getattr(pbase, 'conv', None) is None:
            rows.append((tag, 'keep', 'polymorphic base %s not converted' % pbase.name))
            continue
        if pbase is None and not (base_data or c.has_data_before) and not all_offsets and c.name not in force:
            rows.append((tag, 'keep', 'vptr at 0 (clang-compatible)'))
            continue
        # slots
        if pbase is not None:
            slots = dict(pbase.conv)
            nxt = max(slots.values()) + 4 if slots else 8
        else:
            slots, nxt = {}, 8
        lines, myslots = [], {}
        defined = set(re.findall(r'\b%s\s*::\s*(~?\w+)\s*\(' % re.escape(c.name), c_all))
        unsupported = None
        newitems = {}
        for k, ret, nm, params, const in c.virtuals:
            if nm.startswith('~'):
                sl = slots.get('~', nxt)
                if '~' not in slots:
                    nxt += 4
                slots['~'] = myslots['~'] = sl
                newitems[k] = '/* slot 0x%02X: destructor */' % sl
                continue
            if nm in slots:
                sl = slots[nm]
            else:
                sl = nxt
                nxt += 4
            slots[nm] = myslots[nm] = sl
            ps = [] if params in ('', 'void') else split_params(params)
            decl, names = [], []
            for i, p in enumerate(ps):
                r = pname(p, i)
                if r is None:
                    unsupported = 'parameter %r' % p
                    break
                decl.append(r[0])
                names.append(r[1])
            if unsupported:
                break
            cst = ' const' if const else ''
            if nm in defined:
                newitems[k] = '%s %s(%s)%s; /* slot 0x%02X, defined in this file */' % (ret, nm, ', '.join(decl), cst, sl)
            else:
                newitems[k] = '%s %s(%s)%s { return fe10_vcall_vt<%s>(this, this->%s, 0x%02X%s); }' % (
                    ret, nm, ', '.join(decl), cst, ret, MARK, sl, ''.join(', ' + x for x in names))
        if unsupported:
            rows.append((tag, 'skip', unsupported))
            continue
        # build the TARGET_PC body
        out, pos = [], 0
        for k, (a, b) in enumerate(c.items):
            if k in newitems:
                # keep leading whitespace of the item
                seg = body[a:b]
                lead = seg[:len(seg) - len(seg.lstrip())]
                pre = ''
                if pbase is None and k == c.first_v:
                    ind = lead.split('\n')[-1] if '\n' in lead else ' '
                    pre = 'uint32_t %s; /* MWCC vptr (fe10/vcall.h, tools/port/vconv.py) */\n%s' % (MARK, ind)
                out.append(body[pos:a] + lead + pre + newitems[k])
                pos = b
        out.append(body[pos:])
        newbody = ''.join(out)
        # whole lines of the declaration
        ls = text.rfind('\n', 0, c.start) + 1
        le = text.find('\n', c.end)
        le = len(text) if le < 0 else le + 1
        orig = text[ls:le]
        if text[ls:c.start].strip() or text[c.end:le].strip():
            # other code shares the first/last line: still fine, the whole lines are duplicated
            pass
        host = text[ls:c.bstart] + newbody + text[c.bend:le]
        if not orig.endswith('\n'):
            orig += '\n'
            host += '\n'
        edits.append((ls, le, '#if TARGET_PC\n' + host + '#else\n' + orig + '#endif\n'))
        c.conv = slots
        c.pbase = pbase
        ctor = ' ctor-in-class' if c.ctor else ''
        if re.search(r'\b%s\s*::\s*%s\s*\(' % (re.escape(c.name), re.escape(c.name)), c_all):
            ctor += ' ctor-defined'
        rows.append((tag, 'convert', '%s vptr %s, %d virtuals%s%s' % (
            'derived' if pbase else 'base', 'after base data' if base_data else 'after members' if c.has_data_before else 'at 0',
            len(myslots), ctor + (' data-after-virtuals' if c.data_after else ''), ' (defined here: %s)' % ','.join(sorted(defined & set(myslots))) if defined & set(myslots) else '')))
    for c in classes:
        if getattr(c, 'conv', None) is not None:
            registry[c.name] = c
    if not edits:
        return text, rows
    # overlapping line ranges (two classes on one line): merge by skipping the later one
    edits.sort()
    res, pos, last = [], 0, -1
    for a, b, s in edits:
        if a < last:
            rows.append(('%s' % os.path.relpath(path, ROOT), 'skip', 'two classes share a line'))
            continue
        res.append(text[pos:a])
        res.append(s)
        pos = last = b
    res.append(text[pos:])
    return ''.join(res), rows


VTMEM = re.compile(r'^(\s*)(void\s*\*\*?|u8\s*\*|void\s*\*\s*const)\s*vt\s*;\s*(//.*|/\*.*\*/)?\s*$')


def convert_vt_members(path, text):
    rows = []
    c = strip_comments(text)
    lines = text.split('\n')
    out = []
    pos = 0
    for i, l in enumerate(lines):
        m = VTMEM.match(l)
        if m and '#' not in l:
            # inside a struct body, not the first member?
            st = c.rfind('{', 0, pos)
            prev = c[st + 1:pos] if st >= 0 else ''
            first = not prev.strip() or prev.strip().endswith(('public:', 'private:', 'protected:'))
            if st >= 0 and not first:
                out.append('#if TARGET_PC')
                out.append('%sFE10_P32(void) vt; /* 32-bit MWCC vptr slot (tools/port/vconv.py) */' % m.group(1))
                out.append('#else')
                out.append(l)
                out.append('#endif')
                rows.append(('%s:%d' % (os.path.relpath(path, ROOT), i + 1), 'vt-member', l.strip()))
                pos += len(l) + 1
                continue
        out.append(l)
        pos += len(l) + 1
    return '\n'.join(out), rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('files', nargs='+')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--vt-members', action='store_true')
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--report')
    ap.add_argument('--force', action='append', default=[], help='also convert this class when its MWCC vptr is at 0 (families whose objects already use the 32-bit vptr, e.g. Pad)')
    # the memory-stream family (vtables lbl_80380928/lbl_80380940, Wii vptr +0x10) keeps the
    # consistent host layout M1 uses (vt at +0x20, docs/port/M1_NOTES.md)
    ap.add_argument('--exclude-labels', default='lbl_80380928,lbl_80380940')
    ap.add_argument('--again', action='store_true', help='also files that already contain converted classes')
    a = ap.parse_args()
    registry, allrows = {}, []
    # headers first so that .cpp classes see converted bases
    files = sorted(set(a.files), key=lambda p: (not p.endswith('.h'), p))
    nchg = 0
    for p in files:
        path = os.path.join(ROOT, p) if not os.path.isabs(p) else p
        text = open(path, errors='replace').read()
        hit = [l for l in a.exclude_labels.split(',') if l and re.search(r'\b%s\b' % l, text)]
        if hit:
            allrows.append((os.path.relpath(path, ROOT), 'skip', 'excluded family (%s)' % ','.join(hit)))
            continue
        if (MARK in text or 'fe10_vcall' in text) and not a.force and not a.again:
            allrows.append((os.path.relpath(path, ROOT), 'skip', 'already converted'))
            continue
        new, rows = convert(path, text, registry, a.all, a.vt_members, set(a.force))
        allrows += rows
        if new != text:
            nchg += 1
            if a.write:
                open(path, 'w').write(new)
    for r in allrows:
        print('\t'.join(r))
    if a.report:
        with open(a.report, 'w') as f:
            f.write('# where\taction\tdetail\n')
            for r in allrows:
                f.write('\t'.join(r) + '\n')
    print('files changed: %d%s' % (nchg, '' if a.write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
