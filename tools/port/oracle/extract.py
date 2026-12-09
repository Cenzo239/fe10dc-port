"""Game state of one memory image as a plain dict (JSON), field by field.

Every value is normalised so that a Dolphin image and a port image of the same game state
give equal dicts:
  - runtime numbers are read in the image's runtime byte order (MemImage.endian),
  - pointers to data records become their ID strings (PID_/JID_/IID_/SID_),
  - pointers to units become unit numbers (unit +0xFC),
  - vtable words and other heap pointers are left out (they differ between the two by design),
    pointers that must be there are reported as 'ptr' / None (null).

Layouts: src/game/rH_80112B48/unit.h, docs/formats/save.md (UNIP, BMST, SOKO, FGPT),
docs/formats/fe10data.md (runtime Person/Job/Item, SkillData).

Bytes that no field below covers are listed under 'raw' as hex, so compare.py can still
check them (with byte-order-agnostic word matching).
"""

UNIT_SIZE = 0x3F0
UNIT_COUNT = 254
INV_SIZE = 0x28


class Ctx:
    def __init__(self, m):
        self.m = m
        self.notes = {}   # e.g. ID strings that needed the other byte order

    def note(self, k):
        self.notes[k] = self.notes.get(k, 0) + 1

    def ptr(self, a):
        return self.m.u32(a)

    def idstr(self, slot, prefix, rec_off=0):
        """slot holds a pointer to a record whose +rec_off holds a pointer to an ID string.
        The record pointer is runtime data. The string pointer is runtime data for expanded
        tables (Person/Job/Item) but file data (big-endian) for tables kept in the file
        (SkillData), so both orders are tried and the one that gives `prefix...` wins."""
        m = self.m
        rec = m.u32(slot)
        if not rec:
            return None
        if not m.is_ptr(rec):
            return f'!badptr:{rec:#x}'
        for endian in (m.endian, 'big' if m.endian == 'little' else 'little'):
            sp = m.u32(rec + rec_off, endian)
            if m.is_ptr(sp):
                s = m.cstr(sp)
                if s and s.startswith(prefix):
                    if endian != m.endian:
                        self.note(f'{prefix}string pointer read {endian}-endian')
                    return s
        return f'!noid:{rec:#x}'

    def unitref(self, slot):
        p = self.m.u32(slot)
        if not p:
            return 0
        if not self.m.is_ptr(p):
            return f'!badptr:{p:#x}'
        return self.m.u8(p + 0xFC)


class Cover:
    """bytes of a record that named fields cover; the rest goes to 'raw'"""

    def __init__(self, size):
        self.used = bytearray(size)

    def __call__(self, off, n=1):
        for i in range(off, off + n):
            self.used[i] = 1

    def raw(self, m, base):
        out = {}
        size = len(self.used)
        i = 0
        while i < size:
            if self.used[i]:
                i += 1
                continue
            j = i
            while j < size and not self.used[j]:
                j += 1
            # split into 4-byte aligned words so compare.py can match them one by one
            k = i
            while k < j:
                e = min(j, (k & ~3) + 4)
                b = m.read(base + k, e - k)
                out[f'{k:#05x}'] = None if b is None else b.hex()
                k = e
            i = j
        return out


def inv(c, a, cov=None, off=0):
    """inventory / convoy entry (Inv, 0x28 bytes)"""
    m = c.m
    if cov:
        cov(off, INV_SIZE)
    iid = c.idstr(a, 'IID_')
    if iid is None:
        return None
    name = m.read(a + 6, 0x18)
    name = name[:name.find(b'\0')].decode('ascii', 'replace') if name and b'\0' in name else (name.hex() if name else None)
    return {
        'iid': iid,
        'uses': m.u8(a + 4),
        'flags': m.u8(a + 5),
        'forge_name': name,
        'forge_bonus': [m.s8(a + 0x1E + i) for i in range(4)],
        'color': (m.read(a + 0x22, 4) or b'').hex(),
        'raw26': (m.read(a + 0x26, 2) or b'').hex(),
    }


def bitset_words(m, a, n):
    """bit-set object: MWCC vtable word, then n 32-bit words (runtime order)"""
    return [m.u32(a + 4 + 4 * i) for i in range(n)]


def unit(c, base):
    m = c.m
    if not m.u32(base + 0xEC):
        return None
    cov = Cover(UNIT_SIZE)
    u = {}

    def f(name, off, kind, n=1):
        cov(off, {'u8': 1, 's8': 1, 'u16': 2, 's16': 2, 'u32': 4, 'f32': 4}[kind] * n)
        rd = getattr(m, kind)
        if n == 1:
            u[name] = rd(base + off)
        else:
            sz = {'u8': 1, 's8': 1, 'u16': 2, 's16': 2, 'u32': 4, 'f32': 4}[kind]
            u[name] = [rd(base + off + i * sz) for i in range(n)]

    # map model / animation state at the start of the record: these two change while the map
    # idles (two Dolphin dumps 3 s apart, prologue turn 1), so compare.py ignores them by default
    f('map_anim_002', 0x002, 'u16')
    f('map_anim_080', 0x080, 'f32')
    # map model world position (x, y, z): interpolated by the map animation, differs by a few
    # hundred ulp between Dolphin and the port after units have moved (1-5, turn 2/3)
    f('map_pos', 0x01C, 'f32', 3)
    # model state word (+0x028, bit 1 flips between two Dolphin dumps of the same idle map) and
    # an animation counter byte (+0x0A8; the rest of that word is compared as raw)
    f('map_model_028', 0x028, 'u32')
    f('map_color_030', 0x030, 'u8', 4)   # model tint RGBA (flash when hit / dying)
    f('map_anim_0a8', 0x0A8, 'u8')
    cov(0xEC, 4); u['pid'] = c.idstr(base + 0xEC, 'PID_')
    cov(0xF0, 4); u['jid'] = c.idstr(base + 0xF0, 'JID_')
    cov(0xF4, 4)
    t = m.u32(base + 0xF4)
    u['force'] = m.u8(t + 8) if m.is_ptr(t) else (None if not t else f'!badptr:{t:#x}')
    cov(0xE4, 4); u['link_e4'] = c.unitref(base + 0xE4)
    cov(0xE8, 4); u['link_e8'] = c.unitref(base + 0xE8)
    cov(0xF8, 4); u['link_f8'] = c.unitref(base + 0xF8)
    f('number', 0xFC, 'u8')
    f('group', 0xFD, 'u8')
    f('level', 0xFE, 's8')
    f('exp', 0xFF, 'u8')
    f('u100', 0x100, 'u8')
    f('u101', 0x101, 'u8')
    f('x', 0x102, 's8')
    f('y', 0x103, 's8')
    f('flags108', 0x108, 'u32')
    # bit 0x4 of this word (u64 flags bit 34) = map model off screen (fn_800F7890 culling): it
    # depends on the camera and the aspect ratio (the port draws 16:9), so it is split off
    u['map_offscreen'] = (u['flags108'] >> 2) & 1
    u['flags108'] &= ~4
    f('flags10C', 0x10C, 'u32')
    f('w110', 0x110, 'u16', 2)
    f('hp', 0x114, 's8')
    f('u115', 0x115, 'u8')
    f('move_bonus', 0x116, 's8')
    f('u117', 0x117, 'u8')
    f('u118', 0x118, 'u8')
    f('stat_gain', 0x119, 's8', 8)
    # skills: 18 x {ptr SkillData (file record, SID at +0), u8, u8, 2 pad}
    sk = []
    for i in range(18):
        a = base + 0x12C + 8 * i
        cov(0x12C + 8 * i, 6)
        sid = c.idstr(a, 'SID_')
        if sid is not None:
            sk.append([sid, m.u8(a + 4), m.u8(a + 5)])
    u['skills'] = sk
    u['items'] = [inv(c, base + 0x1BC + INV_SIZE * i, cov, 0x1BC + INV_SIZE * i) for i in range(7)]
    f('weapon_exp', 0x2D4, 's16', 12)
    cov(0x2EC, 4); cov(0x2F0, 12); u['bits2ec'] = bitset_words(m, base + 0x2EC, 3)
    f('support_pts', 0x300, 'u8', 0x48)
    for o in (0x348, 0x358, 0x368):
        cov(o, 4); cov(o + 4, 12); u[f'bits{o:x}'] = bitset_words(m, base + o, 3)
    f('b378', 0x378, 'u8', 2)
    f('h37a', 0x37A, 'u16', 3)
    f('b380', 0x380, 's8')
    f('battle_stats', 0x382, 'u16', 6)
    f('battle_stats_b', 0x38E, 'u8', 2)
    f('ai_390', 0x390, 'u8', 4)
    for o in (0x394, 0x398, 0x39C, 0x3A0, 0x3A4, 0x3AC):
        cov(o, 4)
        p = m.u32(base + o)
        u[f'ptr{o:x}'] = None if not p else ('ptr' if m.is_ptr(p) else f'{p:#x}')
    f('ai_3a8', 0x3A8, 'u8')
    f('ai_cnt', 0x3B0, 'u8', 4)
    f('ai_3b4', 0x3B4, 'u32')
    f('ai_3b8', 0x3B8, 'u16')
    f('ai_3ba', 0x3BA, 'u8', 3)
    f('w3c4', 0x3C4, 'u32')
    f('b3c8', 0x3C8, 'u8')
    f('b3d0', 0x3D0, 'u8')
    u['raw'] = cov.raw(m, base)
    return u


def gamestate(c, g):
    m = c.m
    cov = Cover(0x988)
    s = {}

    def f(name, off, kind, n=1):
        sz = {'u8': 1, 's8': 1, 'u16': 2, 's16': 2, 'u32': 4, 'f32': 4, 'u64': 8}[kind]
        cov(off, sz * n)
        rd = getattr(m, kind)
        s[name] = rd(g + off) if n == 1 else [rd(g + off + i * sz) for i in range(n)]

    f('h00', 0x00, 'u16', 8)
    f('chapter', 0x10, 'u8')
    f('phase_side', 0x11, 'u8')
    f('turn', 0x12, 'u16')
    f('b14', 0x14, 'u8', 4)
    f('gold', 0x18, 'u32', 3)
    f('bonus_exp', 0x24, 'f32', 3)
    cov(0x30, 0x24); s['str30'] = (m.read(g + 0x30, 0x24) or b'').hex()
    cov(0x54, 0x3C); s['raw54'] = (m.read(g + 0x54, 0x3C) or b'').hex()
    f('b90', 0x90, 'u8', 3)
    f('h94', 0x94, 'u16', 3)
    f('b9c', 0x9C, 'u8', 4)
    f('play_time', 0xA0, 'u64')
    f('chapter_time', 0xA8, 'u64')
    f('gold_gained', 0xB0, 'u32')
    f('gold_spent', 0xB4, 'u32')
    f('hb8', 0xB8, 'u16', 2)
    f('score', 0xBC, 'u32')
    f('defeated_chapter', 0xC0, 'u16', 4)
    f('defeated_total', 0xC8, 'u32', 4)
    # bit-set objects: vtable at +0xD8 / +0xEC / +0x100 (fn_80063BB8 stores lbl_8037F7E0 /
    # lbl_8037F7F0 there), then the words; +0xD4, +0xE8, +0xFC are plain fields (raw)
    cov(0xD8, 16); s['bits_d8'] = bitset_words(m, g + 0xD8, 3)
    cov(0xEC, 16); s['bits_ec'] = bitset_words(m, g + 0xEC, 3)
    cov(0x100, 0x34); s['bits_100'] = bitset_words(m, g + 0x100, 12)
    # +0x134 and +0x13C: unit pointers (set in later chapters, e.g. Endgame), compared as unit
    # numbers; +0x138 and +0x140 bytes
    cov(0x134, 4); s['unit_134'] = c.unitref(g + 0x134)
    f('b138', 0x138, 'u8')
    cov(0x13C, 4); s['unit_13c'] = c.unitref(g + 0x13C)
    f('b140', 0x140, 'u8')
    cov(0x544, 16); s['bits_544'] = (m.read(g + 0x544, 16) or b'').hex()
    hist = []
    for i in range(60):
        a = g + 0x554 + 0x10 * i
        cov(0x554 + 0x10 * i, 0x10)
        r = [m.u8(a), m.u8(a + 1), m.u16(a + 2), m.u32(a + 4), m.s16(a + 8), m.s16(a + 10), m.u32(a + 12)]
        if any(r):
            hist.append([i] + r)
    s['history'] = hist
    cov(0x914, 0x18); s['raw914'] = (m.read(g + 0x914, 0x18) or b'').hex()
    f('cursor', 0x934, 'f32', 2)
    n = m.u8(g + 0x954)
    cov(0x954, 1 + 2 * min(n or 0, 25))
    s['pairs954'] = [[m.u8(g + 0x955 + 2 * i), m.u8(g + 0x956 + 2 * i)] for i in range(min(n or 0, 25))]
    s['raw'] = cov.raw(m, g)
    return s


def extract(m):
    c = Ctx(m)
    r = m.roots
    out = {'meta': {k: v for k, v in m.meta.items() if k not in ('regions', 'sparse')}}
    out['meta']['endian'] = m.endian
    out['meta']['roots'] = {k: hex(v) if isinstance(v, int) else v for k, v in r.items()}
    if r.get('gamestate'):
        out['gamestate'] = gamestate(c, r['gamestate'])
    units = {}
    ut = r.get('unit_table')
    if ut and m.is_ptr(ut):
        for i in range(UNIT_COUNT):
            u = unit(c, ut + UNIT_SIZE * i)
            if u is not None:
                units[str(i + 1)] = u
    out['units'] = units
    if r.get('convoy'):
        out['convoy'] = {str(i): e for i in range(300)
                         if (e := inv(c, r['convoy'] + INV_SIZE * i)) is not None}
    if r.get('convoy_wait'):
        # lbl_803E9000 (0x288 bytes): u32 count (16), pointer to the entries, then 16 Inv
        out['convoy_wait'] = {str(i): e for i in range(16)
                              if (e := inv(c, r['convoy_wait'] + 8 + INV_SIZE * i)) is not None}
    if r.get('fgpt'):
        out['fgpt'] = [m.s16(r['fgpt'] + 2 * i) for i in range(6)]
    if r.get('map_phase'):
        out['map_phase'] = m.u8(r['map_phase'])
    if r.get('rng'):   # lbl_804CB5D0: the game's random generator, 3 x u16 (rD fn_80089AA8.cpp)
        out['rng'] = [m.u16(r['rng'] + 2 * i) for i in range(3)]
    if r.get('mind'):
        cov = Cover(0x130)
        out['mind'] = cov.raw(m, r['mind'])
    out['notes'] = c.notes
    return out
