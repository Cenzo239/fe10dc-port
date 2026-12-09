#!/usr/bin/env python3
"""Prototype: high-resolution glyph sheets for the game's bitmap fonts (sharp text).

Each Fonts/*.cms holds GX I4 sheets (256x256) plus a glyph table (font.py). The game binds the
sheets as textures straight from the file, so a 4x sheet with the same layout replaces them
through the texture replacement (texkeys.py lists their keys; mods.cpp category "fonts").

Every glyph is drawn from a vector font at ONE size per script (matched to the original's
median ink height), on the original baseline and centred on the original ink box, so the
game's spacing table (advance, offsets) still fits. A first version stretched each glyph into
its original ink box; that made stroke weights and proportions uneven (2026-11-15).
Output: RGBA PNG, all four channels = intensity (what GX I4 samples as).

All metrics (size, horizontal condensing) are computed once per script over all sheets, so
every glyph gets the same size and weight. The original font is narrow, so the vector font is
condensed by one common factor; only the few glyphs still too wide for their box get squeezed
further. Overflow of a pixel at the top/bottom is clipped rather than shrinking the glyph.

Needs Pillow (upscale/venv). Usage:
  font_hd.py FONT.cms OUTDIR VECTOR_FONT [--latin VECTOR_FONT] [--scale 4]
VECTOR_FONT ("file.ttc#N" selects face N) is used for all glyphs, --latin overrides it for single-byte (Latin) codes.
"""
import argparse
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(HERE)), "tools", "formats"))
from font import Font  # noqa: E402
from lz10 import load  # noqa: E402


def char_of(code):
    """Single-byte codes are Windows-1252 on the US disc (accented Latin at 0x80..0xFF, where
    Shift-JIS would have half-width katakana); two-byte codes are Shift-JIS."""
    try:
        if code < 0x100:
            return bytes([code]).decode("cp1252")
        return bytes([code >> 8, code & 0xFF]).decode("shift_jis")
    except UnicodeDecodeError:
        return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cms")
    ap.add_argument("outdir", help="writes Fonts_<font>_sheet<N>.png for every sheet")
    ap.add_argument("font")
    ap.add_argument("--latin")
    ap.add_argument("--scale", type=int, default=4)
    a = ap.parse_args()
    S = a.scale
    f = Font(load(a.cms))
    W, H = f.sheet_width, f.sheet_height
    origs = []
    for i in range(f.sheet_count):
        rows = f.sheet_pixels(i)
        origs.append(Image.frombytes("L", (W, H), bytes(v for r in rows for v in r)))
    fonts = {}

    def vfont(path, size):
        k = (path, size)
        if k not in fonts:
            file, _, idx = path.partition("#")  # "font.ttc#N" picks a face in a collection
            fonts[k] = ImageFont.truetype(file, size, index=int(idx or 0))
        return fonts[k]

    # All metrics are global per script (Latin / Japanese) over ALL sheets of the font, so every
    # glyph gets the same size, the same horizontal condensing and the same stroke weight.
    items = []
    for g in f.glyphs.values():
        if not g["w"] or not g["h"]:
            continue
        ch = char_of(g["code"])
        box = origs[g["sheet"]].crop((g["x"], g["y"], g["x"] + g["w"], g["y"] + g["h"]))
        ink = box.point(lambda v: 255 if v > 40 else 0).getbbox()
        if ch is None or ink is None or ch.isspace():
            continue
        latin = g["code"] < 0x100
        items.append((g, ch, ink, latin, a.latin if (a.latin and latin) else a.font))
    ref = 200
    hr, wr = {}, {}
    for g, ch, ink, latin, path in items:
        if not (ch.isalnum() and (not latin or ch.isupper() or ch.isdigit())):
            continue
        vb = vfont(path, ref).getbbox(ch, anchor="ls")
        if vb[3] - vb[1] > 0 and vb[2] - vb[0] > 0:
            hr.setdefault(latin, []).append((ink[3] - ink[1]) / (vb[3] - vb[1]))
    med = lambda v: sorted(v)[len(v) // 2]
    pct = lambda v, q: sorted(v)[int(len(v) * q)]
    # Latin: median cap height; Japanese boxes are tight, so size so that 3/4 of them fit
    size = {k: max(4, int(round((med(v) if k else pct(v, 0.25)) * ref * S))) for k, v in hr.items()}
    # horizontal condensing: the original font is narrow; one factor per script so that the
    # typical glyph fits the original ink width
    for g, ch, ink, latin, path in items:
        px = size.get(latin) or size.get(not latin)
        vb = vfont(path, px).getbbox(ch, anchor="ls")
        if vb[2] - vb[0] > 2 * S and ch.isalnum():
            wr.setdefault(latin, []).append(min(1.0, (ink[2] - ink[0]) * S / (vb[2] - vb[0])))
    cond = {k: med(v) for k, v in wr.items()}

    outs = [Image.new("L", (W * S, H * S), 0) for _ in range(f.sheet_count)]
    squeezed = 0
    for g, ch, ink, latin, path in items:
        px = size.get(latin) or size.get(not latin)
        fnt = vfont(path, px)
        vb = fnt.getbbox(ch, anchor="ls")
        vw, vh = vb[2] - vb[0], vb[3] - vb[1]
        if vw <= 0 or vh <= 0:
            continue
        bw, bh = g["w"] * S, g["h"] * S
        base = g["y_off"] * S  # baseline, measured from the box top
        pad = vh + bh
        tmp = Image.new("L", (vw + 4, bh + 2 * pad), 0)
        ImageDraw.Draw(tmp).text((2 - vb[0], base + pad), ch, fill=255, font=fnt, anchor="ls")
        tb = tmp.getbbox()
        if tb is None:
            continue
        top = tb[1] - pad
        glyph = tmp.crop(tb)
        gw, gh = glyph.size
        c = cond.get(latin, 1.0)
        if gw * c > bw:  # rare: still too wide after the common condensing
            c = bw / gw
            squeezed += 1
        glyph = glyph.resize((max(1, int(round(gw * c))), gh), Image.LANCZOS)
        gw = glyph.size[0]
        # no vertical scaling; keep the glyph inside the box by moving it at most a few pixels
        if gh <= bh:
            top = max(0, min(bh - gh, top))
        cx = (ink[0] + ink[2]) / 2 * S
        left = int(round(max(0, min(bw - gw, cx - gw / 2))))
        cell = Image.new("L", (bw, bh), 0)
        cell.paste(glyph, (left, top))
        outs[g["sheet"]].paste(cell, (g["x"] * S, g["y"] * S))
    os.makedirs(a.outdir, exist_ok=True)
    stem = os.path.splitext(os.path.basename(a.cms))[0]
    for i, o in enumerate(outs):
        Image.merge("RGBA", (o, o, o, o)).save(os.path.join(a.outdir, "Fonts_%s_sheet%d.png" % (stem, i)))
    print("%s: %d glyphs, %d sheets, size %s px, condense %s, %d squeezed extra" % (
        stem, len(items), len(outs), size, {k: round(v, 2) for k, v in cond.items()}, squeezed))


if __name__ == "__main__":
    main()
