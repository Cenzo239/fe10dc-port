#!/usr/bin/env python3
"""Offline preview of a map prop (.gs in zmap/<map>/map.cmp): textured software
rasteriser, no third-party packages. Used to look at prop candidates and to compare
original vs rebuilt models (refined_props.py).

  propview.py MAP_CMP NAME.gs OUT.png [--size 480] [--yaw 35] [--pitch 30]
              [--gs FILE] (render this .gs data instead, textures from MAP_CMP)
              [--hl] (tint components that look like round prisms)
              [--wire] (draw triangle edges)
"""
import math
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "formats"))
from gmodel import GModel  # noqa: E402
from lz10 import load  # noqa: E402
from pack import Pack  # noqa: E402
from tpl import TPL  # noqa: E402


def write_png(path, w, h, rgb):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += rgb[y * w * 3:(y + 1) * w * 3]

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def render(model, textures, size=480, yaw=35.0, pitch=30.0, wire=False, tint=None, ss=2,
           bounds=None):
    """tint: {(mesh index, triangle index): (r,g,b)} multiplier."""
    W = H = size * ss
    P, N, T, C = model.positions, model.normals, model.texcoords, model.colors
    tris = []
    for mi, me in enumerate(model.meshes):
        mat = model.materials[me.material] if 0 <= me.material < len(model.materials) else None
        tex = None
        if mat and mat.layers:
            tex = textures.get(mat.layers[0].texture)
        for ti, t in enumerate(me.triangles()):
            tris.append((t, tex, (tint or {}).get((mi, ti))))
    pts = [P[v["pos"]] for t, _, _ in tris for v in t]
    if not pts:
        return bytes(size * size * 3)
    lo = bounds[0] if bounds else [min(p[i] for p in pts) for i in range(3)]
    hi = bounds[1] if bounds else [max(p[i] for p in pts) for i in range(3)]
    ctr = [(a + b) / 2 for a, b in zip(lo, hi)]
    rad = max(1e-6, math.sqrt(sum((b - a) ** 2 for a, b in zip(lo, hi))) / 2)
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))

    def view(p):
        x, y, z = p[0] - ctr[0], p[1] - ctr[1], p[2] - ctr[2]
        x, z = cy * x - sy * z, sy * x + cy * z
        y, z = cp * y - sp * z, sp * y + cp * z
        return x, y, z
    dist = rad * 3.2
    f = (W / 2) / (rad * 1.08) * dist

    def proj(v):
        x, y, z = v
        w = dist - z
        return W / 2 + f * x / w, H / 2 - f * y / w, w
    light = (0.35, 0.8, 0.5)
    ll = math.sqrt(sum(c * c for c in light))
    light = [c / ll for c in light]
    zb = [1e30] * (W * H)
    img = bytearray([236, 236, 236] * (W * H))
    for t, tex, tn in tris:
        vv = [view(P[v["pos"]]) for v in t]
        sc = [proj(v) for v in vv]
        area = (sc[1][0] - sc[0][0]) * (sc[2][1] - sc[0][1]) - (sc[2][0] - sc[0][0]) * (sc[1][1] - sc[0][1])
        if abs(area) < 1e-9:
            continue
        # GX front face: clockwise on screen (y down) -> area < 0 here is front; draw both
        attrs = []
        for v in t:
            n = N[v["nrm"]] if "nrm" in v else (0, 1, 0)
            nl = max(0.0, n[0] * light[0] + n[1] * light[1] + n[2] * light[2])
            # light in model space (rotate light with view = fixed to model); fine for previews
            sh = 0.45 + 0.55 * nl
            c = C[v["clr0"]] if "clr0" in v and C else (255, 255, 255, 255)
            uv = T[v["tex0"]] if "tex0" in v and T else (0.0, 0.0)
            attrs.append((sh * c[0] / 255, sh * c[1] / 255, sh * c[2] / 255, uv[0], uv[1]))
        minx = max(0, int(min(s[0] for s in sc)))
        maxx = min(W - 1, int(max(s[0] for s in sc)) + 1)
        miny = max(0, int(min(s[1] for s in sc)))
        maxy = min(H - 1, int(max(s[1] for s in sc)) + 1)
        (x0, y0, w0), (x1, y1, w1), (x2, y2, w2) = sc
        inv = 1.0 / area
        iw = (1 / w0, 1 / w1, 1 / w2)
        for py in range(miny, maxy + 1):
            fy = py + 0.5
            for px in range(minx, maxx + 1):
                fx = px + 0.5
                b0 = ((x1 - fx) * (y2 - fy) - (x2 - fx) * (y1 - fy)) * inv
                b1 = ((x2 - fx) * (y0 - fy) - (x0 - fx) * (y2 - fy)) * inv
                b2 = 1 - b0 - b1
                if b0 < 0 or b1 < 0 or b2 < 0:
                    continue
                q0, q1, q2 = b0 * iw[0], b1 * iw[1], b2 * iw[2]
                s = q0 + q1 + q2
                depth = 1 / s
                k = py * W + px
                if depth >= zb[k]:
                    continue
                zb[k] = depth
                q0, q1, q2 = q0 / s, q1 / s, q2 / s
                a = [q0 * attrs[0][i] + q1 * attrs[1][i] + q2 * attrs[2][i] for i in range(5)]
                if tex:
                    tw, th, rgba = tex
                    u = int(math.floor(a[3] * tw)) % tw
                    v = int(math.floor(a[4] * th)) % th
                    o = (v * tw + u) * 4
                    tc = rgba[o:o + 3]
                else:
                    tc = (200, 200, 200)
                r, g, b = a[0] * tc[0], a[1] * tc[1], a[2] * tc[2]
                if tn:
                    r, g, b = r * tn[0], g * tn[1], b * tn[2]
                if wire and min(b0, b1, b2) < 0.02 * ss:
                    r, g, b = r * 0.3, g * 0.3, b * 0.3
                o = k * 3
                img[o] = min(255, int(r))
                img[o + 1] = min(255, int(g))
                img[o + 2] = min(255, int(b))
    if ss > 1:
        out = bytearray(size * size * 3)
        for y in range(size):
            for x in range(size):
                for c in range(3):
                    acc = 0
                    for dy in range(ss):
                        o = ((y * ss + dy) * W + x * ss) * 3 + c
                        for dx in range(ss):
                            acc += img[o + dx * 3]
                    out[(y * size + x) * 3 + c] = acc // (ss * ss)
        img = out
    return bytes(img)


def textures_of(pk):
    names = pk.names()
    tp = [n for n in names if n.endswith(".tpl")]
    if not tp:
        return {}
    t = TPL(pk.get(tp[0]))
    out = {}
    for i, im in enumerate(t.images):
        try:
            out[i] = im.decode()
        except Exception:
            pass
    return out


def main(argv):
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument("cmp")
    ap.add_argument("name")
    ap.add_argument("out")
    ap.add_argument("--size", type=int, default=480)
    ap.add_argument("--yaw", type=float, default=35)
    ap.add_argument("--pitch", type=float, default=30)
    ap.add_argument("--gs", default="")
    ap.add_argument("--wire", action="store_true")
    a = ap.parse_args(argv)
    pk = Pack(load(a.cmp))
    raw = open(a.gs, "rb").read() if a.gs else pk.get(a.name)
    m = GModel(raw)
    img = render(m, textures_of(pk), a.size, a.yaw, a.pitch, a.wire)
    write_png(a.out, a.size, a.size, img)


if __name__ == "__main__":
    main(sys.argv[1:])
