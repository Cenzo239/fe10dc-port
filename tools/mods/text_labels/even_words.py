#!/usr/bin/env python3
"""The words of one window as one set: Hit, Dmg and Crt in battle, HP to AS in the battle forecast. All have one size,
one width, the font's own letter spacing, one middle and evenly spaced lines on the height of the numbers beside them.
(Measured one by one, as the other words are, they follow the game's pictures, where every word is spaced differently.)
Writes them into painted.json and labels.json; run it after fit_painted.py or fit_text_labels.py.

usage: even_words.py FONTS_DIR
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_text_labels as b  # noqa: E402

FORECAST = {"font": "plain", "size": 23, "xs": 1.03, "xs_w": .78, "mid": 93.5}
BATTLE = {"font": "sans", "size": 16, "xs": 1.03, "xs_w": .78, "mid": 48.5}
# file, first baseline, distance of the lines, words; then what painted.py has to know
SETS = [
    ("painted", "window/btl_mae/btl_Mae%s.cms#1", FORECAST, 104.1, 30, ["HP", "Mt", "Hit", "Crit"],
     {"set": {"page": [57, 75, 130, 208], "area": [62, 80, 125, 203], "ink": [48, 34, 18]}}),
    ("painted", "window/btl_mae/btl_Mae%s.cms#0", FORECAST, 153.6, 30, ["HP", "Atk", "Def", "Hit", "Crit", "AS"],
     {"set": {"page": [57, 124, 130, 315], "area": [62, 129, 125, 310], "ink": [48, 34, 18]}}),
    ("painted", "window/krbtlwin%s.cms#0", BATTLE, 20.0, 18.9, ["Hit", "Dmg", "Crt"],
     {"set": {"page": [12, 6, 86, 61], "area": [25, 7, 72, 60], "ink": [240, 226, 198, 178], "shadow": [.8, 1.1, .6]}}),
    ("labels", "window/krbtlwin%s.cms#28", {"font": "sans", "size": 17.5, "xs": 1.0, "xs_w": .765, "mid": 20}, 14.2, 19,
     ["Hit", "Dmg", "Crt"], {"set": [[172, 182, 216], [88, 112, 160], [18, 42, 98]]}),
]


def main():
    b.FONTS = sys.argv[1]
    for name in ("painted", "labels"):
        path = os.path.join(HERE, name + ".json")
        with open(path, encoding="utf-8") as f:
            out = json.load(f)
        for file, key, q, first, step, words, more in SETS:
            if file != name:
                continue
            for wide in ("_en", "_en_w"):
                parts, xs = [], q["xs_w" if wide == "_en_w" else "xs"]
                for i, text in enumerate(words):
                    im = b.word(text, q["font"], q["size"], xs, 0)
                    top = b.face(q["font"], q["size"] * b.K, b.threading.get_ident()).getbbox(text, anchor="ls")[1] / b.K
                    base = first + i * step
                    x, y = q["mid"] - im.width / b.K / 2, base + top
                    box = [int(x) - 3, int(y) - 3, int(x + im.width / b.K) + 4, int(y + im.height / b.K) + 4]
                    if name == "labels":            # a sheet of lines
                        box = [0, i * step, 40, (i + 1) * step]
                    parts.append([text, box, q["font"], q["size"], xs, 0.0, round(x, 4), round(y, 4)]
                                 + ([1.625, 0.0, 0.0] if name == "labels" else [0.0]))
                out[key % wide] = dict(more, parts=parts)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("{\n" + ",\n".join("%s: %s" % (json.dumps(k), json.dumps(v)) for k, v in out.items()) + "\n}\n")


if __name__ == "__main__":
    main()
