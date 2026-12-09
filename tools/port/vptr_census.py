#!/usr/bin/env python3
"""P3 round 2: vptr census (docs/port/P3_BOOT.md, "Round 2").

Where does MWCC put the vtable pointer of each game class?  Sources:
  * the dtk asm split (build/RFEE01/asm): MWCC vtables are data objects {0, 0, fn...};
    constructors / destructors store them with `lis rA,VT@ha; addi rB,rA,VT@l; stw rB,off(rC)`;
    virtual calls load `lwz rA,off(rX); lwz rB,slot(rA); mtctr rB; bctrl`.
  * build/port-host/hostgen/selection.tsv (function -> host source file), src/game (which
    files mention a vtable label, which files declare polymorphic classes).

Families: vtables stored by the same function into the same `this` offset are one family
(base ctor inlined/called before the derived store, destructors reverse).  The family's
vptr offset is the offset of the stores relative to `this` (r3 at entry).  Offset 0 =
clang-compatible; > 0 = "vptr after base data" (needs the (a') conversion, fe10/vcall.h).

Outputs (--out, default build/port-host/vptr_census.tsv):
  <out>            one row per vtable: label, family id, vptr offset(s), slots, ctor/dtor
                   functions with their files, source files mentioning the label
  <out>.calls.tsv  virtual call sites per function with vptr offset != 0
  <out>.classes.tsv polymorphic class declarations in src/game (name, bases, file)
and a summary on stdout.
"""
import argparse, collections, glob, os, re, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
GAME_LO, GAME_HI = 0x800068A0, 0x8028BC54

INSN = re.compile(r'^/\* ([0-9A-F]{8}) [0-9A-F]{8}  [0-9A-F ]{11} \*/\t(\S+)\s*(.*)$')
NOWRITE = re.compile(r'^(st|cmp|b|mt|tw|dcb|icb|sync|isync|eieio|crclr|crset|crxor|mcrf|cror)')
SYMLO = re.compile(r'^(\w+)(?:\+(0x[0-9A-Fa-f]+|\d+))?@l$')
MEMOP = re.compile(r'^(-?(?:0x[0-9A-Fa-f]+|\d+))\((r\d+)\)$')
VOLATILE = {'r0'} | {'r%d' % i for i in range(3, 13)}


def num(s):
    return int(s, 0)


def parse_asm(asm_dir):
    funcs, objs, fnnames = {}, {}, set()
    for path in sorted(glob.glob(os.path.join(asm_dir, '**', '*.s'), recursive=True)):
        cur, kind = None, None
        for line in open(path, errors='replace'):
            if line.startswith('.fn '):
                cur, kind = line.split()[1].rstrip(','), 'fn'
                funcs[cur] = []
                fnnames.add(cur)
            elif line.startswith('.obj '):
                cur, kind = line.split()[1].rstrip(','), 'obj'
                objs[cur] = []
            elif line.startswith('.endfn') or line.startswith('.endobj'):
                cur = kind = None
            elif kind == 'fn':
                m = INSN.match(line.rstrip('\n'))
                if m:
                    funcs[cur].append((int(m.group(1), 16), m.group(2), m.group(3)))
                elif line.startswith('.L'):
                    funcs[cur].append((None, 'label', ''))
            elif kind == 'obj':
                s = line.strip()
                if s.startswith('.4byte '):
                    objs[cur].append(s[7:].strip())
                elif s.startswith('.'):
                    objs[cur].append(None)        # non-word content: not a vtable
    return funcs, objs, fnnames


def vtables_of(objs, fnnames):
    vts = {}
    for n, words in objs.items():
        if len(words) < 3 or None in words or words[0] != '0x00000000':
            continue
        # word 1: 0 (primary) or the negative this offset of a secondary vtable
        w1 = words[1]
        if w1 != '0x00000000' and not (w1.startswith('0x') and num(w1) >= 0x80000000):
            continue
        rest = words[2:]
        if all(w in fnnames or w == '0x00000000' for w in rest) and any(w in fnnames for w in rest):
            vts[n] = {'slots': len(rest), 'secondary': w1 != '0x00000000'}
    return vts


def scan_func(name, insns, vts):
    """-> (stores [(vt, off, origin)], vcalls [(off, slot, origin)]).
    origin of the base register: 'this' (r3 at entry), 'ret' (r3 after a call: new object),
    'static:<obj>' (a static object; off is relative to its start) or None."""
    regs, orig = {}, {'r3': 'this'}
    stores, calls = [], []
    SDA = re.compile(r'^(\w+)(?:\+(0x[0-9A-Fa-f]+|\d+))?@sda21(?:\(r0\))?$')

    def kill(r):
        regs.pop(r, None)
        orig.pop(r, None)

    def base_of(reg, off):
        r = regs.get(reg, (None,))
        if r[0] == 'addr' and r[1] not in vts:
            return 'static:' + r[1], r[2] + off
        return orig.get(reg), off
    for addr, mn, ops in insns:
        if mn == 'label':
            continue
        o = [x.strip() for x in ops.split(',')] if ops else []
        if mn == 'lis' and len(o) == 2 and o[1].endswith('@ha'):
            kill(o[0])
            regs[o[0]] = ('ha', o[1][:-3].split('+')[0])
            continue
        if mn == 'addi' and len(o) == 3:
            m = SYMLO.match(o[2])
            if m and regs.get(o[1], (None,))[0] == 'ha' and regs[o[1]][1] == m.group(1):
                kill(o[0])
                regs[o[0]] = ('addr', m.group(1), num(m.group(2)) if m.group(2) else 0)
                continue
        if mn == 'li' and len(o) == 2:
            m = SDA.match(o[1])
            kill(o[0])
            if m:
                regs[o[0]] = ('addr', m.group(1), num(m.group(2)) if m.group(2) else 0)
            continue
        if mn == 'mr' and len(o) == 2:
            r, g = regs.get(o[1]), orig.get(o[1])
            kill(o[0])
            if r:
                regs[o[0]] = r
            if g:
                orig[o[0]] = g
            continue
        if mn == 'stw' and len(o) == 2:
            r = regs.get(o[0], (None,))
            if r[0] == 'addr' and r[1] in vts:
                vt = r[1] + ('+0x%X' % r[2] if r[2] else '')
                m = MEMOP.match(o[1])
                if m:
                    g, off = base_of(m.group(2), num(m.group(1)))
                    stores.append((vt, off, g))
                else:
                    m = SDA.match(o[1])
                    if m:
                        stores.append((vt, num(m.group(2)) if m.group(2) else 0, 'static:' + m.group(1)))
            continue
        if mn == 'lwz' and len(o) == 2:
            m = MEMOP.match(o[1])
            if m:
                base = m.group(2)
                b = regs.get(base, (None,))
                kill(o[0])
                if b[0] == 'vp':
                    regs[o[0]] = ('slot', b[1], b[2], num(m.group(1)), b[4])
                else:
                    g, off = base_of(base, num(m.group(1)))
                    regs[o[0]] = ('vp', base, off, num(m.group(1)), g)
                continue
        if mn == 'mtctr' and len(o) == 1:
            r = regs.get(o[0], (None,))
            if r[0] == 'slot':
                # (vptr offset in the object, slot, origin of the object pointer)
                calls.append((r[2], r[3], r[4]))
            continue
        if mn in ('bl', 'bctrl', 'blrl'):
            for v in VOLATILE:
                kill(v)
            orig['r3'] = 'ret'
            continue
        if o and not NOWRITE.match(mn) and re.match(r'^r\d+$', o[0]):
            kill(o[0])
        if mn.startswith(('lwzu', 'lbzu', 'lhzu', 'stwu', 'lfsu', 'lfdu', 'stfsu', 'stfdu')) and len(o) == 2:
            m = MEMOP.match(o[1])
            if m:
                kill(m.group(2))
    return stores, calls


CLASS = re.compile(r'\b(class|struct)\s+(\w+)\s*(?::\s*([^{;]+?))?\s*\{')


def scan_classes(src):
    """polymorphic class declarations: (name, bases, file, line, nvirt)"""
    out = []
    for path in glob.glob(os.path.join(src, '**', '*'), recursive=True):
        if not path.endswith(('.h', '.hpp', '.c', '.cpp', '.inc')):
            continue
        try:
            txt = open(path, errors='replace').read()
        except OSError:
            continue
        if 'virtual' not in txt:
            continue
        for m in CLASS.finditer(txt):
            # body: brace-balanced
            i, d = m.end(), 1
            while i < len(txt) and d:
                d += {'{': 1, '}': -1}.get(txt[i], 0)
                i += 1
            body = txt[m.end():i]
            nv = len(re.findall(r'\bvirtual\b', body))
            bases = ' '.join((m.group(3) or '').split())
            if nv or bases:
                out.append((m.group(2), bases, os.path.relpath(path, ROOT),
                            txt.count('\n', 0, m.start()) + 1, nv))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--asm', default=os.path.join(ROOT, 'build/RFEE01/asm'))
    ap.add_argument('--selection', default=os.path.join(ROOT, 'build/port-host/hostgen/selection.tsv'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'build/port-host/vptr_census.tsv'))
    a = ap.parse_args()

    funcs, objs, fnnames = parse_asm(a.asm)
    vts = vtables_of(objs, fnnames)
    fsrc = {}
    if os.path.exists(a.selection):
        for line in open(a.selection):
            if not line.startswith('#'):
                p = line.rstrip('\n').split('\t')
                if len(p) >= 2:
                    fsrc[p[0]] = p[1]

    def faddr(f):
        m = re.match(r'fn_([0-9A-F]{8})$', f)
        return int(m.group(1), 16) if m else (funcs[f][0][0] if funcs.get(f) and funcs[f][0][0] else 0)

    store_rows = collections.defaultdict(list)    # vt -> [(func, off, on_this)]
    calls = {}
    for f, ins in funcs.items():
        st, cl = scan_func(f, ins, vts)
        for vt, off, ot in st:
            store_rows[vt.split('+')[0]].append((f, off, ot))
        if cl:
            calls[f] = cl

    # families: union vtables stored by one function at one this-offset
    parent = {v: v for v in vts}

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    byfo = collections.defaultdict(set)
    for vt, rows in store_rows.items():
        for f, off, ot in rows:
            if ot and ot != 'ret':
                byfo[(f, ot, off)].add(vt)
    for vs in byfo.values():
        vs = sorted(vs)
        for v in vs[1:]:
            parent[find(v)] = find(vs[0])
    fams = collections.defaultdict(list)
    for v in vts:
        fams[find(v)].append(v)

    # source files mentioning each label
    mentions = collections.defaultdict(set)
    want = set(vts)
    lab = re.compile(r'\blbl_[0-9A-F]{8}\b')
    for path in glob.glob(os.path.join(ROOT, 'src', 'game', '**', '*'), recursive=True):
        if path.endswith(('.h', '.c', '.cpp', '.inc')):
            for n in set(lab.findall(open(path, errors='replace').read())) & want:
                mentions[n].add(os.path.relpath(path, ROOT))

    classes = scan_classes(os.path.join(ROOT, 'src', 'game'))
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    with open(a.out.replace('.tsv', '') + '.classes.tsv', 'w') as f:
        f.write('# class\tbases\tfile:line\tvirtuals\n')
        for c in sorted(classes):
            f.write('%s\t%s\t%s:%d\t%d\n' % (c[0], c[1], c[2], c[3], c[4]))

    # polymorphic classes per file (own declarations + one level of game includes)
    cls_in = collections.defaultdict(set)
    for c in classes:
        if c[4]:
            cls_in[c[2]].add(c[0])
    inc_cache = {}

    def classes_of(rel):
        if rel not in inc_cache:
            out = set(cls_in.get(rel, ()))
            try:
                txt = open(os.path.join(ROOT, rel), errors='replace').read()
            except OSError:
                txt = ''
            for m in re.finditer(r'#include\s+"(game/[^"]+)"', txt):
                out |= cls_in.get('src/' + m.group(1), set())
            inc_cache[rel] = out
        return inc_cache[rel]

    famrows = []
    with open(a.out, 'w') as out:
        out.write('# vtable\tfamily\tvptr_off\toffs(this)\toffs(static/new)\tslots\tgame\tstore_funcs\tstore_files\tmention_files\n')
        for fid, members in sorted(fams.items()):
            ot_this = [off for v in members for f, off, ot in store_rows.get(v, ()) if ot == 'this']
            ot_oth = [off for v in members for f, off, ot in store_rows.get(v, ()) if ot and ot != 'this']
            fam_off = min(ot_this) if ot_this else min(ot_oth) if ot_oth else None
            files = set()
            for v in sorted(members):
                rows = store_rows.get(v, [])
                thisoffs = sorted({off for _f, off, ot in rows if ot == 'this'})
                other = sorted({off for _f, off, ot in rows if ot and ot != 'this'})
                sf = sorted({f for f, _o, _t in rows})
                sfiles = sorted({fsrc.get(f, '-') for f in sf})
                game = any(GAME_LO <= faddr(f) < GAME_HI for f in sf)
                files |= set(x for x in sfiles if x != '-') | mentions.get(v, set())
                out.write('%s\t%s\t%s\t%s\t%s\t%d%s\t%s\t%s\t%s\t%s\n' % (
                    v, fid, '?' if fam_off is None else '0x%X' % fam_off,
                    ','.join('0x%X' % o for o in thisoffs) or '-',
                    ','.join('0x%X' % o for o in other) or '-', vts[v]['slots'],
                    ' sec' if vts[v]['secondary'] else '', 'game' if game else 'lib',
                    ' '.join(sf) or '-', ' '.join(sfiles) or '-', ' '.join(sorted(mentions.get(v, ()))) or '-'))
            game = any(GAME_LO <= faddr(f) < GAME_HI for v in members for f, _o, _t in store_rows.get(v, ()))
            cl = set()
            for x in files:
                cl |= classes_of(x)
            famrows.append((fid, fam_off, sorted(members), sorted(files), game, sorted(cl)))
    with open(a.out.replace('.tsv', '') + '.families.tsv', 'w') as f:
        f.write('# family\tvptr_off\tgame\tvtables\tnfiles\tclasses(declared in those files/includes)\tfiles\n')
        for fid, off, mem, files, game, cl in sorted(famrows, key=lambda r: (r[1] is None, r[1] or 0, r[0])):
            f.write('%s\t%s\t%s\t%s\t%d\t%s\t%s\n' % (fid, '?' if off is None else '0x%X' % off,
                    'game' if game else 'lib', ' '.join(mem), len(files), ' '.join(cl) or '-', ' '.join(files) or '-'))

    # virtual calls with a non-zero vptr offset
    with open(a.out.replace('.tsv', '') + '.calls.tsv', 'w') as f:
        f.write('# function\tsource\tvptr_off\tslots\n')
        for fn in sorted(calls):
            byoff = collections.defaultdict(set)
            for off, slot, ot in calls[fn]:
                if off:
                    byoff[off].add(slot)
            for off in sorted(byoff):
                f.write('%s\t%s\t0x%X\t%s\n' % (fn, fsrc.get(fn, '-'), off,
                                              ','.join('0x%X' % s for s in sorted(byoff[off]))))

    # summary
    nz = [r for r in famrows if r[1]]
    z = [r for r in famrows if r[1] == 0]
    unk = [r for r in famrows if r[1] is None]
    print('vtables: %d (%d secondary) in %d families' % (len(vts), sum(v['secondary'] for v in vts.values()), len(fams)))
    print('families with vptr at 0 (clang-compatible): %d (%d game), vtables %d, files %d' % (
        len(z), sum(r[4] for r in z), sum(len(r[2]) for r in z), len({x for r in z for x in r[3]})))
    print('families with vptr after base data (offset > 0): %d (%d game), vtables %d, files %d' % (
        len(nz), sum(r[4] for r in nz), sum(len(r[2]) for r in nz), len({x for r in nz for x in r[3]})))
    print('families without a constructor store seen: %d (vtables %d)' % (len(unk), sum(len(r[2]) for r in unk)))
    vc = collections.Counter()
    vcf = collections.Counter()
    for fn, cl in calls.items():
        for off, slot, ot in cl:
            vc['zero' if off == 0 else 'nonzero'] += 1
        if any(off for off, _s, _t in cl):
            vcf[GAME_LO <= faddr(fn) < GAME_HI] += 1
    print('virtual-call sites: %d with vptr at 0, %d with vptr offset > 0 (in %d game functions)' % (
        vc['zero'], vc['nonzero'], vcf[True]))
    print('\nfamilies with vptr offset > 0 (offset, #vtables, #files, classes):')
    for fid, off, mem, files, game, cl in sorted(nz, key=lambda r: (-len(r[3]), r[0])):
        print('  %-14s off 0x%-5X vtables %3d files %3d %s %s' % (fid, off, len(mem), len(files),
              '' if game else '(lib)', ' '.join(cl[:6]) + (' ...' if len(cl) > 6 else '')))


if __name__ == '__main__':
    main()
