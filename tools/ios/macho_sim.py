#!/usr/bin/env python3
"""Retag the Mach-O members of a static library (or object files) from iOS device
(platform 2) to iOS Simulator (platform 7), in place.

  python3 -I tools/ios/macho_sim.py libwebgpu_dawn.a

Used for the prebuilt Dawn package (dawn-ios-arm64), which exists only for devices: the
arm64 code is the same, only LC_BUILD_VERSION's platform differs, so the archive layout,
its symbol table and every offset stay valid. docs/port/IOS.md.
"""
import struct, sys

LC_BUILD_VERSION = 0x32
LC_VERSION_MIN_IPHONEOS = 0x25
FROM, TO = 2, 7


def patch_macho(buf, off, size):
    magic, = struct.unpack_from('<I', buf, off)
    if magic != 0xfeedfacf:
        return 0, 0
    ncmds, = struct.unpack_from('<I', buf, off + 16)
    p = off + 32
    done = bad = 0
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from('<II', buf, p)
        if cmd == LC_BUILD_VERSION:
            plat, = struct.unpack_from('<I', buf, p + 8)
            if plat == FROM:
                struct.pack_into('<I', buf, p + 8, TO)
                done += 1
            elif plat != TO:
                bad += 1
        elif cmd == LC_VERSION_MIN_IPHONEOS:
            bad += 1
        p += cmdsize
    return done, bad


def main():
    for path in sys.argv[1:]:
        buf = bytearray(open(path, 'rb').read())
        done = bad = members = 0
        if buf[:8] == b'!<arch>\n':
            p = 8
            while p + 60 <= len(buf):
                hdr = buf[p:p + 60]
                name = hdr[:16].decode().strip()
                size = int(hdr[48:58].decode().strip())
                data, dsize = p + 60, size
                if name.startswith('#1/'):
                    n = int(name[3:])
                    data += n
                    dsize -= n
                d, b = patch_macho(buf, data, dsize)
                done += d
                bad += b
                members += 1
                p += 60 + size + (size & 1)
        else:
            done, bad = patch_macho(buf, 0, len(buf))
            members = 1
        open(path, 'wb').write(buf)
        print('%s: %d members, %d retagged to iOS Simulator, %d not convertible' % (path, members, done, bad))
        if bad:
            sys.exit(1)


if __name__ == '__main__':
    main()
