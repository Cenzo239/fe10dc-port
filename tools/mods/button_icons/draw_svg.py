"""A renderer for Kenney's "Input Prompts" (CC0), so that a package needs none: filled paths of M, L and Q, nothing
else. Anything it does not know is an error."""
import functools
import re
import xml.etree.ElementTree as ET

from PIL import Image, ImageChops, ImageDraw

SIZE = 512
SUB = 4          # each pixel is SUB x SUB samples


def outlines(d, k):
    """the closed outlines of a path's d, k pixels per unit"""
    tok = re.findall(r"[A-Za-z]|-?[\d.]+", d)
    out, cur, cmd, i = [], [], None, 0
    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]
            i += 1
            if cmd not in "MLQ":
                raise ValueError("path command " + cmd)
        n = 4 if cmd == "Q" else 2
        p = [float(v) * k for v in tok[i:i + n]]
        i += n
        if cmd == "M":
            cur = [(p[0], p[1])]
            out.append(cur)
            cmd = "L"
        elif cmd == "L":
            cur.append((p[0], p[1]))
        else:
            (ax, ay), (bx, by, cx, cy) = cur[-1], p
            for s in range(1, 25):
                t = s / 24
                u = 1 - t
                cur.append((u * u * ax + 2 * u * t * bx + t * t * cx, u * u * ay + 2 * u * t * by + t * t * cy))
    return [o for o in out if len(o) > 2]


@functools.lru_cache(None)
def render(path):
    """512 x 512, transparent"""
    root = ET.parse(path).getroot()
    out = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    big = SIZE * SUB
    for e in root.iter():
        if e.tag.rpartition("}")[2] != "path":
            continue
        m = Image.new("1", (big, big))
        for o in outlines(e.get("d"), big / float(root.get("width"))):   # an outline in another one is a hole
            one = Image.new("1", (big, big))
            ImageDraw.Draw(one).polygon(o, fill=1)
            m = ImageChops.logical_xor(m, one)
        layer = Image.new("RGBA", (SIZE, SIZE), e.get("fill"))
        layer.putalpha(m.convert("L").resize((SIZE, SIZE), Image.BOX))
        out = Image.alpha_composite(out, layer)
    return out
