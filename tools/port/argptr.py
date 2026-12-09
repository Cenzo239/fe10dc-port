#!/usr/bin/env python3
"""P4 (Wii->Mac sweep): integers that the C code hands to pointer parameters.

C files are compiled with -Wno-int-conversion, so an `s32` that m2c (or a hand-written C
draft) typed as an integer and then passes to a `void*` / `T*` parameter converts silently:
the callee gets the 32-bit value as a raw address. On the Wii the value was the pointer; on the
host the 64-bit pointer was already cut to 32 bits on the way in (an `s32 arg0` parameter
truncates the caller's x0) or the value is a Wii address read from a 32-bit slot.

This tool compiles every C file the link selects with -Wint-conversion and, for each
"incompatible integer to pointer conversion passing" diagnostic inside a selected function:

  * (--params only) the argument is a parameter of the function (`arg0`, `arg0 + 0x12C`): the
    parameter becomes `s8 *argN`. Not the default: callers that pass the value as an integer
    (m2c drafts, script words) then hand over a raw zero-extended Wii address. Wrapping the
    use in fe10_i2p() (--values) works for both kinds of caller, because a window pointer's
    low 32 bits are its Wii address (fe10_win is 4 GB aligned): `s32 arg0` keeps exactly that.
  * the argument is a 32-bit slot read `M2C_FIELD(e, s32 *, off)` (optionally `+ K`): the
    read is mapped, `((s8 *)fe10_p32((u32)M2C_FIELD(e, s32 *, off)) + K)`, as a line hunk

  * --values: any other non-constant integer argument (a local that holds a slot value, a
    result of an int-typed call): `fe10_i2p(expr)` (endian.h: the window address of a Wii
    address; values below 0x10000 stay raw small integers / sentinels)

Everything else is listed. After a --write the file is compiled again; new errors undo the
change for that file, new "pointer to integer" diagnostics in the function are listed (a
parameter that is also used as a plain number, check by hand).

Usage: tools/port/argptr.py [--write] [--build build/port-gfx] [FILE.c...]
"""
import argparse
import json
import os
import re
import shlex
import subprocess
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m2cptr import hunk  # noqa: E402
DIAG = re.compile(r"(.*?):(\d+):(\d+): (?:error|warning): incompatible (integer to pointer|pointer to integer) "
                  r"conversion (passing|assigning|initializing|returning) (.*)\[-Wint-conversion\]")


def commands(build, files):
    db = json.load(open(os.path.join(ROOT, build, "compile_commands.json")))
    out = {}
    for e in db:
        f = os.path.relpath(os.path.realpath(e["file"]), ROOT)
        if f.endswith(".c") and (not files or f in files):
            a = shlex.split(e["command"])
            i = a.index("-o")
            del a[i:i + 2]
            a = [x for x in a if x != "-c" and x != "-Wno-int-conversion"]
            out[f] = (a + ["-fsyntax-only", "-Wint-conversion", "-fno-color-diagnostics",
                           "-fno-caret-diagnostics"], e.get("directory", ROOT))
    return out


def diags(cmd):
    argv, cwd = cmd
    p = subprocess.run(argv, cwd=cwd, capture_output=True, text=True)
    out = []
    for l in p.stderr.split("\n"):
        m = DIAG.match(l)
        if m:
            out.append((int(m.group(2)), int(m.group(3)), m.group(4), m.group(5), m.group(6)))
    errs = [l for l in p.stderr.split("\n") if " error: " in l and "-Wint-conversion" not in l]
    return out, errs


def selection(build):
    sel = set()
    for l in open(os.path.join(ROOT, build, "hostgen", "selection.tsv")):
        c = l.rstrip("\n").split("\t")
        if len(c) > 1 and c[1].startswith("src/"):
            sel.add((c[0], c[1]))
    return sel


DEF = re.compile(r"^(?:static\s+)?(?:inline\s+)?[\w\s\*]*?\b(fn_[0-9A-F]{8})\s*\(([^;]*)\)\s*(\{)?\s*(/\*.*\*/)?\s*$")


def functions(lines):
    """-> list of (name, def line index, params text) for definitions (line ends with `{` or
    the next line is `{`); lines inside a #else branch are skipped"""
    out = []
    for i, l in enumerate(lines):
        m = DEF.match(l)
        m2 = re.match(r"^(?:static\s+)?[\w\s\*]*?\b(fn_[0-9A-F]{8})\s*\(\s*$", l)
        if m2:          # parameters on the following lines (sigfix's #if TARGET_PC form)
            out.append((m2.group(1), i, ""))
            continue
        if not m:
            continue
        if not m.group(3) and not (i + 1 < len(lines) and lines[i + 1].strip() == "{"):
            continue
        out.append((m.group(1), i, m.group(2)))
    return out


def enclosing(funcs, ln):
    best = None
    for f in funcs:
        if f[1] < ln:
            best = f
    return best


def arg_at(text, col):
    """the call argument that starts at col (1-based) -> its text"""
    i = col - 1
    d = 0
    j = i
    while j < len(text):
        c = text[j]
        if c in "([":
            d += 1
        elif c in ")]":
            if d == 0:
                break
            d -= 1
        elif c == "," and d == 0:
            break
        j += 1
    return text[i:j].strip()


def in_else(lines, i):
    d = 0
    for j in range(i - 1, -1, -1):
        t = lines[j].strip()
        if t.startswith("#endif"):
            d += 1
        elif t.startswith("#if"):
            if d == 0:
                return False
            d -= 1
        elif t.startswith("#else") and d == 0:
            return True
    return False


def in_pc(lines, i):
    d = 0
    for j in range(i - 1, -1, -1):
        t = lines[j].strip()
        if t.startswith("#endif"):
            d += 1
        elif t.startswith("#if"):
            if d == 0:
                return "TARGET_PC" in t
            d -= 1
        elif t.startswith("#else") and d == 0:
            return False
    return False


def process(path, cmd, sel, write):
    lines = open(os.path.join(ROOT, path)).read().split("\n")
    funcs = functions(lines)
    ds, errs0 = diags(cmd)
    params = defaultdict(set)          # def line -> param names to make pointers
    slot_lines = {}                    # line index -> new text
    inplace = {}                       # host line (inside a TARGET_PC branch) -> new text
    vals = defaultdict(list)
    other = []
    for ln, col, direction, how, rest in ds:
        if direction != "integer to pointer" or how != "passing":
            continue
        f = enclosing(funcs, ln - 1)
        if not f or (f[0], path) not in sel:
            continue
        text = lines[ln - 1]
        a = arg_at(text, col)
        m = re.match(r"^\(?\s*(arg\d+|[a-z]\w*)\s*(?:[+]\s*(0x[0-9A-Fa-f]+|\d+))?\s*\)?$", a)
        if PARAMS and m and re.search(r"\b(?:s32|u32|int|M2C_UNK)\s+%s\b" % m.group(1), f[2]):
            params[f[1]].add(m.group(1))
            continue
        m = re.match(r"^\(?\s*(M2C_FIELD\((.*), [su]32 \*, (0x[0-9A-Fa-f]+|\d+)\))\s*(\+\s*(?:0x[0-9A-Fa-f]+|\d+))?\s*\)?$", a)
        if m and not in_pc(lines, ln - 1) and not in_else(lines, ln - 1):
            new = "((s8 *)fe10_p32((u32)%s)%s)" % (m.group(1), (" " + m.group(4)) if m.group(4) else "")
            cur = slot_lines.get(ln - 1, text)
            if a in cur:
                slot_lines[ln - 1] = cur.replace(a, new, 1)
                continue
        if VALUES and not re.fullmatch(r"\(?\s*-?(0x[0-9A-Fa-f]+|\d+)[uUlL]*\s*\)?", a) \
                and not in_else(lines, ln - 1):
            vals[ln - 1].append((col - 1, a))
            continue
        other.append((ln, f[0], a, rest.strip()[:80]))
    for i, lst in vals.items():
        cur = lines[i] if i not in slot_lines else None
        if cur is None:
            continue            # line already rewritten by the slot form: leave the rest
        for c, a in sorted(lst, reverse=True):
            if cur[c:c + len(a)] == a:
                cur = cur[:c] + "fe10_i2p(%s)" % a + cur[c + len(a):]
        if in_pc(lines, i):
            inplace[i] = cur
        else:
            slot_lines[i] = cur
    if not write or not (params or slot_lines or inplace):
        return params, {**slot_lines, **inplace}, other, []
    orig = list(lines)
    out = []
    for i, l in enumerate(lines):
        if i in params and not in_pc(lines, i) and not in_else(lines, i):
            host = l
            for p in sorted(params[i]):
                host = re.sub(r"\b(?:s32|u32|int|M2C_UNK)\s+%s\b" % p, "s8 *%s" % p, host)
            brace = host.rstrip().endswith("{")
            if brace:
                host = host.rstrip()[:-1].rstrip()
                l2 = l.rstrip()[:-1].rstrip()
            else:
                l2 = l
            out += ["#if TARGET_PC", host + " /* host: pointer argument (argptr.py) */", "#else", l2, "#endif"]
            if brace:
                out.append("{")
        elif i in inplace:
            out.append(inplace[i])
        elif i in slot_lines:
            out += hunk(slot_lines[i], l)   # a leading `}` / trailing `{` stay outside
        else:
            out.append(l)
    open(os.path.join(ROOT, path), "w").write("\n".join(out))
    ds2, errs = diags(cmd)
    if len(errs) > len(errs0):
        open(os.path.join(ROOT, path), "w").write("\n".join(orig))
        return params, slot_lines, other, ["REVERTED: " + e for e in errs[:3]]
    new_lines = open(os.path.join(ROOT, path)).read().split("\n")
    funcs2 = functions(new_lines)
    notes = []
    for ln, col, direction, how, rest in ds2:
        if direction == "pointer to integer":
            f = enclosing(funcs2, ln - 1)
            if f and any(f[0] == g[0] for g in [enclosing(funcs, k) for k in params]):
                notes.append("%d %s: pointer to integer %s %s" % (ln, f[0], how, rest.strip()[:80]))
    return params, {**slot_lines, **inplace}, other, notes


VALUES = False
PARAMS = False      # --params: retype the parameter instead (not robust, see the docstring)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--build", default="build/port-gfx")
    ap.add_argument("--params", action="store_true",
                    help="retype an integer parameter as s8* instead of wrapping its uses")
    ap.add_argument("--values", action="store_true",
                    help="also wrap other non-constant integer arguments in fe10_i2p()")
    ap.add_argument("files", nargs="*")
    a = ap.parse_args()
    global VALUES, PARAMS
    VALUES = a.values
    PARAMS = a.params
    sel = selection(a.build)
    live = {f for _, f in sel}
    files = {os.path.relpath(os.path.realpath(f), ROOT) for f in a.files}
    cmds = commands(a.build, files)
    cmds = {f: c for f, c in cmds.items() if f in live}
    np = ns = 0
    with ThreadPoolExecutor(os.cpu_count() or 8) as ex:
        res = dict(zip(cmds, ex.map(lambda f: process(f, cmds[f], sel, a.write), cmds)))
    for f in sorted(res):
        params, slots, other, notes = res[f]
        if not (params or slots or other or notes):
            continue
        print("== %s" % f)
        for i, ps in sorted(params.items()):
            print("   param -> pointer: line %d %s" % (i + 1, ",".join(sorted(ps))))
            np += len(ps)
        for i in sorted(slots):
            print("   slot read mapped: line %d" % (i + 1))
            ns += 1
        for ln, fn, arg, rest in other:
            print("   left: %d %s `%s` %s" % (ln, fn, arg[:60], rest))
        for n in notes:
            print("   check: %s" % n)
    print("parameters: %d, slot reads: %d%s" % (np, ns, "" if a.write else " (dry run)"), file=sys.stderr)


if __name__ == "__main__":
    main()
