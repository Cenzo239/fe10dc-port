#!/usr/bin/env python3
"""Wii vs host layout of every game struct (P4, Wii->Mac bug-pattern sweep).

Every game object lives in the 32-bit window and is shared between translation units (and with
data files and MWCC-compiled assumptions) by its Wii offsets. A struct that is laid out
differently in the host build (8-byte pointers, clang vptr at 0, bit-field order, `long`) is a
silent bug wherever an object of it is read by another file, a data file or a Wii-offset view.

For every game file the host build links (build/<dir>/hostgen/objects.txt, flags from
compile_commands.json), clang dumps the record layouts twice:

  wii   -target powerpc-unknown-eabi (ILP32, big-endian, PPC EABI alignment), TARGET_PC
        undefined: the original source as MWCC sees it (layout as MWCC, except where noted)
  host  the host build's own command (arm64, mwcc_compat.h, TARGET_PC branches)

and every record defined in src/ that exists in both views is compared: sizeof and the offset
of each data member with the same name (bit-fields: byte of the storage unit only). Records
are paired by name; unnamed records by (file, ordinal of unnamed records in that file).

Known blind spots: polymorphic classes (clang puts the vptr at 0 on PowerPC too; MWCC may put
it after the data, tools/port/vptr_census.py) are compared without the vptr and reported with
kind `poly`; records only one view defines are not compared (host-only copies under another
name).

Usage:
  tools/port/layoutdiff.py [--build build/port-gfx] [-j N] [--out build/port-gfx/layoutdiff]
                           [FILE...]
Output: <out>/report.tsv (one row per differing record per file), <out>/summary.txt (records
grouped by name + defining file, with the files that use them), cache in <out>/cache/.
"""
import argparse
import concurrent.futures as cf
import hashlib
import json
import os
import re
import shlex
import subprocess
import sys
from collections import defaultdict

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

WII_COMPAT = """#ifndef MWCC_COMPAT_H
#define MWCC_COMPAT_H
#define FE10_PROTO
#define __declspec(x)
#define __attribute_section(x)
#define __sync() ((void)0)
#define __isync() ((void)0)
#define __fabs(x) __builtin_fabs(x)
#define __fabsf(x) __builtin_fabsf(x)
#define __abs(x) __builtin_abs(x)
#define __alloca(n) __builtin_alloca(n)
#endif
"""

DUMP = ["-fsyntax-only", "-Wno-everything", "-Xclang", "-fdump-record-layouts-complete",
        "-fno-color-diagnostics"]


def commands(build):
    """(rel source, compile entry) for every game file the host build links.

    objects.txt alone misses two kinds: C files compiled as C++ through build/<dir>/cxxwrap
    wrappers, and objects host_link patched into hostgen/sel/ (weakened duplicates, among
    them most wip/equiv files). Every compile entry whose source (wrapper -> wrapped file)
    owns a function in hostgen/selection.tsv or appears in objects.txt is taken."""
    db = json.load(open(os.path.join(build, "compile_commands.json")))
    if os.name == "nt":
        return commands_nt(build, db)
    objs = [l.strip() for l in open(os.path.join(build, "hostgen", "objects.txt")) if l.strip()]
    live = set()
    for o in objs:
        m = re.search(r"/(src/game/.*)\.o$", o)
        if m and "/cxxwrap/" not in o:
            live.add(os.path.relpath(os.path.realpath(os.path.join(ROOT, m.group(1))), ROOT))
    sel = os.path.join(build, "hostgen", "selection.tsv")
    if os.path.exists(sel):
        for l in open(sel):
            f = l.rstrip("\n").split("\t")
            if len(f) > 1 and not l.startswith("#") and f[1].startswith("src/game/"):
                live.add(f[1])
    out, seen = [], set()
    for e in db:
        f = os.path.realpath(e["file"])
        m = re.search(r"/cxxwrap/(src/game/.*)\.cpp$", f)
        rel = m.group(1) if m else os.path.relpath(f, ROOT)
        if rel in live and rel not in seen:
            seen.add(rel)
            out.append((rel, e))
    return out


def commands_nt(build, db):
    """Windows: objects are .obj, and the build compiles generated copies (win64_abi/) and wrappers
    (cxxwrap/) of the sources. The original files are compared, without the generated shims."""
    live = set()
    for l in open(os.path.join(build, "hostgen", "objects.txt")):
        m = re.search(r"/(src/game/.*?)(\.cpp)?\.o(bj)?$", l.strip().replace("\\", "/"))
        if m:
            live.add(m.group(1) + (m.group(2) or "" if "/cxxwrap/" not in l.replace("\\", "/") else ""))
    sel = os.path.join(build, "hostgen", "selection.tsv")
    if os.path.exists(sel):
        for l in open(sel):
            f = l.rstrip("\n").split("\t")
            if len(f) > 1 and not l.startswith("#") and f[1].startswith("src/game/"):
                live.add(f[1])
    wrap = os.path.join(build, "layoutdiff", "wrap").replace("\\", "/")
    out, seen = [], set()
    for e in db:
        f = e["file"].replace("\\", "/")
        m = re.search(r"/(src/game/.*)$", f)
        if not m:
            continue
        rel = m.group(1)
        cxx = "/cxxwrap/" in f and rel.endswith(".cpp")
        if cxx:
            rel = rel[:-4]
        if rel not in live or rel in seen:
            continue
        seen.add(rel)
        src = ROOT.replace("\\", "/") + "/" + rel
        if cxx:
            w = os.path.join(ROOT, wrap, rel + ".cpp")
            os.makedirs(os.path.dirname(w), exist_ok=True)
            with open(w, "w") as o:
                o.write('extern "C" {\n#include "%s"\n}\n' % src)
            src = w.replace("\\", "/")
        cmd = e["command"].replace('\\"', "\0").replace("\\", "/").replace("\0", '\\"')
        cmd = re.sub(r"-I\S*/win64_abi/src\s", "", cmd).replace(f, src)
        out.append((rel, dict(e, command=cmd, file=src)))
    return out


def host_wii_argv(entry, compat):
    argv = shlex.split(entry["command"])
    host, wii = [], []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a in ("-o", "-MF", "-MT", "-MQ"):
            i += 2
            continue
        if a == "-c" or a.startswith("-O") or a == "-g" or a.startswith("-W"):
            i += 1
            continue
        if a == entry["file"] or os.path.realpath(a) == os.path.realpath(entry["file"]):
            i += 1
            continue
        if a == "-arch":
            host += ["-arch", argv[i + 1]]
            wii += ["-target", "powerpc-unknown-eabi"]
            i += 2
            continue
        if a == "-include" and argv[i + 1] == "mwcc_compat.h":
            host += [a, argv[i + 1]]
            wii += ["-include", compat]
            i += 2
            continue
        if a.startswith("-I") and "port/include" in (a[2:] or argv[i + 1]):
            host += [a] if a != "-I" else [a, argv[i + 1]]
            i += 1 if a != "-I" else 2
            continue
        host.append(a)
        wii.append(a)
        i += 1
    src = entry["file"]
    if "-arch" not in argv:     # no Apple clang: the host is the compiler's default target
        wii.insert(1, "--target=powerpc-unknown-eabi")
    return host + DUMP + [src], wii + DUMP + [src]


REC = re.compile(r"^\s*0 \| (struct|class|union) (.*?)(?: \(empty\))?$")
FIELD = re.compile(r"^\s*(\d+)(?::(\d+)-(\d+))? \|( +)(.*)$")
SIZE = re.compile(r"\[sizeof=(\d+), (?:dsize=\d+, )?align=(\d+)")


def parse(text):
    """-> list of records {kind, name, size, align, fields: {name: (off, type, bit)}, poly, loc}"""
    recs = []
    for blk in text.split("*** Dumping AST Record Layout")[1:]:
        lines = blk.strip("\n").split("\n")
        m = REC.match(lines[0])
        if not m:
            continue
        kind, name = m.group(1), m.group(2).strip()
        r = {"kind": kind, "name": name, "fields": {}, "order": [], "poly": False,
             "size": None, "align": None}
        for ln in lines[1:]:
            s = SIZE.search(ln)
            if s:
                r["size"], r["align"] = int(s.group(1)), int(s.group(2))
                break
            f = FIELD.match(ln)
            if not f:
                continue
            depth = len(f.group(4)) - 1
            body = f.group(5)
            if "vtable pointer" in body or "vftable pointer" in body:
                r["poly"] = True
                continue
            if depth != 2:      # members of this record only (nested records/bases at depth 4+)
                if depth == 0:
                    pass
                continue
            # body: "TYPE NAME" or "struct X (base)" or "TYPE"
            if body.endswith("(base)") or body.endswith("(primary base)") or \
               body.endswith("(virtual base)"):
                r["order"].append(("<base>" + body, int(f.group(1)), body))
                continue
            mm = re.match(r"(.*?)\s*([A-Za-z_]\w*)$", body)
            if not mm or not mm.group(1):
                continue
            ty, fname = mm.group(1).strip(), mm.group(2)
            bit = f.group(2) is not None
            r["fields"][fname] = (int(f.group(1)), ty, bit)
            r["order"].append((fname, int(f.group(1)), ty))
        recs.append(r)
    return recs


UNNAMED = re.compile(r"\(unnamed (?:struct|class|union) at (.*?):(\d+):(\d+)\)|\(anonymous (?:struct|class|union) at (.*?):(\d+):(\d+)\)")


def keyed(recs):
    """name -> record; unnamed records keyed as file#ordinal; only records defined in ROOT/src."""
    out = {}
    ordn = defaultdict(int)
    for r in recs:
        m = UNNAMED.search(r["name"])
        if m:
            path = m.group(1) or m.group(4)
            if not os.path.realpath(path).startswith(os.path.join(ROOT, "src")):
                continue
            rel = os.path.relpath(os.path.realpath(path), ROOT).replace(os.sep, "/")
            k = "%s#%d" % (rel, ordn[rel])
            ordn[rel] += 1
            r["loc"] = rel
            out[k] = r
        elif not r["name"].startswith("__"):
            out[r["name"]] = r
    return out


def is_ptrish(ty):
    return "*" in ty or "ptr32" in ty or "FE10_P32" in ty or "(*)" in ty


TSIZE = {"u8": 1, "s8": 1, "char": 1, "signed char": 1, "unsigned char": 1, "bool": 1,
         "BOOL": 4, "u16": 2, "s16": 2, "short": 2, "unsigned short": 2, "u32": 4, "s32": 4,
         "int": 4, "unsigned int": 4, "unsigned": 4, "long": 4, "unsigned long": 4,
         "u64": 8, "s64": 8, "long long": 8, "unsigned long long": 8}


def unit(off, ty):
    n = TSIZE.get(ty.replace("volatile ", "").replace("const ", "").strip(), 1)
    return off - off % n


def compare(w, h):
    """-> (problem list, cause) for a record pair."""
    probs = []
    causes = set()
    for fname, (woff, wty, wbit) in w["fields"].items():
        if fname not in h["fields"]:
            continue
        hoff, hty, hbit = h["fields"][fname]
        if wbit and hbit:
            if unit(woff, wty) != unit(hoff, hty):
                probs.append("%s@%#x->%#x(bit:%s)" % (fname, woff, hoff, wty))
                causes.add("bitfield")
            continue
        if woff != hoff:
            probs.append("%s@%#x->%#x(%s)" % (fname, woff, hoff, wty))
    if w["size"] != h["size"]:
        probs.insert(0, "size %#x->%#x" % (w["size"], h["size"]))
    if probs and not causes - {"bitfield"}:
        if w["poly"] or h["poly"]:
            causes.add("vptr")
        else:
            # members before the first moved one (or all members when only the size changed)
            moved = [w["fields"][f][0] for f in w["fields"] if f in h["fields"]
                     and not w["fields"][f][2] and w["fields"][f][0] != h["fields"][f][0]]
            lim = min(moved) if moved else 1 << 30
            ptrs = [f for f, (o, t, b) in w["fields"].items() if o < lim and is_ptrish(t)]
            if ptrs:
                causes.add("ptr")
                probs.append("ptr:" + ",".join(ptrs[:4]))
            elif any(p.startswith("size") or "(bit:" not in p for p in probs):
                causes.add("other")
    return probs, ",".join(sorted(causes))


def wsig(r):
    return (r["size"], tuple((f, o) for f, o, t in r["order"]))


def headers_hash():
    h = hashlib.sha1(b"v3")
    for top in ("src", "port/include"):
        for dp, dn, fn in os.walk(os.path.join(ROOT, top)):
            dn.sort()
            for f in sorted(fn):
                if f.endswith((".h", ".hpp", ".inc")):
                    h.update(open(os.path.join(dp, f), "rb").read())
    return h.hexdigest().encode()


def run_one(args):
    rel, entry, compat, cache, hh = args
    host, wii = host_wii_argv(entry, compat)
    try:
        data = open(os.path.join(ROOT, rel), "rb").read()
    except OSError:
        return rel, None, "unreadable"
    # cache key: all headers + file content + command
    key = hashlib.sha1(hh + data + entry["command"].encode()).hexdigest()
    cf_ = os.path.join(cache, key + ".json")
    if os.path.exists(cf_):
        try:
            return rel, json.load(open(cf_)), None
        except Exception:
            pass
    res = {}
    for view, argv in (("wii", wii), ("host", host)):
        p = subprocess.run(argv, cwd=entry.get("directory", ROOT), capture_output=True, text=True)
        if p.returncode != 0:
            err = [l for l in p.stderr.split("\n") if "error:" in l][:3]
            res[view + "_err"] = err
        res[view] = p.stdout
    w = keyed(parse(res["wii"]))
    h = keyed(parse(res["host"]))
    rows = []
    if not w or not h:      # a view failed before any layout (fatal error): nothing to compare
        w = {}
    for k, wr in w.items():
        hr = h.get(k)
        if not hr or wr["size"] is None or hr["size"] is None:
            continue
        probs, cause = compare(wr, hr)
        rows.append({"rec": k, "kind": "poly" if (wr["poly"] or hr["poly"]) else wr["kind"],
                     "wsize": wr["size"], "hsize": hr["size"], "probs": probs, "cause": cause,
                     "wsig": repr(wsig(wr)), "same": not probs})
    out = {"rows": rows, "wii_err": res.get("wii_err"), "host_err": res.get("host_err"),
           "nw": len(w), "nh": len(h)}
    json.dump(out, open(cf_, "w"))
    return rel, out, None


def rec_home(name, cache_defs={}):
    """Where a named record is defined (first src/game or src/ hit), for grouping."""
    if "#" in name:
        return name.split("#")[0]
    if name in cache_defs:
        return cache_defs[name]
    base = name.split("::")[-1].split("<")[0]
    try:
        p = subprocess.run(["git", "grep", "-l", "-E",
                            r"(struct|class|union)\s+%s\s*(:[^;{]*)?\{|\}\s*%s\s*;" % (re.escape(base), re.escape(base)),
                            "--", "src"], cwd=ROOT, capture_output=True, text=True)
        hits = [l for l in p.stdout.split("\n") if l]
    except Exception:
        hits = []
    cache_defs[name] = ",".join(sorted(hits, key=lambda s: (not s.endswith(".h"), s))[:3]) or "?"
    return cache_defs[name]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default="build/port-gfx")
    ap.add_argument("--out")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 8)
    ap.add_argument("--no-cache", action="store_true")
    ap.add_argument("files", nargs="*")
    a = ap.parse_args()
    build = os.path.join(ROOT, a.build)
    out = os.path.abspath(a.out) if a.out else os.path.join(build, "layoutdiff")
    cache = os.path.join(out, "cache")
    os.makedirs(cache, exist_ok=True)
    if a.no_cache:
        for f in os.listdir(cache):
            os.remove(os.path.join(cache, f))
    compat = os.path.join(out, "wii_compat.h")
    open(compat, "w").write(WII_COMPAT)
    cmds = commands(build)
    if a.files:
        want = {os.path.relpath(os.path.realpath(f), ROOT).replace(os.sep, "/") for f in a.files}
        cmds = [c for c in cmds if c[0] in want]
    # files that provide at least one selected function (others only weak duplicates)
    used = defaultdict(int)
    try:
        for l in open(os.path.join(build, "hostgen", "selection.tsv")):
            c = l.rstrip("\n").split("\t")
            if len(c) > 1 and c[1].startswith("src/"):
                used[c[1]] += 1
    except OSError:
        pass
    hh = headers_hash()
    jobs = [(rel, e, compat, cache, hh) for rel, e in cmds]
    results = {}
    errs = 0
    with cf.ThreadPoolExecutor(a.j) as ex:
        for rel, res, err in ex.map(run_one, jobs):
            if res is None:
                continue
            results[rel] = res
            if res.get("wii_err") or res.get("host_err"):
                errs += 1
    # report: rows grouped by (record name, Wii layout); a group whose host layout differs in
    # some files and equals the Wii layout in others is MIXED (one object, two layouts)
    groups = defaultdict(lambda: {"bad": [], "ok": [], "probs": None, "cause": "", "kind": None,
                                  "w": None, "h": set()})
    with open(os.path.join(out, "report.tsv"), "w") as f:
        f.write("file\trecord\tkind\tcause\twii_size\thost_size\tproblems\n")
        for rel in sorted(results):
            for r in results[rel]["rows"]:
                g = groups[(r["rec"], r["wsig"])]
                g["kind"], g["w"] = r["kind"], r["wsize"]
                if r["same"]:
                    g["ok"].append(rel)
                    continue
                f.write("%s\t%s\t%s\t%s\t%#x\t%#x\t%s\n" % (
                    rel, r["rec"], r["kind"], r["cause"], r["wsize"], r["hsize"],
                    " ".join(r["probs"])))
                g["bad"].append(rel)
                if used.get(rel):
                    g["live"] = g.get("live", 0) + used[rel]
                g["probs"] = g["probs"] or r["probs"]
                g["cause"] = g["cause"] or r["cause"]
                g["h"].add(r["hsize"])
    bad = {k: g for k, g in groups.items() if g["bad"]}
    nmixed = sum(1 for g in bad.values() if g["ok"])

    def rank(kv):
        g = kv[1]
        return (not g["ok"], not g.get("live"), {"ptr": 0, "other": 1, "bitfield": 2, "vptr": 3}.get(
            g["cause"].split(",")[0], 4), -len(g["bad"]), kv[0][0])

    def flist(fs):
        fs = sorted(fs, key=lambda f: (-used.get(f, 0), f))
        return " ".join(f + ("" if used.get(f) else "(unused)") for f in fs[:6]) + (" ... (+%d)" % (len(fs) - 6) if len(fs) > 6 else "")

    with open(os.path.join(out, "summary.txt"), "w") as f:
        f.write("# %d files compared, %d with clang errors in a view (layouts still dumped)\n"
                % (len(results), errs))
        f.write("# %d record layouts differ (wii -> host), %d of them MIXED (the same Wii layout "
                "is kept in other files)\n" % (len(bad), nmixed))
        f.write("# cause: ptr = pointer member(s) before the first moved member, vptr = "
                "polymorphic (clang vptr at 0), bitfield = storage unit moved, other\n\n")
        for (name, _), g in sorted(bad.items(), key=rank):
            f.write("%s%-40s %-6s %-9s %#6x->%s  bad=%d ok=%d live_fns=%d home=%s\n    %s\n    bad: %s\n%s" % (
                "MIXED " if g["ok"] else "", name, g["kind"], g["cause"], g["w"],
                ",".join("%#x" % x for x in sorted(g["h"])), len(g["bad"]), len(g["ok"]),
                g.get("live", 0),
                rec_home(name), " ".join(g["probs"][:7]), flist(g["bad"]),
                ("    ok:  %s\n" % flist(g["ok"])) if g["ok"] else ""))
    with open(os.path.join(out, "errors.txt"), "w") as f:
        for rel in sorted(results):
            r = results[rel]
            if r.get("wii_err") or r.get("host_err"):
                f.write("%s\n  wii: %s\n  host: %s\n" % (rel, r.get("wii_err"), r.get("host_err")))
    print("files %d, view errors %d, differing record layouts %d (mixed %d) -> %s" % (
        len(results), errs, len(bad), nmixed, out))


if __name__ == "__main__":
    main()
