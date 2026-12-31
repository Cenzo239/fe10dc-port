#!/usr/bin/env python3
"""Build the "button-icons" mod: the game's Wii/Classic/GameCube button glyphs redrawn as Xbox,
PlayStation (draw_glyphs.py) or Nintendo Switch buttons (Kenney "Input Prompts", CC0), 6x the original size, or as the keys of the
keyboard. One mod with four variants (subfolders Xbox/, PlayStation/, Switch/,
Keyboard/), switched live by the mod menu ("Button icons").

Keyboard/ is a kit, not finished textures: keys/ (draw_keys.py), icon.png and icon_wide.png (the
sheets without their buttons) and cells.tsv (where they go). The game puts the keys the player has
bound into it (port/rvl-extra/keyicons.cpp).

    build_button_icons.py [--kenney DIR] --keys texkeys.tsv --src DIR [--hd DIR] --out MODDIR

--kenney  the buttons from the unpacked Kenney "Input Prompts" folder (contains "<set>/Vector/*.svg")
          for Xbox and PlayStation too
--keys    tools/mods/texkeys.py output (source, index, w, h, fmt, key, png)
--src     decoded original textures, named like the "png" column (upscale/work/src/all)
--hd      optional 4x upscales with the same names (upscale/work/pt/all); the button cells are
          pasted into them so the other icons on the shared sheet stay HD. Without it the
          original sheet is enlarged with nearest-neighbour.
--out     mod folder; writes <style>/textures/other/<key>.png and mod.ini, README.md, LICENSE.txt

The button glyphs share window/icon.cms (768x288, 24x24 cells) with the item and weapon icons,
and Aurora replaces whole textures, so the mod ships the whole sheet. icon_wide.cms is the same
layout squeezed to 18x24 cells for the game's 16:9 mode. Mapping: mapping.tsv (Wii button ->
controller position) and styles.tsv (position -> glyph per style) next to this file.

Needs Pillow and numpy, and with --kenney cairosvg (cairo from Homebrew: DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib).
Where cairo is not available (Windows), the resvg_py package (pip, wraps resvg, MPL-2.0) is used instead.
No game data is stored in the repo; everything game-derived is written to --out only.
"""
import argparse
import csv
import functools
import io
import os
import shutil
import sys

try:
    import cairosvg
except (ImportError, OSError):  # no native cairo (e.g. Windows): use resvg
    cairosvg = None
    try:
        import resvg_py
    except ImportError:  # a release package: pre-rendered .png next to each .svg
        resvg_py = None
from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SCALE = 6     # the controllers' sheets, with their half size beside them (_mip1): 4x was coarser than a large screen
KIT = 4       # the keyboard's kit
CELL = 24
OUTLINE = (20, 22, 30)  # dark backing behind letters and around the glyph


def read_mapping():
    rows = []
    with open(os.path.join(HERE, "mapping.tsv"), encoding="utf-8") as f:
        for line in f:
            if not line.strip() or line.startswith("#"):
                continue
            p = line.rstrip("\n").split("\t")
            p += [""] * (7 - len(p))
            rows.append(dict(sheet=p[0], row=int(p[1]), col=int(p[2]), span=int(p[3]), role=p[4],
                             button=p[5], note=p[6]))
    return rows


STYLES = ("Xbox", "PlayStation", "Switch")
KEYBOARD = "Keyboard"
SHOULDERS = ("lb", "rb", "lt", "rt")
SHEETS = (("window/icon.cms", 24), ("window/icon_wide.cms", 18))   # cell width: normal, for 16:9
SPARE = ((2, 5), (2, 7))   # row, column: the second halves of the Classic L and R, whose buttons take one cell here
WORDS = ((2, 30, "MAX"), (2, 31, "HALF"))   # row, column: the words over a laguz whose gauge is full or half full
WORD_BOX = 0.9, 13.0, 23.1, 21.8    # the letters in the 24 px cell, their outline (0.9 px) around them
KENNEY_SET = {"Xbox": "Xbox Series", "PlayStation": "PlayStation Series", "Switch": "Nintendo Switch"}


def read_styles():
    """role -> {style: glyph}"""
    out = {}
    with open(os.path.join(HERE, "styles.tsv"), encoding="utf-8") as f:
        for line in f:
            if not line.strip() or line.startswith("#"):
                continue
            p = line.rstrip("\n").split("\t")
            out[p[0]] = dict(zip(STYLES, p[1:4]))
    return out


@functools.lru_cache(None)
def open_png(path):
    return Image.open(path).convert("RGBA")


@functools.lru_cache(None)
def render_svg(path, size):
    """(the same picture for every caller: not to be changed)"""
    png_path = path[:-4] + ".png"
    if not cairosvg and not resvg_py and os.path.exists(png_path):
        # a release package: glyphs pre-rendered at 512 px (tools/mods/button_icons/prerender.py),
        # no SVG renderer needed on the player's computer
        return open_png(png_path).resize((size, size), Image.LANCZOS)
    if cairosvg:
        png = cairosvg.svg2png(url=path, output_width=size, output_height=size)
    else:
        png = bytes(resvg_py.svg_to_bytes(svg_path=path, width=size, height=size))
    return Image.open(io.BytesIO(png)).convert("RGBA")


def render_glyph(kenney, glyph, size):
    """glyph = (style, names, role) at size x size; "a+b" = union (first wins colour);
    "own:NAME" = glyphs/NAME.svg next to this script. Without kenney: our own drawing of its role,
    for Switch Kenney's."""
    style, names, role = glyph
    if not kenney and style == "Switch":
        import draw_svg
        ims = [draw_svg.render(os.path.join(HERE, "kenney", KENNEY_SET[style], "Vector", n + ".svg")) for n in names.split("+")]
        return functools.reduce(lambda under, im: Image.alpha_composite(im, under), ims).resize((size, size), Image.LANCZOS)
    if not kenney:
        import draw_glyphs   # numpy: only here
        return draw_glyphs.render(style, role).resize((size, size), Image.LANCZOS)
    vec = os.path.join(kenney, KENNEY_SET[style], "Vector")
    out = None
    for name in names.split("+"):
        if name.startswith("own:"):
            path = os.path.join(HERE, "glyphs", name[4:] + ".svg")
        else:
            path = os.path.join(vec, name + ".svg")
        im = render_svg(path, size)
        if out is None:
            out = im
        else:
            out = Image.alpha_composite(im, out)
    return out


def with_backing(im, ring):
    """Fill the glyph's holes (knocked-out letters) and a ring of `ring` px around it with a
    dark colour, so the glyph reads on any window background like the game's own icons."""
    a = im.getchannel("A").point(lambda v: 255 if v > 40 else 0)
    # inside = everything the outside flood fill does not reach
    w, h = a.size
    pad = Image.new("L", (w + 2, h + 2), 0)
    pad.paste(a, (1, 1))
    ImageDraw.floodfill(pad, (0, 0), 128)
    inside = pad.crop((1, 1, w + 1, h + 1)).point(lambda v: 0 if v == 128 else 255)
    if ring > 0:
        inside = inside.filter(ImageFilter.MaxFilter(2 * ring + 1))
    inside = inside.filter(ImageFilter.GaussianBlur(0.6))
    back = Image.new("RGBA", im.size, OUTLINE + (0,))
    back.putalpha(inside.point(lambda v: v * 235 // 255))
    return Image.alpha_composite(back, im)


@functools.lru_cache(None)   # icon.cms and icon_wide.cms take the same glyphs
def fit_glyph(kenney, glyph, box_w, box_h, ring):
    """Render glyph to fit box_w x box_h (pixels, final size) keeping its aspect. (Not to be changed)"""
    big = render_glyph(kenney, glyph, 1024)
    bbox = big.getchannel("A").getbbox()
    gw, gh = bbox[2] - bbox[0], bbox[3] - bbox[1]
    inner_w, inner_h = box_w - 2 * ring, box_h - 2 * ring
    s = min(inner_w / gw, inner_h / gh)
    size = max(8, round(1024 * s))
    im = render_glyph(kenney, glyph, size)  # re-render from vector at the final scale
    bb = im.getchannel("A").getbbox()
    im = im.crop(bb)
    canvas = Image.new("RGBA", (box_w, box_h), (0, 0, 0, 0))
    canvas.alpha_composite(im, ((box_w - im.width) // 2, (box_h - im.height) // 2))
    return with_backing(canvas, ring)


def save_levels(im, path):
    """with the half size as level 1: the game reads these pictures with GX_NEAR, and Aurora filters a replacement
    only when it has more than one level (jagged letters otherwise)"""
    im.save(path + ".png", optimize=True)
    im.convert("RGBa").resize((im.width // 2, im.height // 2), Image.BOX).convert("RGBA").save(path + "_mip1.png", optimize=True)


def clear_spare(im, cw, scale):
    for row, col in SPARE:
        im.paste((0, 0, 0, 0), (col * cw * scale, row * CELL * scale, (col + 1) * cw * scale, (row + 1) * CELL * scale))


def word_cell(text, orig, scale):
    """a word of the sheet as real letters, 24 px wide; its colours row by row from the player's own sheet"""
    import numpy as np
    from draw_shapes import font
    x0, y0, x1, y1 = WORD_BOX
    px = np.asarray(orig, "f4")
    lum = px[..., :3] @ np.array([.299, .587, .114], "f4") * (px[..., 3] > 127)
    at, colour = [], []
    for y in range(int(y0), CELL):
        on = lum[y] > max(90, .75 * lum[y].max())
        if on.sum() > 2:
            at.append(y + .5)
            colour.append(np.median(px[y][on][:, :3], 0))
    for _ in range(2):                                  # an even gradient below the white line at the top
        colour[2:-1] = [(colour[k - 1] + 2 * colour[k] + colour[k + 1]) / 4 for k in range(2, len(colour) - 1)]
    big = 4 * scale                                     # drawn at four times the size
    f = font(200)
    f = font(round(200 * (y1 - y0) * big / (f.getbbox("H")[3] - f.getbbox("H")[1])))
    left, _, right, _ = f.getbbox(text)
    _, top, _, bottom = f.getbbox("H")
    im = Image.new("L", (right - left, bottom - top))
    ImageDraw.Draw(im).text((-left, -top), text, font=f, fill=255)
    im = im.resize((round((x1 - x0) * big), round((y1 - y0) * big)), Image.LANCZOS)
    page = Image.new("L", (CELL * big, CELL * big))
    page.paste(im, (round(x0 * big), round(y0 * big)))
    rim = page                                          # grown by a round pen
    n = .9 * big
    for k in range(48):
        a = k * np.pi / 24
        rim = ImageChops.lighter(rim, ImageChops.offset(page, round(n * np.cos(a)), round(n * np.sin(a))))
    letters, rim = (np.asarray(m.resize((CELL * scale, CELL * scale), Image.BOX), "f4") / 255 for m in (page, rim))
    rows = (np.arange(CELL * scale) + .5) / scale
    c = np.stack([np.interp(rows, at, [k[i] for k in colour]) for i in range(3)], 1)[:, None]
    rgb = c * (letters / np.maximum(rim, 1e-6))[..., None]
    return Image.fromarray(np.dstack([rgb, rim * 255]).round().clip(0, 255).astype("u1"), "RGBA")


def set_words(im, orig, cw, scale):
    for row, col, text in WORDS:
        g = word_cell(text, orig.crop((col * cw, row * CELL, (col + 1) * cw, (row + 1) * CELL)), scale)
        if cw != CELL:
            g = g.convert("RGBa").resize((cw * scale, CELL * scale), Image.LANCZOS).convert("RGBA")
        im.paste(g, (col * cw * scale, row * CELL * scale))


def load_base(src_dir, hd_dir, png, w, h, scale):
    hd = os.path.join(hd_dir, png) if hd_dir else None
    if hd and os.path.exists(hd):
        im = Image.open(hd).convert("RGBA")
        if im.size == (w * 4, h * 4):
            if scale != 4:
                im = im.convert("RGBa").resize((w * scale, h * scale), Image.LANCZOS).convert("RGBA")
            return im, "hd"
    im = Image.open(os.path.join(src_dir, png)).convert("RGBA")
    return im.resize((w * scale, h * scale), Image.NEAREST), "original"


def find(dirpath, png):
    for root, _, files in os.walk(dirpath):
        if png in files:
            return root
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kenney")
    ap.add_argument("--keys", required=True)
    ap.add_argument("--src", required=True)
    ap.add_argument("--hd")
    ap.add_argument("--out", required=True)
    ap.add_argument("--style", choices=STYLES + (KEYBOARD,), help="only this one (build_all.py runs one process each)")
    ap.add_argument("--preview", help="also write a sheet of the glyph rows (original + each style)")
    args = ap.parse_args()

    keys = {}
    with open(args.keys, encoding="utf-8") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            keys[(r["source"], int(r["index"]))] = r

    mapping = read_mapping()
    styles = read_styles()
    ring = round(0.75 * SCALE)
    previews = []  # (label, image of rows 1-3 of icon.cms at 4x)

    def base_for(source, index, scale=SCALE):
        r = keys[(source, index)]
        w, h = int(r["w"]), int(r["h"])
        sd = find(args.src, r["png"])
        hd = find(args.hd, r["png"]) if args.hd else None
        if sd is None:
            sys.exit(f"missing decoded texture {r['png']} under {args.src}")
        im, kind = load_base(sd, hd, r["png"], w, h, scale)
        orig = Image.open(os.path.join(sd, r["png"])).convert("RGBA")
        return r, w, h, im, kind, orig

    def keyboard():
        kit = os.path.join(args.out, KEYBOARD)
        if os.path.isdir(kit):
            shutil.rmtree(kit)
        import draw_keys   # numpy: only here
        draw_keys.draw(os.path.join(kit, "keys"))
        with open(os.path.join(kit, "cells.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("# a picture and the texture it replaces, then its cells: x, y, w, h (pixels), "
                    "the width before the squeeze, the button that goes there\n")
            for source, cw in SHEETS:
                r, w, h, im, kind, orig = base_for(source, 0, KIT)
                name = os.path.basename(source)[:-4] + ".png"
                f.write("%s\t%s\n" % (name, r["key"]))
                for m in mapping:
                    if m["sheet"] != "icon":
                        continue
                    x0, y0, bw, bh = (v * KIT for v in (m["col"] * cw, m["row"] * CELL, m["span"] * cw, CELL))
                    im.paste(Image.new("RGBA", (bw, bh), (0, 0, 0, 0)), (x0, y0))
                    f.write("%d\t%d\t%d\t%d\t%d\t%s\n" % (x0, y0, bw, bh, m["span"] * CELL * KIT, m["role"]))
                clear_spare(im, cw, KIT)
                set_words(im, orig, cw, KIT)
                im.save(os.path.join(kit, name), optimize=True)
                print(f"{KEYBOARD}: kit of {r['key']}.png (base {kind})")

    if args.style in (None, KEYBOARD):
        keyboard()
    if args.style == KEYBOARD:
        return
    for style in [args.style] if args.style else STYLES:
        glyph = lambda role: (style, styles[role][style], role)  # noqa: E731
        tex = os.path.join(args.out, style, "textures", "other")
        if os.path.isdir(tex):
            shutil.rmtree(tex)
        os.makedirs(tex)

        # icon sheets: normal (24 px cells) and wide (18 px cells)
        for source, cw in SHEETS:
            r, w, h, im, kind, orig = base_for(source, 0)
            if source == "window/icon.cms" and not previews:
                ow = orig.width
                previews.append(("Original", orig.crop((0, CELL, ow, 4 * CELL)).resize(
                    (ow * SCALE, 3 * CELL * SCALE), Image.NEAREST)))
            for m in mapping:
                if m["sheet"] != "icon":
                    continue
                x0 = m["col"] * cw * SCALE
                y0 = m["row"] * CELL * SCALE
                bw = m["span"] * cw * SCALE
                bh = CELL * SCALE
                # render at the unsqueezed width, then squeeze like the game's wide sheet
                full_w = m["span"] * CELL * SCALE
                glyph_w = full_w
                if m["span"] > 1 and m["role"] in SHOULDERS:   # not much larger than in one cell
                    glyph_w = round(1.25 * CELL * SCALE)
                g = fit_glyph(args.kenney, glyph(m["role"]), glyph_w, bh, ring)
                if glyph_w != full_w:
                    cell = Image.new("RGBA", (full_w, bh), (0, 0, 0, 0))
                    cell.alpha_composite(g, ((full_w - glyph_w) // 2, 0))
                    g = cell
                if bw != full_w:
                    g = g.resize((bw, bh), Image.LANCZOS)
                im.paste(Image.new("RGBA", (bw, bh), (0, 0, 0, 0)), (x0, y0))
                im.alpha_composite(g, (x0, y0))
            clear_spare(im, cw, SCALE)
            set_words(im, orig, cw, SCALE)
            save_levels(im, os.path.join(tex, r["key"]))
            print(f"{style}: {source}[0] -> {r['key']}.png (base {kind})")
            if source == "window/icon.cms":
                previews.append((style, im.crop((0, CELL * SCALE, im.width, 4 * CELL * SCALE))))

        # ctrlinfo.tpl: GameCube control overlay glyphs (whole small textures)
        for m in mapping:
            if not m["sheet"].startswith("ctrl"):
                continue
            idx = int(m["sheet"][4:])
            r, w, h, im, kind, orig = base_for("window/ctrlinfo.tpl", idx)
            W, H = w * SCALE, h * SCALE
            if idx == 2:
                # big A on its dish: keep the dish, cover the green ball (about 44 of 64 px)
                d = round(44 * SCALE * 0.98)
                g = fit_glyph(args.kenney, glyph(m["role"]), d, d, ring)
                im.alpha_composite(g, ((W - d) // 2, (H - d) // 2))
            else:
                sz = min(W, H)
                wide = m["role"] in SHOULDERS
                g = fit_glyph(args.kenney, glyph(m["role"]), W if wide else sz, sz, ring)
                im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
                im.alpha_composite(g, ((W - g.width) // 2, (H - g.height) // 2))
            save_levels(im, os.path.join(tex, r["key"]))
            print(f"{style}: window/ctrlinfo.tpl[{idx}] -> {r['key']}.png (base {kind})")

    if args.style and args.style != STYLES[0]:   # the mod's own files: once
        return
    with open(os.path.join(args.out, "mod.ini"), "w", encoding="utf-8") as f:
        f.write("[mod]\nname = Button Icons\n"
                "description = Wii button icons shown as Xbox, PlayStation or Switch buttons "
                "or as your keys\n"
                "priority = 10\ndefault = on\ncategories = ignore\n"
                "variants = " + ", ".join(STYLES + (KEYBOARD,)) + "\n")
    # copies carry a provenance line (the repo's game-data guard refuses files identical to
    # anything in a mods folder, so the mod copies must differ from the sources)
    for name, mark in (("README.md", "\n<!-- generated by tools/mods/button_icons -->\n"),
                       ("LICENSE.txt", "\n(generated by tools/mods/button_icons)\n"),
                       ("mapping.tsv", "# generated by tools/mods/button_icons\n"),
                       ("styles.tsv", "# generated by tools/mods/button_icons\n")):
        with open(os.path.join(HERE, name), encoding="utf-8") as f:
            text = f.read()
        with open(os.path.join(args.out, name), "w", encoding="utf-8") as f:
            f.write(text + mark)

    if args.preview:
        W = max(im.width for _, im in previews)
        H = sum(im.height + 24 for _, im in previews)
        sheet = Image.new("RGBA", (W, H), (58, 64, 96, 255))
        dr = ImageDraw.Draw(sheet)
        y = 0
        for name, im in previews:
            dr.text((4, y + 2), name, fill=(255, 255, 0, 255))
            sheet.alpha_composite(im, (0, y + 20))
            y += im.height + 24
        sheet.save(args.preview)


if __name__ == "__main__":
    main()
