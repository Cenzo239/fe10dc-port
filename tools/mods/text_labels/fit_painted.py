#!/usr/bin/env python3
"""Measures painted.json (words painted on a picture, see painted.py) from painted_words.json: the size, width,
letter spacing and place that come nearest to the game's own letters. Only needed when a word or a font changes.

usage: fit_painted.py FILES FONTS_DIR [TEXT]
Needs numpy, opencv and Pillow.
"""
import functools
import json
import multiprocessing
import os
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import build_text_labels as b  # noqa: E402
import painted as p  # noqa: E402
import textgfx as t  # noqa: E402

OTHER = {("window/jyokyo/jyokyo_en_w.cms#1", "MAP"): "Map"}     # the 16:9 picture says it differently


def twins(k):
    s, i = k.rsplit("#", 1)
    if "_en." not in s:
        return []
    a = [s.replace("_en.", "_en_w."), s.replace("_en.", "_w_en.")]
    return [x + "#" + i for x in a + ([s.replace("divforce_en", "divforce_wide_en")] if "divforce_en" in s else [])]


def coverage(im, box, ink, clean, grey=105, loose=0, whole=0):
    """how much of every pixel is letter, by brightness against the closed surface"""
    x0, y0, x1, y1 = box
    a = im[..., 3] / 255
    m = np.zeros_like(a)
    if ink == "alpha":
        m[y0:y1, x0:x1] = a[y0:y1, x0:x1]
        return np.clip(m / np.percentile(m[m > .05], 90), 0, 1)
    if ink == "rgb":                                    # letters cut out of a glow: only their colour says where
        q = im[y0:y1, x0:x1, :3] @ p.LUM
        m[y0:y1, x0:x1] = np.clip((q.max() - q) / (q.max() - q.min()), 0, 1)
        return m
    v = (im[..., :3] @ p.LUM) * a + grey * (1 - a) if a.min() < .98 else im[..., :3] @ p.LUM
    pad = 14
    Y0, X0 = max(0, y0 - pad), max(0, x0 - pad)
    cut = slice(Y0, y1 + pad), slice(X0, x1 + pad)
    q = v[cut]
    lim = np.zeros_like(q)
    lim[y0 - Y0:y1 - Y0, x0 - X0:x1 - X0] = 1
    if loose:
        bg = grey
    elif clean is not None:
        bg = (clean[..., :3] @ p.LUM)[cut]
    else:
        hole = lim.copy()
        for _ in range(4):
            bg = p.close(np.dstack([q] * 4), hole, 0)[..., 0]
            d = np.abs(q - bg) * lim
            hole = p.grow((d > .22 * np.percentile(d, 99.5)).astype("f4"), 1)
    d = np.clip((q - bg) * lim * (1 if ink == "light" else -1), 0, None)
    d = np.clip(d / max(np.percentile(d[d > .3 * d.max()], 70), 1), 0, 1)
    d = np.where(d < .22, 0, d)
    n, lab, st, _ = cv2.connectedComponentsWithStats((d > .3).astype("u1"), connectivity=8)
    keep = np.zeros_like(d)
    Y, X = np.nonzero(lim)
    for i in range(1, n):                               # crumbs of the surface, and what reaches in from outside
        x, y, w, h, area = st[i]
        edge = (x <= X.min()) + (y <= Y.min()) + (x + w > X.max()) + (y + h > Y.max())
        if area >= 4 and d[lab == i].max() > .6 and (a.min() < .98 or whole or not edge):
            keep[lab == i] = 1
    d *= p.grow(keep, 1)
    m[cut] = d
    return m


def straight(m, rise, box):
    if not rise:
        return m
    c = (box[0] + box[2]) / 2
    return cv2.warpAffine(m, np.float32([[1, 0, 0], [rise, 1, -rise * c]]), m.shape[::-1])


GAP = 0.                                                # extra room between two words, in letter heights


def leaned(key, text, size, track):
    """textgfx.glyph_mask with the gap and the lean of build_text_labels.word()"""
    f, sl = t.font(key, size), b.SLANT.get(key, 0)
    pad = int(size) + 8
    gap = GAP * size
    w = int(f.getlength(text) + abs(track) * len(text) + abs(gap) * text.count(" ") + 2 * pad)
    im = Image.new("L", (w, int(size * 2 + 2 * pad)))
    d = ImageDraw.Draw(im)
    for i, ch in enumerate(text):
        d.text((pad + (f.getlength(text[:i]) if i else 0) + i * track + gap * text[:i].count(" "), pad), ch, font=f, fill=255)
    g = np.asarray(im, "f4") / 255
    ys, xs = np.nonzero(g > .02)
    g = g[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    if sl:
        h, w = g.shape
        g = cv2.warpAffine(g, np.float32([[1, -sl, sl * h], [0, 1, 0]]), (int(w + sl * h) + 1, h))
        x = np.nonzero(g.max(0) > .02)[0]
        g = g[:, x.min():x.max() + 1]
    return g


def score(st, q, m):
    global GAP
    GAP = q["gap"]
    return t.score(st, q, m, None)


def place(st, m, bb, like=None, same=False):
    """the best of several starts: the letter spacing decides which letters meet. like: the word as measured in
    the 4:3 picture (here it is only squeezed), same: as measured in other pictures (only the place is new)"""
    global GAP
    th, tw = (bb[3] - bb[1]) * t.S, (bb[2] - bb[0]) * t.S
    soft = cv2.GaussianBlur(m, (0, 0), 1.2)
    starts = []
    tight = st["font"] == "script" and st["text"] == "Lv"     # too little to measure the spacing

    def start(q):
        global GAP
        GAP = q["gap"]
        g = cv2.GaussianBlur(t.down(t.layers(st, q, (m.shape[0] * t.S, m.shape[1] * t.S))[0], m.shape), (0, 0), 1.2)
        starts.append((float(((g - soft) ** 2).sum()), len(starts), q))
    if like:
        for sq in (1.,) if same else (.68, .72, .75, .78, .82, .9, 1.):
            q = dict(like, xs=like["xs"] * sq, ow=0., sx=0., sy=0.)
            GAP = q["gap"]
            h, w = t.glyph_mask(st["font"], st["text"], q["size"], q["track"]).shape
            for dx in range(-12, 13, 3):
                for dy in range(-8, 9, 4):
                    start(dict(q, X=bb[0] * t.S + tw / 2 - w * q["xs"] / 2 + dx, Y=bb[1] * t.S + th / 2 - h / 2 + dy))
    else:
        for hi in (1., .94, 1.06):
            for tr in (0,) if tight else (0, .03, .06, .1, .15, .2, .27):
                for gap in (0, -.32, -.24, -.16, -.08, .1, .2, .3) if " " in st["text"] else (0,):
                    size, GAP = 100., gap
                    for _ in range(3):
                        size *= th * hi / t.glyph_mask(st["font"], st["text"], size, tr * size).shape[0]
                    w = t.glyph_mask(st["font"], st["text"], size, tr * size).shape[1]
                    for dy in (0, -4, 4):
                        start(dict(size=size, xs=tw / w, track=tr * size, gap=gap, X=bb[0] * t.S, Y=bb[1] * t.S + dy, ow=0., sx=0., sy=0.))
    best = None
    for _, _, q in sorted(starts)[:8]:
        steps = dict(size=q["size"] * .04, xs=.04, track=q["size"] * .02, gap=.05, X=2., Y=2.)
        for k in ("size", "track", "gap") * bool(like) + ("xs",) * same + ("gap",) * (" " not in st["text"]) + ("track",) * tight:
            steps.pop(k, 0)
        e = score(st, q, m)
        for _ in range(7):
            moved = True
            while moved:
                moved = False
                for k in steps:
                    for sg in (1, -1):
                        r = dict(q)
                        r[k] += sg * steps[k]
                        if k == "size":                 # around the middle, not around the corner
                            r["X"] -= sg * steps[k] / q["size"] * tw / 2
                            r["Y"] -= sg * steps[k] / q["size"] * th / 2
                        elif k == "track":
                            r["X"] -= sg * steps[k] * q["xs"] * (len(st["text"]) - 1) / 2
                        elif k == "xs":
                            r["X"] -= sg * steps[k] / q["xs"] * tw / 2
                        elif k == "gap":
                            r["X"] -= sg * steps[k] * q["size"] * q["xs"] / 2
                        if r["xs"] < .3 or r["size"] < 4:
                            continue
                        n = score(st, r, m)
                        if n < e - 1e-6:
                            e, q, moved = n, r, True
            steps = {k: v / 2 for k, v in steps.items()}
        if best is None or e < best[1]:
            best = q, e
    return best


def measure(files, only, fixed, one):
    name, s = one
    first_of = {}
    out, cache = {}, {}

    def picture(k):
        f, i = k.rsplit("#", 1)
        if f not in cache:
            try:
                cache[f] = b.pictures(files, f)
            except (OSError, StopIteration):
                cache[f] = []
        if int(i) >= len(cache[f]):
            return None, None
        w, h, px = cache[f][int(i)][0].decode()
        return np.frombuffer(bytes(px), "u1").reshape(h, w, 4).astype("f4"), cache[f][int(i)][1]
    first = prev = None
    for k in [name] + twins(name):
        im, key = picture(k)
        if im is None or only not in k:
            continue
        if key == first:                                # the 16:9 picture is the same one
            out[k] = prev
            continue
        lab = {n: v for n, v in s.items() if n not in ("parts", "parts_w", "ink", "on", "same", "whole")}
        clean = None
        if "clean" in s:
            lab["clean"] = k.rsplit("#", 1)[0] + "#" + s["clean"].rsplit("#", 1)[1]
            clean = picture(lab["clean"])[0]
        lab["parts"], errs = [], []
        for i, (text, box, font) in enumerate(s["parts"] if k == name else s.get("parts_w", s["parts"])):
            box = [box[0], box[1], min(box[2], im.shape[1]), min(box[3] or im.shape[0], im.shape[0])]
            text, other = OTHER.get((k, text), text), (k, text) in OTHER
            if font is None:
                lab["parts"].append([text, box, None])
                continue
            try:
                m = coverage(im, box, s["ink"], clean, s.get("on", 105), s.get("loose"), s.get("whole"))
            except IndexError:
                sys.exit("no letters found: " + k + " " + text)
            m = straight(m.astype("f4"), s.get("rise", 0), box)
            ys, xs = np.nonzero(m > .3)
            X, Y = max(0, xs.min() - 10), max(0, ys.min() - 10)     # the surroundings of the word are enough
            q, e = place(dict(text=text, outline=0, shadow=None, font=font), m[Y:ys.max() + 11, X:xs.max() + 11],
                         (xs.min() - X, ys.min() - Y, xs.max() + 1 - X, ys.max() + 1 - Y),
                         fixed.get((k.split("#")[0], text)) or (None if other else first_of.get(i) or s.get("same") and first_of.get(0)),
                         (k.split("#")[0], text) in fixed or bool(s.get("same") and i))
            if not other:
                first_of.setdefault(i, dict(q))
            n = 1 / t.S
            lab["parts"].append([text, box, font] + [round(float(v), 4) for v in (
                q["size"] * n, q["xs"], q["track"] * n, q["X"] * n + X, q["Y"] * n + Y, q["gap"])])
            if os.environ.get("FIT_VIEW"):              # the measured letters (red) over the new ones (green)
                g = b.letters(lab["parts"][-1], m.shape, 0)
                z = p.K
                v = np.dstack([g * 0, g, cv2.resize(m, None, fx=z, fy=z, interpolation=cv2.INTER_NEAREST)])
                v = v[max(0, box[1]) * z:box[3] * z, box[0] * z:box[2] * z] * 255
                cv2.imwrite(os.path.join(os.environ["FIT_VIEW"], (k + "_" + text).replace("/", "_") + ".png"), v)
            if e / max(1, float(m.sum())) > .6 and s.get("rise") is None:
                print("   weak: " + k + " " + text)
            errs.append(e / max(1, float(m.sum())))
        out[k] = lab
        first, prev = first or key, prev or lab
        print("%-52s %s" % (k, " ".join("%.2f" % e for e in errs)), flush=True)
    return out


def main():
    files, fonts = sys.argv[1:3]
    only = sys.argv[3] if len(sys.argv) > 3 else ""
    b.FONTS = fonts
    for k, f in b.FACES.items():
        t.FONTS[k] = (os.path.join(fonts, f), 0)
    t.glyph_mask = leaned
    with open(os.path.join(HERE, "painted_words.json"), encoding="utf-8") as f:
        spec = json.load(f)
    path = os.path.join(HERE, "painted.json")
    out = {}
    if only and os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            out = json.load(f)
    todo = [x for x in spec.items() if any(only in k for k in [x[0]] + twins(x[0]))]
    with multiprocessing.get_context("fork").Pool(6) as pool:
        def run(names, fixed):
            for part in pool.imap_unordered(functools.partial(measure, files, only, fixed), names):
                out.update(part)
        run(todo, {})
        # the same word in several pictures of a file has one size
        group = {}
        for k, v in out.items():
            for q in v["parts"]:
                if q[2]:
                    group.setdefault((k.split("#")[0], q[0]), []).append((k, q))
        fixed = {g: dict(size=float(np.median([q[3] for _, q in v])) * t.S, xs=float(np.median([q[4] for _, q in v])),
                         track=float(np.median([q[5] for _, q in v])) * t.S, gap=0., X=0., Y=0.)
                 for g, v in group.items() if len({k for k, _ in v}) > 1 and " " not in g[1]
                 and max(q[3] for _, q in v) < 1.25 * min(q[3] for _, q in v)}
        files_ = {g[0] for g in fixed}
        print("-- one size for the same word", flush=True)
        run([x for x in todo if any(k.split("#")[0] in files_ for k in [x[0]] + twins(x[0]))], fixed)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("{\n" + ",\n".join("%s: %s" % (json.dumps(k), json.dumps(v)) for k, v in sorted(out.items())) + "\n}\n")


if __name__ == "__main__":
    main()
