"""Shapes and lettering for draw_keys.py: distance fields on a 64 unit grid, painted in layers. CC0."""
import os

import numpy as np
from PIL import Image, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SIZE = 512
K = SIZE / 64              # grid unit -> pixel
Y, X = (np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) + 0.5) / K
# the letters on the keys: Arial Bold of macOS and Windows, its free twin Liberation Sans on Linux; else the
# sans serif a Linux package brings for the sharp font (modbuilder/fonts)
FONTS = [os.environ.get("FE10_KEY_FONT", ""),
         "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
         os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "Fonts", "arialbd.ttf"),
         "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
         "/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf",
         "/usr/share/fonts/liberation-sans/LiberationSans-Bold.ttf",
         "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
         "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
         os.path.join(HERE, "..", "..", "..", "fonts", "jp.otf")]
FONT = next((f for f in FONTS if f and os.path.isfile(f)), None)


# --- shapes ---

def circle(r, x=32, y=32):
    return np.hypot(X - x, Y - y) - r


def box(x0, y0, x1, y1, r=0.0):
    """r: one radius, or (top left, top right, bottom right, bottom left)"""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    px, py = X - cx, Y - cy
    if isinstance(r, tuple):
        r = np.where(py < 0, np.where(px < 0, r[0], r[1]), np.where(px < 0, r[3], r[2]))
    qx, qy = np.abs(px) - (x1 - x0) / 2 + r, np.abs(py) - (y1 - y0) / 2 + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def segment(a, b, r):
    (ax, ay), (bx, by) = a, b
    dx, dy = bx - ax, by - ay
    t = np.clip(((X - ax) * dx + (Y - ay) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(X - ax - t * dx, Y - ay - t * dy) - r


def polygon(pts, r=0.0):
    """r: round corners (the shape grows by r)"""
    d, s = np.full_like(X, 1e9), np.ones_like(X)
    for i, (ax, ay) in enumerate(pts):
        bx, by = pts[i - 1]
        ex, ey, wx, wy = bx - ax, by - ay, X - ax, Y - ay
        t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1)
        d = np.minimum(d, (wx - ex * t) ** 2 + (wy - ey * t) ** 2)
        c1, c2, c3 = Y >= ay, Y < by, ex * wy > ey * wx
        s = np.where((c1 & c2 & c3) | (~c1 & ~c2 & ~c3), -s, s)
    return s * np.sqrt(d) - r


def union(*d):
    return np.minimum.reduce(d)


def cover(d):
    return np.clip(0.5 - d * K, 0, 1)


# --- painting ---

class Pen:
    def __init__(self):
        self.rgb = np.zeros((SIZE, SIZE, 3), np.float32)   # premultiplied
        self.a = np.zeros((SIZE, SIZE), np.float32)

    def paint(self, m, colour):
        """colour: (r, g, b) 0..255, or one per pixel"""
        ys, xs = np.flatnonzero(m.any(1)), np.flatnonzero(m.any(0))
        if not len(ys):
            return
        w = np.s_[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]      # only where there is something to paint
        c, m = np.broadcast_to(np.asarray(colour, np.float32), self.rgb.shape)[w], m[w]
        self.rgb[w] = c * m[..., None] + self.rgb[w] * (1 - m[..., None])
        self.a[w] = m + self.a[w] * (1 - m)

    def done(self):
        a = np.maximum(self.a, 1e-6)[..., None]
        out = np.concatenate([np.clip(self.rgb / a, 0, 255), np.clip(self.a, 0, 1)[..., None] * 255], -1)
        return Image.fromarray((out + 0.5).astype(np.uint8), "RGBA")


def font(px):
    if not FONT:
        raise SystemExit("no font for the letters on the keys (FE10_KEY_FONT)")
    # BASIC: else the spacing depends on whether the system has the library fribidi
    return ImageFont.truetype(FONT, px, layout_engine=ImageFont.Layout.BASIC)
