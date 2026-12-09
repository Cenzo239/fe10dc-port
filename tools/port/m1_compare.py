#!/usr/bin/env python3
"""Compare fe10data_dump (game loaders run natively) with tools/formats/fe10data.py.

usage: m1_compare.py TABLE READER.jsonl DUMP.jsonl

The dump prints what the game keeps in its runtime structs. Where the game transforms
a file value (string -> index, rank letters -> weapon EXP, ID lists -> bitmask, skill
list -> 18-slot list) the dump field is called *_rt, and this script applies the SAME
transform to the reader's value before comparing. The transform tables are not typed in
here: they are parsed from the game's own source (fn_801109FC, fn_8010FFFC, fn_8010F988)
with the strings read from main.dol, or taken from fe10data.py.

Reader fields the game does not keep at all are listed as "not retained" and skipped.
"""
import json, os, re, struct, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'formats'))
import fe10data  # noqa: E402

NOT_RETAINED = {
    'persons': ['offset', 'unk_hdr1'],
    'jobs': ['offset'],
    'items': ['offset'],
}
DERIVED = {  # reader fields that are pure functions of other reader fields
    'persons': ['weapon_ranks'],
    'jobs': ['base_ranks', 'max_ranks'],
    'items': [],
}


def dol_strings():
    d = open(os.path.join(ROOT, 'orig', 'RFEE01', 'sys', 'main.dol'), 'rb').read()
    offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144]); sizes = struct.unpack('>18I', d[144:216])

    def cstr(a):
        for i in range(18):
            if sizes[i] and addrs[i] <= a < addrs[i] + sizes[i]:
                o = offs[i] + a - addrs[i]
                return d[o:d.index(b'\0', o)].decode('shift_jis')
        raise KeyError(hex(a))
    return cstr


def symaddr(name):
    for line in open(os.path.join(ROOT, 'config', 'RFEE01', 'symbols.txt')):
        if line.startswith(name + ' '):
            return int(re.search(r':0x([0-9A-Fa-f]+);', line).group(1), 16)
    raise KeyError(name)


def fn_body(path, name):
    s = open(os.path.join(ROOT, path)).read()
    i = s.index(name + '(')
    i = s.index('{', i)
    d, j = 1, i + 1
    while d:
        d += {'{': 1, '}': -1}.get(s[j], 0)
        j += 1
    return s[i:j]


def string_table(path, fn):
    """(string -> value) of a strcmp chain `fn_80291188(s, t + OFF) == 0) ... VALUE`;
    first match wins, like the game. Returns (table, default)."""
    cstr = dol_strings()
    base = symaddr('lbl_803680E8')
    body = fn_body(path, fn)
    table = {}
    for m in re.finditer(r't \+ (0x[0-9a-fA-F]+|\d+)\) == 0\)\s*(?:\{[^}]*?\|= (0x[0-9A-Fa-f]+)ULL;\s*return;\s*\}|return (0x[0-9a-fA-F]+|\d+);|return;)', body):
        val = m.group(2) or m.group(3)
        table.setdefault(cstr(base + int(m.group(1), 0)), int(val, 0) if val else 0)
    last = re.search(r'return fn_80291188\(s, t \+ (0x[0-9a-f]+)\) \? (0x[0-9a-fA-F]+|\d+) : (0x[0-9a-fA-F]+|\d+);', body)
    default = 0
    if last:
        table.setdefault(cstr(base + int(last.group(1), 16)), int(last.group(3), 0))
        default = int(last.group(2), 0)
    return table, default


SFXC, SFXC_DEF = string_table('src/game/rP_80105B04/fn_8010F73C.cpp', 'int fn_801109FC')
ATTR, _ = string_table('src/game/rP_80105B04/fn_8010F988.cpp', 'void fn_8010FFFC')
CATEGORY, CATEGORY_DEF = string_table('src/game/rP_80105B04/fn_8010F988.cpp', 'int fn_8010F988')


def sfxc_bits(lst):
    v = 0
    for s in lst:
        v |= 0x8000 if s is None else SFXC.get(s, SFXC_DEF)
    return v & 0xFFFF


def rank_rt(s):  # fn_801115A8: one char per weapon type, no default case
    out = [0] * 12
    if not s:
        return out
    m = {'*': 0x14B, 'S': 0xFB, 'A': 0xB5, 'B': 0x79, 'C': 0x47, 'D': 0x1F, 'E': 1, '-': 0}
    for i in range(12):
        if i < len(s) and s[i] in m:
            out[i] = m[s[i]]
    return out


def affinity_rt(s):  # fn_801194FC
    if s is None:
        return -1
    return fe10data.AFFINITY_INDEX.get(s, 0)


def slots_rt(ids):  # fn_8011AEA0 / SlotAdd: an existing entry is overwritten in place
    out = []
    for i in ids:
        if i is None:
            continue
        if i not in out and len(out) < 18:
            out.append(i)
    return out


def fe38(t):  # fn_8010FE38 flag bits by weapon type
    return {0: 1, 1: 1, 2: 1, 3: 1, 4: 1, 13: 1, 5: 5, 6: 3, 7: 3, 8: 3, 9: 3, 10: 3,
            11: 0x10, 15: 0x40, 16: 0xA0, 14: 0x20}.get(t, 0)


def norm_reader(table, r):
    r = dict(r)
    for k in NOT_RETAINED[table] + DERIVED[table]:
        r.pop(k, None)
    if table == 'persons':
        r['affinity_rt'] = affinity_rt(r.pop('affinity'))
        r['weapon_ranks_rt'] = rank_rt(r.pop('weapon_ranks_str'))
        ids = (['SID_FEMALE'] if r.pop('female') else []) + r.pop('skills') + [r.pop('extra_skill')]
        r['skills_rt'] = slots_rt(ids)
    elif table == 'jobs':
        r['base_ranks_rt'] = rank_rt(r['base_ranks_str'])
        r['max_ranks_rt'] = rank_rt(r.pop('max_ranks_str'))
        r['skills_rt'] = slots_rt(r.pop('skills'))
        r['class_types_rt'] = sfxc_bits(r.pop('class_types'))
        r['max_level_rt'] = 40 if 'SID_ANIMALIZE' in r['skills_rt'] else 20
        r['bases'] = dict(r['bases'], lck=0)       # the loader forces the Luck base to 0
    elif table == 'items':
        wti = fe10data.WEAPON_TYPE_INDEX
        r['type_rt'] = wti.get(r.pop('type'), 0)
        r['type2_rt'] = wti.get(r.pop('type2'), 0)
        rank = r.pop('rank')
        r['rank_rt'] = 0 if rank is None else {'*': 0x14B, 'SS': 0x14B, 'S': 0xFB, 'A': 0xB5, 'B': 0x79,
                                                  'C': 0x47, 'D': 0x1F, 'E': 1}.get(rank, 0)
        bits = fe38(r['type_rt'])
        for a in r.pop('attributes'):
            bits |= ATTR.get(a, 0)
        r['attributes_rt'] = bits
        r['effective_vs_rt'] = sfxc_bits(r.pop('effective_vs'))
        sb = r.pop('stat_bonus')
        r['stat_bonus_rt'] = [sb[k] for k in fe10data.STATS10] if sb else [0] * 10
        gb = r.pop('growth_bonus')
        r['growth_bonus_rt'] = [gb[k] for k in fe10data.STATS8] if gb else [0] * 8
        r['category_rt'] = CATEGORY.get(r['iid'], CATEGORY_DEF)
    return r


def sjis(v):
    if isinstance(v, str):
        return v.encode('latin-1').decode('shift_jis')
    if isinstance(v, list):
        return [sjis(x) for x in v]
    if isinstance(v, dict):
        return {k: sjis(x) for k, x in v.items()}
    return v


def main():
    table, rpath, dpath = sys.argv[1:4]
    reader = [json.loads(l) for l in open(rpath, encoding='utf-8') if l.strip()]
    dump = [sjis(json.loads(l)) for l in open(dpath, encoding='utf-8') if l.strip()]
    bad = []
    if len(reader) != len(dump):
        bad.append('record count: reader %d, dump %d' % (len(reader), len(dump)))
    fields = set()
    for i, (r, d) in enumerate(zip(reader, dump)):
        n = norm_reader(table, r)
        fields |= set(n)
        for k in sorted(set(n) | set(d)):
            if n.get(k, '<missing>') != d.get(k, '<missing>'):
                bad.append('record %d (%s) field %s: reader %r, dump %r'
                           % (i + 1, r.get('pid') or r.get('jid') or r.get('iid'), k, n.get(k, '<missing>'), d.get(k, '<missing>')))
    print('%s: %d records, %d fields compared; not retained by the game: %s'
          % (table, len(dump), len(fields), ', '.join(NOT_RETAINED[table]) or '-'))
    for b in bad[:20]:
        print('  ' + b)
    if len(bad) > 20:
        print('  ... %d more' % (len(bad) - 20))
    print('%s %s' % ('PASS' if not bad else 'FAIL', table))
    return 0 if not bad else 1


if __name__ == '__main__':
    sys.exit(main())
