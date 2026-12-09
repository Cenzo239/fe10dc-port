"""Self test with synthetic memory (no game data): the same game state written once in Wii
layout (big-endian, Dolphin raw dump and Dolphin save state) and once in port layout
(little-endian runtime fields, other heap addresses, FE10DUMP), then planted bugs."""
import json
import os
import struct
import tempfile

import compare as cmp_mod
import extract as ex
import memimg


class Writer:
    def __init__(self, endian, heap):
        self.e = '>' if endian == 'big' else '<'
        self.mem = {}   # base -> bytearray
        self.mem[0x80000000] = bytearray(0x01800000)
        self.mem[0x90000000] = bytearray(0x04000000)
        self.heap = heap
        self.mem[0x80000000][0:6] = b'RFEE01'   # disc header copy at the start of MEM1

    def buf(self, a):
        for b, m in self.mem.items():
            if b <= a < b + len(m):
                return m, a - b
        raise ValueError(hex(a))

    def put(self, a, data):
        m, o = self.buf(a)
        m[o:o + len(data)] = data

    def w(self, fmt, a, v, big=False):
        self.put(a, struct.pack(('>' if big else self.e) + fmt, v))

    def alloc(self, n):
        a = self.heap
        self.heap += (n + 31) & ~31
        return a

    def string(self, s):
        a = self.alloc(len(s) + 1)
        self.put(a, s.encode() + b'\0')
        return a


def build(endian, heap, unit_table_slot=None, mutate=None):
    """the same state; returns (Writer, roots)"""
    w = Writer(endian, heap)
    gs = 0x803CAB38
    roots = {k: v for k, v in memimg.WII_ROOTS.items() if not isinstance(v, tuple)}
    w.w('B', gs + 0x10, 7)
    w.w('H', gs + 0x12, 3)
    w.w('I', gs + 0x18, 5000)
    w.w('f', gs + 0x24, 60.0)
    w.w('I', gs + 0xD8, 0x80000001)
    w.w('I', gs + 0xA0, 123456 if endian == 'big' else 999)   # play time: ignored
    w.w('I', gs + 0x934, struct.unpack('<I', struct.pack('<f', 12.0))[0])
    # FE10Data: persons/jobs/items (runtime structs) and a skill record kept in file form
    def rec(idstr, size=0x50):
        r = w.alloc(size)
        w.w('I', r, w.string(idstr))
        return r
    persons = {p: rec(p, 0xFC) for p in ('PID_MICAIAH', 'PID_EDWARD', 'PID_PUGO')}
    jobs = {j: rec(j, 0x11C) for j in ('JID_LIGHTMAGE', 'JID_MYRMIDON', 'JID_BANDIT')}
    items = {i: rec(i) for i in ('IID_THUNDER', 'IID_VULNERARY', 'IID_IRONSWORD')}
    skill = w.alloc(0x2C)
    w.w('I', skill, w.string('SID_SHADE'), big=True)   # file data: big-endian on both
    team0, team1 = w.alloc(0xC), w.alloc(0xC)
    w.w('B', team1 + 8, 1)
    table = w.alloc(254 * 0x3F0)
    if endian == 'big':
        w.w('I', 0x804CB810, table)
        roots['unit_table'] = ('ptr', 0x804CB810)
    else:
        roots['unit_table'] = table
    roots.pop('forces', None)

    def mkunit(n, pid, jid, team, x, y, hp, flags, its):
        u = table + 0x3F0 * (n - 1)
        w.w('I', u + 0xEC, persons[pid])
        w.w('I', u + 0xF0, jobs[jid])
        w.w('I', u + 0xF4, team)
        w.w('B', u + 0xFC, n)
        w.w('b', u + 0xFE, 1)
        w.w('b', u + 0x102, x)
        w.w('b', u + 0x103, y)
        w.w('I', u + 0x10C, flags)
        w.w('H', u + 0x110, 0x0034)
        w.w('b', u + 0x114, hp)
        for i, (iid, uses, fl) in enumerate(its):
            a = u + 0x1BC + 0x28 * i
            w.w('I', a, items[iid])
            w.w('B', a + 4, uses)
            w.w('B', a + 5, fl)
        w.w('I', u + 0x12C, skill)
        w.w('h', u + 0x2D4, 31)
        w.w('I', u + 0x2F0, 0x00010000)
        w.w('I', u + 0x3D8, 0xDEADBEEF)   # raw word with no named field
        w.w('I', u + 0x3E0, w.alloc(16))  # raw heap pointer
        return u
    mkunit(1, 'PID_MICAIAH', 'JID_LIGHTMAGE', team0, 5, 6, 16, 0x0, [('IID_THUNDER', 45, 0x80), ('IID_VULNERARY', 3, 0)])
    mkunit(2, 'PID_EDWARD', 'JID_MYRMIDON', team0, 6, 6, 18, 0x0, [('IID_IRONSWORD', 40, 0x80)])
    p = mkunit(9, 'PID_PUGO', 'JID_BANDIT', team1, 20, 3, 25, 0x4000, [('IID_IRONSWORD', 46, 0)])
    w.w('I', p + 0xE4, table + 0x3F0)   # link to unit 2
    if mutate:
        mutate(w, table)
    return w, roots


def to_raw(w, d):
    m1, m2 = os.path.join(d, 'mem1.raw'), os.path.join(d, 'mem2.raw')
    with open(m1, 'wb') as f:
        f.write(w.mem[0x80000000])
    with open(m2, 'wb') as f:
        f.write(w.mem[0x90000000])
    return m1, m2


def to_state(w, d, lz4):
    """a Dolphin save state in the 2023+ format (Memory DoState inside other data)"""
    mem1 = bytes(w.mem[0x80000000]) + bytes(0x02000000 - 0x01800000)
    payload = (b'\x11' * 1234 +
               struct.pack('<IIBIBI', 0x02000000, 0x40000, 1, 0x100, 1, 0x04000000) +
               mem1 + bytes(0x40000) + struct.pack('<I', 0x42) + bytes(0x100) + struct.pack('<I', 0x42) +
               bytes(w.mem[0x90000000]) + struct.pack('<I', 0x42) + b'\x22' * 99)
    ver = b'5.0-25000'
    head = b'RFEE01' + bytes(18) + struct.pack('<II', 0xBAADBEEF, len(ver)) + ver
    if lz4:
        import lz4.block
        body = bytearray()
        step = 0x7E000000 // 64
        for i in range(0, len(payload), step):
            c = lz4.block.compress(payload[i:i + step], store_size=False)
            body += struct.pack('<i', len(c)) + c
        head += struct.pack('<HHIQ', 1, 1, 0, len(payload))
    else:
        body = payload
        head += struct.pack('<HHIQ', 1, 0, 0, len(payload))
    p = os.path.join(d, 'RFEE01.s01')
    with open(p, 'wb') as f:
        f.write(head + body)
    return p


def to_fe10dump(w, roots, d, name='port.fe10dump'):
    p = os.path.join(d, name)
    meta = json.dumps({'source': 'port', 'endian': 'little', 'frame': 1, 'label': 'selftest', 'roots': roots}).encode()
    with open(p, 'wb') as f:
        f.write(b'FE10DUMP' + struct.pack('<II', 1, len(meta)) + meta)
        for base, m in w.mem.items():
            for a in range(0, len(m), 0x10000):
                blk = m[a:a + 0x10000]
                if any(blk):
                    f.write(struct.pack('<II', base + a, len(blk)) + blk)
    return p


def check(name, cond, detail=''):
    print(('ok   ' if cond else 'FAIL ') + name + (f': {detail}' if detail and not cond else ''))
    return cond


def run():
    ok = True
    with tempfile.TemporaryDirectory() as d:
        wii, wroots = build('big', 0x90100000)
        port, proots = build('little', 0x90A00000)   # other heap addresses
        m1, m2 = to_raw(wii, d)
        ref = ex.extract(memimg.load([m1, m2]))
        dump = to_fe10dump(port, proots, d)
        oth = ex.extract(memimg.load(dump))
        ok &= check('units found', sorted(ref['units']) == ['1', '2', '9'], ref['units'].keys())
        ok &= check('ids resolved', ref['units']['9']['pid'] == 'PID_PUGO' and
                    ref['units']['1']['items'][0]['iid'] == 'IID_THUNDER' and
                    ref['units']['1']['skills'] == [['SID_SHADE', 0, 0]], ref['units']['1'])
        ok &= check('unit link', ref['units']['9']['link_e4'] == 2)
        res = cmp_mod.compare(ref, oth)
        ok &= check('same state, other byte order and heap: no differences', not res.diffs, res.diffs[:5])
        ok &= check('raw words matched (swap4 + ptr)', res.raw_stats.get('swap4', 0) >= 3 and
                    res.raw_stats.get('ptr', 0) >= 3, res.raw_stats)

        # planted bugs in the port image
        def hidden_bit(w, t):   # a flag bit the port sets wrongly (Pugo hidden bit)
            w.w('I', t + 0x3F0 * 8 + 0x10C, 0x4000 | 0x10)
        def bitfield_order(w, t):   # Inv flags with MWCC vs clang bit order (0x80 -> 0x01)
            w.w('B', t + 0x1BC + 5, 0x01)
        def word_order(w, t):   # u16 pair at +0x110 swapped (two-halfword struct read as u32)
            w.w('H', t + 0x110, 0)
            w.w('H', t + 0x112, 0x0034)
        def raw_byte(w, t):     # a byte nobody has named yet
            w.w('B', t + 0x3E8, 7)
        for fn, want in ((hidden_bit, 'units.9.flags10C'), (bitfield_order, 'units.1.items[0].flags'),
                         (word_order, 'units.1.w110'), (raw_byte, 'units.1.raw[0x3e8]')):
            bad, broots = build('little', 0x90A00000, mutate=fn)
            st = ex.extract(memimg.load(to_fe10dump(bad, broots, d, 'bad.fe10dump')))
            r = cmp_mod.compare(ref, st)
            ok &= check(f'planted bug {fn.__name__} found at {want}', [p for p, _, _ in r.diffs] == [want],
                        r.diffs)

        # Dolphin save states
        st0 = ex.extract(memimg.load(to_state(wii, d, lz4=False)))
        ok &= check('save state (uncompressed) = raw dump', not cmp_mod.compare(ref, st0).diffs)
        try:
            import lz4.block  # noqa: F401
            have = True
        except ImportError:
            have = False
        if have:
            sp = to_state(wii, d, lz4=True)
            st1 = ex.extract(memimg.load(sp))
            ok &= check('save state (LZ4) = raw dump', not cmp_mod.compare(ref, st1).diffs)
            import lz4.block
            sample = bytes(range(256)) * 50 + b'abcabcabcabc' * 300 + bytes(5000)
            c = lz4.block.compress(sample, store_size=False)
            import importlib
            import sys
            saved = sys.modules.pop('lz4.block'), sys.modules.pop('lz4')
            sys.modules['lz4'] = None
            try:
                importlib.reload(memimg)
                ok &= check('pure Python LZ4 decoder', memimg.lz4_block_decompress(c, len(sample)) == sample)
            finally:
                del sys.modules['lz4']
                sys.modules['lz4.block'], sys.modules['lz4'] = saved
                importlib.reload(memimg)
        else:
            print('skip LZ4 save state test (pip install lz4)')
    print('selftest', 'passed' if ok else 'FAILED')
    return 0 if ok else 1
