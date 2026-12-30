#!/usr/bin/env python3
"""Draw the key caps and mouse pictures of the button-icons mod's Keyboard set. Our own drawings, CC0.

    draw_keys.py OUT [--preview PNG]

Writes OUT/<file>.png (128 px high, as wide as the picture) and OUT/keys.tsv: name, file, wide file.
name is what the game calls the input (port/rvl-extra/input.cpp: what is printed on the key, or
"Mouse Left"). The square picture fits a cell of the game's icon sheet; the wide one, where there is
one, has the word on it and is used where there is room. The game puts them where the player's own
bindings need them (port/rvl-extra/keyicons.cpp).

To add a key: a row in KEYS. Look at --preview.
"""
import argparse
import functools
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from draw_shapes import K, SIZE, X, Y, Pen, box, circle, cover, font, polygon, segment, union  # noqa: E402

HEIGHT = 128
INK = (30, 33, 42)
FACE = (240, 242, 246)
ACCENT = (24, 118, 242)     # the mouse button that is meant

# name -> what is on the square cap (a word, two lines, or a sign of SIGNS), the word of the wide cap
KEYS = {
    "Return": ("enter", "Enter"), "Escape": ("Esc", ""), "Backspace": ("backspace", ""), "Tab": ("Tab", ""),
    "Space": ("space", "Space"), "CapsLock": ("Caps", ""), "PrintScreen": ("Prt|Sc", ""), "ScrollLock": ("Scr|Lk", ""),
    "Pause": ("Pau|se", "Pause"), "Insert": ("Ins", ""), "Home": ("Home", ""), "PageUp": ("Pg|Up", ""), "Delete": ("Del", ""),
    "End": ("End", ""), "PageDown": ("Pg|Dn", ""), "Up": ("up", ""), "Down": ("down", ""), "Left": ("left", ""),
    "Right": ("right", ""), "Left+Right": ("left right", ""), "Up+Down": ("up down", ""), "Arrows": ("arrows", ""), "Numlock": ("Num|Lk", ""), "Application": ("menu", ""), "Menu": ("menu", ""),
    "Left Ctrl": ("Ctrl", ""), "Right Ctrl": ("Ctrl", ""), "Left Shift": ("shift", "Shift"),
    "Right Shift": ("shift", "Shift"), "Left Alt": ("Alt", ""), "Right Alt": ("Alt", ""), "AltGr": ("Alt|Gr", ""),
    "Left GUI": ("Win", ""), "Right GUI": ("Win", ""), "Left Windows": ("Win", ""), "Right Windows": ("Win", ""),
    "Left Command": ("Cmd", ""), "Right Command": ("Cmd", ""), "Left Option": ("Opt", ""), "Right Option": ("Opt", ""),
    "Keypad Enter": ("Num|enter", ""), "Ae": ("\u00c4", ""), "Oe": ("\u00d6", ""), "Ue": ("\u00dc", ""), "ss": ("\u00df", ""),
}
KEYS.update({chr(c): (chr(c), "") for c in range(0x21, 0x7F) if not chr(c).islower()})
KEYS.update({"F%d" % i: ("F%d" % i, "") for i in range(1, 25)})
KEYS.update({"Keypad " + c: ("Num|" + c, "") for c in "0123456789./*-+="})
MOUSE = ("Left", "Middle", "Right", "Back", "Forward", "Side Button", "Wheel Up", "Wheel Down", "Wheel")
PUNCTUATION = {"/": "slash", "\\": "backslash", ":": "colon", "*": "star", "?": "question", '"': "quote", "<": "less",
               ">": "greater", "|": "bar", ".": "period", "%": "percent", "#": "hash", "&": "and", "'": "apostrophe"}


def arrow(way, s=1.0, x=32.0, y=30.0):
    pts = [(0, -10.5 * s), (11 * s, 7 * s), (-11 * s, 7 * s)]
    for _ in range({"up": 0, "right": 1, "down": 2, "left": 3}[way]):
        pts = [(-b, a) for a, b in pts]
    return polygon([(x + a, y + b) for a, b in pts], 1.8 * s)


def enter(s=1.0, x=32.0, y=30.0):
    def at(a, b):
        return x + a * s, y + b * s
    return union(segment(at(13, -10), at(13, 4), 2.6 * s), segment(at(13, 4), at(-6, 4), 2.6 * s),
                 polygon([at(-16, 4), at(-6, -4.5), at(-6, 12.5)], 1.2 * s))


def sign(name):
    if name == "left right":
        return union(arrow("left", 0.95, 18.5), arrow("right", 0.95, 45.5))
    if name == "up down":
        return union(arrow("up", 0.92, 32, 18), arrow("down", 0.92, 32, 42))
    if name == "arrows":
        return union(arrow("up", 0.62, 32, 15.5), arrow("down", 0.62, 32, 44.5), arrow("left", 0.62, 17.5), arrow("right", 0.62, 46.5))
    if name in ("up", "down", "left", "right"):
        return arrow(name)
    if name == "enter":
        return enter()
    if name == "space":
        return union(segment((16, 28), (16, 37), 2.6), segment((16, 37), (48, 37), 2.6), segment((48, 28), (48, 37), 2.6))
    if name == "shift":
        d = union(polygon([(32, 15), (47, 31), (17, 31)], 1.2), box(24.5, 30, 39.5, 44, 1.5))
        return np.abs(d + 1.7) - 1.7
    if name == "backspace":
        d = np.abs(polygon([(12.5, 30), (24, 18), (50, 18), (50, 42), (24, 42)], 2.0) + 1.4) - 1.6
        return union(d, segment((30, 24.5), (41, 35.5), 1.9), segment((41, 24.5), (30, 35.5), 1.9))
    if name == "menu":
        return union(*[segment((20, y), (44, y), 2.2) for y in (21, 30, 39)])
    return None


def plastic(p, d, lip, top, bottom):
    """a light key: dark rim, its front side below, the lit top face"""
    p.paint(cover(d), (16, 17, 22))
    v = np.clip((Y - top) / (bottom - top), 0, 1)
    p.paint(cover(d + 1.9), np.stack([150 - 40 * v, 154 - 40 * v, 168 - 40 * v], -1))
    up = np.roll(d, -round(lip * K), 0)
    face = np.maximum(d + 1.9, up + 1.9 + 0.6)
    shade = (1.02 - 0.13 * v)[..., None]
    p.paint(cover(face), np.clip(np.asarray(FACE, np.float32) * shade, 0, 255))
    ring = cover(face) * (1 - cover(face + 1.1))
    p.paint(ring * np.clip(1.15 - 1.6 * v, 0, 1), (255, 255, 255))


def word(p, s, h, x=32.0, y=30.0, wide=50.0):
    """dark letters, at most `wide` grid units"""
    f = font(200)
    t, b = f.getbbox("H")[1::2]
    size = 200 * h * K / (b - t)
    x0, _, x1, _ = font(round(size)).getbbox(s)
    size *= min(1.0, wide * K / (x1 - x0))
    f = font(round(size))
    x0, _, x1, _ = f.getbbox(s)
    t, b = f.getbbox("H")[1::2]
    if len(s) == 1 and not s.isalnum():
        y0, y1 = f.getbbox(s)[1::2]
        if y1 - y0 < (b - t) * 0.75 or y1 > b + 2:      # a comma, a minus: larger, but where it belongs
            f = font(round(size * 1.25))
            x0, _, x1, _ = f.getbbox(s)
            t, b = f.getbbox("H")[1::2]
    im = Image.new("L", (SIZE, SIZE))
    ImageDraw.Draw(im).text((x * K - (x0 + x1) / 2, y * K - (t + b) / 2), s, font=f, fill=255)
    p.paint(np.asarray(im, np.float32) / 255, INK)


@functools.lru_cache(None)
def blank(x0, y0, x1, y1, r, lip):
    p = Pen()
    plastic(p, box(x0, y0, x1, y1, r), lip, y0, y1)
    return p


def key(*shape):
    """a key without a sign; each shape is painted once"""
    p, b = Pen(), blank(*shape)
    p.rgb, p.a = b.rgb.copy(), b.a.copy()
    return p


def square(label):
    p = key(4, 4, 60, 61, 11, 5.0)
    d = sign(label)
    if d is not None:
        p.paint(cover(d), INK)
    elif len(label) > 1 and "|" in label:
        a, b = label.split("|", 1)
        if len(b) == 1 or b == "enter":     # the number pad: small Num, large key
            word(p, a, 9.5, y=16.5, wide=40)
            if b == "enter":
                p.paint(cover(enter(0.78, y=38)), INK)
            else:
                word(p, b, 20, y=37)
        else:
            word(p, a, 14, y=20, wide=44)
            word(p, b, 14, y=40, wide=44)
    else:
        word(p, label, {1: 29, 2: 23, 3: 18}.get(len(label), 16), wide=46 if len(label) > 2 else 42)
    return p


def wide(label):
    """the same height as a square cap once it is cut out: 57 units there, 32 here"""
    k = 32 / 57
    w = {5: 62}.get(len(label), 50)
    p = key(32 - w / 2, 16, 32 + w / 2, 48, 11 * k, 5.0 * k)
    word(p, label, 13, y=30.6, wide=w - 12)
    return p


def mouse(what):
    p = Pen()
    body = box(13, 3, 51, 61, (18, 18, 19, 19))
    if what in ("Back", "Forward", "Side Button"):         # the thumb's buttons, on the left side
        for name, y0, y1 in (("Forward", 19, 31), ("Back", 33, 45)):
            d = box(6, y0, 20, y1, 4)
            p.paint(cover(d), (16, 17, 22))
            p.paint(cover(d + 1.9), ACCENT if name == what or what == "Side Button" else (176, 180, 192))
    plastic(p, body, 2.0, 3, 61)
    inside = body + 2.4
    top = np.maximum(inside, Y - 28)
    side = {"Left": np.maximum(top, X - 31), "Right": np.maximum(top, 33 - X)}.get(what)
    if side is not None:
        v = np.clip((Y - 3) / 25, 0, 1)
        c = np.asarray(ACCENT, np.float32)
        p.paint(cover(side), c + (255 - c) * (0.30 * (1 - v))[..., None])
    for d in (np.maximum(np.abs(Y - 28.6) - 0.75, inside), np.maximum(np.abs(X - 32) - 0.75, top)):
        p.paint(cover(d), (92, 96, 110))
    big = what in ("Middle", "Wheel", "Wheel Up", "Wheel Down")
    pill = box(27.2, 8.5, 36.8, 25.5, 4.8) if big else box(28.7, 10.5, 35.3, 22.5, 3.3)
    p.paint(cover(pill - 1.3), (16, 17, 22))
    p.paint(cover(pill), ACCENT if big else (150, 154, 168))
    if what.startswith("Wheel"):            # turning: arrows above and below the middle of the mouse
        for name, y in (("up", 37), ("down", 50)):
            on = what == "Wheel" or what == "Wheel " + name.title()
            p.paint(cover(arrow(name, 0.62, 32, y)), INK if on else (188, 191, 201))
    return p


def finish(p):
    im = p.done()
    im = im.crop(im.getchannel("A").getbbox())
    return im.resize((max(1, round(im.width * HEIGHT / im.height)), HEIGHT), Image.LANCZOS)


def file_name(name):
    if len(name) == 1 or name.startswith("Keypad ") and len(name) == 8:
        c = PUNCTUATION.get(name[-1], name[-1])
        name = name[:-1] + (c if len(c) > 1 or c.isalnum() else "u%02x" % ord(c))
    return name.lower().replace(" ", "_")


def draw(out, preview=None):
    """all pictures and keys.tsv into the folder out"""
    os.makedirs(out, exist_ok=True)
    pool = ThreadPoolExecutor(min(8, os.cpu_count() or 1))
    jobs, rows = {}, []

    def job(kind, what):
        if (kind, what) not in jobs:
            jobs[kind, what] = pool.submit(lambda: finish(kind(what)))
        return jobs[kind, what]

    for name, (label, big) in KEYS.items():
        rows.append((name, file_name(name), job(square, label), job(wide, big) if big else None))
    for what in MOUSE:
        rows.append(("Mouse " + what, file_name("Mouse " + what), job(mouse, what), None))
    files = [(im, file + ".png") for _, file, im, _ in rows] + [(big, file + "_wide.png") for _, file, _, big in rows if big]
    # a copy each: Pillow keeps the options of a save in the image, and some keys share one
    list(pool.map(lambda j: j[0].result().copy().save(os.path.join(out, j[1]), optimize=True), files))
    with open(os.path.join(out, "keys.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# from tools/mods/button_icons/draw_keys.py: the input, its picture, its wide picture\n")
        for name, file, im, big in rows:
            f.write("%s\t%s.png\t%s\n" % (name, file, file + "_wide.png" if big else ""))
    if preview:
        ims = [r[2].result() for r in rows] + [r[3].result() for r in rows if r[3]]
        sheet = Image.new("RGBA", (1500, 1120), (24, 46, 40, 255))
        x = y = 8
        for im in ims:
            if x + im.width // 2 > 1490:
                x, y = 8, y + 72
            sheet.alpha_composite(im.resize((im.width // 2, 64), Image.LANCZOS), (x, y))
            x += im.width // 2 + 8
        for h in (45, 32, 24):
            x, y = 8, y + 76
            for im in [i for i, r in zip(ims, rows) if r[0] in "WASDQEVRFCMZP" or r[0] in ("Escape", "Tab", "Space", "Return", "F5", "F9", "F1", "PageUp", "Up", "Down")
                       or r[0].startswith("Mouse")] + ims[len(rows):]:
                g = im.resize((round(im.width * h / 128), h), Image.LANCZOS)
                if x + g.width > 1490:
                    break
                sheet.alpha_composite(g, (x, y))
                x += g.width + 6
        sheet.save(preview)
    print("%d pictures -> %s" % (len(rows), out))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--preview", help="all pictures on one")
    a = ap.parse_args()
    draw(a.out, a.preview)

if __name__ == "__main__":
    main()
