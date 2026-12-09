#!/usr/bin/env python3
"""Link preparation of the whole-game host executable fe10_host (P2).

Input: the objects CMake compiled from every compilable src/game file (exact files,
equiv/, wip/ drafts; tools/port/host_sources.py) and the host objects (port/rvl-extra).

1. Definition selection. Several files may define the same symbol (an exact file and its
   wip/ draft, region copies of a helper, data defined in two files ...). For every game
   function fn_X one definition is selected:
       host object (port/rvl-extra)                        rank 0 (host replacements win)
       file in which check_func reports fn_X OK (survey)   rank 1 (region) / 2 (auto/)
       other non-draft file (non-matching)                 rank 3
       equiv/ file                                         rank 4
       wip/ draft                                          rank 5
   ties: the file named after the function, then the path. An object is linked when it
   supplies a selected game function (plus, transitively, objects that are the only
   definition of a non-game symbol a linked object needs). Every other strong definition
   of a symbol in the linked objects is turned into a weak definition by setting
   N_WEAK_DEF in the Mach-O symbol table of a copy of the object: the linker then binds
   every reference, also those inside the object that holds the weakened copy, to the
   selected definition. No source file is edited for this. (Exception: clang may already
   have inlined a weakened copy into a caller of the same file.)
   Other duplicated symbols (C++ methods with real names, data, helpers): the best-ranked
   file's definition wins; for data the larger definition among equal ranks.
2. Data and stubs: tools/port/gen_data.py (host mode) generates every game data object
   not defined in C and stubs for every symbol still unresolved.

Outputs (in --out-dir): objects.txt (linker -filelist), patched objects in sel/,
host_data.c, host_stubs.c, data_report.txt, selection.tsv, link_report.txt.
"""
import subprocess, argparse, json, os, re, shutil, struct, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_data  # noqa: E402

GAME_LO, GAME_HI = 0x800068A0, 0x8028BC54
N_WEAK_DEF = 0x80
RENAMED = {'fe10_game_main': 'main'}   # host name -> game symbol (host_sources.FILE_DEFS)


def macho_symbols(path):
    """-> (defs {name: (weak, size)}, undefs set); C-level names (leading '_' removed)"""
    d = open(path, 'rb').read()
    magic, _cpu, _sub, _ft, ncmds = struct.unpack_from('<IiiII', d, 0)
    assert magic == 0xfeedfacf, path
    off, sects, symtab = 32, [None], None
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<II', d, off)
        if cmd == 0x19:   # LC_SEGMENT_64
            nsects = struct.unpack_from('<I', d, off + 64)[0]
            for k in range(nsects):
                so = off + 72 + 80 * k
                addr, size = struct.unpack_from('<QQ', d, so + 32)
                sects.append((addr, size))
        elif cmd == 2:
            symtab = struct.unpack_from('<IIII', d, off + 8)
        off += cs
    defs, undefs, allsyms = {}, set(), []
    if not symtab:
        return defs, undefs
    symoff, nsyms, stroff, _ = symtab
    for i in range(nsyms):
        strx, typ, sect, desc, val = struct.unpack_from('<IBBHQ', d, symoff + 16 * i)
        if typ & 0xE0:   # stab
            continue
        e = d.index(b'\0', stroff + strx)
        name = d[stroff + strx:e].decode('latin-1')
        if (typ & 0x0E) == 0x0E:
            allsyms.append((sect, val, name, typ, desc))
        elif (typ & 0x0E) == 0 and (typ & 1):
            undefs.add(name[1:] if name.startswith('_') else name)
    allsyms.sort()
    for j, (sect, val, name, typ, desc) in enumerate(allsyms):
        if not (typ & 1) or (typ & 0x10):
            continue
        end = sects[sect][0] + sects[sect][1] if sect < len(sects) else val
        for s2, v2, *_r in allsyms[j + 1:]:
            if s2 == sect and v2 > val:
                end = v2
                break
            if s2 != sect:
                break
        defs[name[1:] if name.startswith('_') else name] = (bool(desc & N_WEAK_DEF), end - val)
    return defs, undefs


INIT_SECT = b'__fe10_initfn'   # host main runs these (section$start/end$__DATA$__fe10_initfn)


def has_mod_init(path):
    d = open(path, 'rb').read(8192)
    return b'__mod_init_func' in d


def weaken(src, dst, names, move_init=False):
    """copy src to dst with N_WEAK_DEF on the external definitions in `names`; with
    move_init, the C++ static initialiser list (__DATA,__mod_init_func) becomes a plain
    data section __DATA,__fe10_initfn, so dyld does not run game initialisers before the
    host main (the Wii runs them from __init_cpp after OSInit)."""
    d = bytearray(open(src, 'rb').read())
    ncmds = struct.unpack_from('<I', d, 16)[0]
    off, done = 32, 0
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<II', d, off)
        if cmd == 0x19 and move_init:
            nsects = struct.unpack_from('<I', d, off + 64)[0]
            for k in range(nsects):
                so = off + 72 + 80 * k
                if d[so:so + 16].rstrip(b'\0') == b'__mod_init_func':
                    d[so:so + 16] = INIT_SECT.ljust(16, b'\0')
                    flags = struct.unpack_from('<I', d, so + 64)[0]
                    struct.pack_into('<I', d, so + 64, flags & ~0xFF)   # S_MOD_INIT_FUNC_POINTERS -> S_REGULAR
                    done += 1
        if cmd == 2:
            symoff, nsyms, stroff, _ = struct.unpack_from('<IIII', d, off + 8)
            for i in range(nsyms):
                o = symoff + 16 * i
                strx, typ, _sect, desc = struct.unpack_from('<IBBH', d, o)
                if (typ & 0x0F) != 0x0F or (typ & 0xE0):
                    continue
                e = d.index(b'\0', stroff + strx)
                name = d[stroff + strx:e].decode('latin-1')
                if (name[1:] if name.startswith('_') else name) in names:
                    struct.pack_into('<H', d, o + 6, desc | N_WEAK_DEF)
                    done += 1
        off += cs
    with open(dst, 'wb') as f:
        f.write(d)
    return done


def src_of(obj):
    i = obj.find('/src/game/')
    if i < 0:
        return None
    rel = obj[i + 1:]
    rel = rel[:-2] if rel.endswith('.o') else rel
    return rel[:-4] if rel.endswith('.c.cpp') else rel   # P4: C file compiled as C++ (cxxwrap)


def file_kind(rel):
    if rel is None:
        return 'host'
    if '/wip/' in rel:
        return 'wip'
    if '/equiv/' in rel:
        return 'equiv'
    return 'exact'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--objects-list', required=True, help='file with the game object paths (one per line)')
    ap.add_argument('--host', nargs='*', default=[], help='host objects (always linked, their definitions win)')
    ap.add_argument('--extern-libs', nargs='*', default=[],
                    help='static libraries linked after the objects (P4: Aurora); their global '
                         'definitions count as defined (SDK names -> forwards instead of stubs)')
    ap.add_argument('--out-dir', required=True)
    ap.add_argument('--survey', default=os.path.join(ROOT, 'build/tmp/buildtree/survey.json'))
    ap.add_argument('--version', default='RFEE01')
    a = ap.parse_args()
    out = a.out_dir
    seld = os.path.join(out, 'sel')
    os.makedirs(seld, exist_ok=True)

    objs = [l.strip() for l in open(a.objects_list) if l.strip()]
    # survey: functions check_func reports OK, per file
    ok = {}
    if os.path.exists(a.survey):
        for x in json.load(open(a.survey)):
            for fn, st in x['funcs'].items():
                if st == 'OK':
                    ok.setdefault(fn, set()).add(x['file'])
    syms = gen_data.load_symbols(os.path.join(ROOT, 'config', a.version, 'symbols.txt'))
    game_funcs = {n for n, v in syms.items() if v[2] == 'function' and GAME_LO <= v[1] < GAME_HI}

    info = {}
    for o in objs + a.host:
        info[o] = macho_symbols(o)
    host = set(a.host)

    def game_name(n):
        return RENAMED.get(n, n)

    def rank(o, n):
        if o in host:
            return (0, '', o)
        rel = src_of(o)
        k = file_kind(rel)
        gn = game_name(n)
        if k == 'wip':
            r = 5
        elif k == 'equiv':
            r = 4
        elif rel in ok.get(gn, ()):
            r = 2 if rel.startswith('src/game/auto/') else 1
        else:
            r = 3
        named = 0 if os.path.basename(rel).startswith(gn + '.') else 1
        return (r, named, rel)

    # definitions per symbol (strong only; weak ones coalesce on their own)
    strong = {}
    for o, (defs, _u) in info.items():
        for n, (weak, _size) in defs.items():
            if not weak:
                strong.setdefault(n, []).append(o)
    chosen = {}
    for n, os_ in strong.items():
        if game_name(n) in game_funcs or n.startswith('fn_'):
            chosen[n] = min(os_, key=lambda o: rank(o, n))
    linked = set(host) | set(chosen.values())
    # objects that are the only (best) definition of something a linked object needs
    while True:
        need = set()
        for o in linked:
            need |= info[o][1]
        have = set()
        for o in linked:
            have |= set(info[o][0])
        add = set()
        for n in need - have:
            if n in strong:
                add.add(min(strong[n], key=lambda o: rank(o, n)))
        add -= linked
        if not add:
            break
        linked |= add
    # resolve every multiply-defined strong symbol among the linked objects
    to_weaken = {}
    for n, os_ in strong.items():
        cand = [o for o in os_ if o in linked]
        if len(cand) < 2:
            if cand and n not in chosen:
                chosen[n] = cand[0]
            continue
        if n in chosen and chosen[n] in linked:
            best = chosen[n]
        else:
            best = min(cand, key=lambda o: (rank(o, n)[0], -info[o][0][n][1], rank(o, n)[1:]))
            chosen[n] = best
        for o in cand:
            if o != best:
                to_weaken.setdefault(o, set()).add(n)
    # write objects (patched copies where needed)
    files, ninit = [], 0
    for i, o in enumerate(sorted(linked - host)):
        mi = has_mod_init(o)
        ninit += mi
        if o in to_weaken or mi:
            dst = os.path.join(seld, '%04d_%s' % (i, os.path.basename(o)))
            weaken(o, dst, to_weaken.get(o, set()), move_init=mi)
            files.append(dst)
        else:
            files.append(o)
    # P4: markers around the game objects (ld64 lays __text out in input order): the OS layer
    # preempts a spinning thread only while its pc is game code (os_rvl.cpp preemptHandler)
    marks = []
    for nm_ in ('fe10_game_text_begin', 'fe10_game_text_end'):
        src = os.path.join(out, nm_ + '.c')
        obj = os.path.join(out, nm_ + '.o')
        with open(src, 'w') as f:
            f.write('/* GENERATED by host_link.py */\nvoid %s(void) {}\n' % nm_)
        # iOS (tools/ios/ios_build.sh): FE10_MARKER_CFLAGS carries -target/-isysroot
        flags = os.environ.get('FE10_MARKER_CFLAGS', '-arch arm64').split()
        subprocess.run(['cc', '-c', '-O0'] + flags + [src, '-o', obj], check=True)
        marks.append(obj)
    files = [marks[0]] + files + [marks[1]]
    with open(os.path.join(out, 'objects.txt'), 'w') as f:
        f.write('\n'.join(files) + '\n')

    # symbol sets of what is linked -> data + stubs
    defined, undefined = set(), set()
    for o in linked:
        defined |= set(info[o][0])
        undefined |= info[o][1]
    defined |= {game_name(n) for n in defined if n in RENAMED}
    for lib in a.extern_libs:
        out_ = subprocess.run(['nm', '-gU', lib], capture_output=True, text=True).stdout
        for line in out_.splitlines():
            parts = line.split()
            if len(parts) == 3 and parts[1] in ('T', 'D', 'S', 'B'):
                defined.add(parts[2][1:] if parts[2].startswith('_') else parts[2])
    g = gen_data.HostGen(defined, undefined - defined, version=a.version)
    res = g.run(os.path.join(out, 'host_data.c'), os.path.join(out, 'host_stubs.c'), os.path.join(out, 'data_report.txt'))

    # selection table + statistics
    by_func = {}
    for n, o in chosen.items():
        if n in RENAMED.values():      # the host's own main(), not the game's
            continue
        gn = game_name(n)
        if gn in game_funcs:
            by_func[gn] = o
    cnt = {}
    with open(os.path.join(out, 'selection.tsv'), 'w') as f:
        f.write('# function\tsource\tkind\tcandidates\n')
        for fn in sorted(game_funcs, key=lambda n: syms[n][1]):
            o = by_func.get(fn)
            host_name = {v: k for k, v in RENAMED.items()}.get(fn, fn)
            cands = len(strong.get(host_name, []))
            if o is None:
                k = 'stub' if fn in res['stubs'] else 'missing-unreferenced'
                src = '-'
            elif o in host:
                k, src = 'host', os.path.basename(o)
            else:
                rel = src_of(o)
                k = file_kind(rel)
                if k == 'exact':
                    k = 'exact-ok' if rel in ok.get(fn, ()) else 'exact-nonmatching'
                src = rel
            cnt[k] = cnt.get(k, 0) + 1
            f.write('%s\t%s\t%s\t%d\n' % (fn, src, k, cands))
    nweak = sum(len(v) for v in to_weaken.values())
    lk = {}
    for o in linked - host:
        k = file_kind(src_of(o))
        lk[k] = lk.get(k, 0) + 1
    with open(os.path.join(out, 'link_report.txt'), 'w') as f:
        f.write('objects compiled: %d; linked: %d %s; host objects: %d\n' % (len(objs), len(linked - host),
                                                                          sorted(lk.items()), len(host)))
        f.write('game functions: %d; by definition: %s\n' % (len(game_funcs), sorted(cnt.items())))
        f.write('weakened duplicate definitions: %d in %d objects\n' % (nweak, len(to_weaken)))
        f.write('objects with C++ static initialisers (moved to __fe10_initfn): %d\n' % ninit)
        f.write('data: %s\n' % sorted(res['kinds'].items()))
        f.write('stubs: %d (forwards %d)\n' % (len(res['stubs']), len(res['forwards'])))
    print(open(os.path.join(out, 'link_report.txt')).read(), end='')


if __name__ == '__main__':
    main()
