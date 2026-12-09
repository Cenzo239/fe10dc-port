#!/usr/bin/env python3
"""P4: make a C game file compile as C++ on the host (before listing it in host_cxx_c.txt).

C files whose structs must keep the Wii layout have to be compiled as C++ (ptr32 / be32 are
C++ classes; tools/port/host_cxx_c.txt). C accepts things C++ rejects; this tool compiles the
file the way host_sources.py does (C++ wrapper `extern "C" { #include FILE }`, host flags of an
existing C-as-C++ file) and fixes the mechanical cases in whole-line `#if TARGET_PC` hunks:

  assigning to 'T' from incompatible type 'void *'           -> `= (T)` cast at the column
  cannot initialize a variable of type 'T' with ... 'void *'  -> `= (T)` cast after the `=`
  initializing / returning 'T' from 'void *'                 -> cast

Everything else (missing prototypes, int <-> pointer arguments, overload mismatches) is
listed for hand work. Runs up to 8 passes (one cast can unmask the next error).

Usage: tools/port/cxxfix.py [--write] [--build build/port-gfx] FILE.c...
"""
import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def cxx_argv(build):
    db = json.load(open(os.path.join(ROOT, build, "compile_commands.json")))
    ref = next(e for e in db if "/cxxwrap/" in e["file"])
    argv = shlex.split(ref["command"])
    out = []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "-o":
            i += 2
            continue
        if a == "-c" or a == ref["file"] or a.endswith(".c.cpp"):
            i += 1
            continue
        out.append(a)
        i += 1
    return out, ref.get("directory", ROOT)


def errors(path, argv, cwd):
    with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as t:
        t.write('extern "C" {\n#include "%s"\n}\n' % os.path.abspath(path))
        w = t.name
    try:
        p = subprocess.run(argv + ["-fsyntax-only", "-ferror-limit=0", "-fno-color-diagnostics",
                                   "-fno-caret-diagnostics", w], cwd=cwd, capture_output=True,
                           text=True)
    finally:
        os.unlink(w)
    ap = os.path.abspath(path)
    out = []
    for l in p.stderr.split("\n"):
        m = re.match(r"(.*?):(\d+):(\d+): error: (.*)", l)
        if m:
            out.append((os.path.abspath(m.group(1)) == ap, int(m.group(2)), int(m.group(3)),
                        m.group(4), m.group(1)))
    return out


CAST = [
    re.compile(r"assigning to '(.+?)'(?: \(aka '.*?'\))? from incompatible type 'void \*'"),
    re.compile(r"cannot initialize a variable of type '(.+?)'(?: \(aka '.*?'\))? with an [lr]value of type 'void \*'"),
    re.compile(r"cannot initialize return object of type '(.+?)'(?: \(aka '.*?'\))? with an [lr]value of type 'void \*'"),
    re.compile(r"cannot initialize a member subobject of type '(.+?)'(?: \(aka '.*?'\))? with an [lr]value of type 'void \*'"),
]


def in_hunk(lines, i):
    """line i (0-based) already inside a TARGET_PC branch?"""
    depth = 0
    for j in range(i - 1, -1, -1):
        s = lines[j].strip()
        if s.startswith("#endif"):
            depth += 1
        elif s.startswith("#if"):
            if depth == 0:
                return "TARGET_PC" in s and "!" not in s
            depth -= 1
        elif s.startswith("#else") and depth == 0:
            return False
    return False


def fix_line(text, col, ty, kind):
    """insert `(ty)` at the right place; col is 1-based (clang: the right-hand side for an
    assignment / return, the variable name for an initialisation)."""
    j = col - 1
    if kind in (1, 3):
        eq = text.find("=", j)
        if eq < 0:
            return None
        j = eq + 1
        while j < len(text) and text[j] == " ":
            j += 1
    if j > len(text):
        return None
    return text[:j] + "(%s)" % ty + text[j:]


def run(path, argv, cwd, write):
    lines = open(path).read().split("\n")
    host = {}               # line index -> host text
    manual = []
    for _pass in range(8):
        errs = errors(path, argv, cwd)
        own = [e for e in errs if e[0]]
        changed = False
        for _, ln, col, msg, _f in own:
            i = ln - 1
            for k, rx in enumerate(CAST):
                m = rx.search(msg)
                if not m:
                    continue
                ty = m.group(1)
                if "*" not in ty and "(" not in ty:
                    break       # void* -> integer: the C code truncates a pointer; hand work
                if ty.startswith("struct ") or ty.startswith("union "):
                    ty = ty.split(" ", 1)[1]
                cur = host.get(i, lines[i])
                new = fix_line(cur, col, ty, k)
                if new and new != cur:
                    host[i] = new
                    changed = True
                break
        if not changed:
            manual = [(ln, msg) for own_, ln, col, msg, f in errs if own_ and
                      not any(rx.search(msg) for rx in CAST)]
            other = [(f, ln, msg) for own_, ln, col, msg, f in errs if not own_]
            break
        # apply to a temp copy for the next pass
        tmp = list(lines)
        for i, t in host.items():
            tmp[i] = t
        if write or True:
            # passes compile the file itself: write the candidate, restore below if dry
            open(path, "w").write("\n".join(tmp))
    # final write: hunks
    out = []
    for i, l in enumerate(lines):
        if i in host and not in_hunk(lines, i):
            out += ["#if TARGET_PC", host[i], "#else", l, "#endif"]
        elif i in host:
            out.append(host[i])
        else:
            out.append(l)
    open(path, "w").write("\n".join(out if write else lines))
    return len(host), manual, other


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--build", default="build/port-gfx")
    ap.add_argument("files", nargs="+")
    a = ap.parse_args()
    argv, cwd = cxx_argv(a.build)
    for f in a.files:
        n, manual, other = run(f, argv, cwd, a.write)
        print("== %s: %d cast(s)%s, %d left" % (f, n, "" if a.write else " (dry)", len(manual)))
        for ln, msg in manual:
            print("   %d: %s" % (ln, msg))
        for fn, ln, msg in other[:10]:
            print("   (in %s:%d) %s" % (os.path.relpath(fn, ROOT), ln, msg))


if __name__ == "__main__":
    main()
