#!/usr/bin/env python3
"""P3 round 2: map split file statics onto the Wii object (host build).

The decomp often writes the statics of one Wii translation unit (CodeWarrior pools them
behind one base register, symbols.json `"...bss.0": "lbl_X"`) as `static T name[...];`
declarations in each file (or header) that uses them, so the host gets one private copy per
file while other files (m2c drafts, hand-written views) use the Wii symbol. This tool turns a
block of such declarations into a TARGET_PC branch of views into the Wii object:

    #if TARGET_PC
    extern "C" u8 lbl_X[];
    typedef u8 fe10_t_sQ[0x20];
    #define sQ (*(fe10_t_sQ*)(lbl_X + 0x1D30))
    ...
    #else
    <original declarations>
    #endif

Offsets: a `/* +0xNNN` comment on the line, else the previous offset + the previous Wii size
(u8/s8/char arrays with constant dims, and types given with --size T=N). Declarations whose
type holds host pointers (`T*` / `T* x[...]`) stay per-file statics (their Wii and host sizes
differ). Usage:
  tools/port/statics_map.py --base lbl_8042E798 --first LINE --last LINE [--size T=N ...] [--write] FILE
"""
import argparse, re, sys

ap = argparse.ArgumentParser()
ap.add_argument('file')
ap.add_argument('--base', required=True)
ap.add_argument('--first', type=int, required=True)
ap.add_argument('--last', type=int, required=True)
ap.add_argument('--size', action='append', default=[])
ap.add_argument('--write', action='store_true')
ap.add_argument('--shared', help='host-pointer statics become extern "C" globals <prefix><name> (define them once on the host side)')
a = ap.parse_args()
sizes = {'u8': 1, 's8': 1, 'char': 1, 'u16': 2, 's16': 2, 'u32': 4, 's32': 4, 'f32': 4, 'int': 4}
for x in a.size:
    k, v = x.split('=')
    sizes[k] = int(v, 0)
L = open(a.file).read().split('\n')
blk = L[a.first - 1:a.last]
DECL = re.compile(r'^static\s+(.+?)\s+(\w+)\s*(\[[^\]]+\])?\s*;\s*(?:/\*\s*\+0x([0-9A-Fa-f]+).*)?$')
B = 'fe10_base_' + a.base   # own name: other declarations of the Wii symbol may have other types
out = ['extern "C" u8 %s[] __asm__("_%s");   /* = %s */' % (B, a.base, a.base)]
off, prev = None, None
ok = 0
for l in blk:
    s = l.strip()
    m = DECL.match(s)
    if not m:
        if s:
            out.append(l)
        continue
    ty, nm, dim, c = m.groups()
    if c:
        off = int(c, 16)
    elif prev is not None:
        off = prev
    else:
        sys.exit('no offset for %s' % nm)
    n = 1
    if dim:
        try:
            n = int(eval(dim[1:-1].replace('sizeof', '0+')))
        except Exception:
            n = None
    base = ty.replace('const ', '').strip()
    esz = sizes.get(base)
    prev = off + esz * n if (esz is not None and n is not None) else None
    if '*' in ty:
        if a.shared:
            out.append('#define %s %s%s' % (nm, a.shared, nm))
            out.append('extern "C" %s %s%s%s; /* host pointers: one shared host global */' % (ty, a.shared, nm, dim or ''))
        else:
            out.append('static %s %s%s; /* host pointers: per-file */' % (ty, nm, dim or ''))
        continue
    if dim:
        out.append('typedef %s fe10_t_%s%s;' % (ty, nm, dim))
        out.append('#define %s (*(fe10_t_%s*)(%s + 0x%X))' % (nm, nm, B, off))
    else:
        out.append('#define %s (*(%s*)(%s + 0x%X))' % (nm, ty, B, off))
    ok += 1
new = L[:a.first - 1] + ['#if TARGET_PC', '/* Host: views of the Wii object %s (split file statics, tools/port/statics_map.py) */' % a.base] + out + ['#else'] + blk + ['#endif'] + L[a.last:]
print('\n'.join(out))
print('mapped %d' % ok, file=sys.stderr)
if a.write:
    open(a.file, 'w').write('\n'.join(new))
