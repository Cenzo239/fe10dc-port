#!/usr/bin/env python3
"""Unpack a Wii SD save export (data.bin, as written by Data Management or Dolphin's export)
into a playtest save template: OUT/banner.bin + every file of the save (e.g. FE10_US.dat).

Layout (same as Dolphin Source/Core/Core/WiiSave.cpp):
  0x0000  header, 0xF0C0 bytes, AES-128-CBC with the SD key/IV:
          u64 title id, u32 banner size, u8 perms, u8 unk, u8 md5[16], u16 unk, banner...
  0xF0C0  Bk header, 0x80 bytes, plain: u32 0x70, u32 'Bk'0001, u32 ngid, u32 file count,
          u32 files size, ..., u64 title id at 0x60
  0xF140  per file: 0x80-byte header (u32 0x03ADF17E, u32 size, u8 perms, u8 attr, u8 type
          (1 file, 2 dir), char name[0x45], u8 iv[16] at 0x50), then the data padded to 0x40,
          AES-128-CBC with the SD key and the header's IV.
AES runs through the openssl command line tool (no Python crypto module needed).
The Wii SD key and IV belong to Nintendo and are not part of this project: pass them as
environment variables FE10_WII_SD_KEY / FE10_WII_SD_IV (32 hex digits each).

Usage: FE10_WII_SD_KEY=... FE10_WII_SD_IV=... tools/formats/wiisave.py data.bin OUT_DIR
"""
import os, struct, subprocess, sys

SD_KEY = os.environ.get('FE10_WII_SD_KEY', '').replace(' ', '').lower()
SD_IV = os.environ.get('FE10_WII_SD_IV', '').replace(' ', '').lower()
FILE_MAGIC = 0x03ADF17E


def aes_dec(data, iv_hex):
    p = subprocess.run(['openssl', 'enc', '-d', '-aes-128-cbc', '-nopad', '-K', SD_KEY, '-iv', iv_hex],
                       input=data, capture_output=True, check=True)
    return p.stdout


def unpack(path, out):
    if len(SD_KEY) != 32 or len(SD_IV) != 32:
        sys.exit('set FE10_WII_SD_KEY and FE10_WII_SD_IV (the Wii SD key/IV, 32 hex digits each; not included)')
    d = open(path, 'rb').read()
    hdr = aes_dec(d[:0xF0C0], SD_IV)
    tid, bsize = struct.unpack('>QI', hdr[:12])
    print('title id %016X (%s), banner 0x%X bytes' % (tid, tid.to_bytes(8, 'big')[4:].decode('ascii', 'replace'), bsize))
    bk = d[0xF0C0:0xF140]
    if bk[4:8] != b'Bk\x00\x01':
        sys.exit('not a Wii save export (Bk header missing)')
    nfiles, fsize = struct.unpack('>II', bk[12:20])
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, 'banner.bin'), 'wb').write(hdr[0x20:0x20 + bsize])
    pos = 0xF140
    for _ in range(nfiles):
        fh = d[pos:pos + 0x80]
        magic, size, perm, attr, typ = struct.unpack('>IIBBB', fh[:11])
        if magic != FILE_MAGIC:
            sys.exit('bad file header at 0x%X' % pos)
        name = fh[11:0x50].split(b'\0')[0].decode('ascii')
        iv = fh[0x50:0x60].hex()
        pos += 0x80
        if typ == 2:
            os.makedirs(os.path.join(out, name), exist_ok=True)
            print('dir  %s' % name)
            continue
        padded = (size + 0x3F) & ~0x3F
        data = aes_dec(d[pos:pos + padded], iv)[:size]
        pos += padded
        dst = os.path.join(out, name)
        os.makedirs(os.path.dirname(dst) or out, exist_ok=True)
        open(dst, 'wb').write(data)
        print('file %s 0x%X bytes' % (name, size))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    unpack(sys.argv[1], sys.argv[2])
