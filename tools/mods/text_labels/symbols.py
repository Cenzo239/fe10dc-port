"""The three small symbols of the terrain window (avoid, defence, resistance: 16x16 pixels in the game), drawn anew as
clean shapes at 8x. The shapes are ours; every colour is read from the player's own picture (the pixel is named).
"""
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

K, S = 8, 4                                             # 8x, drawn 4x larger again and averaged


class Page:
    def __init__(self, im):
        self.im = np.asarray(im, "f4")
        self.h, self.w = self.im.shape[:2]
        self.rgb = np.zeros((self.h * K * S, self.w * K * S, 3), "f4")
        self.a = np.zeros(self.rgb.shape[:2], "f4")

    def mask(self):
        m = Image.new("L", (self.w * K * S, self.h * K * S))
        return m, ImageDraw.Draw(m)

    def polygon(self, pts):
        m, d = self.mask()
        d.polygon([(x * K * S, y * K * S) for x, y in pts], fill=255)
        return np.asarray(m, "f4") / 255

    def stroke(self, pts):
        """pts: (x, y, width), round everywhere"""
        m, d = self.mask()
        n = K * S
        for (x0, y0, w0), (x1, y1, w1) in zip(pts, pts[1:]):
            k = max(1, int(math.hypot(x1 - x0, y1 - y0) * n / 3))
            for i in range(k + 1):
                t = i / k
                x, y, r = (x0 + (x1 - x0) * t) * n, (y0 + (y1 - y0) * t) * n, (w0 + (w1 - w0) * t) * n / 2
                d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return np.asarray(m, "f4") / 255

    def colour(self, x, y):
        return self.im[y, x, :3]

    def put(self, m, c):
        """c: one colour, or one per pixel"""
        m3 = m[..., None]
        self.rgb = self.rgb * (1 - m3) + np.asarray(c, "f4") * m3
        self.a = self.a * (1 - m) + m

    def done(self):
        def small(v):
            return v.reshape(self.h * K, S, self.w * K, S, -1).mean((1, 3))
        a = small(self.a)
        c = small(self.rgb)                             # rgb is premultiplied: it starts at 0 where nothing is
        full = np.divide(c, a, out=np.zeros_like(c), where=a > 1e-3)
        near = Image.fromarray((np.dstack([c, a * 255])).clip(0, 255).astype("u1"), "RGBA").filter(ImageFilter.GaussianBlur(6))
        near = np.asarray(near, "f4")                   # the empty parts take the colour beside them: no dark fringe
        near = near[..., :3] * 255 / np.maximum(near[..., 3:], 1)
        full = np.where(a > 1e-3, full, near)
        return Image.fromarray(np.dstack([full, a * 255]).round().clip(0, 255).astype("u1"), "RGBA")


def grown(m, r):
    """r in pixels of the game's picture, round"""
    n = r * K * S
    im = Image.fromarray((m * 255).astype("u1"))
    im = im.filter(ImageFilter.GaussianBlur(n / 2))
    t = .023 * 255                                      # where the blurred edge of a straight side is n away
    return np.clip((np.asarray(im, "f4") - t) / 2 + .5, 0, 1)


def shrunk(m, r):
    return 1 - grown(1 - m, r)


def curve(p0, p1, p2, p3, n=24):
    out = []
    for i in range(n + 1):
        t = i / n
        out.append(tuple((1 - t) ** 3 * a + 3 * (1 - t) ** 2 * t * b + 3 * (1 - t) * t * t * c + t ** 3 * d
                         for a, b, c, d in zip(p0, p1, p2, p3)))
    return out


def avoid(p):
    """an arrow to the right with a tail that curls under it"""
    head = p.polygon([(8.1, 1.2), (13.7, 5.6), (8.1, 10.2)])
    tail = [(9., 6.45, 2.3)] + curve((7.4, 6.45, 2.3), (4.2, 6.2, 2.2), (2.6, 7.4, 1.8), (2.65, 10.2, 1.5))
    hook = curve((2.65, 10.2, 1.5), (2.7, 12.6, 1.4), (3.6, 13.7, 1.3), (4.7, 13.4, 1.2))
    hook += curve((4.7, 13.4, 1.2), (6., 13., 1.1), (6.55, 11., 1.), (6.6, 8.7, .8))
    back, front = p.stroke(hook), p.stroke(tail)
    whole = np.maximum(np.maximum(head, front), back)
    p.put(grown(whole, .8), p.colour(7, 1))
    light, body, dark = p.colour(8, 1), p.colour(9, 5), p.colour(6, 9)
    x = (np.arange(p.a.shape[1]) + .5) / (K * S)
    t = np.clip((x - 3) / 3.2, 0, 1)[None, :, None]     # the hook goes into the shade
    p.put(back, light * (1 - t) + dark * t)
    shape = np.maximum(head, front)
    p.put(shape, light)
    p.put(shrunk(shape, .75), body)


def defence(p):
    """a shield: a light rim, a dark groove, a grey field"""
    def shield(i):
        """i pixels inside the rim, with corners"""
        x0, x1, y0, y1 = 1.5 + i, 13.5 - i, .6 + i, 14.7 - 1.22 * i
        q = curve((x1, 8.2), (x1, 8.2 + (y1 - 8.2) * .5), (7.5 + (x1 - 7.5) * .5, y1 - 1.5), (7.5, y1))
        return p.polygon([(x0, y0), (x1, y0)] + q + [(15 - x, y) for x, y in reversed(q)])
    y, x = (np.mgrid[0:p.a.shape[0], 0:p.a.shape[1]] + .5) / (K * S)
    t = np.clip((x - 11.4 + np.maximum(y - 8, 0) * .62) * .8 + .5, 0, 1)[..., None]     # the light comes from the left
    p.put(grown(shield(0), .45), p.colour(1, 1))
    p.put(shield(.45), p.colour(2, 2) * (1 - t) + p.colour(12, 5) * t)
    t = np.clip((x - 9.9 + np.maximum(y - 8, 0) * .62) * .8 + .5, 0, 1)[..., None]
    p.put(shield(1.45), p.colour(3, 5) * (1 - t) + p.colour(11, 5) * t)
    p.put(shield(2.4), p.colour(5, 3))
    p.put(shield(3.2), p.colour(5, 5))
    p.put(shield(3.95), p.colour(8, 6))


def resistance(p):
    """a magic circle: a ring, a star of two triangles, a small ring"""
    c, r = 7.5, 6.9
    light, mid, dark = p.colour(5, 0), p.colour(6, 0), p.colour(5, 1)

    def ring(q, w):
        return p.stroke([(c + q * math.cos(i * math.pi / 60), c + q * math.sin(i * math.pi / 60), w) for i in range(121)])

    p.put(ring(2.95, .62), dark)
    for turn in (90, 270):
        k = [(c + r * math.cos(math.radians(turn + i * 120)), c + r * math.sin(math.radians(turn + i * 120)), .72) for i in range(4)]
        p.put(p.stroke(k), mid)
    p.put(ring(r, 1.05), mid)
    p.put(ring(r, .4), light)


def draw(name, im):
    p = Page(im)
    globals()[name](p)
    return p.done()
