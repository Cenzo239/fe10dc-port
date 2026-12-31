"""The buttons of the controllers, drawn here: no download, no SVG renderer, only Pillow and numpy. Taken over
from the Path of Radiance port (fe9-port, tools/mods/button_icons/draw_glyphs.py). Our own drawings, CC0, no
artwork by Microsoft, Sony or Nintendo.

    draw_glyphs.py PREVIEW.png      all of them on one picture

render(style, role) gives one, 512 x 512. To change a button: edit its function below (coordinates on a 64 x 64
grid, centre 32,32) and look at the preview. A role of styles.tsv is drawn by the function of the same name. A
shape is a distance field in grid units (negative inside); body() turns any shape into a moulded, lit button.
"""
import functools
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from draw_shapes import K, SIZE, X, Y, Pen, box, circle, cover, font, polygon, segment, union  # noqa: E402

LIGHT = (-0.32, -0.95)     # from the top, a little left

WHITE = (244, 246, 250)
BLACK = (33, 35, 41)       # the plastic of the face buttons
SHELL = (52, 55, 64)       # shoulders, d-pad, small buttons
LETTER = {"south": "A", "east": "B", "west": "X", "north": "Y"}
XBOX = {"south": (112, 214, 78), "east": (250, 82, 70), "west": (72, 160, 255), "north": (255, 200, 40)}
PS = {"south": (120, 174, 250), "east": (255, 100, 104), "west": (240, 140, 208), "north": (64, 220, 176)}
SHOULDER = {
    "Xbox": {"lb": "LB", "rb": "RB", "lt": "LT", "rt": "RT"},
    "PlayStation": {"lb": "L1", "rb": "R1", "lt": "L2", "rt": "R2"},
    "Switch": {"lb": "L", "rb": "R", "lt": "ZL", "rt": "ZR"},
}


def blur(m, r):
    im = Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8))
    return np.asarray(im.filter(ImageFilter.GaussianBlur(r * K)), np.float32) / 255


class Button(Pen):
    def body(self, d, base, rim=1.5, dome=1.0):
        """a moulded button: metal rim, dark groove, domed face with a gloss on its upper half"""
        gy, gx = np.gradient(d)
        n = np.hypot(gx, gy) + 1e-6
        lit = (gx * LIGHT[0] + gy * LIGHT[1]) / n          # -1 edge away from the light, 1 towards it
        ys = Y[cover(d) > 0.5]
        top, bottom = float(ys.min()), float(ys.max())
        v = np.clip((Y - top) / (bottom - top), 0, 1)
        r = np.clip(0.5 + 0.5 * lit, 0, 1) ** 1.5
        self.paint(cover(d), np.stack([72 + 168 * r, 76 + 168 * r, 88 + 162 * r], -1))
        self.paint(cover(d + rim), (8, 9, 12))
        f = d + rim + 0.55
        face = cover(f)
        shade = 1.35 - 0.62 * v
        edge = np.clip(1 + f / 4.5, 0, 1) ** 2             # the bevel, strongest at the edge
        shade = shade + edge * (0.95 * lit - 0.12) * dome
        self.paint(face, np.clip(np.asarray(base, np.float32) * shade[..., None], 0, 255))
        w = float((X[cover(d) > 0.5]).max() - X[cover(d) > 0.5].min())
        gloss = cover(f + 1.3) * np.clip(1 - np.hypot((X - 32) / (w * 0.62), (Y - top) / ((bottom - top) * 0.56)), 0, 1)
        self.paint(np.clip(gloss * 0.62 * dome, 0, 0.42), (255, 255, 255))

    def ink(self, m, colour, glow=0.0):
        """a symbol printed on a button: shadow below it, a little lighter at its top"""
        if glow:
            self.paint(blur(m, 2.2) * glow * self.a, colour)
        self.paint(np.roll(blur(m, 0.5), round(0.8 * K), 0) * 0.75 * self.a, (0, 0, 0))
        ys = Y[m > 0.5]
        v = np.clip((Y - ys.min()) / (ys.max() - ys.min() + 1e-6), 0, 1)
        c = np.asarray(colour, np.float32)
        light = c + (255 - c) * 0.28
        self.paint(m, light + (c - light) * v[..., None])

    def text(self, s, h, colour, x=32, y=32, glow=0.0):
        """capitals h grid units high, centred on what is really drawn"""
        f = font(200)
        t, b = f.getbbox("H")[1::2]
        f = font(round(200 * h * K / (b - t)))
        x0, y0, x1, y1 = f.getbbox(s)
        im = Image.new("L", (SIZE, SIZE))
        ImageDraw.Draw(im).text((x * K - (x0 + x1) / 2, y * K - (y0 + y1) / 2), s, font=f, fill=255)
        self.ink(np.asarray(im, np.float32) / 255, colour, glow)

    def arrow(self, x, y, way, size=5.0):
        """a small solid triangle that points up, down, left or right"""
        pts = [(0, -size * 0.62), (size, size * 0.62), (-size, size * 0.62)]
        for _ in range({"up": 0, "right": 1, "down": 2, "left": 3}[way]):
            pts = [(-b, a) for a, b in pts]
        d = polygon([(x + a, y + b) for a, b in pts], 0.7)
        self.paint(cover(d - 1.5), (10, 11, 15))
        self.paint(cover(d), WHITE)


# --- the buttons: f(pen, style, role) ---

def face(p, style, role):
    p.body(circle(26), BLACK)
    if style != "PlayStation":
        p.text(LETTER[role], 27, XBOX[role] if style == "Xbox" else WHITE, glow=0.3 if style == "Xbox" else 0)
        return
    if role == "south":
        d = union(segment((22.5, 22.5), (41.5, 41.5), 2.6), segment((41.5, 22.5), (22.5, 41.5), 2.6))
    elif role == "east":
        d = np.abs(circle(12.2)) - 2.5
    elif role == "west":
        d = np.abs(box(21.5, 21.5, 42.5, 42.5, 1)) - 2.5
    else:
        d = np.abs(polygon([(32, 18.5), (44.6, 39.5), (19.4, 39.5)], 0.6)) - 2.4
    p.ink(cover(d), PS[role], 0.3)


def shoulder(p, style, role):
    """bumpers are flat, triggers tall; the outer corner is the round one"""
    left, trigger = role[0] == "l", role[1] == "t"
    big, y0 = (22, 10) if trigger else (15, 17)
    inner = 9 if trigger else 6
    p.body(box(2, y0, 62, 49, (big, inner, 6, 7) if left else (inner, big, 7, 6)), SHELL)
    # the build makes both equally high in their cells: a trigger's letters are drawn larger and in its middle,
    # so that LT stands beside LB in a help bar in the same size and on the same line
    p.text(SHOULDER[style][role], 22 if trigger else 18.5, WHITE, 32.5 if left else 31.5, 30.2 if trigger else 33.5)


def stick(p, style, role):
    letter, way = role[0].upper(), role[3:]
    press = way == "press"
    r = 26 if not way or press else 17
    p.body(circle(r), SHELL, dome=0.6)
    p.body(circle(r * 0.74), BLACK, rim=0.9, dome=-0.7)      # the hollow for the thumb
    p.text(letter + ("3" if style == "PlayStation" else "S") if press else letter, r * (0.56 if press else 0.72), WHITE)
    if press:
        return
    if way in ("v", "all"):
        p.arrow(32, 8, "up", 7)
        p.arrow(32, 56, "down", 7)
    if way in ("h", "all"):
        p.arrow(8, 32, "left", 7)
        p.arrow(56, 32, "right", 7)


def dpad(p, style, role):
    way = role[5:]     # "" and "all": the whole cross
    if style == "PlayStation":     # four keys that point at the centre
        keys = []
        for turn in range(4):
            pts = [(-6, -24), (6, -24), (6, -11.5), (0, -5), (-6, -11.5)]
            for _ in range(turn):
                pts = [(-b, a) for a, b in pts]
            keys.append(polygon([(32 + a, 32 + b) for a, b in pts], 1.8))
        for d in keys:
            p.body(d, SHELL, rim=1.2)
        at = 15
    else:
        p.body(union(box(6, 23, 58, 41, 3.5), box(23, 6, 41, 58, 3.5)), SHELL)
        p.body(circle(6), BLACK, rim=0.6, dome=-0.6)
        at = 14
    for name, x, y in (("up", 32, at), ("down", 32, 64 - at), ("left", at, 32), ("right", 64 - at, 32)):
        if way in ("", "all") or (way == "v") == (name in ("up", "down")):
            p.arrow(x, y, name, 4.2)


def start(p, style, role):
    p.body(circle(26), SHELL)
    if style == "Switch":
        d = union(segment((32, 19.5), (32, 44.5), 3.4), segment((19.5, 32), (44.5, 32), 3.4))
    else:
        d = union(*[segment((21.5, y), (42.5, y), 2.3) for y in (23, 32, 41)])
    p.ink(cover(d), WHITE)


def back(p, style, role):
    p.body(circle(26), SHELL)
    if style == "Switch":
        d = segment((19.5, 32), (44.5, 32), 3.4)
    elif style == "PlayStation":   # Create: three rays
        d = union(segment((32, 19), (32, 31), 2.3), segment((19.5, 25), (25.5, 35), 2.3),
                  segment((44.5, 25), (38.5, 35), 2.3))
    else:                          # View: one window in front of another
        d = np.abs(box(27, 28, 45, 44, 2)) - 1.7
        d = union(d, np.maximum(np.abs(box(19, 20, 37, 36, 2)) - 1.7, -(box(27, 28, 45, 44, 2) - 3.4)))
    p.ink(cover(d), WHITE)


def guide(p, style, role):
    p.body(circle(26), SHELL)
    if style == "PlayStation":
        p.text("PS", 17, WHITE)
        return
    d = union(polygon([(32, 18), (46, 31), (18, 31)], 1.2), box(22.5, 29, 41.5, 45, 1.5))
    p.ink(cover(np.maximum(d, -box(29, 36, 35, 47))), WHITE)


DRAW = {"start": start, "back": back, "guide": guide}
DRAW.update(dict.fromkeys(LETTER, face))
DRAW.update(dict.fromkeys(("lb", "rb", "lt", "rt"), shoulder))


@functools.lru_cache(None)
def render(style, role):
    if role[:2] in ("ls", "rs") and role[3:] != "press" or role[:4] == "dpad" and style == "Switch":
        style = "Xbox"       # drawn the same
    p = Button()
    (DRAW.get(role) or (dpad if role.startswith("dpad") else stick))(p, style, role)
    return p.done()


def main():
    from build_button_icons import STYLES, read_styles
    big, small, per = 150, 48, 11
    roles = list(read_styles())
    lines = [roles[i:i + per] for i in range(0, len(roles), per)]
    sheet = Image.new("RGBA", ((big + 8) * per, (big + small + 22) * len(STYLES) * len(lines)), (58, 74, 66, 255))
    for k, line in enumerate(lines):
        for y, style in enumerate(STYLES):
            top = (k * len(STYLES) + y) * (big + small + 22)
            for x, role in enumerate(line):
                im = render(style, role)
                sheet.alpha_composite(im.resize((big, big), Image.LANCZOS), (x * (big + 8) + 4, top + 4))
                sheet.alpha_composite(im.resize((small, small), Image.LANCZOS), (x * (big + 8) + 4 + (big - small) // 2, top + big + 10))
    sheet.save(sys.argv[1])


if __name__ == "__main__":
    main()
