"""Field-by-field comparison of two extracted states (extract.py), reference first.

Plain fields must be equal. Raw words (bytes no named field covers) are matched without
knowing their type: equal bytes, equal after a 4-byte or 2-byte swap (a u32 / u16 in the
other byte order), or both a pointer into Wii memory (heap addresses differ by design) all
count as a match.
"""
import fnmatch

DEFAULT_IGNORE = [
    'meta*', 'notes*',
    'gamestate.play_time', 'gamestate.chapter_time',   # wall-clock based
    'units.*.map_anim_*',                              # map animation, changes while idle
    'units.*.map_pos',                                 # model position, animation rounding
    'units.*.map_model_028',                           # model state bit, flips while idle
    'units.*.map_color_030',                           # model tint, map flash animation
    'units.*.map_offscreen',                           # model culling bit, camera / 16:9
    'rng',             # reported on its own line as a step distance (rng_distance)
]


def rnd_step(st):
    """one call of the game's rnd() (rD fn_80089AA8.cpp) on [a, b, c]"""
    a, b, c = st
    t = ((b << 11) + (a >> 5)) & 0xFFFF
    c = (c << 1) & 0xFFFF
    if b & 0x8000:
        c = (c + 1) & 0xFFFF
    t ^= c
    return [t, a, b]


def rng_distance(ra, rb, limit=200000):
    """how many rnd() calls lead from one state to the other: +n (port ahead), -n, or None"""
    if ra == rb:
        return 0
    for sign, x, y in ((1, ra, rb), (-1, rb, ra)):
        st = list(x)
        for n in range(1, limit + 1):
            st = rnd_step(st)
            if st == list(y):
                return sign * n
    return None

# raw words that hold an f32 on both sides may differ in the last bits: the port's clang
# contracts a*b+c into fused multiply-adds and evaluates some float math in another order
# than MWCC (first real comparison: map positions at unit +0x1C..+0x24 differ by 1..4 ulp)
FLOAT_ULP = 16


def _f32ish(v):
    e = (v >> 23) & 0xFF
    return 0x60 <= e <= 0x9F     # |x| roughly 1e-10 .. 1e10, normal number

MEMRANGES = ((0x80000000, 0x81800000), (0x84000000, 0x88000000), (0x90000000, 0x94000000))


def _ptrlike(v):
    return any(lo <= v < hi for lo, hi in MEMRANGES)


def raw_match(a, b):
    """'eq', 'swap4', 'swap2', 'mix', 'ptr', 'f32~' or None"""
    if a == b:
        return 'eq'
    if a is None or b is None:
        return None
    x, y = bytes.fromhex(a), bytes.fromhex(b)
    if len(x) != len(y):
        return None
    if len(x) == 4 and x == y[::-1]:
        return 'swap4'
    if len(x) % 2 == 0 and x == b''.join(y[i:i + 2][::-1] for i in range(0, len(y), 2)):
        return 'swap2'
    if len(x) == 3 and x[0] == y[0] and x[1:] == y[1:][::-1]:
        return 'swap2'   # a byte, then a u16 (run starting at an odd offset, e.g. unit +0x3BD)
    if len(x) == 4:
        # a u16 next to two bytes: one half equal, the other byte-swapped
        h = [(x[i:i + 2] == y[i:i + 2], x[i:i + 2] == y[i:i + 2][::-1]) for i in (0, 2)]
        if all(eq or sw for eq, sw in h) and any(eq for eq, _ in h):
            return 'mix'
        vx = int.from_bytes(x, 'big')
        vy_le, vy_be = int.from_bytes(y, 'little'), int.from_bytes(y, 'big')
        if _ptrlike(vx) and (_ptrlike(vy_le) or _ptrlike(vy_be)):
            return 'ptr'
        for vy in (vy_le, vy_be):
            if _f32ish(vx) and _f32ish(vy) and (vx >> 31) == (vy >> 31) and abs(vx - vy) <= FLOAT_ULP:
                return 'f32~'
    return None


class Result:
    def __init__(self):
        self.diffs = []          # (path, ref, other)
        self.raw_stats = {}      # kind -> count
        self.compared = 0

    def add(self, path, a, b):
        self.diffs.append((path, a, b))


def walk(path, a, b, res, ignore):
    if any(fnmatch.fnmatchcase(path, p) for p in ignore):
        return
    if path.endswith('.raw') or path == 'mind':
        keys = sorted(set(a or {}) | set(b or {}))
        for k in keys:
            va, vb = (a or {}).get(k), (b or {}).get(k)
            p = f'{path}[{k}]'
            if any(fnmatch.fnmatchcase(p, q) for q in ignore):
                continue
            res.compared += 1
            kind = raw_match(va, vb)
            if kind is None:
                res.add(p, va, vb)
            else:
                res.raw_stats[kind] = res.raw_stats.get(kind, 0) + 1
        return
    if isinstance(a, dict) and isinstance(b, dict):
        for k in sorted(set(a) | set(b), key=lambda k: (len(k), k)):
            if k not in a:
                res.add(f'{path}.{k}' if path else k, '<missing>', _short(b[k]))
            elif k not in b:
                res.add(f'{path}.{k}' if path else k, _short(a[k]), '<missing>')
            else:
                walk(f'{path}.{k}' if path else k, a[k], b[k], res, ignore)
        return
    if isinstance(a, list) and isinstance(b, list) and len(a) == len(b) and \
            any(isinstance(x, (dict, list)) for x in a + b):
        for i, (x, y) in enumerate(zip(a, b)):
            walk(f'{path}[{i}]', x, y, res, ignore)
        return
    res.compared += 1
    if isinstance(a, float) or isinstance(b, float):
        if a is not None and b is not None and abs(a - b) <= 1e-6 * max(1.0, abs(a)):
            return
    if a != b:
        res.add(path, a, b)


def _short(v):
    if isinstance(v, dict):
        if 'pid' in v:
            return f"<unit {v.get('pid')}>"
        if 'iid' in v:
            return f"<item {v.get('iid')}>"
        return '<%d fields>' % len(v)
    return v


def compare(ref, other, ignore=()):
    res = Result()
    walk('', ref, other, res, list(DEFAULT_IGNORE) + list(ignore))
    return res


def _fmt(v):
    if isinstance(v, int) and not isinstance(v, bool) and abs(v) > 9:
        return f'{v} ({v:#x})'
    return repr(v)


def report(res, ref, other, names=('ref', 'port'), limit=200):
    lines = []
    lines.append(f'{names[0]}: {ref["meta"].get("source")} {ref["meta"].get("file", "")}')
    lines.append(f'{names[1]}: {other["meta"].get("source")} {other["meta"].get("file", "")}')
    gs = ref.get('gamestate', {})
    lines.append(f'chapter {gs.get("chapter")} turn {gs.get("turn")} phase {gs.get("phase_side")}; '
                 f'units {len(ref.get("units", {}))} / {len(other.get("units", {}))}')
    lines.append(f'{res.compared} values compared, {len(res.diffs)} differ; raw words: ' +
                 ', '.join(f'{k} {v}' for k, v in sorted(res.raw_stats.items())))
    if ref.get('rng') is not None and other.get('rng') is not None:
        n = rng_distance(ref['rng'], other['rng'])
        lines.append('rng: %s %s, %s %s: %s' % (
            names[0], ' '.join('%04x' % v for v in ref['rng']), names[1],
            ' '.join('%04x' % v for v in other['rng']),
            'same state' if n == 0 else
            ('%s is %d rnd() calls ahead' % (names[1] if n > 0 else names[0], abs(n)) if n is not None
             else 'not on one sequence within 200000 calls')))
    for side, d in ((names[0], ref), (names[1], other)):
        if d.get('notes'):
            lines.append(f'notes {side}: ' + '; '.join(f'{k} x{v}' for k, v in d['notes'].items()))
    if not res.diffs:
        lines.append('no differences')
        return '\n'.join(lines)
    lines.append('')
    w = max(len(p) for p, _, _ in res.diffs[:limit])
    for p, a, b in res.diffs[:limit]:
        label = p
        if p.startswith('units.'):
            n = p.split('.')[1]
            pid = ref.get('units', {}).get(n, {}).get('pid') or other.get('units', {}).get(n, {}).get('pid')
            label = f'{p} [{pid}]'
        lines.append(f'  {label:<{w + 20}} {names[0]} {_fmt(a)}  {names[1]} {_fmt(b)}')
    if len(res.diffs) > limit:
        lines.append(f'  ... {len(res.diffs) - limit} more (--limit)')
    return '\n'.join(lines)
