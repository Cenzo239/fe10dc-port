#!/usr/bin/env python3
"""Test saves with chosen items: copies one save slot of FE10_US.dat into another slot and
rewrites the inventories of its units and the convoy (tools/formats/savegame.py, byte-exact
round trip). Every other slot and the system block stay as they are.

  cheatsave.py IN.dat OUT.dat --src 3 --dst 5 --layout usable
  cheatsave.py IN.dat OUT.dat --src 3 --dst 5 --layout layout.json
  cheatsave.py IN.dat --list                 # slots, units and items of IN.dat

Layouts: a preset name (see PRESETS) or a JSON file
  {"units": {"PID_MICAIAH": ["IID_ANGELROBE", "IID_HERB:3", ...], ...},   # max 7 per unit
   "convoy": ["IID_...", ...],                                              # max 100 (army 1 part)
   "gold": 99999, "hp": {"PID_MEG": 1}}
Units not named keep their items. "IID_X:N" sets the uses (default: ItemData uses).
Item names may omit the IID_ prefix. A preset "all-<from>-<to>" puts ItemData indices
from..to (1-based) into the inventories (in unit order) and then the convoy.
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "formats"))
import savegame as S   # noqa: E402
import fe10data        # noqa: E402

CONVOY_PART = 100      # the runtime splits the 300 records into three convoys of 100 (fn_801059EC)


def item_table(fe10data_path):
    b = fe10data.load(fe10data_path)
    return fe10data.parse_items(b)


def find_fe10data(path):
    if path:
        return path
    for c in ("orig/RFEE01/files/FE10Data.cms", "../orig/RFEE01/files/FE10Data.cms"):
        p = os.path.join(HERE, "..", "..", "..", c)
        if os.path.exists(p):
            return p
    sys.exit("FE10Data.cms not found, pass --fe10data")


def make_item(spec, itbl_iid, uses_of):
    name, _, uses = spec.partition(":")
    if not name.startswith("IID_"):
        name = "IID_" + name
    short = name[4:]
    if short not in itbl_iid:
        sys.exit("unknown item %s" % name)
    idx = itbl_iid.index(short) + 1
    return {"iid_index": idx, "uses": int(uses) if uses else uses_of[name], "flags": 0, "iid": name}


# Usable-in-base items first (stat boosters, healing, scrolls...), then staves and
# laguz items; weapons fill the rest. Indices are ItemData order (1-based).
def preset_order(items):
    by = {r["iid"]: r["index"] for r in items}
    usable = list(range(by["IID_ANGELROBE"], by["IID_RUDOLGEM"] + 1))
    staves = list(range(by["IID_LIVE"], by["IID_GODDESSROD"] + 1))
    special = list(range(by["IID_JUDGE"], by["IID_FLUTTER"] + 1))
    weapons = [i for i in range(1, by["IID_JUDGE"])]
    return usable, staves, special, weapons


def apply_layout(slot, layout, items):
    itbl_iid = slot["itbl"]["iid"]
    uses_of = {r["iid"]: max(1, r["uses"]) for r in items}
    units = {u["pid"]: u for u in slot["units"] if u.get("force") is not None}
    for pid, lst in layout.get("units", {}).items():
        if pid not in units:
            sys.exit("no unit %s in this slot (have %s)" % (pid, ", ".join(units)))
        if len(lst) > 7:
            sys.exit("%s: more than 7 items" % pid)
        inv = [make_item(s, itbl_iid, uses_of) for s in lst]
        units[pid]["items"] = inv + [None] * (7 - len(inv))
    if "convoy" in layout:
        conv = [make_item(s, itbl_iid, uses_of) for s in layout["convoy"]]
        if len(conv) > CONVOY_PART:
            sys.exit("convoy: more than %d items" % CONVOY_PART)
        keep = [c for c in slot["convoy"] if c["slot"] >= CONVOY_PART]
        slot["convoy"] = [dict(c, slot=i) for i, c in enumerate(conv)] + keep
    for pid, hp in layout.get("hp", {}).items():   # wounded units for healing items
        units[pid]["hp"] = hp
    if "gold" in layout:
        slot["game"]["gold"] = [layout["gold"]] * 3   # one purse per army


def preset(name, slot, items):
    """usable: every non-weapon item that does something in the base + staves + laguz items,
    weapons after that until the 7 x units + 100 convoy places are full.
    all-A-B: ItemData indices A..B."""
    players = [u for u in slot["units"] if u.get("force") is not None]
    names = {r["index"]: r["iid"] for r in items}
    if name == "usable":
        usable, staves, special, weapons = preset_order(items)
        order = usable + staves + special + weapons
    elif name.startswith("all-"):
        a, b = name[4:].split("-")
        order = list(range(int(a), int(b) + 1))
    else:
        sys.exit("unknown preset %s" % name)
    room = 7 * len(players) + CONVOY_PART
    order = order[:room]
    lay = {"units": {}, "convoy": []}
    k = 0
    for u in players:
        lay["units"][u["pid"]] = [names[i] for i in order[k:k + 7]]
        k += 7
    lay["convoy"] = [names[i] for i in order[k:]]
    return lay


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("inp")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--src", type=int)
    ap.add_argument("--dst", type=int)
    ap.add_argument("--layout")
    ap.add_argument("--fe10data")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--last", action="store_true", help="also make DST the file's last-used slot (title Continue / file menu cursor)")
    ap.add_argument("--dump-layout", help="write the layout that was applied (JSON)")
    a = ap.parse_args()
    fd = find_fe10data(a.fe10data)
    items = item_table(fd)
    rel = S.load_reliance(fd)
    data = bytearray(open(a.inp, "rb").read())
    d = S.parse_file(bytes(data), reliance=rel)
    if a.list:
        for s in d["saves"]:
            if s.get("empty"):
                print("slot %d: empty" % s["index"])
                continue
            h = s["header"]
            print("slot %d: chapter %d turn %d" % (s["index"], h.get("chapter", -1), h.get("turn", -1)))
            for u in s.get("units", []):
                print("   %3d %-14s %s" % (u["unit_no"], u["pid"], " ".join((i or {}).get("iid", "-")[4:] if i else "-" for i in u["items"])))
            print("   convoy:", " ".join(c["iid"][4:] for c in s.get("convoy", [])))
        return
    if a.out is None or a.src is None or a.dst is None or not a.layout:
        ap.error("need OUT, --src, --dst and --layout")
    slot = d["saves"][a.src]
    if slot.get("empty") or "units" not in slot:
        sys.exit("source slot %d is empty or unreadable" % a.src)
    if a.layout.endswith(".json"):
        lay = json.load(open(a.layout))
    else:
        lay = preset(a.layout, slot, items)
    apply_layout(slot, lay, items)
    slot["header"]["slot"] = a.dst
    blk = S.build_slot(slot)
    o = S.SLOT_BASE + a.dst * S.SLOT_SIZE
    data[o:o + S.SLOT_SIZE] = blk
    if a.last:
        sysd = S.parse_system(bytes(data[:S.SYS_SIZE]))
        sysd["last_slot"] = a.dst
        data[:S.SYS_SIZE] = S.set_crc(S.build_system(sysd))
    open(a.out, "wb").write(bytes(data))
    if a.dump_layout:
        json.dump(lay, open(a.dump_layout, "w"), indent=1)
    chk = S.parse_file(bytes(data), reliance=rel)["saves"][a.dst]
    n = sum(1 for u in chk["units"] for i in u["items"] if i) + len(chk["convoy"])
    print("slot %d -> %d: %d items, crc ok %s" % (a.src, a.dst, n, chk["header"]["crc_ok"]))


if __name__ == "__main__":
    main()
