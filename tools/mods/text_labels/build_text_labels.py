#!/usr/bin/env python3
"""Sharp lettering for the words the game has as pictures (part of the sharp-font mod): Time and Turn, HP, the tabs
of the status screen, the words of the help bar on the map, the letters of the phase banners.

labels.json says for every texture which word stands where in which font (measured once with fit_text_labels.py:
sizes and places in pixels of the original). The letters are drawn from the font, the outline and the drop shadow
from the letters; the colours come from the player's own disc, row by row, so gradients stay. No picture of the
game is in the repository. After the Path of Radiance port (tools/mods/text_labels of fe9-port).

Output: OUTDIR/textures/labels/tex1_*.png at 8x, with the 4x and 2x size (_mip1, _mip2) as for the fonts. An HD
pack with lettering of its own wins over them (mods.cpp).

Fonts: Libertinus Sans Bold (SIL Open Font License), TeX Gyre Pagella and Schola (GUST Font License).

usage: build_text_labels.py FILES OUTDIR FONTS_DIR [--only TEXT]
Needs Pillow and numpy.
"""
import argparse
import functools
import json
import math
import os
import sys
import threading
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "formats"))
sys.path.insert(0, os.path.join(HERE, ".."))
from lz10 import load  # noqa: E402
from texkeys import keys_for  # noqa: E402
from tpl import _iter_tpls  # noqa: E402

K = 8                                       # output pixels per pixel of the original
LUM = np.array([.299, .587, .114], "f4")
FACES = {"sans": "LibertinusSans-Bold.otf", "serif": "texgyrepagella-bold.otf", "serifi": "texgyrepagella-bolditalic.otf",
         "banner": "texgyreschola-bolditalic.otf", "sansi": "LibertinusSans-Italic.otf", "century": "texgyreschola-bold.otf"}
FONTS = ""


def cells(a, k=K):
    """the mean of every k x k pixels"""
    return a.reshape(a.shape[0] // k, k, a.shape[1] // k, k).mean((1, 3))


@functools.lru_cache(None)
def face(name, size, thread):
    """a font belongs to one thread: FreeType draws wrong letters if two use it at once"""
    return ImageFont.truetype(os.path.join(FONTS, FACES[name]), size, layout_engine=ImageFont.Layout.BASIC)


def word(text, name, size, xs, track):
    """the word as coverage at 8x, cut to its ink"""
    f = face(name, size * K, threading.get_ident())
    p = int(size * K) + 8
    adv = [f.getlength(text[:i]) + i * track * K for i in range(len(text))]
    im = Image.new("L", (math.ceil(f.getlength(text) + abs(track) * K * len(text)) + 2 * p, 3 * p))
    d = ImageDraw.Draw(im)
    for ch, x in zip(text, adv):
        d.text((p + x, p), ch, font=f, fill=255)
    im = im.crop(im.getbbox())
    return im.resize((max(1, round(im.width * xs)), im.height), Image.BOX if xs < 1 else Image.BILINEAR)


def shift(m, dx, dy):
    o = np.zeros_like(m)
    h, w = m.shape
    if abs(dx) < w and abs(dy) < h:
        o[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = m[max(0, -dy):h - max(0, dy), max(0, -dx):w - max(0, dx)]
    return o


def dilate(m, r):
    """`m` grown by r pixels, with a soft edge"""
    n, o = math.ceil(r), m.copy()
    for dy in range(-n, n + 1):
        for dx in range(-n, n + 1):
            k = min(1., r + .5 - math.hypot(dx, dy))
            if k > 0 and (dx or dy):
                np.maximum(o, shift(m, dx, dy) * k, out=o)
    return o


def layers(part, shape):
    """letters, outline and shadow of a word at 8x"""
    text, _, font, size, xs, track, x, y, ow, sx, sy = part
    im = word(text, font, size, xs, track)
    page = Image.new("L", (shape[1] * K, shape[0] * K))
    page.paste(im, (round(x * K), round(y * K)))
    g = np.asarray(page, "f4") / 255
    o = dilate(g, ow * K) if ow else np.zeros_like(g)
    s = np.zeros_like(g)
    if sx or sy:
        b, n = np.maximum(g, o), 2 * K
        for t in range(1, n + 1):
            np.maximum(s, shift(b, round(sx * K * t / n), round(sy * K * t / n)), out=s)
    return g, o, s


def rows(im, w, smooth=0):
    """the colour of every row where w says the layer is alone, as a gradient over the rows at 8x"""
    n = len(im)
    c = np.full((n, 4), np.nan, "f4")
    for y in range(n):
        on = w[y] > .6
        if on.any():
            c[y] = np.median(im[y][on], 0)
    ok = ~np.isnan(c[:, 0])
    if not ok.any():
        c[:] = np.median(im[w > .3], 0) if (w > .3).any() else [0, 0, 0, 255]
        ok[:] = True
    at = np.arange(n)
    c = np.stack([np.interp(at, at[ok], c[ok, i]) for i in range(4)], 1)
    if smooth:
        k = np.ones(2 * smooth + 1) / (2 * smooth + 1)
        c = np.stack([np.convolve(np.pad(c[:, i], smooth, mode="edge"), k, "valid") for i in range(4)], 1)
    y8 = (np.arange(n * K) + .5) / K - .5
    return np.stack([np.interp(y8, at, c[:, i]) for i in range(4)], 1).astype("f4")


def one_dark(im, w):
    """one colour for an outline: the darker half of its pixels (a rim of the letters' colour leaks in else)"""
    px = im[w > .6]
    if len(px) < 4:
        return rows(im, w)
    v = px[:, :3] @ LUM
    return np.repeat(np.median(px[v <= np.median(v)], 0)[None], len(im) * K, 0).astype("f4")


def tone(im, px, pc):
    """the colour at one end of the brightness: the pixels around percentile `pc`"""
    v = px[:, :3] @ LUM
    lo, hi = np.percentile(v, [max(0, pc - 10), min(100, pc + 10)])
    c = np.median(px[(v >= lo) & (v <= hi)], 0)
    c[3] = 255
    return np.repeat(c[None], len(im) * K, 0).astype("f4")


def over(dst, colour, cover):
    """`colour` (per row) laid over the premultiplied picture as far as `cover`"""
    a = (cover * colour[:, None, 3] / 255)[..., None]
    dst *= 1 - a
    dst[..., :3] += colour[:, None, :3] / 255 * a
    dst[..., 3:] += a


def clusters(v):
    lo, hi = np.percentile(v, 15), np.percentile(v, 85)
    for _ in range(10):
        m = np.abs(v - lo) > np.abs(v - hi)
        if m.all() or not m.any():
            break
        lo, hi = v[~m].mean(), v[m].mean()
    return lo, hi


def render(im, lab, pool=None):
    """im: the original, RGBA 0..255; pool: the pixels of all words with the same colours"""
    im = im.astype("f4")
    a = im[..., 3] / 255
    out = np.zeros((a.shape[0] * K, a.shape[1] * K, 4), "f4")
    if lab.get("sheet"):                    # other things stand beside the words: enlarged
        pre = im.copy() / 255
        for p in lab["parts"]:
            x0, y0, x1, y1 = p[1]
            pre[y0:y1, x0:x1] = 0
        pre[..., :3] *= pre[..., 3:]
        out = np.stack([np.asarray(Image.fromarray(pre[..., c]).resize(out.shape[1::-1], Image.BICUBIC)) for c in range(4)], 2).clip(0, 1)
    todo, shared = [], np.zeros_like(a)
    for p in lab["parts"]:
        x0, y0, x1, y1 = p[1]
        a0 = np.zeros_like(a)
        a0[y0:y1, x0:x1] = a[y0:y1, x0:x1]
        g, o, s = layers(p, a.shape)
        g1, o1, s1 = cells(g), cells(o), cells(s)
        w = g1 * (a0 > .5)
        if p[8] or p[9] or p[10]:           # which pixels are letters, which outline or shadow
            v = im[..., :3] @ LUM
            lo, hi = clusters(v[a0 > .5])
            light = np.abs(v - hi) < np.abs(v - lo)
            f = (light if lab.get("fill", "light") == "light" else ~light) * a0
            w = np.where(g1 > .9, np.minimum(g1, f + .2), 0)
        elif not (a0 > .5).any():           # a faint word
            w = g1 * (a0 > .5 * a0.max())
        digit = lab.get("uniform") and len(p[0]) == 1
        if digit:
            shared += w
        todo.append((p, a0, g, o, s, g1, o1, s1, w, digit))
    dark = lab.get("fill") == "dark"        # dark letters with a light edge: one colour each
    even = lab.get("even")                  # light letters of one colour with a dark shadow, the same for all words
    if even:
        pool = im[a > .5]
    same = rows(im, shared, lab.get("smooth", 0)) if lab.get("uniform") else None
    # digits of a set share the colours of the letters, the outline and the shadow
    rim, drop = np.zeros_like(a), np.zeros_like(a)
    for p, a0, g, o, s, g1, o1, s1, w, digit in todo:
        if digit:
            solid = a0 > .5
            rim += np.clip(o1 - g1 * 1.5, 0, 1) * solid * (p[8] > 0)
            drop += np.clip(s1 - np.maximum(g1, o1) * 1.5, 0, 1) * solid * (p[9] > 0 or p[10] > 0)
    for p, a0, g, o, s, g1, o1, s1, w, digit in todo:
        solid = a0 > .5
        if p[9] or p[10]:
            ws = drop if digit else np.clip(s1 - np.maximum(g1, o1) * 1.5, 0, 1) * solid
            over(out, tone(im, im[solid] if pool is None else pool, 96) if dark else tone(im, pool, 4) if even else one_dark(im, ws) if lab.get("flat") else rows(im, ws), s)
        if p[8]:
            wo = rim if digit else np.clip(o1 - g1 * 1.5, 0, 1) * solid
            over(out, rows(im, wo) if lab.get("rim") else one_dark(im, wo), o)
        c = same if digit else tone(im, im[solid] if pool is None else pool, 20) if dark else tone(im, pool, 75) if even else rows(im, w, lab.get("smooth", 0))
        over(out, c * np.array([1, 1, 1, lab.get("gain", 1)], "f4"), g)
    al = out[..., 3:]
    out[..., :3] = np.divide(out[..., :3], al, out=np.zeros_like(out[..., :3]), where=al > 0)
    if lab.get("sheet") is None:            # no black in the empty parts: it would shine through at the edges
        c = rows(im, todo[0][8], 0)[:, None, :3] / 255
        out[..., :3] = np.where(al > 0, out[..., :3], c)
    return Image.fromarray((out * 255).round().clip(0, 255).astype("u1"), "RGBA")


def shrink(im):
    """half the size, colours weighted by how much is there"""
    a = np.asarray(im, "f4")
    pre = np.dstack([a[..., :3] * a[..., 3:], a[..., 3]])
    pre = pre.reshape(a.shape[0] // 2, 2, a.shape[1] // 2, 2, 4).mean((1, 3))
    plain = a[..., :3].reshape(a.shape[0] // 2, 2, a.shape[1] // 2, 2, 3).mean((1, 3)).copy()
    rgb = np.divide(pre[..., :3], pre[..., 3:], out=plain, where=pre[..., 3:] > 0)
    return Image.fromarray(np.dstack([rgb, pre[..., 3]]).round().clip(0, 255).astype("u1"), "RGBA")


def pictures(files, source):
    """the pictures of a file: [(image, key)]"""
    path = os.path.join(files, *source.split(":")[0].split("/"))
    if ":" in source:
        raw = next(r for n, r in _iter_tpls(files, lambda p: os.path.normpath(p) == os.path.normpath(path))
                   if n.replace(os.sep, "/").endswith(source))
    else:
        raw = load(path)
    return [(img, key) for _, img, key in keys_for(raw)]


def main():
    global FONTS
    ap = argparse.ArgumentParser()
    ap.add_argument("files")
    ap.add_argument("out")
    ap.add_argument("fonts")
    ap.add_argument("--only")
    a = ap.parse_args()
    files, FONTS = os.path.realpath(a.files), a.fonts
    with open(os.path.join(HERE, "labels.json"), encoding="utf-8") as f:
        labels = {k: v for k, v in json.load(f).items() if not a.only or a.only in k}
    d = os.path.join(a.out, "textures", "labels")
    os.makedirs(d, exist_ok=True)
    with ThreadPoolExecutor(max(1, min(8, os.cpu_count() or 2))) as ex:
        names = sorted({k.rsplit("#", 1)[0] for k in labels})
        src = dict(zip(names, ex.map(lambda s: pictures(files, s), names)))

        def picture(k):
            s, i = k.rsplit("#", 1)
            w, h, px = src[s][int(i)][0].decode()
            return np.frombuffer(bytes(px), "u1").reshape(h, w, 4).astype("f4")
        pool = {s: np.concatenate([p[p[..., 3] > 127] for p in (picture(k) for k in labels if labels[k].get("pool") and k.startswith(s + "#"))])
                for s in {k.rsplit("#", 1)[0] for k in labels if labels[k].get("pool")}}

        def one(k):
            s, i = k.rsplit("#", 1)
            key = src[s][int(i)][1]
            out = render(picture(k), labels[k], pool.get(s))
            for tail in ("", "_mip1", "_mip2"):
                out.save(os.path.join(d, key + tail + ".png"))
                out = shrink(out)
        list(ex.map(one, labels))
    print("%d words and letters redrawn at %dx" % (len(labels), K))


if __name__ == "__main__":
    main()
