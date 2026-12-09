#!/usr/bin/env python3
"""P4: small struct arguments that one side passes by value and the other by pointer.

The PPC EABI passes every struct argument by reference, so on the Wii `void f(Color c)` and a
caller's `void f(Color* c)` (or `const u8* col`) are the same call. Under AAPCS64 a struct of
up to 16 bytes travels in registers (Vec: three s-registers), so the two spellings disagree on
the host. For every function defined in a linked file, this tool compares the definition's
parameters with the prototypes in the other linked files (host view: TARGET_PC branches) and,
where a parameter is a small struct by value on one side and a pointer / reference on the
other, rewrites the caller's prototype line into a `#if TARGET_PC` hunk: the declaration with
the definition's convention, and a same-name function-like macro that converts the argument
(`*(const fe10_rgba*)(a)` for a pointer passed to a by-value parameter, the address of a
compound-literal copy for a value passed to a pointer parameter). Call sites stay unchanged.

Usage: tools/port/byvalfix.py [--write] [--sources build/port-gfx/sources.tsv]
"""
import argparse, os, re, collections

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
RGBA = set('C4 Color GXColor GXColor2 GXC RGBA fe10_rgba GXColor8 Col Col4 Rgba Clr C4u Colour Color4 GXCol TColor'.split())
VEC3 = set('Vec Vec3 fe10_vec3 VecF Vf'.split())
SMALL = RGBA | VEC3
PROTO = re.compile(r'(?:^|(?<=[;{}\n]))([ \t]*(?:extern\s+)?(?:"C"\s+)?(?:static\s+)?(?:inline\s+)?(?:FE10_PROTO\s+)?(?:FE10_PROTO\s+)?(?:extern\s+)?)'
                   r'([\w\s\*&]+?)\b(fn_[0-9A-F]{8})\s*\(([^()]*)\)\s*([;{])')


def host_view(t):
    return re.sub(r'#if TARGET_PC\n(.*?)#else\n.*?#endif\n', r'\1', t, flags=re.S)


def split_params(a):
    a = a.strip()
    if a in ('', 'void'):
        return []
    return [p.strip() for p in a.split(',')]


def kind(p):
    """'V:rgba' / 'V:vec3' small struct by value, 'P' pointer, 'R' reference, '-' other"""
    q = re.sub(r'\b(const|struct|volatile)\b', ' ', p).strip()
    m = re.match(r'(\w+)\s*([\*&]*)', q)
    if not m:
        return '?'
    t, st = m.group(1), m.group(2)
    if st == '&':
        return 'R'
    if st:
        return 'P'
    if t in RGBA:
        return 'V:rgba'
    if t in VEC3:
        return 'V:vec3'
    return '-'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--sources', default=os.path.join(ROOT, 'build', 'port-gfx', 'sources.tsv'))
    a = ap.parse_args()
    files = [l.split('\t')[0] for l in open(a.sources) if not l.startswith('#') and l.rstrip('\n').split('\t')[2:3] == ['ok']]
    defs, decls = {}, collections.defaultdict(list)
    for f in files:
        t = host_view(open(os.path.join(ROOT, f), errors='replace').read())
        for m in PROTO.finditer(t):
            name, args, end = m.group(3), m.group(4), m.group(5)
            if '...' in args:
                continue
            if end == '{':
                defs.setdefault(name, (f, split_params(args)))
            else:
                decls[f].append(name)
    edits = collections.defaultdict(dict)   # file -> name -> conv list
    for f, names in decls.items():
        for name in set(names):
            if name not in defs or defs[name][0] == f:
                continue
            edits[f][name] = None
    nfix = 0
    for f in sorted(edits):
        path = os.path.join(ROOT, f)
        text = open(path, errors='replace').read()
        lines = text.split('\n')
        out, changed = [], 0
        in_pc = 0
        for i, l in enumerate(lines):
            s = l.strip()
            if s.startswith('#if'):
                in_pc += 1
            elif s.startswith('#endif'):
                in_pc = max(0, in_pc - 1)
            m = re.match(r'^([ \t]*(?:extern\s+(?:"C"\s+)?)?(?:FE10_PROTO\s+)?(?:extern\s+)?)((?:const\s+|struct\s+|unsigned\s+|signed\s+)*[A-Za-z_]\w*[\s\*&]+)(fn_[0-9A-F]{8})\s*\(([^()]*)\)\s*;\s*(//.*|/\*.*\*/)?\s*$', l)
            if m and m.group(2).strip() in ('return', 'else', 'case', 'goto', 'do'):
                m = None
            if not m or in_pc or m.group(3) not in edits[f]:
                out.append(l)
                continue
            name = m.group(3)
            dp = defs[name][1]
            cp = split_params(m.group(4))
            if len(dp) != len(cp) or re.search(r'#define\s+%s\s*\(' % name, text):
                out.append(l)
                continue
            newp, conv, bad = [], [], False
            for k, (d, c) in enumerate(zip(dp, cp)):
                kd, kc = kind(d), kind(c)
                if kd.startswith('V:') and kc in ('P', 'R'):
                    ty = 'fe10_rgba' if kd == 'V:rgba' else 'fe10_vec3'
                    newp.append(ty)
                    conv.append(('*(const %s*)(a%d)' if kc == 'P' else '*(const %s*)&(a%d)') % (ty, k))
                elif kd in ('P', 'R') and kc.startswith('V:'):
                    newp.append('const void*')
                    conv.append('FE10_ADDR(a%d)' % k)
                else:
                    newp.append(c)
                    conv.append('a%d' % k)
            if all(c == 'a%d' % k for k, c in enumerate(conv)):
                out.append(l)
                continue
            argl = ', '.join('a%d' % k for k in range(len(cp)))
            out += ['#if TARGET_PC',
                    '%sFE10_PROTO %s%s(%s);  /* FE10_PROTO: argument convention of the definition (tools/port/byvalfix.py) */'
                    % (m.group(1), m.group(2), name, ', '.join(newp)),
                    '#define %s(%s) %s(%s)  /* FE10_PROTO */' % (name, argl, name, ', '.join(conv)),
                    '#else', l, '#endif']
            changed += 1
            print('%s:%d %s: %s' % (f, i + 1, name, ', '.join(c for c in conv if not re.fullmatch(r'a\d+', c))))
        if changed:
            nfix += changed
            if a.write:
                open(path, 'w').write('\n'.join(out))
    print('prototypes rewritten: %d%s' % (nfix, '' if a.write else ' (dry run)'))


if __name__ == '__main__':
    main()
