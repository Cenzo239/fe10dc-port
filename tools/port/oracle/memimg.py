"""Memory images for the state oracle: Wii (Dolphin) RAM and the native port's game window.

Both are seen as {Wii address: bytes} plus two facts the extractor needs:

  endian  byte order of runtime fields ('big' on the Wii, 'little' in the port). Data the
          port keeps in file form (big-endian on both) is read with explicit big-endian reads.
  roots   addresses of the static objects the extractor starts from (unit table, game
          state, convoy, ...). On the Wii they are the symbol addresses (pointers read from
          their sbss slots); the port writes its own (they may live in the widened region).

Loaders:
  FE10DUMP file           port (port/rvl-extra/statedump.cpp)
  mem1.raw [+ mem2.raw]   Dolphin: Debug > Memory > Dump MRAM / Dump ExRAM (User/Dump/)
  Dolphin save state      .sav / .s01-.s10 (uncompressed or LZ4, State.cpp of Dolphin 2023+)
"""
import json
import os
import re
import struct
from bisect import bisect_right

MEM1 = (0x80000000, 0x01800000)
MEM2 = (0x90000000, 0x04000000)

# Wii symbol addresses (config/RFEE01/symbols.txt)
WII_ROOTS = {
    'gamestate': 0x803CAB38,
    'unit_table': ('ptr', 0x804CB810),
    'forces': ('ptr', 0x804CB814),
    'convoy': 0x803E92A0,
    'convoy_wait': 0x803E9000,
    'fgpt': 0x803E9288,
    'mind': 0x803CA870,
    'map_phase': 0x804CB830,
    'rng': 0x804CB5D0,
}


class MemImage:
    def __init__(self, chunks, endian, roots=None, meta=None):
        self.chunks = sorted(chunks, key=lambda c: c[0])   # [(addr, bytes)]
        self.starts = [a for a, _ in self.chunks]
        self.endian = endian
        self.e = '>' if endian == 'big' else '<'
        self.meta = meta or {}
        self.roots = {}
        for k, v in (roots or {}).items():
            if isinstance(v, tuple) and v[0] == 'ptr':
                self.roots[k] = self.u32(v[1]) or 0
            else:
                self.roots[k] = v

    # -- raw access -------------------------------------------------------------------
    def read(self, addr, n):
        """bytes at addr, or None when any of it is outside the image (missing pages of a
        sparse dump are zero)."""
        if addr is None or addr < 0:
            return None
        i = bisect_right(self.starts, addr) - 1
        if i < 0:
            return self._gap(addr, n)
        a, b = self.chunks[i]
        if addr + n <= a + len(b):
            return b[addr - a:addr - a + n]
        return self._gap(addr, n)

    def _gap(self, addr, n):
        # sparse FE10DUMP: zero pages inside a committed region are left out
        if self.meta.get('sparse') and self.mapped(addr, n):
            out = bytearray(n)
            for a, b in self.chunks:
                lo, hi = max(a, addr), min(a + len(b), addr + n)
                if lo < hi:
                    out[lo - addr:hi - addr] = b[lo - a:hi - a]
            return bytes(out)
        return None

    def mapped(self, addr, n=1):
        for lo, size in self.meta.get('regions', [MEM1, MEM2]):
            if lo <= addr and addr + n <= lo + size:
                return True
        return False

    def is_ptr(self, v):
        return v is not None and v != 0 and self.mapped(v)

    def _un(self, fmt, addr, endian=None):
        e = self.e if endian is None else ('>' if endian == 'big' else '<')
        b = self.read(addr, struct.calcsize(fmt))
        return None if b is None else struct.unpack(e + fmt, b)[0]

    def u8(self, a): return self._un('B', a)
    def s8(self, a): return self._un('b', a)
    def u16(self, a, endian=None): return self._un('H', a, endian)
    def s16(self, a, endian=None): return self._un('h', a, endian)
    def u32(self, a, endian=None): return self._un('I', a, endian)
    def u64(self, a, endian=None): return self._un('Q', a, endian)
    def f32(self, a, endian=None): return self._un('f', a, endian)

    def cstr(self, a, maxlen=64):
        b = self.read(a, maxlen)
        if b is None:
            # near the end of a chunk: shrink
            for n in (32, 16, 8):
                b = self.read(a, n)
                if b is not None:
                    break
        if b is None:
            return None
        z = b.find(b'\0')
        if z < 0:
            return None
        try:
            s = b[:z].decode('ascii')
        except UnicodeDecodeError:
            return None
        return s if s.isprintable() else None


# -- loaders --------------------------------------------------------------------------

def load_fe10dump(path):
    with open(path, 'rb') as f:
        data = f.read()
    if data[:8] != b'FE10DUMP':
        raise ValueError(f'{path}: not an FE10DUMP file')
    ver, mlen = struct.unpack_from('<II', data, 8)
    if ver != 1:
        raise ValueError(f'{path}: FE10DUMP version {ver}')
    meta = json.loads(data[16:16 + mlen])
    pos = 16 + mlen
    chunks = []
    while pos + 8 <= len(data):
        a, n = struct.unpack_from('<II', data, pos)
        pos += 8
        chunks.append((a, data[pos:pos + n]))
        pos += n
    meta['sparse'] = True
    meta['regions'] = [MEM1, (0x84000000, 0x04000000), MEM2]
    meta['file'] = path
    return MemImage(chunks, meta.get('endian', 'little'), meta.get('roots'), meta)


def load_dolphin_raw(mem1, mem2=None):
    chunks = []
    with open(mem1, 'rb') as f:
        chunks.append((MEM1[0], f.read()[:MEM1[1]]))
    if mem2:
        with open(mem2, 'rb') as f:
            chunks.append((MEM2[0], f.read()[:MEM2[1]]))
    meta = {'source': 'dolphin-raw', 'file': mem1, 'regions': [MEM1, MEM2]}
    return MemImage(chunks, 'big', WII_ROOTS, meta)


def lz4_block_decompress(src, out_max):
    """LZ4 block format (no frame); pure Python fallback when the lz4 module is missing."""
    try:
        import lz4.block
        return lz4.block.decompress(src, uncompressed_size=out_max)
    except ImportError:
        pass
    out = bytearray()
    i, n = 0, len(src)
    while i < n:
        tok = src[i]
        i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]
                i += 1
                lit += b
                if b != 255:
                    break
        out += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | src[i + 1] << 8
        i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]
                i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(out) - off
        if off >= ml:
            out += out[start:start + ml]
        else:
            for k in range(ml):
                out.append(out[start + k])
    return bytes(out)


def dolphin_state_payload(path):
    """Decompressed DoState payload of a Dolphin save state (Dolphin State.cpp, header with
    version string and StateExtendedBaseHeader; compression 0 = none, 1 = LZ4 blocks)."""
    with open(path, 'rb') as f:
        data = f.read()
    game_id = data[:6].decode('ascii', 'replace')
    lzo_size = struct.unpack_from('<I', data, 8)[0]
    if lzo_size:
        raise ValueError(f'{path}: old LZO state (Dolphin before 2023); save it again with a '
                         'current Dolphin or use Dump MRAM/ExRAM')
    pos = 24
    cookie, vlen = struct.unpack_from('<II', data, pos)
    pos += 8
    version = data[pos:pos + vlen].decode('ascii', 'replace')
    pos += vlen
    hver, comp, payload_off, usize = struct.unpack_from('<HHIQ', data, pos)
    pos += 16 + payload_off
    info = {'game_id': game_id, 'dolphin': version, 'compression': comp, 'size': usize}
    if comp == 0:
        return data[pos:], info
    if comp != 1:
        raise ValueError(f'{path}: unknown compression type {comp}')
    out = bytearray()
    while len(out) < usize:
        clen = struct.unpack_from('<i', data, pos)[0]
        pos += 4
        if clen <= 0:
            raise ValueError(f'{path}: bad LZ4 block length {clen}')
        out += lz4_block_decompress(data[pos:pos + clen], min(0x7E000000, usize - len(out)))
        pos += clen
    return bytes(out), info


# MemoryManager::DoState: u32 ram_size, u32 l1_size, u8 fake_vmem, u32 fake_vmem_size,
# u8 have_exram, u32 exram_size, then RAM, L1, marker, [fake vmem], marker, EXRAM, marker
_MEMHDR = re.compile(rb'(?:\x00\x00\x80\x01|\x00\x00\x00\x02)\x00\x00\x04\x00[\x00\x01]....\x01\x00\x00\x00\x04',
                     re.DOTALL)


def load_dolphin_state(path):
    payload, info = dolphin_state_payload(path)
    for m in _MEMHDR.finditer(payload):
        p = m.start()
        ram, l1 = struct.unpack_from('<II', payload, p)
        fake = payload[p + 8]
        fake_size = struct.unpack_from('<I', payload, p + 9)[0]
        exram = struct.unpack_from('<I', payload, p + 14)[0]
        q = p + 18
        mem1 = payload[q:q + ram]
        if mem1[:6] != info['game_id'].encode()[:6] and mem1[0x18:0x1C] != b'\x5d\x1c\x9e\xa3':
            continue
        q += ram + l1
        if struct.unpack_from('<I', payload, q)[0] != 0x42:
            continue
        q += 4
        if fake:
            q += fake_size
        q += 4   # marker
        mem2 = payload[q:q + exram]
        meta = {'source': 'dolphin-state', 'file': path, 'regions': [MEM1, MEM2], **info}
        return MemImage([(MEM1[0], mem1[:MEM1[1]]), (MEM2[0], mem2[:MEM2[1]])], 'big', WII_ROOTS, meta)
    raise ValueError(f'{path}: memory block not found in the save state')


def load(paths):
    """One image from the command-line arguments (see module docstring)."""
    if isinstance(paths, str):
        paths = [paths]
    p = paths[0]
    with open(p, 'rb') as f:
        head = f.read(32)
    if head[:8] == b'FE10DUMP':
        return load_fe10dump(p)
    size = os.path.getsize(p)
    if size in (0x01800000, 0x02000000):
        return load_dolphin_raw(p, paths[1] if len(paths) > 1 else None)
    return load_dolphin_state(p)
