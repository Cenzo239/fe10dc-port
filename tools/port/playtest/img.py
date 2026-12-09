"""Tiny image helpers without third-party packages: PPM (P6) read/write, box downscale,
PNG write, difference metrics, contact sheets."""
import struct
import zlib


class Img:
    __slots__ = ("w", "h", "px")  # px: bytes/bytearray RGB, row-major

    def __init__(self, w, h, px):
        self.w, self.h, self.px = w, h, px


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    tok, pos = [], 0
    while len(tok) < 4:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos) + 1
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        tok.append(data[pos:end])
        pos = end
    if tok[0] != b"P6" or tok[3] != b"255":
        raise ValueError(f"{path}: not an 8-bit P6 PPM")
    w, h = int(tok[1]), int(tok[2])
    pos += 1
    return Img(w, h, data[pos:pos + w * h * 3])


def write_ppm(img, path):
    with open(path, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (img.w, img.h))
        f.write(bytes(img.px))


def write_png(img, path):
    raw = bytearray()
    stride = img.w * 3
    for y in range(img.h):
        raw.append(0)
        raw += img.px[y * stride:(y + 1) * stride]

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", img.w, img.h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 6)))
        f.write(chunk(b"IEND", b""))


def downscale(img, f):
    """Box filter by an integer factor (edges cropped)."""
    w, h = img.w // f, img.h // f
    src, stride, n = img.px, img.w * 3, f * f
    out = bytearray(w * h * 3)
    for y in range(h):
        acc = [0] * (w * 3)
        for sy in range(y * f, y * f + f):
            row = src[sy * stride: sy * stride + w * f * 3]
            for x in range(w):
                base = x * f * 3
                seg = row[base: base + f * 3]
                acc[x * 3] += sum(seg[0::3])
                acc[x * 3 + 1] += sum(seg[1::3])
                acc[x * 3 + 2] += sum(seg[2::3])
        o = y * w * 3
        out[o:o + w * 3] = bytes(v // n for v in acc)
    return Img(w, h, out)


def diff(a, b, tol=24, mask=None):
    """(mean abs difference per channel 0..255, fraction of pixels with any channel > tol,
    heat map image: differing pixels red, ignored pixels blue, over a dimmed copy of b).
    mask: optional bytes, one per pixel, nonzero = ignore."""
    if (a.w, a.h) != (b.w, b.h):
        raise ValueError(f"size {a.w}x{a.h} vs {b.w}x{b.h}")
    pa, pb = a.px, b.px
    total, bad, n = 0, 0, 0
    heat = bytearray(len(pb))
    for i in range(0, len(pa), 3):
        g = (pb[i] + pb[i + 1] + pb[i + 2]) // 9
        if mask is not None and mask[i // 3]:
            heat[i], heat[i + 1], heat[i + 2] = g, g, 96 + g
            continue
        n += 1
        d0 = abs(pa[i] - pb[i])
        d1 = abs(pa[i + 1] - pb[i + 1])
        d2 = abs(pa[i + 2] - pb[i + 2])
        total += d0 + d1 + d2
        if d0 > tol or d1 > tol or d2 > tol:
            bad += 1
            heat[i] = 255
        else:
            heat[i] = heat[i + 1] = heat[i + 2] = g
    n = max(n, 1)
    return total / (n * 3), bad / n, Img(a.w, a.h, heat)


def unstable(a, b, tol=24):
    """bytearray mask: 1 where a and b differ by more than tol in any channel"""
    pa, pb = a.px, b.px
    m = bytearray(a.w * a.h)
    for i in range(0, len(pa), 3):
        if abs(pa[i] - pb[i]) > tol or abs(pa[i + 1] - pb[i + 1]) > tol or abs(pa[i + 2] - pb[i + 2]) > tol:
            m[i // 3] = 1
    return m


def dilate(m, w, h, r):
    """square dilation by r pixels"""
    out = bytearray(len(m))
    for y in range(h):
        for x in range(w):
            if m[y * w + x]:
                for yy in range(max(0, y - r), min(h, y + r + 1)):
                    out[yy * w + max(0, x - r): yy * w + min(w, x + r + 1)] = b"\x01" * (min(w, x + r + 1) - max(0, x - r))
    return out


def write_pgm(m, w, h, path):
    with open(path, "wb") as f:
        f.write(b"P5\n%d %d\n255\n" % (w, h))
        f.write(bytes(255 if v else 0 for v in m))


def read_pgm(path):
    data = open(path, "rb").read()
    head = data.split(b"\n", 3)
    w, h = map(int, head[1].split())
    return w, h, bytes(1 if v else 0 for v in head[3][:w * h])


def sheet(imgs, cols, pad=4):
    """Tile equally sized images into one."""
    if not imgs:
        return None
    w, h = imgs[0].w, imgs[0].h
    rows = (len(imgs) + cols - 1) // cols
    W, H = cols * (w + pad) + pad, rows * (h + pad) + pad
    out = bytearray(b"\x40" * (W * H * 3))
    for k, im in enumerate(imgs):
        ox = pad + (k % cols) * (w + pad)
        oy = pad + (k // cols) * (h + pad)
        for y in range(min(h, im.h)):
            s = y * im.w * 3
            d = ((oy + y) * W + ox) * 3
            out[d:d + w * 3] = im.px[s:s + w * 3]
    return Img(W, H, out)
