#!/usr/bin/env python3
"""Measures labels.json for build_text_labels.py. Only needed when a word or a font changes.

The words come from tools/mods/textgfx_labels.json and textgfx_phase.json (as in the HD pack) and from
words.json (the numbers of the battle windows, Miss!, No Damage!), the fit from textgfx.py (size, width,
letter spacing, place, outline and shadow that come nearest to the game's own picture), with the free fonts of
the packages in place of the macOS fonts.

usage: fit_text_labels.py FILES FONTS_DIR [TEXT]      (FONTS_DIR: made by fetch_fonts.py)
Needs numpy, opencv and Pillow.
"""
import json
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
MODS = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, MODS)
import fit_painted  # noqa: E402
import textgfx as t  # noqa: E402

FACES = {"sans": "LibertinusSans-Bold.otf", "serif": "texgyrepagella-bold.otf", "serifi": "texgyrepagella-bolditalic.otf",
         "banner": "texgyreschola-bolditalic.otf", "sansi": "LibertinusSans-Italic.otf", "century": "texgyreschola-bold.otf",
         "script": "texgyrechorus-mediumitalic.otf"}
INSTEAD = {"rounded": "sans", "helvnm": "sans", "helvb": "sans", "avenird": "sans", "palab": "serif", "palabi": "script", "baskbi": "banner"}

BANNER = 35.8, .92      # the middle of what the 33 letters give one by one


def main():
    files, fonts = sys.argv[1:3]
    only = sys.argv[3] if len(sys.argv) > 3 else ""
    for k, f in FACES.items():
        t.FONTS[k] = (os.path.join(fonts, f), 0)
    tmp = tempfile.mkdtemp()
    src, tsv = os.path.join(tmp, "src"), os.path.join(tmp, "keys.tsv")
    spec = {}
    for n in ("textgfx_labels.json", "textgfx_phase.json", os.path.join("text_labels", "words.json")):
        with open(os.path.join(MODS, n), encoding="utf-8") as f:
            spec.update(json.load(f))
    for s in spec.values():
        if s.get("fill") == "dark":         # the tabs of the status screen: the same two colours
            s["pool"] = 1
        if s.get("lines") in (["Victory"], ["Defeat"]):
            s.update(fill="dark", shadow=[1, 1])
    # the 16:9 twins of a picture hold the same words, squeezed
    todo = {n: (n, s) for n, s in spec.items()}
    for n, s in spec.items():
        for w in t.twin(n) or []:
            todo.setdefault(w, (n, s))
    want = sorted({n.split("_")[0] + "/" + n.split("_")[1].split(".")[0] for n in spec if n.startswith("window")}) + ["yme/EID_PHASE"]
    for tool, out in (("extract_textures.py", src), ("texkeys.py", tsv)):
        subprocess.run([sys.executable, os.path.join(MODS, tool), "--files", files, out] + want, check=True)
    with open(tsv, encoding="utf-8") as f:
        where = {r[6][:-4]: "%s#%s" % (r[0], r[1]) for r in (x.rstrip("\n").split("\t") for x in list(f)[1:])}
    out, fits_of = {}, {}
    for name, (first, s) in todo.items():
        p = os.path.join(src, name + ".png")
        if not os.path.exists(p) or only not in name:
            continue
        img = np.asarray(Image.open(p).convert("RGBA")).astype(np.float32)
        a = img[..., 3] / 255
        W = a.shape[1]
        if "parts" in s:
            parts = [(q["text"], q["box"], q.get("font")) for q in s["parts"]]
        else:
            parts = [(x, (0, y0, W, y1), None) for x, (y0, y1) in zip(s["lines"], t.bands(a, len(s["lines"])))]
        fk = s["font"] if isinstance(s["font"], str) else s["font"][0]
        targets, fits, err = [t.prep(img, a, b, s) for _, b, _ in parts], [], 0
        for (x, _, own), (a0, f0, bb) in zip(parts, targets):
            st = dict(text=x, outline=s.get("outline", 0), shadow=s.get("shadow"), font=INSTEAD.get(own or fk, own or fk))
            # dark letters have a light edge one pixel wide (too faint for the fit to find its width)
            fix = dict(sx=1., sy=1.) if s.get("fill") == "dark" else None
            if name.startswith("yme"):      # the letters of a banner: one size and width, or they differ in weight
                fix = dict(size=BANNER[0] * t.S, xs=BANNER[1])
            if st["font"] == "script":      # several starts: H and P would end up in one another
                q, e = fit_painted.place(st, a0, bb)
            else:
                q, e = t.fit_line(st, a0, f0, bb, fix)
            fits.append((st, q))
        if s.get("uniform"):
            idx = [i for i, x in enumerate(parts) if len(x[0]) == 1]
            fix = {k: float(np.median([fits[i][1][k] for i in idx])) for k in ("size", "xs", "ow", "track")}
            for i in idx:
                fits[i] = (fits[i][0], t.fit_line(fits[i][0], *targets[i], fix)[0])
        err = sum(t.score(st, q, z[0], z[1]) for (st, q), z in zip(fits, targets)) / max(1, sum(float(z[0].sum()) for z in targets))
        # sizes and places in pixels of the original
        k = 1 / t.S
        lab = {"parts": [[st["text"], [int(v) for v in b], st["font"]] + [round(float(v), 4) for v in
                         (q["size"] * k, q["xs"], q["track"] * k, q["X"] * k, q["Y"] * k, q["ow"] if st["outline"] else 0,
                          q["sx"] if st["shadow"] else 0, q["sy"] if st["shadow"] else 0)]
                         for (st, q), (_, b, _) in zip(fits, parts)]}
        for x in ("fill", "uniform", "smooth", "gain", "pool", "rim", "even"):
            if s.get(x):
                lab[x] = s[x]
        if s.get("crisp"):
            lab["flat"] = 1
        if "parts" in s:
            lab["sheet"] = 1
        out[where[name]] = lab
        print("%-50s %.3f" % (where[name], err), flush=True)
    # one outline for all words of a file: they stand next to each other
    for f in {k.split("#")[0] for k in out}:
        ps = [p for k, v in out.items() if k.split("#")[0] == f for p in v["parts"] if p[8]]
        for p in ps:
            p[8] = round(float(np.median([q[8] for q in ps])), 4)
    if only:                                # the others stay as they are
        with open(os.path.join(HERE, "labels.json"), encoding="utf-8") as f:
            out = {**json.load(f), **out}
    with open(os.path.join(HERE, "labels.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write("{\n" + ",\n".join("%s: %s" % (json.dumps(k), json.dumps(v)) for k, v in sorted(out.items())) + "\n}\n")


if __name__ == "__main__":
    main()
