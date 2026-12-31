#!/usr/bin/env python3
"""Which part of the game a texture belongs to: port/rvl-extra/texture_areas.inc for the mod menu's
Textures > Customize page (mods.cpp).

    texture_areas.py KEYS.tsv OUT.inc        KEYS.tsv = the table of texkeys.py (every file of the disc)

An HD pack names its files after the hash of the original texture, not after the place it is used in.
The table holds the low 32 bits of those hashes, sorted, one list per area. No texture, no palette and
no file name of the disc is in it. A texture used in several places counts to the first area in ORDER.
"""
import csv
import json
import os
import sys

ORDER = ["pointer", "cursor", "labels", "icons", "menus", "portraits", "illustrations", "characters", "maps", "arenas"]
FOLDER = {"Face": "portraits", "illust": "illustrations", "s": "illustrations", "intro": "illustrations",
          "zmap": "maps", "gmap": "maps", "sky": "maps", "zbg": "arenas",
          "window": "menus", "etc": "menus", "system": "menus", "Movie": "menus",
          "zu": "characters", "ymu": "characters", "yme": "characters", "xwp": "characters"}


def area(source, index, labels):
    if "%s#%s" % (source, index) in labels or source.startswith("yme/EID_PHASE"):
        return "labels"
    if source.startswith("window/icon"):
        return "icons"
    if source == "window/route.tpl" and index == "19":
        return "pointer"
    if source == "etc/cursor.tpl":
        return "cursor"
    return FOLDER.get(source.split("/")[0])   # Fonts/: a category of its own in every pack


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "text_labels", "labels.json"), encoding="utf-8") as f:
        labels = json.load(f)
    labels = labels.get("labels", labels)
    # A word painted on a picture (painted.json) stays with its picture: an HD pack brings a better one. "loose": only
    # the word is in the texture. "picture": something else is in it as well.
    with open(os.path.join(here, "text_labels", "painted.json"), encoding="utf-8") as f:
        labels = set(labels) | {k for k, v in json.load(f).items() if v.get("loose") and not v.get("picture")}
    with open(os.path.join(here, "text_labels", "symbols.json"), encoding="utf-8") as f:
        labels |= set(json.load(f))
    best = {}
    with open(argv[0], encoding="utf-8", newline="") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            a = area(r["source"], r["index"], labels)
            if not a:
                continue
            h = int(r["key"].split("_")[2], 16)
            if h not in best or ORDER.index(a) < ORDER.index(best[h]):
                best[h] = a
    if len({h & 0xFFFFFFFF for h in best}) != len(best):
        sys.exit("two textures share the low 32 bits: store more of the hash")
    with open(argv[1], "w", encoding="utf-8", newline="\n") as f:
        f.write("/* made by tools/mods/texture_areas.py: low 32 bits of the texture hashes of each area */\n")
        for a in ORDER:
            v = sorted(h & 0xFFFFFFFF for h, b in best.items() if b == a)
            f.write("constexpr uint32_t kArea_%s[] = {\n" % a)
            for i in range(0, len(v), 12):
                f.write(",".join("0x%x" % x for x in v[i:i + 12]) + ",\n")
            f.write("};\n")
            print("%-14s %d" % (a, len(v)))


if __name__ == "__main__":
    main(sys.argv[1:])
