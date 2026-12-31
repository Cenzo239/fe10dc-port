#!/usr/bin/env python3
"""Sharp lettering for the words the game has as pictures (part of the sharp-font mod): Time and Turn, HP, the tabs
of the status screen, the words of the help bar on the map, the letters of the phase banners.

labels.json says for every texture which word stands where in which font (measured once with fit_text_labels.py:
sizes and places in pixels of the original). The letters are drawn from the font, the outline and the drop shadow
from the letters; the colours come from the player's own disc, row by row, so gradients stay. No picture of the
game is in the repository. painted.json and painted.py: the same for words painted on a picture. symbols.py: the symbols of the terrain window. After the Path of Radiance port (tools/mods/text_labels of fe9-port).

Output: OUTDIR/textures/labels/tex1_*.png at 8x, with the 4x and 2x size (_mip1, _mip2) as for the fonts. An HD
pack with lettering of its own wins over them (mods.cpp).

Fonts: Libertinus Sans and Serif (SIL Open Font License), TeX Gyre Pagella, Schola and Chorus (GUST Font License).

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
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "formats"))
sys.path.insert(0, os.path.join(HERE, ".."))
import painted  # noqa: E402
import symbols  # noqa: E402
from lz10 import load  # noqa: E402
from texkeys import keys_for  # noqa: E402
from tpl import _iter_tpls  # noqa: E402

K = 8                                       # output pixels per pixel of the original
LUM = np.array([.299, .587, .114], "f4")
FACES = {"sans": "LibertinusSans-Bold.otf", "serif": "texgyrepagella-bold.otf", "serifi": "texgyrepagella-bolditalic.otf",
         "banner": "texgyreschola-bolditalic.otf", "sansi": "LibertinusSans-Italic.otf", "century": "texgyreschola-bold.otf",
         "script": "texgyrechorus-mediumitalic.otf", "slant": "LibertinusSerif-Regular.otf", "slants": "LibertinusSans-Bold.otf",
         "plain": "LibertinusSans-Regular.otf"}
SLANT = {"slant": .22, "slants": .2}        # upright letters leaned to the right
LARGE = 100000                              # pixels of the game's picture from which on 4x is enough
ATONCE = 1300000                             # as many of them are painted at the same time (2 to 3 kB of memory each)
FATTER = {"script", "plain"}                      # the strokes 1/8 pixel wider on every side
FONTS = ""
RLE = 3                                     # zlib's Z_RLE


def cells(a, k=K):
    """the mean of every k x k pixels"""
    return a.reshape(a.shape[0] // k, k, a.shape[1] // k, k).mean((1, 3))


@functools.lru_cache(None)
def face(name, size, thread):
    """a font belongs to one thread: FreeType draws wrong letters if two use it at once"""
    return ImageFont.truetype(os.path.join(FONTS, FACES[name]), size, layout_engine=ImageFont.Layout.BASIC)


def word(text, name, size, xs, track, gap=0):
    """the word as coverage at 8x, cut to its ink"""
    f = face(name, size * K, threading.get_ident())
    p = int(size * K) + 8
    adv = [f.getlength(text[:i]) + i * track * K + gap * size * K * text[:i].count(" ") for i in range(len(text))]
    im = Image.new("L", (math.ceil(f.getlength(text) + abs(track) * K * len(text) + abs(gap) * size * K * text.count(" ")) + 2 * p, 3 * p))
    d = ImageDraw.Draw(im)
    for ch, x in zip(text, adv):
        d.text((p + x, p), ch, font=f, fill=255)
    im = im.crop(im.getbbox())
    if name in SLANT:
        w = int(im.height * SLANT[name]) + 1
        im = im.transform((im.width + w, im.height), Image.AFFINE, (1, SLANT[name], -w, 0, 1, 0), Image.BICUBIC)
        im = im.crop(im.getbbox())
    return im.resize((max(1, round(im.width * xs)), im.height), Image.BOX if xs < 1 else Image.BILINEAR)


def shift(m, dx, dy):
    o = np.zeros_like(m)
    h, w = m.shape
    if abs(dx) < w and abs(dy) < h:
        o[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = m[max(0, -dy):h - max(0, dy), max(0, -dx):w - max(0, dx)]
    return o


def inked(m, more=0):
    """the part of `m` that is not empty, and `more` pixels around it"""
    y, x = np.nonzero(m.any(1))[0], np.nonzero(m.any(0))[0]
    if not len(y):
        return slice(0, 0), slice(0, 0)
    return slice(max(0, y[0] - more), y[-1] + 1 + more), slice(max(0, x[0] - more), x[-1] + 1 + more)


def dilate(m, r):
    """`m` grown by r pixels, with a soft edge"""
    n, page = math.ceil(r), m
    box = inked(m, n)
    m = m[box]
    o = m.copy()
    for dy in range(-n, n + 1):
        for dx in range(-n, n + 1):
            k = min(1., r + .5 - math.hypot(dx, dy))
            if k > 0 and (dx or dy):
                np.maximum(o, shift(m, dx, dy) * k, out=o)
    page = page.copy()
    page[box] = o
    return page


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
        box = inked(b, math.ceil(max(abs(sx), abs(sy)) * K) + 1)
        for t in range(1, n + 1):
            np.maximum(s[box], shift(b[box], round(sx * K * t / n), round(sy * K * t / n)), out=s[box])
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
    box = inked(cover)
    dst, colour, cover = dst[box], colour[box[0]], cover[box]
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
            over(out, rows(im, wo) if lab.get("rim") else np.float32([lab["set"][2] + [255]] * len(out)) if "set" in lab else one_dark(im, wo), o)
        c = same if digit else tone(im, im[solid] if pool is None else pool, 20) if dark else tone(im, pool, 75) if even else rows(im, w, lab.get("smooth", 0))
        if "set" in lab:                    # the same colours for every word: at the top, at the bottom, outline
            on = np.nonzero(g.max(1) > .5)[0]
            t = np.clip((np.arange(len(out)) - on[0]) / (p[3] * .64 * K), 0, 1)[:, None]
            c = np.float32(lab["set"][0] + [255]) * (1 - t) + np.float32(lab["set"][1] + [255]) * t
            c = c.astype("f4")
        over(out, c * np.array([1, 1, 1, lab.get("gain", 1)], "f4"), g)
    al = out[..., 3:]
    out[..., :3] = np.divide(out[..., :3], al, out=np.zeros_like(out[..., :3]), where=al > 0)
    if lab.get("sheet") is None:            # no black in the empty parts: it would shine through at the edges
        c = rows(im, todo[0][8], 0)[:, None, :3] / 255
        out[..., :3] = np.where(al > 0, out[..., :3], c)
    return Image.fromarray((out * 255).round().clip(0, 255).astype("u1"), "RGBA")


def letters(part, shape, rise):
    """a word of painted.json as coverage at 8x"""
    text, box, font, size, xs, track, x, y, gap = part
    page = Image.new("L", (shape[1] * K, shape[0] * K))
    page.paste(word(text, font, size, xs, track, gap), (round(x * K), round(y * K)))
    if font in FATTER:
        b = page.getbbox()                  # (the empty part of the page stays empty)
        if b:
            b = (max(0, b[0] - 2), max(0, b[1] - 2), min(page.width, b[2] + 2), min(page.height, b[3] + 2))
            page.paste(page.crop(b).filter(ImageFilter.MaxFilter(3)), b[:2])
    if rise:                                # the line climbs to the right
        c = (box[0] + box[2]) / 2 * K
        page = page.transform(page.size, Image.AFFINE, (1, 0, 0, rise, 1, -rise * c), Image.BICUBIC)
    return np.asarray(page, "f4") / 255


def shrink(im):
    """half the size, colours weighted by how much is there"""
    im = np.asarray(im)
    out = np.empty((im.shape[0] // 2, im.shape[1] // 2, 4), "u1")
    if painted.FAST:
        im = np.ascontiguousarray(im)
        painted.FAST.fe10_shrink(im.ctypes.data, *out.shape[:2], out.ctypes.data)
        return Image.fromarray(out, "RGBA")
    four = lambda q: (q[::2, ::2] + q[1::2, ::2] + q[::2, 1::2] + q[1::2, 1::2]) / 4    # whole numbers: exact
    for y in range(0, len(out), 16):        # a few rows at a time: stays in the processor's cache
        a = im[2 * y:2 * y + 32].astype("f4")
        plain = four(a[..., :3])
        a[..., :3] *= a[..., 3:]
        pre = four(a)
        np.divide(pre[..., :3], pre[..., 3:], out=plain, where=pre[..., 3:] > 0)
        out[y:y + 16, :, :3] = plain.round().clip(0, 255)
        out[y:y + 16, :, 3] = pre[..., 3].round().clip(0, 255)
    return Image.fromarray(out, "RGBA")


def pictures(files, source):
    """the pictures of a file: [(image, key)]"""
    path = os.path.join(files, *source.split(":")[0].split("/"))
    if ":" in source:
        raw = next(r for n, r in _iter_tpls(files, lambda p: os.path.normpath(p) == os.path.normpath(path))
                   if n.replace(os.sep, "/").endswith(source))
    else:
        raw = load(path)
    return [(img, key) for _, img, key in keys_for(raw)]


def in_turn(pool, work, size):
    """work(k) for every k of size, the largest first, and only as many at the same time as fit into ATONCE"""
    room, free = threading.Condition(), [ATONCE]

    def run(k):
        n = min(size[k], ATONCE)
        with room:
            room.wait_for(lambda: free[0] >= n)
            free[0] -= n
        try:
            work(k)
        finally:
            with room:
                free[0] += n
                room.notify_all()
    list(pool.map(run, sorted(size, key=lambda k: -size[k])))


def main():
    global FONTS
    ap = argparse.ArgumentParser()
    ap.add_argument("files")
    ap.add_argument("out")
    ap.add_argument("fonts")
    ap.add_argument("--only")
    ap.add_argument("--pack", help="only for an HD pack of your own: its pictures (tex1_*.png) under the painted words")
    a = ap.parse_args()
    files, FONTS = os.path.realpath(a.files), a.fonts
    with open(os.path.join(HERE, "labels.json"), encoding="utf-8") as f:
        labels = {k: v for k, v in json.load(f).items() if not a.only or a.only in k}
    with open(os.path.join(HERE, "painted.json"), encoding="utf-8") as f:
        paints = {k: v for k, v in json.load(f).items() if not a.only or a.only in k}
    with open(os.path.join(HERE, "symbols.json"), encoding="utf-8") as f:
        signs = {k: v for k, v in json.load(f).items() if not a.only or a.only in k}
    d = os.path.join(a.out, "textures", "labels")
    os.makedirs(d, exist_ok=True)
    with ThreadPoolExecutor(max(1, min(8, os.cpu_count() or 2))) as ex:
        names = sorted({k.rsplit("#", 1)[0] for k in list(labels) + list(paints) + list(signs)})
        src = dict(zip(names, ex.map(lambda s: pictures(files, s), names)))

        def picture(k):
            s, i = k.rsplit("#", 1)
            w, h, px = src[s][int(i)][0].decode()
            return np.frombuffer(bytes(px), "u1").reshape(h, w, 4).astype("f4")
        pool = {s: np.concatenate([p[p[..., 3] > 127] for p in (picture(k) for k in labels if labels[k].get("pool") and k.startswith(s + "#"))])
                for s in {k.rsplit("#", 1)[0] for k in labels if labels[k].get("pool")}}

        def store(out, key):
            for tail in ("", "_mip1", "_mip2"):
                # runs only: the same pixels, packed four times as fast, a tenth larger
                out.save(os.path.join(d, key + tail + ".png"), compress_type=RLE)
                out = shrink(out)

        def one(k):
            s, i = k.rsplit("#", 1)
            key = src[s][int(i)][1]
            out = render(picture(k), labels[k], pool.get(s))
            store(out, key)
        def area(k):
            s, i = k.rsplit("#", 1)
            return src[s][int(i)][0].width * src[s][int(i)][0].height
        in_turn(ex, one, {k: area(k) * (.5 + .4 * len(v["parts"])) for k, v in labels.items()})
        done, pack = {}, {}
        if a.pack:
            pack = {n: os.path.join(r, n) for r, _, ns in os.walk(a.pack) for n in ns if n.startswith("tex1_") and "_mip" not in n}

        def two(k):
            s, i = k.rsplit("#", 1)
            key, lab = src[s][int(i)][1], paints[k]
            im = picture(k)
            base = pack.get(key + ".png")
            if a.pack and not base:
                return
            empty = None
            if base:
                with Image.open(base) as f:
                    base = np.asarray(f.convert("RGBA"), "f4")
                if "clean" in lab:                      # the same picture without the word, as the pack has it
                    s, i = lab["clean"].rsplit("#", 1)
                    empty = pack.get(src[s][int(i)][1] + ".png")
                    if empty:
                        with Image.open(empty) as f:
                            empty = np.asarray(f.convert("RGBA"), "f4")
            words = [(p[1], None if p[2] is None else functools.partial(letters, p, im.shape, lab.get("rise", 0))) for p in lab["parts"]]
            out = painted.paint(im, words, lab, picture(lab["clean"]) if "clean" in lab else None, base, empty)
            if im.shape[0] * im.shape[1] > LARGE:       # a page as large as the screen: 4x is plenty
                out = shrink(out)
            store(out, key)
        for k, name in signs.items() if not a.pack else ():
            s, i = k.rsplit("#", 1)
            out = symbols.draw(name, picture(k))
            store(out, src[s][int(i)][1])
        for k in paints:                    # a 16:9 picture can be the same as the other one
            done.setdefault(src[k.rsplit("#", 1)[0]][int(k.rsplit("#", 1)[1])][1], k)
        with ThreadPoolExecutor(max(2, min(6, os.cpu_count() or 2))) as big:
            in_turn(big, two, {k: area(k) for k in done.values()})
    print("%d words and letters redrawn at %dx, %d pictures with words, %d symbols" % (len(labels), K, len(done), len(signs)))


if __name__ == "__main__":
    main()
