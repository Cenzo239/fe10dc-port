#!/usr/bin/env python3
"""Build a texture mod folder from upscaled PNGs (docs/port/MODS.md).

Input: the key table from texkeys.py and one or more upscale output folders whose files are
named like upscale/ names them ("<path with _>_<index>.png", column `png` of the table).
Output: <mods dir>/<mod id>/textures/{portraits,illustrations,other}/tex1_....png plus mod.ini.
Category by disc folder: Face/ -> portraits, illust/ -> illustrations, Fonts/ -> fonts,
everything else -> other.

By default the mod files are symlinks to the upscale outputs (no extra disk space; the game
follows them). --copy writes real files, e.g. to hand the mod to another machine.
Re-running is safe: existing entries are replaced, entries whose source is gone are removed.
Files modified in the last 2 minutes are skipped (an upscale run may still be writing them).

Usage:
  build_pack.py --keys build/mods/texkeys.tsv --out ~/Library/Application\\ Support/fe10_host/mods \\
      --id hd-textures --name "HD Textures (upscale)" SRC_DIR [SRC_DIR ...]
The first SRC_DIR that has a file wins (list hand-picked sets such as final_illust first).
"""
import argparse
import os
import shutil
import sys
import time


def category(source):
    if source.startswith("Face/"):
        return "portraits"
    if source.startswith("illust/"):
        return "illustrations"
    if source.startswith("Fonts/"):
        return "fonts"
    return "other"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--keys", required=True)
    ap.add_argument("--out", required=True, help="mods folder")
    ap.add_argument("--id", required=True)
    ap.add_argument("--name")
    ap.add_argument("--description", default="")
    ap.add_argument("--priority", type=int, default=0)
    ap.add_argument("--copy", action="store_true")
    ap.add_argument("--min-age", type=float, default=120, help="skip files younger than this (s)")
    ap.add_argument("src", nargs="+")
    a = ap.parse_args()

    rows = []
    with open(a.keys) as f:
        next(f)
        for line in f:
            src, idx, w, h, fmt, key, png = line.rstrip("\n").split("\t")
            rows.append((src, key, png))

    # index the source folders once (name -> path); first folder wins
    have = {}
    now = time.time()
    for d in a.src:
        for dp, _, fns in os.walk(d):
            for fn in fns:
                if fn.endswith(".png") and fn not in have:
                    p = os.path.join(dp, fn)
                    if now - os.path.getmtime(p) >= a.min_age:
                        have[fn] = os.path.abspath(p)

    root = os.path.join(os.path.expanduser(a.out), a.id)
    tex = os.path.join(root, "textures")
    # an upscale name shared by different textures (window/butai.cms #4 and window/butai.tpl #4
    # both become window_butai_4.png) cannot tell which one the file is: leave those originals
    keys_of = {}
    for src, key, png in rows:
        keys_of.setdefault(png, set()).add(key)
    want = {}
    for src, key, png in rows:
        p = have.get(png)
        if not p or len(keys_of[png]) > 1:
            continue
        dst = os.path.join(tex, category(src), key + ".png")
        want.setdefault(dst, p)  # duplicate textures share one key: first source wins

    stats = {}
    for dst, p in want.items():
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.lexists(dst):
            if not a.copy and os.path.islink(dst) and os.readlink(dst) == p:
                stats[dst.split(os.sep)[-2]] = stats.get(dst.split(os.sep)[-2], 0) + 1
                continue
            os.remove(dst)
        if a.copy:
            shutil.copyfile(p, dst)
        else:
            os.symlink(p, dst)
        stats[dst.split(os.sep)[-2]] = stats.get(dst.split(os.sep)[-2], 0) + 1
    removed = 0
    if os.path.isdir(tex):
        for dp, _, fns in os.walk(tex):
            for fn in fns:
                p = os.path.join(dp, fn)
                if p not in want:
                    os.remove(p)
                    removed += 1
    os.makedirs(root, exist_ok=True)
    with open(os.path.join(root, "mod.ini"), "w") as f:
        f.write("[mod]\nname = %s\ndescription = %s\npriority = %d\n" % (a.name or a.id, a.description, a.priority))
    total = len({k for _, k, _ in rows})
    print("%s: %s (%d of %d distinct textures), %d stale removed" % (
        root, ", ".join("%s %d" % kv for kv in sorted(stats.items())), len(want), total, removed))


if __name__ == "__main__":
    sys.exit(main())
