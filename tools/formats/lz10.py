"""Nintendo LZ10 ("LZ77 type 0x10") decompressor used by FE10 *.cms / *.cmp files.

lz10_fast.c does the same in C, along with the mod builder's other slow loops: a package has the
library next to this file, a source checkout builds it into build/mods on first use. Without it
(no compiler, FE10_FAST=0) everything runs in Python, with the same result.

Header: u8 0x10, u24 little-endian decompressed size. Then groups of one flag
byte (MSB first) followed by 8 tokens: bit 0 -> literal byte, bit 1 -> 2-byte
back-reference: length = (b0 >> 4) + 3, distance = ((b0 & 0xF) << 8 | b1) + 1.
If the u24 size is 0, a u32 LE size follows (not seen in FE10, supported anyway).
"""
import ctypes
import os
import subprocess
import sys

_fast = None


def _find_lib():
    here = os.path.dirname(os.path.abspath(__file__))
    name = "fast.dll" if sys.platform == "win32" else "libfast.dylib" if sys.platform == "darwin" else "libfast.so"
    # a package never compiles: on a Mac without the developer tools `cc` opens an install dialog
    out = os.path.join(here, name)
    if os.path.exists(out):
        return out
    root = os.path.dirname(os.path.dirname(here))
    src = [os.path.join(here, n) for n in ("lz10_fast.c", "mathfast.c")]
    if not all(map(os.path.exists, src)):
        return None
    out = os.path.join(root, "build", "mods", name)
    if not os.path.exists(out) or os.path.getmtime(out) < max(map(os.path.getmtime, src)):
        if sys.platform == "darwin" and subprocess.run(["/usr/bin/xcode-select", "-p"], capture_output=True).returncode:
            return None
        os.makedirs(os.path.dirname(out), exist_ok=True)
        tmp = "%s.%d" % (out, os.getpid())     # several processes may come here at once
        try:
            subprocess.check_call([os.environ.get("CC", "clang" if sys.platform == "win32" else "cc"),
                                   *FLAGS, "-o", tmp, src[0]] + ([] if sys.platform == "win32" else ["-lm"]))
            os.replace(tmp, out)
        finally:
            if os.path.exists(tmp):
                os.remove(tmp)
    return out


FLAGS = ["-O2", "-shared", "-fPIC", "-ffp-contract=off"] if sys.platform != "win32" else ["-O2", "-shared", "-ffp-contract=off"]


def fast_lib():
    """the C library, or False"""
    global _fast
    if _fast is None:
        _fast = False
        try:
            path = _find_lib() if os.environ.get("FE10_FAST") != "0" else None
            if path:
                lib = ctypes.CDLL(path)
                ptr, num, flt, size = ctypes.c_void_p, ctypes.c_long, ctypes.c_float, ctypes.c_size_t
                for f, res, args in (
                        ("lz10", num, [ctypes.c_char_p, size, ptr, size]),
                        ("lz10c", num, [ctypes.c_char_p, size, ptr, ctypes.c_int]),
                        ("fe10_blur", None, [ptr, num, num, ptr, num, ptr, ptr, ptr]),
                        ("fe10_level", flt, [ptr, num, flt, flt]),
                        ("fe10_solve", None, [ptr, ptr, num, num, ptr] + [num] * 5
                         + [ptr, ptr, flt, ptr, num, ptr, ptr, ptr, ptr]),
                        ("fe10_cape", num, [num, ptr, ptr, ptr, num] + [ptr] * 6 + [ctypes.c_double] * 3
                         + [num, num, ptr, ptr, ptr, num] + [ptr] * 4),
                        ("fe10_gauss", None, [ptr, num, num, num, ptr, num, ptr, ptr]),
                        ("fe10_resize", num, [ptr] + [num] * 5 + [ctypes.c_int, ptr]),
                        ("fe10_finish", None, [ptr, ptr, num, ptr]),
                        ("fe10_shrink", None, [ptr, num, num, ptr]),
                        ("fe10_grain", None, [ptr, ptr, ptr, num, num, num, ptr, num, ptr])):
                    getattr(lib, f).restype, getattr(lib, f).argtypes = res, args
                _fast = lib
        except Exception:  # noqa: BLE001
            pass
    return _fast


def decompress(data: bytes) -> bytes:
    lib = fast_lib()
    if lib and len(data) >= 8 and data[0] == 0x10:
        data = bytes(data)
        size = data[1] | data[2] << 8 | data[3] << 16 or int.from_bytes(data[4:8], "little")
        buf = ctypes.create_string_buffer(max(size, 1))
        if lib.lz10(data, len(data), buf, size) == size:
            return ctypes.string_at(buf, size)
    return _decompress_py(data)     # (and says what is wrong with the data)


def _decompress_py(data: bytes) -> bytes:
    if not data or data[0] != 0x10:
        raise ValueError("not LZ10 data (first byte %r)" % (data[:1],))
    size = data[1] | data[2] << 8 | data[3] << 16
    pos = 4
    if size == 0:
        size = int.from_bytes(data[4:8], "little")
        pos = 8
    out = bytearray()
    while len(out) < size:
        flags = data[pos]
        pos += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if flags & (0x80 >> bit):
                b0, b1 = data[pos], data[pos + 1]
                pos += 2
                length = (b0 >> 4) + 3
                dist = ((b0 & 0xF) << 8 | b1) + 1
                start = len(out) - dist
                if start < 0:
                    raise ValueError("back-reference before start of output")
                for i in range(length):
                    out.append(out[start + i])
            else:
                out.append(data[pos])
                pos += 1
    return bytes(out[:size])


def compress(data: bytes, chain: int = 24) -> bytes:
    """Greedy LZ10: 3..18 byte matches, distance 1..4096; data below 16 MiB.
    Keeps the packs about as small as the disc's (the literal-only stream is ~2.3x larger)."""
    lib = fast_lib()
    if lib and len(data) >= 3:
        data = bytes(data)
        buf = ctypes.create_string_buffer(len(data) + len(data) // 8 + 16)
        n = lib.lz10c(data, len(data), buf, chain)
        if n > 0:
            return ctypes.string_at(buf, n)
    return _compress_py(data, chain)


def _compress_py(data, chain):
    n = len(data)
    out = bytearray([0x10, n & 0xFF, n >> 8 & 0xFF, n >> 16 & 0xFF])
    heads = {}
    i = 0
    while i < n:
        flag_pos = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if i >= n:
                break
            best_len, best_dist = 0, 0
            if i + 3 <= n:
                key = data[i:i + 3]
                cands = heads.get(key)
                if cands:
                    maxl = min(18, n - i)
                    for j in reversed(cands[-chain:]):
                        dist = i - j
                        if dist > 4096:
                            break
                        l = 3
                        while l < maxl and data[j + l] == data[i + l]:
                            l += 1
                        if l > best_len:
                            best_len, best_dist = l, dist
                            if l == maxl:
                                break
            step = best_len if best_len >= 3 else 1
            for k in range(i, min(i + step, n - 2)):
                heads.setdefault(data[k:k + 3], []).append(k)
            if best_len >= 3:
                flags |= 0x80 >> bit
                v = ((best_len - 3) << 12) | (best_dist - 1)
                out += bytes([v >> 8, v & 0xFF])
                i += best_len
            else:
                out.append(data[i])
                i += 1
        out[flag_pos] = flags
    while len(out) % 4:
        out.append(0)
    return bytes(out)


def is_lz10(data: bytes) -> bool:
    return len(data) >= 4 and data[0] == 0x10


def load(path: str) -> bytes:
    """Read a file, transparently decompressing LZ10 (.cms/.cmp)."""
    with open(path, "rb") as f:
        data = f.read()
    if path.endswith((".cms", ".cmp")) and is_lz10(data):
        return decompress(data)
    return data


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: lz10.py IN.cms OUT")
    with open(sys.argv[1], "rb") as f:
        out = decompress(f.read())
    with open(sys.argv[2], "wb") as f:
        f.write(out)
    print("%d bytes" % len(out))
