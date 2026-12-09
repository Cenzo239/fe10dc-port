#!/usr/bin/env python3
"""Draws the original app icon for the Radiant Dawn Mac port (no game artwork).

A sword standing in front of a rising sun at dawn, on a macOS-style rounded
square. Writes a 1024x1024 PNG. Usage: make_icon.py out.png
"""
import math
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 2048            # supersampled canvas
BODY = 1648         # 824 * 2: macOS icon grid body
OFF = (S - BODY) // 2
RAD = 370           # corner radius (185 * 2)
HORIZON = OFF + int(BODY * 0.68)
CX = S // 2


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def vgrad(stops, h):
    """stops: list of (pos 0..1, rgb). Returns h x 3 array."""
    out = np.zeros((h, 3), np.float32)
    for y in range(h):
        t = y / (h - 1)
        for i in range(len(stops) - 1):
            p0, c0 = stops[i]
            p1, c1 = stops[i + 1]
            if p0 <= t <= p1:
                u = (t - p0) / (p1 - p0)
                out[y] = lerp(c0, c1, u)
                break
    return out


def main(path):
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))

    # --- sky -------------------------------------------------------------
    sky_h = HORIZON - OFF
    sky = vgrad([
        (0.00, (18, 22, 58)),
        (0.40, (52, 44, 110)),
        (0.70, (170, 78, 104)),
        (0.88, (240, 140, 80)),
        (1.00, (255, 206, 120)),
    ], sky_h)
    body = np.zeros((BODY, BODY, 4), np.float32)
    body[:sky_h, :, :3] = sky[:, None, :]
    body[sky_h:, :, :3] = sky[-1]
    body[:, :, 3] = 255
    # radial glow around the sun
    yy, xx = np.mgrid[0:BODY, 0:BODY].astype(np.float32)
    d = np.hypot(xx - BODY / 2, (yy - sky_h) * 1.25)
    glow = np.clip(1 - d / (BODY * 0.62), 0, 1) ** 2.2
    glow[sky_h:] = 0
    body[:, :, 0] += glow * 70
    body[:, :, 1] += glow * 55
    body[:, :, 2] += glow * 10
    body = np.clip(body, 0, 255)
    bimg = Image.fromarray(body.astype(np.uint8))

    # --- stars -----------------------------------------------------------
    rng = np.random.default_rng(7)
    sd = ImageDraw.Draw(bimg)
    for _ in range(55):
        x = rng.uniform(40, BODY - 40)
        y = rng.uniform(30, sky_h * 0.42)
        r = rng.choice([2.5, 3.5, 5.0], p=[0.6, 0.3, 0.1])
        a = int(255 * (1 - y / (sky_h * 0.5)) * rng.uniform(0.5, 1.0))
        sd.ellipse([x - r, y - r, x + r, y + r], fill=(255, 245, 225, max(a, 40)))

    # --- sun rays (soft wedges) -----------------------------------------
    rays = Image.new("RGBA", (BODY, BODY), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rays)
    sun_c = (BODY / 2, sky_h)
    n = 26
    for i in range(n):
        a0 = math.pi + (i + 0.30) * math.pi / n
        a1 = math.pi + (i + 0.70) * math.pi / n
        L = BODY * 0.95
        pts = [sun_c,
               (sun_c[0] + L * math.cos(a0), sun_c[1] + L * math.sin(a0)),
               (sun_c[0] + L * math.cos(a1), sun_c[1] + L * math.sin(a1))]
        rd.polygon(pts, fill=(255, 226, 160, 26 if i % 2 else 16))
    rays = rays.filter(ImageFilter.GaussianBlur(10))
    bimg = Image.alpha_composite(bimg, rays)

    # --- sun disk ---------------------------------------------------------
    sun = Image.new("RGBA", (BODY, BODY), (0, 0, 0, 0))
    sdr = ImageDraw.Draw(sun)
    R = BODY * 0.25
    sdr.ellipse([sun_c[0] - R * 1.18, sun_c[1] - R * 1.18, sun_c[0] + R * 1.18, sun_c[1] + R * 1.18],
                fill=(255, 214, 120, 90))
    sun = sun.filter(ImageFilter.GaussianBlur(28))
    sdr = ImageDraw.Draw(sun)
    sdr.ellipse([sun_c[0] - R, sun_c[1] - R, sun_c[0] + R, sun_c[1] + R], fill=(255, 236, 170, 255))
    sdr.ellipse([sun_c[0] - R * 0.86, sun_c[1] - R * 0.86, sun_c[0] + R * 0.86, sun_c[1] + R * 0.86],
                fill=(255, 246, 205, 255))
    bimg = Image.alpha_composite(bimg, sun)

    # --- land: two layers of hills --------------------------------------
    land = Image.new("RGBA", (BODY, BODY), (0, 0, 0, 0))
    ld = ImageDraw.Draw(land)
    far = [(0, sky_h + 10)]
    for x in range(0, BODY + 1, 8):
        y = sky_h - 30 + 34 * math.sin(x / BODY * math.pi * 2.6 + 0.8) + 18 * math.sin(x / BODY * 11)
        far.append((x, y))
    far += [(BODY, BODY), (0, BODY)]
    ld.polygon(far, fill=(74, 46, 86, 255))
    bimg = Image.alpha_composite(bimg, land)
    land = Image.new("RGBA", (BODY, BODY), (0, 0, 0, 0))
    ld = ImageDraw.Draw(land)
    near = [(0, BODY)]
    for x in range(0, BODY + 1, 8):
        y = sky_h + 70 + 40 * math.sin(x / BODY * math.pi * 1.4 + 2.2)
        near.append((x, y))
    near.append((BODY, BODY))
    ld.polygon(near, fill=(28, 26, 52, 255))
    ld.line(near[1:-1], fill=(120, 70, 96, 255), width=10)
    # shade the near hill: warm rim light fading into night
    shade = np.zeros((BODY, BODY, 4), np.uint8)
    top = int(sky_h + 30)
    h = BODY - top
    ramp = np.linspace(1, 0, h) ** 1.6
    shade[top:, :, 0] = 92
    shade[top:, :, 1] = 54
    shade[top:, :, 2] = 98
    shade[top:, :, 3] = (ramp[:, None] * 150).astype(np.uint8)
    shade_img = Image.fromarray(shade)
    land_a = land.split()[3]
    shaded = Image.alpha_composite(land, shade_img)
    shaded.putalpha(land_a)
    land = shaded
    ld = ImageDraw.Draw(land)
    fg = [(0, BODY)]
    for x in range(0, BODY + 1, 8):
        y = sky_h + 300 + 50 * math.sin(x / BODY * math.pi * 1.9 + 0.3)
        fg.append((x, y))
    fg.append((BODY, BODY))
    ld.polygon(fg, fill=(20, 18, 40, 255))
    ld.line(fg[1:-1], fill=(60, 44, 80, 255), width=8)
    near_land = land

    # --- sword -------------------------------------------------------------
    sw = Image.new("RGBA", (BODY, BODY), (0, 0, 0, 0))
    wd = ImageDraw.Draw(sw)
    c = BODY / 2
    tip_y = sky_h + 240          # tip sunk into the ground
    guard_y = BODY * 0.33
    bw = 66                      # half blade width
    # shadow/outline
    out = 16
    blade = [(c - bw, guard_y), (c + bw, guard_y), (c + bw, tip_y - 150), (c, tip_y), (c - bw, tip_y - 150)]
    blade_o = [(c - bw - out, guard_y - out), (c + bw + out, guard_y - out), (c + bw + out, tip_y - 150),
               (c, tip_y + out * 1.6), (c - bw - out, tip_y - 150)]
    wd.polygon(blade_o, fill=(16, 14, 34, 255))
    wd.polygon(blade, fill=(214, 222, 236, 255))
    wd.polygon([(c, guard_y), (c + bw, guard_y), (c + bw, tip_y - 150), (c, tip_y)], fill=(160, 172, 196, 255))
    # fuller
    wd.rectangle([c - 9, guard_y + 30, c + 9, tip_y - 260], fill=(120, 132, 160, 255))
    # crossguard
    gw, gh = 300, 46
    wd.rounded_rectangle([c - gw - out, guard_y - gh - out, c + gw + out, guard_y + out], 34,
                         fill=(16, 14, 34, 255))
    wd.rounded_rectangle([c - gw, guard_y - gh, c + gw, guard_y], 26, fill=(232, 178, 64, 255))
    wd.rounded_rectangle([c - gw, guard_y - gh, c + gw, guard_y - gh / 2], 20, fill=(252, 214, 110, 255))
    # gem
    wd.ellipse([c - 40, guard_y - gh / 2 - 40, c + 40, guard_y - gh / 2 + 40], fill=(16, 14, 34, 255))
    wd.ellipse([c - 28, guard_y - gh / 2 - 28, c + 28, guard_y - gh / 2 + 28], fill=(70, 140, 230, 255))
    wd.ellipse([c - 14, guard_y - gh / 2 - 20, c + 4, guard_y - gh / 2 - 4], fill=(190, 225, 255, 255))
    # grip
    grip_top = guard_y - gh - 230
    wd.rounded_rectangle([c - 34 - out, grip_top - out, c + 34 + out, guard_y - gh + 4], 22, fill=(16, 14, 34, 255))
    wd.rounded_rectangle([c - 34, grip_top, c + 34, guard_y - gh], 18, fill=(92, 52, 40, 255))
    for k in range(6):
        yk = grip_top + 22 + k * 34
        wd.line([(c - 32, yk), (c + 32, yk + 16)], fill=(60, 32, 26, 255), width=8)
    # pommel
    pr = 52
    py = grip_top - 34
    wd.ellipse([c - pr - out, py - pr - out, c + pr + out, py + pr + out], fill=(16, 14, 34, 255))
    wd.ellipse([c - pr, py - pr, c + pr, py + pr], fill=(232, 178, 64, 255))
    wd.ellipse([c - pr * 0.55, py - pr * 0.7, c + pr * 0.1, py - pr * 0.1], fill=(252, 220, 130, 255))
    # glow behind sword
    glow_l = sw.split()[3].filter(ImageFilter.GaussianBlur(30))
    halo = Image.new("RGBA", (BODY, BODY), (255, 230, 170, 0))
    halo.putalpha(glow_l.point(lambda v: int(v * 0.45)))
    bimg = Image.alpha_composite(bimg, halo)
    bimg = Image.alpha_composite(bimg, sw)
    bimg = Image.alpha_composite(bimg, near_land)

    # --- subtle top sheen + inner edge ------------------------------------
    sheen = np.zeros((BODY, BODY, 4), np.uint8)
    t = np.linspace(1, 0, BODY // 3)
    sheen[: BODY // 3, :, :3] = 255
    sheen[: BODY // 3, :, 3] = (t[:, None] ** 2 * 22).astype(np.uint8)
    bimg = Image.alpha_composite(bimg, Image.fromarray(sheen))

    # --- rounded-square mask ---------------------------------------------
    mask = Image.new("L", (BODY, BODY), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, BODY - 1, BODY - 1], RAD, fill=255)
    bimg.putalpha(Image.fromarray(np.minimum(np.array(bimg.split()[3]), np.array(mask))))

    # drop shadow like system icons
    shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sm = Image.new("L", (S, S), 0)
    ImageDraw.Draw(sm).rounded_rectangle([OFF, OFF + 24, OFF + BODY, OFF + BODY + 24], RAD, fill=110)
    sm = sm.filter(ImageFilter.GaussianBlur(28))
    shadow.putalpha(sm)
    img = Image.alpha_composite(img, shadow)
    img.alpha_composite(bimg, (OFF, OFF))

    img.resize((1024, 1024), Image.LANCZOS).save(path)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "AppIcon.png")
