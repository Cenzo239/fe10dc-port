"""Sharp words that are painted on a picture (a strip of parchment, a bar, a glow): used by build_text_labels.py.

painted.json says which word stands where in which font (measured with fit_painted.py). For each word:
  1. the surface under it is closed: shade from around the word, grain of the picture from beside it, or taken
     from the same surface without a word where the disc has one ("clean"),
  2. glow, light edge and shadow are measured on the original (how much of each explains the pixels around the
     letters) and made again from the new letters,
  3. the letters come from the font, in the colours of the original. "trace" words are too special for a font:
     the outline of the original's own letters is followed instead.
The base is the player's own picture enlarged, or the picture of an HD pack (build_text_labels.py --pack).
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "formats"))
from lz10 import fast_lib  # noqa: E402

K = 8
LUM = np.array([.299, .587, .114], "f4")
FAST = fast_lib()                                       # the same in C (lz10_fast.c), or False
HOW = {Image.BOX: 0, Image.BILINEAR: 1, Image.BICUBIC: 2}


def whole(a):
    """a's floats one after the other in memory, for the C functions"""
    return np.ascontiguousarray(a, "f4")


def blur(a, s):
    """gaussian over the first two axes"""
    r = int(3 * s + 1)
    k = np.exp(-np.arange(-r, r + 1) ** 2 / (2 * s * s)).astype("f4")
    k /= k.sum()
    a = np.asarray(a, "f4")
    h, w = a.shape[:2]
    if FAST and a.size:
        a, out, c = whole(a), np.empty(a.shape, "f4"), a[0, 0].size
        line = np.empty((w + 2 * r) * c, "f4")
        FAST.fe10_gauss(a.ctypes.data, h, w, c, k.ctypes.data, r, line.ctypes.data, out.ctypes.data)
        return out
    some = max(1, 60000 // max(1, a[0].size))           # rows at a time: what is worked on stays in the processor's cache
    for ax in (0, 1):
        out = np.zeros_like(a)
        for y in range(0, h, some):
            o = out[y:y + some]
            if ax == 0:
                p = a[np.clip(np.arange(y - r, y + len(o) + r), 0, h - 1)]
            else:
                p = np.take(a[y:y + some], np.clip(np.arange(-r, w + r), 0, w - 1), 1)
            t = np.empty_like(o)
            for i, f in enumerate(k):
                np.multiply(p[i:i + len(o)] if ax == 0 else p[:, i:i + w], f, out=t)
                o += t
        a = out
    return a


def soft(a, s):
    """blur for large s: on a smaller copy"""
    f = max(1, int(s // 3))
    h, w = a.shape[:2]
    if f == 1 or min(h, w) < 4 * f:
        return blur(a, s)
    return resize(blur(resize(a, w // f, h // f, Image.BOX), s / f), w, h, Image.BILINEAR)


def resize(a, w, h, how=Image.BICUBIC):
    a = np.asarray(a, "f4")
    if a.shape[:2] == (h, w):
        return a
    if SAME and how in HOW:
        out = np.empty((h, w) + a.shape[2:], "f4")
        a = whole(a)
        if FAST.fe10_resize(a.ctypes.data, *a.shape[:2], a[0, 0].size, h, w, HOW[how], out.ctypes.data) == 0:
            return out
    return resize_pil(a, w, h, how)


def resize_pil(a, w, h, how):
    if a.ndim == 2:
        return np.asarray(Image.fromarray(a).resize((w, h), how))
    out = np.empty((h, w, a.shape[2]), "f4")
    for i in range(a.shape[2]):
        out[..., i] = np.asarray(Image.fromarray(a[..., i]).resize((w, h), how))
    return out


def same():
    """does the C function give the bits of this Pillow?"""
    r = np.random.default_rng(1)
    for h, w, sizes in ((37, 41, ((296, 328), (19, 21), (9, 41), (37, 90), (5, 300), (300, 5))),
                        (90, 40, ((45, 20), (30, 13), (10, 1), (11, 5))), (44, 90, ((22, 45), (24, 80), (24, 79), (24, 81)))):
        a = r.uniform(-300, 300, (h, w, 4)).astype("f4")
        for H, W in sizes:
            for how in HOW:
                out = np.empty((H, W, 4), "f4")
                if FAST.fe10_resize(a.ctypes.data, h, w, 4, H, W, HOW[how], out.ctypes.data) or (out != resize_pil(a, W, H, how)).any():
                    return False
    return True


SAME = bool(FAST) and same()


def parts(a):
    """a few rows at a time: large pictures without large copies in between, and faster"""
    return (slice(y, y + 16) for y in range(0, len(a), 16))


def cells(a):
    return a.reshape(a.shape[0] // K, K, a.shape[1] // K, K, *a.shape[2:]).mean((1, 3))


def up(a):
    return resize(a, a.shape[1] * K, a.shape[0] * K)


def shift(a, dx, dy):
    h, w = a.shape[:2]
    return a[np.clip(np.arange(h) - dy, 0, h - 1)][:, np.clip(np.arange(w) - dx, 0, w - 1)]


def grow(m, r):
    """m (0..1) made larger by r pixels"""
    if r < 1:
        return m
    a = (np.clip(m, 0, 1) * 255).astype("u1")
    for _ in (0, 1):                                    # the largest of 2r + 1 in a column, then in a row
        n = len(a)
        a = np.pad(a, ((r, r), (0, 0)))
        have = 1
        while have < 2 * r + 1:
            step = min(have, 2 * r + 1 - have)
            a = np.maximum(a[:-step], a[step:])
            have += step
        a = np.ascontiguousarray(a[:n].T)
    return a.astype("f4") / 255


def shade(im, ok):
    """the picture where ok, and a smooth surface through it elsewhere (coarse to fine)"""
    h, w = ok.shape
    if min(h, w) <= 2 or ok.min() > 0:
        return np.divide((im * ok[..., None]).sum((0, 1)), max(ok.sum(), 1e-6)) * np.ones_like(im) if ok.min() <= 0 else im
    H, W = (h + 1) // 2, (w + 1) // 2
    o = resize(ok, W, H, Image.BOX)
    s = resize(im * ok[..., None], W, H, Image.BOX) / np.maximum(o, 1e-6)[..., None]
    low = resize(shade(s, np.minimum(o * 4, 1) * (o > 1e-4)), w, h, Image.BILINEAR)
    return im * ok[..., None] + low * (1 - ok[..., None])


def close(im, hole, rough=1., page=0):
    """im (h, w, 4) with the hole (0..1) closed; k pixels per original pixel come from the caller's sizes.
    page: a sheet with dark edges: its surface goes on behind the word, the edges and what lies around it do not"""
    solid = (hole < .02).astype("f4")
    if solid.min() > 0:
        return im
    ok = solid
    if page:
        v = im[..., :3] @ LUM
        ring = (grow(hole, 16) > .5) & (solid > .5)
        ok = solid * (np.abs(v - np.median(v[ring])) < page) if ring.any() else solid
    low = shade(im, ok)
    for _ in range(3):                                  # the steps of the coarse levels smoothed away
        low = soft(low, 6)
        for q in parts(low):
            low[q] = im[q] * ok[q][..., None] + low[q] * (1 - ok[q][..., None])
    s = 10
    fine, there = soft(im * solid[..., None], s), soft(solid, s)
    for q in parts(fine):
        fine[q] = (im[q] - fine[q] / np.maximum(there[q], 1e-3)[..., None]) * solid[q][..., None]
    acc = np.zeros_like(im)
    h, w = solid.shape
    lim = 2.2 * np.sqrt((fine ** 2).sum((0, 1)) / max(solid.sum(), 1))
    line = np.empty(solid.shape, "f4")
    for q in parts(fine):
        line[q] = (np.abs(fine[q]) > lim * 1.6).any(-1)
    # not from the edge of the hole, and grain only: the lines of a damask, a crack or a border stay out
    inner = np.maximum(grow(1 - solid, 6), grow(line, 3)) < .5
    order = []
    for n in range(1, 40):
        for dy in (0, h // 9, -h // 9, h // 5, -h // 5):
            order += [(n * w // 41 + 11, dy), (-n * w // 41 - 7, dy)]
    order.sort(key=lambda d: abs(d[0]) + 3 * abs(d[1]))
    if FAST:
        at, fine, solid = np.array(order, "i4"), whole(fine), whole(solid)
        FAST.fe10_grain(solid.ctypes.data, inner.ctypes.data, fine.ctypes.data, h, w, fine.shape[2], at.ctypes.data, len(at), acc.ctypes.data)
        order = []
    ny, nx = np.nonzero(solid < .5) if order else ([], [])      # what still has no grain
    for dx, dy in order:
        if not len(ny):
            break
        sy, sx = ny - dy, nx - dx
        g = (sy >= 0) & (sy < h) & (sx >= 0) & (sx < w)
        g[g] = inner[sy[g], sx[g]]
        acc[ny[g], nx[g]] = fine[sy[g], sx[g]]
        ny, nx = ny[~g], nx[~g]
    del fine
    edge = blur(hole, 2)
    for q in parts(acc):
        e = np.maximum(np.clip(edge[q] * 1.6, 0, 1)[..., None], 1 - solid[q][..., None])
        acc[q] = im[q] * (1 - e) + (low[q] + np.clip(acc[q], -lim, lim) * rough) * e
    return acc


def outline(im, box, how):
    """the original's own letters: their outline at 8x, with sharp corners"""
    x0, y0, x1, y1 = box
    a = im[..., 3] / 255 if how.get("by", "alpha") == "alpha" else im[..., :3] @ LUM / 255
    lo, hi = how["range"]
    m = np.zeros_like(a)
    m[y0:y1, x0:x1] = np.clip((a[y0:y1, x0:x1] - lo) / (hi - lo), 0, 1)
    s, edge = how.get("smooth", 2.6), how.get("edge", .1)
    u = up(m)
    cut = lambda v: np.clip((v - .5) / edge / 2 + .5, 0, 1)
    for _ in range(how.get("rounds", 6)):               # the outline is moved until its mean is the original
        u = u + .55 * blur(up(m - cells(cut(blur(u, s)))), s)
    return cut(blur(u, s))


def cells4(a):
    return resize(a, a.shape[1] // K, a.shape[0] // K, Image.BOX).reshape(a.shape[0] // K, a.shape[1] // K, -1)


def colours(im, bg, g1, lab, pic=None):
    """what the letters are painted with, premultiplied: one colour, one per row, or the picture's own"""
    h, w = g1.shape
    if lab.get("own") == "picture":                     # the picture as it is, its own rim included
        m = np.clip((pic[..., 3:] - 40) / 60, 0, 1)
        far = resize(soft(cells4(pic * m), 1.5) / np.maximum(soft(cells4(m)[..., 0], 1.5), 1e-3)[..., None], w * K, h * K)
        c = np.where(m > 0, pic * 255 / np.maximum(pic[..., 3:], 40), 0) * m + far * 255 / np.maximum(far[..., 3:], 40) * (1 - m)
        return np.dstack([c[..., :3], np.full(m.shape[:2], 255, "f4")]).clip(0, 255)
    if lab.get("own"):                                  # metal: the picture itself, pulled over the edge
        q = np.clip((g1 - .6) / .4, 0, 1)[..., None]
        s = lab["own"]
        d = blur(q, s)
        c = blur(im * q, s) / np.maximum(d, 1e-3)
        far = soft(im * q, 8) / np.maximum(soft(q, 8), 1e-4)
        t = np.clip(d * 6, 0, 1)
        return up(c * t + far * (1 - t))
    sure = g1 >= max(.45, np.quantile(g1[g1 > .3], .62))
    px = im[sure]
    v = px[:, :3] @ LUM
    ref = bg[sure][:, :3] @ LUM
    q = np.quantile(v, .3 if v.mean() < ref.mean() else .7)
    one = np.median(px[(v <= q) if v.mean() < ref.mean() else (v >= q)], 0)
    if lab.get("mid"):
        one = np.median(px, 0)
    if not lab.get("rows"):
        return np.broadcast_to(one, (h * K, w * K, 4))
    num, den = np.zeros((h, 4), "f4"), np.zeros(h, "f4")
    for y in range(h):
        on = g1[y] > .72
        if on.any():
            c = np.median(im[y][on], 0)
            t = np.clip(abs(c[:3] @ LUM - ref.mean()) / max(abs(one[:3] @ LUM - ref.mean()), 1), 0, 1) ** 4
            num[y], den[y] = c * on.sum() * t, on.sum() * t         # a row of thin strokes says little
    s = lab["rows"]
    num, den = blur(num[:, None], s)[:, 0], blur(den[:, None], s)[:, 0]
    r = np.where(den[:, None] > .05, num / np.maximum(den, 1e-6)[:, None], one)
    y8 = (np.arange(h * K) + .5) / K - .5
    r = np.stack([np.interp(y8, np.arange(h), r[:, i]) for i in range(4)], 1)
    return np.broadcast_to(r[:, None], (h * K, w * K, 4))


def around(g, lab):
    """what may lie around letters, at 8x: a light or dark edge on two sides, a narrow and a wide glow"""
    out = []
    if not lab.get("no_edge"):
        out += [blur(shift(g, 8, 8), 3), blur(shift(g, -6, -6), 3)]
    if lab.get("drop"):
        out += [shift(g, round(lab["drop"][0] * K), round(lab["drop"][1] * K))]
    for s in lab.get("glow", (1., 2.6)):
        out.append(np.minimum(soft(g, s * K) * (1 + s), 1))
    return out


def surface(b, hole, area):
    """b (premultiplied, 8x) with everything inside `area` (x0, y0, x1, y1 at 8x) as its surroundings are: the wide
    glow painted around old words goes too. The grain comes from between the words. hole: the old letters, 0..1"""
    h, w = hole.shape
    lim = np.zeros((h, w), "f4")
    lim[area[1]:area[3], area[0]:area[2]] = 1
    low = shade(b, 1 - lim)
    for _ in range(4):
        low = b * (1 - lim[..., None]) + soft(low, 5 * K) * lim[..., None]
    free = (hole < .02).astype("f4")
    s = 1.5 * K
    fine = b - soft(b * free[..., None], s) / np.maximum(soft(free, s), 1e-3)[..., None]
    out, have = fine * free[..., None], free.copy()
    cols = np.nonzero((free < .5).any(0))[0]            # the letters' own place: grain from beside them, else from above or below
    beside = [(-cols[0] + 2 * K, 0), (w - cols[-1] - 2 * K, 0)] * 3 if len(cols) else []
    for dx, dy in beside + [(0, d * K * n) for n in range(1, 40) for d in (1, -1)]:
        need = have < .5
        if not need.any():
            break
        yy, xx = np.nonzero(need)
        sy, sx = yy + dy, xx + dx
        g = (sy >= 0) & (sy < h) & (sx >= 0) & (sx < w)
        yy, xx, sy, sx = yy[g], xx[g], sy[g], sx[g]
        g = have[sy, sx] > .5
        out[yy[g], xx[g]], have[yy[g], xx[g]] = out[sy[g], sx[g]], 1
    lims = 2.5 * np.sqrt((out ** 2).mean((0, 1)))
    e = np.clip(blur(lim, K) * 2 - 1, 0, 1)[..., None]
    return b * (1 - e) + (low + np.clip(out, -lims, lims)) * e


def paint_set(im, words, lab, pack=None):
    """the words of one window as one set: one colour, no glow or the same shadow for all, on a closed surface.
    lab["set"]: page = the plain surface around the words, area = the part of it that is made new"""
    im, s = np.asarray(im, "f4"), lab["set"]
    words = [(box, q() if callable(q) else q) for box, q in words]
    H, W = im.shape[:2]
    base = im if pack is None else np.asarray(pack, "f4")
    pre = lambda q: q * np.dstack([q[..., 3:] / 255] * 3 + [np.ones_like(q[..., 3:])])
    big = resize(pre(base), W * K, H * K).clip(0, 255)
    x0, y0, x1, y1 = s["page"]
    S1, S8 = (slice(y0, y1), slice(x0, x1)), (slice(y0 * K, y1 * K), slice(x0 * K, x1 * K))
    g = np.max([q for _, q in words], 0)
    old = im[S1][..., :3] @ LUM
    alpha = float(np.median(im[S1][..., 3]))
    ink = np.float32(s["ink"][:3] + [255]) * (s["ink"][3] if len(s["ink"]) > 3 else alpha) / 255
    near = np.zeros((H, W), "f4")                       # the old letters: what differs most from the surface
    near[s["area"][1]:s["area"][3], s["area"][0]:s["area"][2]] = 1
    v = np.abs(old - np.median(old))
    hole = grow((v > s.get("differs", 24)).astype("f4") * near[S1], 2)
    hole8 = np.maximum(resize(hole, (x1 - x0) * K, (y1 - y0) * K, Image.BILINEAR), grow(np.clip(g[S8], 0, 1), 4))
    a = [(q - o) * K for q, o in zip(s["area"], (x0, y0, x0, y0))]
    b = surface(big[S8], hole8, a)
    if "shadow" in s:                                   # strength, softness and how far it reaches
        k, r, far = s["shadow"]
        d = np.clip(soft(grow(g[S8], round(far * K)), r * K), 0, 1)[..., None] * k
        a = s["ink"][3] if len(s["ink"]) > 3 else alpha
        dark = np.float32([58 * a / 255, 50 * a / 255, 34 * a / 255, a])
        b = b * (1 - d) + dark * d
    b = b * (1 - g[S8][..., None]) + ink * g[S8][..., None]
    b[..., 3] = b[..., 3].clip(0, 255)
    b[..., :3] = np.minimum(b[..., :3].clip(0, 255), b[..., 3:])
    big[S8] = b
    return finish(big)


def finish(big, fill=None):
    """the premultiplied picture as an image; fill: the colour where it is empty. A few rows at a time"""
    out = np.empty(big.shape, "u1")
    if FAST:
        big, fill = whole(big), None if fill is None else whole(fill)
        FAST.fe10_finish(big.ctypes.data, None if fill is None else fill.ctypes.data, big.shape[0] * big.shape[1], out.ctypes.data)
        return Image.fromarray(out, "RGBA")
    for y in range(0, len(big), 16):
        b = big[y:y + 16]
        al = b[..., 3:]
        rgb = np.divide(b[..., :3] * 255, al, out=np.zeros_like(b[..., :3]), where=al > .5)
        if fill is not None:
            t = np.clip(al / 24, 0, 1)
            rgb = rgb * t + fill[y:y + 16] * (1 - t)
        out[y:y + 16, :, :3] = rgb.round().clip(0, 255)
        out[y:y + 16, :, 3:] = al.round().clip(0, 255)
    return Image.fromarray(out, "RGBA")


def paint(im, words, lab, clean=None, pack=None, empty=None):
    """im: the original (h, w, 4) 0..255; words: [(box, letters at 8x or None = traced)]; -> the picture at 8x"""
    if "set" in lab:
        return paint_set(im, words, lab, pack)
    im = np.asarray(im, "f4")
    H, W = im.shape[:2]
    pre = im.copy()
    pre[..., :3] *= pre[..., 3:] / 255
    base = im if pack is None else np.asarray(pack, "f4")
    big = resize(base * np.dstack([base[..., 3:] / 255] * 3 + [np.ones_like(base[..., 3:])]), W * K, H * K)
    np.clip(big, 0, 255, out=big)
    if empty is not None:
        empty = resize(empty * np.dstack([empty[..., 3:] / 255] * 3 + [np.ones_like(empty[..., 3:])]), W * K, H * K).clip(0, 255)
    pad = lab.get("pad", 24)
    for box, g in words:
        if g is None:
            g = outline(im, box, lab["trace"])
        elif callable(g):                               # drawn now: the letters of all words need much memory
            g = g()
        x0, y0, x1, y1 = max(0, box[0] - pad), max(0, box[1] - pad), min(W, box[2] + pad), min(H, box[3] + pad)
        S1, S8 = (slice(y0, y1), slice(x0, x1)), (slice(y0 * K, y1 * K), slice(x0 * K, x1 * K))
        g = g[S8]
        i1, b8, g1 = pre[S1], big[S8], cells(g)
        r = lab.get("reach", 3)
        hole1 = np.clip(grow(np.clip(g1 * 3, 0, 1), r), 0, 1)
        lim = np.zeros_like(hole1)                      # nothing outside the word's box is touched
        lim[box[1] - y0:box[3] - y0, box[0] - x0:box[2] - x0] = 1
        if clean is None and not lab.get("loose") and (g1 > .6).any():
            # the old letters go as well where the new ones do not cover them
            v = i1[..., :3] @ LUM
            d = v - close(np.dstack([v] * 4), np.maximum(hole1, .9 * lim), 0)[..., 0]
            top = np.median(d[(g1 > .6)])
            old = ((d / top if abs(top) > 4 else d * 0) > .3).astype("f4")
            hole1 = np.maximum(hole1, grow(old * lim * (grow(hole1, 6) > .5), 2))
        hole1 *= lim
        hole8 = np.clip(resize(hole1, *b8.shape[1::-1], Image.BILINEAR) * 1.0, 0, 1)
        if lab.get("loose"):
            keep = np.float32([0, 0, 0, bool(lab.get("black"))]) * 255
            c1, c8 = i1 * (1 - lim[..., None]) + lim[..., None] * keep, keep * resize(lim, *b8.shape[1::-1], Image.NEAREST)[..., None] + b8 * (1 - resize(lim, *b8.shape[1::-1], Image.NEAREST)[..., None])
        elif clean is not None:
            q = clean.astype("f4").copy()
            q[..., :3] *= q[..., 3:] / 255
            c1 = q[S1]
            hole1 = np.maximum(hole1, grow((np.abs(i1 - c1).max(-1) > 6) * lim, 1) * lim)
            hole8 = np.clip(resize(hole1, *b8.shape[1::-1], Image.BILINEAR), 0, 1)
            c8 = b8 * (1 - hole8[..., None]) + (up(q[S1]) if empty is None else empty[S8]) * hole8[..., None]
        else:
            inside = np.clip(blur(lim, 1.5) * 2.2 - 1.1, 0, 1) * lim    # fades out at the edge of the box
            h8 = blur(hole8, 6) * np.clip(resize(inside, *b8.shape[1::-1], Image.BILINEAR), 0, 1)
            h8 = np.maximum(h8, np.clip(blur(g, 4) * 3, 0, 1))[..., None]
            c1 = close(i1, hole1, 1., lab.get("page", 0))
            c8 = close(b8, hole8, lab.get("rough", .7), lab.get("page", 0))
            c8 = c8.copy() if c8 is b8 else c8
            for q in parts(c8):
                c8[q] = b8[q] * (1 - h8[q]) + c8[q] * h8[q]
            hole8 = h8[..., 0]
        # what the halo adds: least squares over the pixels beside the letters
        L8 = [b * hole8 for b in around(g, lab)]        # farther out the picture still has its own
        ring = (g1 < .2) & (lim > 0) & (grow(np.clip(g1 * 3, 0, 1), 7) > .5)
        halo = []
        if L8 and ring.sum() > 20:
            A = np.stack([cells(b)[ring] for b in L8], 1)
            c = np.linalg.solve(A.T @ A + .02 * len(A) * np.eye(A.shape[1]), A.T @ (i1 - c1)[ring]).astype("f4")
            halo = list(zip(L8, c))
        ink = colours(i1, c1, g1, lab, b8)
        for q in parts(b8):
            under = c8[q] + sum(b[q][..., None] * v for b, v in halo)
            under[..., 3] = under[..., 3].clip(0, 255)
            under[..., :3] = np.minimum(under[..., :3].clip(0, 255), under[..., 3:])
            b8[q] = under * (1 - g[q][..., None]) + ink[q] * g[q][..., None]
        del c8, ink, L8, halo                           # (before the next word needs as much)
    fill = None
    if (big[..., 3] < 1).any():                         # no black in the empty parts: it would shine through at the edges
        s = soft(resize(big, W, H, Image.BOX), 3)
        fill = resize(s[..., :3] * 255 / np.maximum(s[..., 3:], .05), W * K, H * K, Image.BILINEAR)
    return finish(big, fill)
