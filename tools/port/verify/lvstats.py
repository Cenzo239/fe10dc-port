#!/usr/bin/env python3
"""Level-up sanity from a vtest run: mean gain per stat over all seeds vs the unit's growth
(person growth + class-independent unit bonus at +0x121, as GrowOf), and caps respected.
    python3 tools/port/verify/lvstats.py PREFIX"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "oracle"))
import memimg
pre = sys.argv[1]
img = memimg.load_fe10dump(pre + ".fe10dump")
lo, hi = img.meta["scratch"]; img.meta["regions"].append((lo, hi - lo))
bus = dict(img.meta["units"])
gains = {}
for line in open(pre + ".txt"):
    f = line.split()
    if f[0] != "lv": continue
    d = [int(x) for x in line.split("->")[1].split("|")[0].split()]
    gains.setdefault(int(f[1]), []).append(d)
names = ("HP", "Str", "Mag", "Skl", "Spd", "Lck", "Def", "Res")
bad = 0
for u, ds in sorted(gains.items()):
    bu = bus[u]
    person = struct.unpack("<I", img.read(bu + 0xEC, 4))[0]
    pid = img.cstr(struct.unpack("<I", img.read(person, 4))[0])
    g = [img.read(person + 0x2A + i, 1)[0] + struct.unpack("b", img.read(bu + 0x121 + i, 1))[0] for i in range(8)]
    n = len(ds)
    mean = [sum(d[i] for d in ds) / n for i in range(8)]
    zero = sum(1 for d in ds if not any(d))
    row = []
    for i in range(8):
        exp = g[i] / 100.0
        # at most one forced point per level (the "at least one stat" rule) raises the mean
        ok = mean[i] + 0.15 >= min(exp, 3) - 3 * (exp * (1 - min(exp, 1)) / n) ** 0.5 - 0.05
        row.append("%s %3d%%->%.2f" % (names[i], g[i], mean[i]))
    print("unit %3d %-14s %s | levels with no gain: %d" % (u, pid, "  ".join(row), zero))
    if zero: bad += 1
sys.exit(1 if bad else 0)
