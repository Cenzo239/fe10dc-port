#!/usr/bin/env python3
"""Turn sigcheck findings into host-only declaration fixes (P2 step 2).

Reads the sigcheck analysis (tools/port/sigcheck.py, same cache) and rewrites local function
declarations for the host build. Every edit has the form

    #if TARGET_PC
    <declaration with the definition's ABI>
    #else
    <original lines, unchanged>
    #endif

so the MWCC input does not change (tools/port/ppcheck.py proves it). A declaration that is
already inside a TARGET_PC-only branch is rewritten in place (re-runs do not wrap twice).

Handled (non-draft files only, i.e. not wip/ or equiv/):
  * critical rows with fix `auto` / `auto+fwd` (ptr-int, fnptr-int, ret, arity, float-int) for
    functions. Per slot:
      - integer declared, pointer defined:  C++ `p32arg` (callers keep passing 32-bit values),
                                            C   the definition's pointer type
      - pointer declared, integer defined:  C++ `ptr32<const void>` (passed as the 32-bit
                                            window offset, like the definition reads it),
                                            C   the definition's integer type
      - pointer return declared, integer returned: C++ `ptr32<T>` (M1 pattern), C the integer
      - integer return declared, pointer returned (C++): the definition's type, else `p32ret`
        (converts to the window offset where the caller code wants an integer; step 3a)
      - pointer declared, integer defined (C++): `ptr32<const void>`, else `i32arg` (also
        accepts integers; step 3a)
      - anything else: the definition's type
  * fix `call`: unprototyped m2c declarations `M2C_UNK fn_X();` get the definition's prototype.
Types are rendered from the definition (builtin C types; `struct Name*` when the record name
is usable there, otherwise `void*`). Every new declaration starts with the empty host macro
FE10_PROTO (mwcc_compat.h): it marks generated code (only declarations with the marker are
rewritten again; hand-written TARGET_PC code such as M1's is left alone), and keeps the text
distinct for tools/build/gen_tu.py, which de-duplicates identical declaration texts across
the files of a C unit and must never mistake a host prototype for an active original.

Every candidate is compiled with the host flags (clang -fsyntax-only, as sigcheck): an edit is
kept only if it adds no error to any translation unit that sees it; otherwise the next, more
conservative variant is tried (e.g. keep the declared return type), and finally the row is left
for manual work (reported).

Usage:
  tools/port/sigfix.py --dry-run          # plan only, print statistics
  tools/port/sigfix.py                    # apply (and compile-check) all edits
  tools/port/sigfix.py --files 'src/game/rM_*' --symbol fn_80077064
Report: build/port/sigfix/report.tsv (one line per row: action, variant or reason).
"""
import argparse
import collections
import fnmatch
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sigcheck as S  # noqa: E402

ROOT = S.ROOT
OUT = os.path.join(ROOT, "build", "port", "sigfix")
SLOT_CLASSES = {"ptr-int", "fnptr-int", "ret", "arity", "float-int"}
MARK = "FE10_PROTO"

# ---------------------------------------------------------------------------------------
# source text helpers


def mask(text):
    """Comments and string/char literal contents -> spaces (newlines kept); same length."""
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = " "
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != "\n":
                    out[k] = " "
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            for k in range(i + 1, min(j, n)):
                out[k] = " "
            i = j + 1
        else:
            i += 1
    return "".join(out)


TPC_IF = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$")


def branch_states(masked):
    """Per line (0-based): 'host' (only with TARGET_PC), 'mwcc' (only without), or ''."""
    states = []
    stack = []   # entries: [kind of current branch: 'host'/'mwcc'/'' , is_tpc_cond]
    for line in masked.split("\n"):
        m = TPC_IF.match(line)
        cur = next((s for s, _ in reversed(stack) if s), "")
        if m:
            d, rest = m.group(1), m.group(2).strip()
            if d in ("if", "ifdef", "ifndef"):
                pos = re.fullmatch(r"TARGET_PC|defined\s*\(?\s*TARGET_PC\s*\)?", rest) and d in ("if", "ifdef")
                neg = (d == "ifndef" and rest == "TARGET_PC") or \
                    (d == "if" and re.fullmatch(r"!\s*(TARGET_PC|defined\s*\(?\s*TARGET_PC\s*\)?)", rest))
                stack.append(["host" if pos else "mwcc" if neg else "", bool(pos or neg)])
            elif d == "elif" and stack:
                stack[-1] = ["", stack[-1][1]] if not stack[-1][1] else ["?", True]
            elif d == "else" and stack:
                if stack[-1][1]:
                    stack[-1][0] = {"host": "mwcc", "mwcc": "host"}.get(stack[-1][0], "?")
            elif d == "endif" and stack:
                stack.pop()
            states.append(cur)   # directive line itself
            continue
        states.append(cur)
    return states


class Src:
    def __init__(self, rel):
        self.rel = rel
        self.path = os.path.join(ROOT, rel)
        self.text = open(self.path, encoding="utf-8", errors="surrogateescape").read()
        self.masked = mask(self.text)
        self.lstart = [0]
        for i, c in enumerate(self.text):
            if c == "\n":
                self.lstart.append(i + 1)
        self.states = branch_states(self.masked)

    def line_of(self, off):
        lo, hi = 0, len(self.lstart) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if self.lstart[mid] <= off:
                lo = mid
            else:
                hi = mid - 1
        return lo   # 0-based

    def line_end(self, ln):
        return self.lstart[ln + 1] if ln + 1 < len(self.lstart) else len(self.text)


class Decl:
    """A function declaration found in the text."""
    __slots__ = ("start", "end", "name_off", "lp", "rp", "prefix", "params", "storage", "ret")


STORAGE = re.compile(r'^((?:\s*(?:extern\s*"C"(?!\+)|(?:extern|static|inline|__inline|' + MARK + r')(?!\w))\s*)*)')


def find_decl(src, name, line):
    """Locate `name(` on 1-based line; return Decl or (None, reason)."""
    ln = line - 1
    if ln >= len(src.lstart):
        return None, "line out of range"
    a, b = src.lstart[ln], src.line_end(ln)
    m = re.search(r"\b%s\b" % re.escape(name), src.masked[a:b])
    if not m:
        return None, "name not on line"
    no = a + m.start()
    j = no + len(name)
    while j < len(src.masked) and src.masked[j] in " \t\r\n":
        j += 1
    if j >= len(src.masked) or src.masked[j] != "(":
        return None, "not a function declarator"
    lp = j
    depth = 0
    k = lp
    while k < len(src.masked):
        c = src.masked[k]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                break
        elif c in ";{}":
            return None, "unbalanced parameter list"
        k += 1
    rp = k
    e = rp + 1
    while e < len(src.masked) and src.masked[e] in " \t\r\n":
        e += 1
    if e >= len(src.masked) or src.masked[e] != ";":
        return None, "declaration does not end after the parameter list"
    end = e + 1
    s = no
    while s > 0 and src.masked[s - 1] not in ";{}":
        if src.masked[s - 1] == "\n":
            # stop at a preprocessor line
            ls = src.line_of(s - 1)
            if src.masked[src.lstart[ls]:s - 1].lstrip().startswith("#"):
                break
        s -= 1
    while s < no and src.masked[s] in " \t\r\n":
        s += 1
    prefix = src.text[s:no]
    mprefix = src.masked[s:no]
    if "(" in mprefix or "," in mprefix or "=" in mprefix or "#" in mprefix:
        return None, "complex declaration prefix"
    if re.search(r"\b(typedef|return|if|while|for|switch)\b", mprefix):
        return None, "not a declaration"
    d = Decl()
    d.start, d.end, d.name_off, d.lp, d.rp = s, end, no, lp, rp
    d.prefix = prefix
    sm = STORAGE.match(prefix)
    d.storage = re.sub(r"\b%s\b\s*" % MARK, "", sm.group(1)) if sm else ""
    d.ret = prefix[len(sm.group(1)) if sm else 0:].strip()
    d.params = split_params(src.text[lp + 1:rp], src.masked[lp + 1:rp])
    return d, ""


def find_var_decl(src, name, line):
    """Locate a single-declarator `extern T name...;` on 1-based line (step 3a: asm-only data)."""
    ln = line - 1
    if ln >= len(src.lstart):
        return None, "line out of range"
    a, b = src.lstart[ln], src.line_end(ln)
    m = re.search(r"\b%s\b" % re.escape(name), src.masked[a:b])
    if not m:
        return None, "name not on line"
    no = a + m.start()
    e = src.masked.find(";", no)
    if e < 0 or "\n#" in src.masked[no:e]:
        return None, "declaration does not end"
    s = no
    while s > 0 and src.masked[s - 1] not in ";{}":
        if src.masked[s - 1] == "\n":
            ls = src.line_of(s - 1)
            if src.masked[src.lstart[ls]:s - 1].lstrip().startswith("#"):
                break
        s -= 1
    while s < no and src.masked[s] in " \t\r\n":
        s += 1
    stmt = src.masked[s:e]
    if "," in stmt or "=" in stmt or "(" in stmt or "#" in stmt:
        return None, "complex data declaration"
    if not re.match(r'\s*(%s\s+)?extern\b' % MARK, stmt):
        return None, "not an extern data declaration"
    d = Decl()
    d.start, d.end, d.name_off, d.lp, d.rp = s, e + 1, no, None, None
    d.prefix = src.text[s:no]
    d.storage = 'extern "C" ' if re.match(r'\s*(%s\s+)?extern\s*"C"' % MARK, stmt) else "extern "
    d.ret = ""
    d.params = []
    return d, ""


def render_var_variants(row, d, ref, cpp, known):
    dt, ft = d["type"], ref["type"]
    if ft[0] == "fn":
        raise Unsupported("reference is a function")
    name = row["symbol"]
    out = []
    for void_records in (False, True):
        R = Renderer(cpp, known, void_records=void_records)
        try:
            txt = R.decl(ft, name)
        except Unsupported:
            continue
        out.append(("var-ref%s" % ("-void" if void_records else ""), "%s %s%s;" % (MARK, "extern ", txt)))
    if cpp and kind(dt) == "I" and kind(ft) == "P":
        out.append(("var-p32ret", "%s extern p32ret %s;" % (MARK, name)))
    seen, res = set(), []
    for lab, txt in out:
        if txt not in seen:
            seen.add(txt)
            res.append((lab, txt))
    if not res:
        raise Unsupported("cannot render the reference type")
    return res


def split_params(text, masked):
    out = []
    depth = 0
    last = 0
    for i, c in enumerate(masked):
        if c in "([<":
            depth += 1
        elif c in ")]>":
            depth -= 1
        elif c == "," and depth == 0:
            out.append(text[last:i].strip())
            last = i + 1
    tail = text[last:].strip()
    if tail or out:
        out.append(tail)
    return out


# ---------------------------------------------------------------------------------------
# type rendering

INTNAMES = {(1, "s"): "signed char", (1, "u"): "unsigned char", (2, "s"): "short",
            (2, "u"): "unsigned short", (4, "s"): "int", (4, "u"): "unsigned int",
            (4, "e"): "int", (8, "s"): "long long", (8, "u"): "unsigned long long"}
IDENT = re.compile(r"^[A-Za-z_]\w*$")


class Unsupported(Exception):
    pass


class Renderer:
    """Def type tuple -> C/C++ source text."""

    def __init__(self, cpp, known_tags, void_records=False, char_plain=True):
        self.cpp, self.known, self.void_records, self.char_plain = cpp, known_tags, void_records, char_plain

    def base(self, t, pointee=False):
        k = t[0]
        if k == "void":
            return "void"
        if k == "int":
            if t[1] == 1 and t[2] == "s" and self.char_plain:
                return "char"
            n = INTNAMES.get((t[1], t[2]))
            if not n:
                raise Unsupported("int %r" % (t,))
            return n
        if k == "float":
            return "float" if t[1] == 4 else "double"
        if k == "rec":
            name = t[1]
            if not pointee:
                raise Unsupported("record by value")
            if S.wrapper(t) != t:
                raise Unsupported("compat wrapper")
            if self.void_records or not IDENT.match(name) or (not self.cpp and name not in self.known):
                return None   # -> void
            return "struct " + name
        raise Unsupported("type %r" % (t,))

    def decl(self, t, inner="", pointee=False):
        k = t[0]
        if k == "ptr":
            sub = t[1]
            if sub[0] in ("fn", "arr"):
                return self.decl(sub, "(*%s)" % inner)
            if sub[0] == "rec":
                b = self.base(sub, pointee=True)
                if b is None:
                    return ("void *" + inner).strip()
                return (b + " *" + inner).strip()
            return self.decl(sub, "*" + inner, pointee=True)
        if k == "arr":
            return self.decl(t[1], "%s[%s]" % (inner, "" if t[2] is None else t[2]), pointee=True)
        if k == "fn":
            if t[2] is None:
                raise Unsupported("unprototyped function type")
            ps = ", ".join(self.decl(p) for p in t[2])
            if t[3]:
                ps = (ps + ", ..." if ps else "...")
            if not ps:
                ps = "void"
            return self.decl(t[1], "%s(%s)" % (inner, ps))
        b = self.base(t, pointee)
        if b is None:
            b = "void"
        return (b + " " + inner).strip()


def kind(t):
    t = S.wrapper(t)
    k = t[0]
    if k in ("ptr", "arr"):
        return "P"
    if k == "int":
        return "I" if t[1] <= 4 else "L"
    if k == "float":
        return "F%d" % t[1]
    if k == "void":
        return "V"
    if k == "rec":
        return "R"
    return "?"


def slot_critical(dt, ft, ctx):
    out = []
    S.cmp_type(dt, ft, ctx, out, "arg")
    return any(c in S.CRITICAL for c, _ in out)


# ---------------------------------------------------------------------------------------
# planning


class Edit:
    def __init__(self, row, decl, variants):
        self.row, self.decl, self.variants = row, decl, variants   # variants: [(label, text)]
        self.choice = None   # index into variants, or None (left alone)


def render_variants(row, d, ref, src, decl, lay_d, lay_r, known, cpp):
    """List of (label, new declaration text) to try in order."""
    dt, ft = d["type"], ref["type"]
    if dt[0] != "fn" or ft[0] != "fn":
        raise Unsupported("not a function")
    if ft[2] is None:
        raise Unsupported("definition is unprototyped")
    ctx = S.Ctx(lay_d, lay_r)
    noproto = dt[2] is None
    storage = decl.storage
    mark = MARK + " "
    name = row["symbol"]
    variants = []
    for void_records in (False, True):
        R = Renderer(cpp, known, void_records=void_records)
        try:
            fps = [R.decl(p) for p in ft[2]]
            fret = R.decl(ft[1])
        except Unsupported:
            if void_records:
                raise
            continue
        if noproto:
            ps = list(fps)
            psv = ", ".join(ps) + (", ..." if ft[3] else "")
            rets = [("def", fret)]
            if kind(ft[1]) != kind(dt[1]) and decl.ret:
                rets.append(("declret", decl.ret))
            for rl, rt in rets:
                variants.append(("proto-%s%s" % (rl, "-void" if void_records else ""),
                                 "%s%s%s %s(%s);" % (storage, mark, rt, name, psv or "void")))
            if ps and not ft[3]:
                for rl, rt in rets:
                    variants.append(("proto-%s-extra%s" % (rl, "-void" if void_records else ""),
                                     "%s%s%s %s(%s, ...);" % (storage, mark, rt, name, ", ".join(ps))))
            continue
        # prototyped declaration: per slot
        dps = list(dt[2])
        if len(decl.params) == 1 and decl.params[0].strip() in ("void", ""):
            textps = []
        else:
            textps = [x for x in decl.params if x.strip() != "..."]
        if len(textps) != len(dps):
            raise Unsupported("parameter text does not match the declaration (%d vs %d)" % (len(textps), len(dps)))
        newps = []
        newps2 = []   # alternative: i32arg for pointer-declared / integer-defined slots
        changed = False
        for i, fp in enumerate(ft[2]):
            if i >= len(dps):
                newps.append(fps[i])
                newps2.append(fps[i])
                changed = True
                continue
            dp = dps[i]
            kd, kf = kind(dp), kind(fp)
            if not slot_critical(dp, fp, ctx) and not (kd != kf and {kd, kf} & {"P", "F4", "F8", "L"}):
                newps.append(textps[i])
                newps2.append(textps[i])
                continue
            changed = True
            if cpp and kd == "I" and kf == "P":
                newps.append("p32arg")
                newps2.append("p32arg")
            elif cpp and kd == "P" and kf == "I":
                newps.append("ptr32<const void>")
                newps2.append("i32arg")
            else:
                newps.append(fps[i])
                newps2.append(fps[i])
        if len(dps) > len(ft[2]):
            changed = True   # extra declared parameters dropped (arity)
        variadic = ", ..." if ft[3] else ""
        if dt[3] and not ft[3]:
            changed = True
        pstr = ", ".join(newps) + variadic if newps else ("..." if ft[3] else "void")
        pstrs = [pstr]
        if newps2 != newps:
            pstrs.append(", ".join(newps2) + variadic)
        # return
        kd, kf = kind(dt[1]), kind(ft[1])
        rets = []
        if kd == kf and (kd != "P" or not slot_critical(dt[1], ft[1], ctx)):
            rets.append(("keep", decl.ret))
        elif kd == "V":
            rets.append(("keep", decl.ret))   # result not used (minor)
        elif cpp and kd == "P" and kf == "I":
            pt = re.sub(r"\*\s*$", "", decl.ret.strip()).strip()
            pt = re.sub(r"^(extern\s+)", "", pt)
            if pt and "*" not in pt[-1:] and "(" not in pt:
                rets.append(("ptr32", "ptr32<%s>" % pt))
            rets.append(("keep", decl.ret))
        else:
            rets.append(("def", fret))
            if cpp and kd == "I" and kf == "P":
                rets.append(("p32ret", "p32ret"))   # caller code uses the pointer as an integer
            rets.append(("keep", decl.ret))
        for pi, ps_ in enumerate(pstrs):
            for rl, rt in rets:
                if rl == "keep" and not changed:
                    continue
                variants.append(("slots-%s%s%s" % (rl, "-i32arg" if pi else "", "-void" if void_records else ""),
                                 "%s%s%s %s(%s);" % (storage, mark, rt, name, ps_)))
    # de-duplicate, keep order
    seen = set()
    out = []
    for lab, txt in variants:
        if txt not in seen:
            seen.add(txt)
            out.append((lab, txt))
    if not out:
        raise Unsupported("nothing to change at declaration level")
    return out


def norm_ws(s):
    return re.sub(r"\s+", " ", s.strip())


# ---------------------------------------------------------------------------------------
# applying edits to a file


def build_text(src, edits):
    """Apply chosen edits (Edit.choice not None) to src.text; return new text or raise."""
    chosen = [e for e in edits if e.choice is not None]
    if not chosen:
        return src.text
    inplace, wrap = [], []
    for e in chosen:
        ln = src.line_of(e.decl.start)
        (inplace if src.states[ln] == "host" else wrap).append(e)
    # replacements in place (inside a TARGET_PC-only branch)
    repl = [(e.decl.start, e.decl.end, e.variants[e.choice][1]) for e in inplace]
    # wrap groups: line ranges
    ranges = []
    for e in sorted(wrap, key=lambda e: e.decl.start):
        a = src.line_of(e.decl.start)
        b = src.line_of(e.decl.end - 1)
        if ranges and a <= ranges[-1][1] + 1 + blank_run(src, ranges[-1][1] + 1, a):
            ranges[-1][1] = max(ranges[-1][1], b)
            ranges[-1][2].append(e)
        else:
            ranges.append([a, b, [e]])
    for a, b, es in ranges:
        ra, rb = src.lstart[a], src.line_end(b)
        orig = src.text[ra:rb]
        if not orig.endswith("\n"):
            orig += "\n"
        new = orig
        for e in sorted(es, key=lambda e: -e.decl.start):
            s0, s1 = e.decl.start - ra, e.decl.end - ra
            new = new[:s0] + e.variants[e.choice][1] + new[s1:]
        repl.append((ra, rb, "#if TARGET_PC\n" + new + "#else\n" + orig + "#endif\n"))
    text = src.text
    for a, b, t in sorted(repl, key=lambda r: -r[0]):
        text = text[:a] + t + text[b:]
    return text


def blank_run(src, a, b):
    """number of blank lines from line a up to b (exclusive) if all blank, else -1 -> no merge"""
    if a >= b:
        return 0
    for ln in range(a, b):
        if src.masked[src.lstart[ln]:src.line_end(ln)].strip():
            return -10**9
    return b - a


def wrap_ok(src, e):
    """Can the declaration's lines be duplicated into a TARGET_PC branch?"""
    ln = src.line_of(e.decl.start)
    if src.states[ln] == "host":
        return ""
    if src.states[ln] == "mwcc" or src.states[ln] == "?":
        return "declaration in an MWCC-only branch"
    a, b = src.line_of(e.decl.start), src.line_of(e.decl.end - 1)
    ra, rb = src.lstart[a], src.line_end(b)
    m = src.masked[ra:rb]
    rest = m[:e.decl.start - ra] + m[e.decl.end - ra:]
    if rest.count("{") != rest.count("}") or rest.count("(") != rest.count(")"):
        return "other code on the declaration's lines"
    if re.search(r"(?m)^\s*#", m):
        return "preprocessor line inside the declaration"
    # comment or string crossing the range boundaries
    t = src.text[ra:rb]
    if mask(t) != m:
        return "comment crosses the declaration's lines"
    return ""


# ---------------------------------------------------------------------------------------
# compile check

def compile_errors(rel, path=None):
    fl = S.flags_for(rel, False)
    p = subprocess.run(["clang"] + fl + [path or rel], cwd=ROOT, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE)
    errs = collections.Counter()
    for l in p.stderr.decode("utf-8", "replace").splitlines():
        if path:
            l = l.replace(path, rel)
        if " error: " in l:
            l = re.sub(r"^.*?:\d+:\d+: error: ", "", l)
        elif not l.startswith("error:"):
            continue
        errs[re.sub(r":\d+:\d+", "", l)] += 1   # locations inside messages shift with the edit
    return errs


def new_errors(before, after):
    d = after - before
    return d


def tmp_path(rel):
    d, b = os.path.split(rel)
    return os.path.join(d, ".sigfix_" + b)


def check_source(rel, text, base):
    """Compile `text` as file rel (via a sibling temp copy); True if no new errors."""
    tp = tmp_path(rel)
    with open(os.path.join(ROOT, tp), "w", encoding="utf-8", errors="surrogateescape") as f:
        f.write(text)
    try:
        errs = compile_errors(rel, tp)
    finally:
        os.unlink(os.path.join(ROOT, tp))
    return not new_errors(base, errs), errs


def greedy_file(src, edits, base, test):
    """Choose variants: all first variants together, else edit by edit (greedy)."""
    for e in edits:
        e.choice = 0
    ok, _ = test(build_text(src, edits))
    if ok:
        return
    for e in edits:
        e.choice = None
    for e in edits:
        for vi in range(len(e.variants)):
            e.choice = vi
            ok, _ = test(build_text(src, edits))
            if ok:
                break
            e.choice = None


# ---------------------------------------------------------------------------------------


def includers_of(header):
    sys.path.insert(0, HERE)
    import ppcheck
    return ppcheck.includers(header)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--files", action="append", help="fnmatch glob on declaring files")
    ap.add_argument("--symbol", action="append")
    ap.add_argument("--no-call", action="store_true", help="skip fix=call rows")
    ap.add_argument("--no-slots", action="store_true", help="skip fix=auto rows")
    ap.add_argument("--linked-drafts", action="store_true", help="also equiv/ and wip/ files the host link uses (build/port-host/hostgen/selection.tsv)")
    args = ap.parse_args()
    os.chdir(ROOT)
    os.makedirs(OUT, exist_ok=True)
    for dp, _dn, fns in os.walk(os.path.join(ROOT, "src", "game")):
        for fn in fns:
            if fn.startswith(".sigfix_"):
                os.unlink(os.path.join(dp, fn))

    files = S.game_files()
    res = S.run_files(files, False, args.jobs, quiet=True)
    rows, _info, _symstat, lay = S.analyse(res)
    decls = collections.defaultdict(list)
    for f, r in res.items():
        for d in r["decls"]:
            d = dict(d)
            d["type"] = S.tup(d["type"])
            d["tu"] = f
            d["file"] = d["file"] or f
            decls[d["name"]].append(d)

    def ref_of(name):
        defs = [d for d in decls[name] if d["def"] and not d["static"]]
        defs.sort(key=lambda d: (S.rank_path(d["file"]), d["file"]))
        return defs[0] if defs else None

    report = []
    sel = []
    linked = set()
    if args.linked_drafts:
        sel_tsv = os.path.join(ROOT, "build", "port-host", "hostgen", "selection.tsv")
        for l in open(sel_tsv):
            if not l.startswith("#"):
                linked.add(l.split("\t")[1])
    for r in rows:
        if r["draft"] and r["file"] not in linked:
            continue
        if args.files and not any(fnmatch.fnmatch(r["file"], g) for g in args.files):
            continue
        if args.symbol and r["symbol"] not in args.symbol:
            continue
        if r["fix"] in ("auto", "auto+fwd") and not args.no_slots and (
                r["class"] in SLOT_CLASSES or (r["class"] == "arr-ptr" and r["symbol"].startswith("lbl_"))):
            sel.append(("slots", r))
        elif r["fix"] == "call" and not args.no_call:
            sel.append(("call", r))
    print("selected rows: %d (%s)" % (len(sel), dict(collections.Counter(k for k, _ in sel))))

    # plan per file
    plans = collections.defaultdict(list)   # rel -> [Edit]
    srcs = {}
    seen_decl = {}
    sel_var = []
    for what, r in sel:
        rel = r["file"]
        line = int(r["line"])
        name = r["symbol"]
        cand = [d for d in decls[name] if d["file"] == rel and d["line"] == line and not d["def"]]
        ref = ref_of(name)
        if not cand or not ref:
            report.append((r, "skip", "declaration/definition record not found"))
            continue
        if "/wip/" in ref["file"]:
            report.append((r, "skip", "definition is a wip/ draft"))
            continue
        d = cand[0]
        if d["kind"] != "fn":
            if ref["kind"] == "var":
                sel_var.append((r, d, ref))
            else:
                report.append((r, "skip", "data declaration (manual)"))
            continue
        if d.get("cxx") or ref.get("cxx"):
            report.append((r, "skip", "C++ linkage"))
            continue
        key = (rel, line, name)
        if key in seen_decl:
            report.append((r, "dup", ""))
            continue
        seen_decl[key] = True
        if rel not in srcs:
            srcs[rel] = Src(rel)
        src = srcs[rel]
        decl, why = find_decl(src, name, line)
        if decl is None:
            report.append((r, "skip", why))
            continue
        # language of the code that sees the declaration
        if rel.endswith(".h"):
            incs = includers_of(rel)
            langs = {os.path.splitext(x)[1] for x in incs}
            if not incs or len(langs) != 1:
                report.append((r, "skip", "header seen from C and C++" if incs else "header without includers"))
                continue
            cpp = ".cpp" in langs
        else:
            cpp = rel.endswith(".cpp")
        tu_lay = lay.get(d["tu"]) or {}
        known = set(k.split("::")[-1] for k in tu_lay) | set(
            re.findall(r"\b(?:struct|union)\s+([A-Za-z_]\w*)", src.masked[:decl.start]))
        try:
            variants = render_variants(r, d, ref, src, decl, lay.get(d["tu"]), lay.get(ref["tu"]), known, cpp)
        except Unsupported as ex:
            report.append((r, "skip", str(ex)))
            continue
        e = Edit(r, decl, variants)
        why = wrap_ok(src, e)
        if why:
            report.append((r, "skip", why))
            continue
        if src.states[src.line_of(decl.start)] == "host":
            if not re.match(r"\s*(extern\s*\"C\"\s*|extern\s+|static\s+)*%s\b" % MARK, decl.prefix):
                report.append((r, "skip", "hand-written TARGET_PC code (M1), left alone"))
                continue
            if norm_ws(variants[0][1]) == norm_ws(src.text[decl.start:decl.end]):
                report.append((r, "skip", "already rewritten (same text)"))
                continue
        plans[rel].append(e)
    # asm-only data (step 3a): declarations follow port/include/fe10/host_decls.h
    for r, d, ref in sel_var:
        rel = r["file"]
        key = (rel, int(r["line"]), r["symbol"])
        if key in seen_decl:
            continue
        seen_decl[key] = True
        if rel not in srcs:
            srcs[rel] = Src(rel)
        src = srcs[rel]
        decl, why = find_var_decl(src, r["symbol"], int(r["line"]))
        if decl is None:
            report.append((r, "skip", why))
            continue
        if rel.endswith(".h"):
            incs = includers_of(rel)
            langs = {os.path.splitext(x)[1] for x in incs}
            if not incs or len(langs) != 1:
                report.append((r, "skip", "header seen from C and C++" if incs else "header without includers"))
                continue
            cpp = ".cpp" in langs
        else:
            cpp = rel.endswith(".cpp")
        known = set(re.findall(r"\b(?:struct|union)\s+([A-Za-z_]\w*)", src.masked[:decl.start]))
        try:
            variants = render_var_variants(r, d, ref, cpp, known)
        except Unsupported as ex:
            report.append((r, "skip", str(ex)))
            continue
        e = Edit(r, decl, variants)
        why = wrap_ok(src, e)
        if why:
            report.append((r, "skip", why))
            continue
        if src.states[src.line_of(decl.start)] == "host":
            if MARK not in decl.prefix:
                report.append((r, "skip", "hand-written TARGET_PC code (M1), left alone"))
                continue
            if norm_ws(variants[0][1]) == norm_ws(src.text[decl.start:decl.end]):
                report.append((r, "skip", "already rewritten (same text)"))
                continue
        plans[rel].append(e)
    nplanned = sum(len(v) for v in plans.values())
    print("planned edits: %d in %d files (%d headers)" % (nplanned, len(plans), sum(1 for f in plans if f.endswith(".h"))))
    if args.dry_run:
        for rel, es in sorted(plans.items())[:40]:
            for e in es:
                print("%s:%s %s\n    %s\n -> %s" % (rel, e.row["line"], e.row["class"],
                                                  norm_ws(srcs[rel].text[e.decl.start:e.decl.end]),
                                                  " | ".join(v for _, v in e.variants)))
        write_report(report, plans)
        return

    # headers first (serially; every includer is compiled)
    for rel in sorted(f for f in plans if f.endswith(".h")):
        src = srcs[rel]
        edits = plans[rel]
        incs = includers_of(rel)
        with ThreadPoolExecutor(max_workers=args.jobs) as ex:
            base = dict(zip(incs, ex.map(compile_errors, incs)))
        orig = src.text

        def test(text, incs=incs, base=base, src=src, ex_jobs=args.jobs):
            with open(src.path, "w", encoding="utf-8", errors="surrogateescape") as f:
                f.write(text)
            with ThreadPoolExecutor(max_workers=ex_jobs) as ex:
                errs = list(ex.map(compile_errors, incs))
            return all(not new_errors(base[i], e) for i, e in zip(incs, errs)), None
        try:
            greedy_file(src, edits, None, test)
            final = build_text(src, edits)
        except BaseException:
            with open(src.path, "w", encoding="utf-8", errors="surrogateescape") as f:
                f.write(orig)
            raise
        with open(src.path, "w", encoding="utf-8", errors="surrogateescape") as f:
            f.write(final)
        print("header %s: %d/%d edits kept (%d includers)" % (
            rel, sum(1 for e in edits if e.choice is not None), len(edits), len(incs)))

    # source files in parallel
    def do_file(rel):
        src = srcs[rel]
        edits = plans[rel]
        base = compile_errors(rel)
        greedy_file(src, edits, base, lambda text: check_source(rel, text, base))
        final = build_text(src, edits)
        if final != src.text:
            with open(src.path, "w", encoding="utf-8", errors="surrogateescape") as f:
                f.write(final)
        return rel
    cfiles = sorted(f for f in plans if not f.endswith(".h"))
    with ThreadPoolExecutor(max_workers=args.jobs) as ex:
        for i, _ in enumerate(ex.map(do_file, cfiles)):
            if (i + 1) % 100 == 0:
                print("  %d/%d files" % (i + 1, len(cfiles)), file=sys.stderr)
    write_report(report, plans)


def write_report(report, plans):
    stat = collections.Counter()
    with open(os.path.join(OUT, "report.tsv"), "w") as f:
        f.write("symbol\tfile\tline\tclass\tfix\taction\tdetail\n")
        for r, act, why in report:
            stat[(act, why if act == "skip" else "")] += 1
            f.write("\t".join([r["symbol"], r["file"], str(r["line"]), r["class"], r["fix"], act, why]) + "\n")
        for rel, es in sorted(plans.items()):
            for e in es:
                if e.choice is None:
                    act, det = "manual", "no variant compiles: " + " | ".join(v for _, v in e.variants)
                else:
                    act, det = "fixed", "%s: %s" % e.variants[e.choice]
                stat[(act, e.variants[e.choice][0] if e.choice is not None else "")] += 1
                f.write("\t".join([e.row["symbol"], rel, str(e.row["line"]), e.row["class"], e.row["fix"], act, det]) + "\n")
    for k, v in sorted(stat.items(), key=lambda kv: -kv[1]):
        print("%6d  %s %s" % (v, k[0], k[1]))


if __name__ == "__main__":
    main()
