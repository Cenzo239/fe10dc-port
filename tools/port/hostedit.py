#!/usr/bin/env python3
"""Apply host-only (TARGET_PC) edits from spec files (P2 step 3a, docs/port/SIGCHECK.md).

Usage: tools/port/hostedit.py [--dry] SPEC...

Spec entries:
  @@func PATH SYMBOL        followed by the host version of the whole function
  @@dup PATH SYMBOL         same, but emitted as a whole-function duplicate
                            (#if TARGET_PC host #else original #endif; gen_tu.py WARN-CHUNKS);
                            only for changes the in-place form cannot express (void -> int)
  @@sub PATH                followed by original text, a line '@@->', host text (whole lines
                            containing the original text are duplicated into a TARGET_PC branch)
  @@ins PATH                anchor text, a line '@@at', host-only lines inserted before it
Output form keeps tools/build/gen_tu.py's chunker happy: the function head is never preceded
by a directive; parameter lists are switched inside the parentheses, a pointer return by a
TARGET_PC-only '*' after the original return type; body changes are line hunks
  #if TARGET_PC / host / #else / original / #endif
grown until both sides are brace-balanced. Verified: TARGET_PC undefined -> original tokens,
TARGET_PC=1 -> host tokens.
"""
import re, sys, difflib, os

TOK = re.compile(r"""[A-Za-z_]\w*|\.?\d(?:[eEpP][+-]|[\w.])*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\.\.\.|<<=|>>=|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||::|[-+*/%&|^!=<>]=?|\S""")

def toks(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    s = re.sub(r"//[^\n]*", " ", s)
    return TOK.findall(s)

def unif(text, pc):
    """evaluate only '#if TARGET_PC' / '#ifdef TARGET_PC' / '#else' / '#endif' we emit (nesting aware for others)."""
    out = []; stack = []
    for l in text.split("\n"):
        s = l.strip()
        if re.match(r"#\s*(if|ifdef)\s+TARGET_PC\s*$", s):
            stack.append(("pc", pc)); continue
        if re.match(r"#\s*if", s):
            stack.append(("o", True)); out.append(l) if all(v for _, v in stack[:-1]) else None; continue
        if re.match(r"#\s*else", s) and stack and stack[-1][0] == "pc":
            stack[-1] = ("pc", not stack[-1][1]); continue
        if re.match(r"#\s*endif", s) and stack:
            k = stack.pop()
            if k[0] == "pc": continue
            if all(v for _, v in stack): out.append(l)
            continue
        if all(v for _, v in stack):
            out.append(l)
    return "\n".join(out)

def find_func(t, sym):
    for m in re.finditer(r"^[^\n;#{}]*\b" + sym + r"\s*\(", t, re.M):
        # find the opening brace of the body after the matching ')'
        i = m.end(); dep = 1
        while dep and i < len(t):
            if t[i] == "(": dep += 1
            elif t[i] == ")": dep -= 1
            i += 1
        j = i
        while j < len(t) and t[j] in " \t\n": j += 1
        # allow 'const' etc
        k = j
        while k < len(t) and t[k] not in "{;": k += 1
        if k >= len(t) or t[k] != "{": continue
        dep = 1; e = k + 1
        while dep and e < len(t):
            c = t[e]
            if c == "{": dep += 1
            elif c == "}": dep -= 1
            elif c in "\"'":
                q = c; e += 1
                while t[e] != q: e += 2 if t[e] == "\\" else 1
            elif t.startswith("//", e):
                e = t.find("\n", e) - 1
            elif t.startswith("/*", e):
                e = t.find("*/", e) + 1
            e += 1
        return m.start(), m.end(), i, k, e   # start, after 'name(', after ')', '{', after '}'
    return None

def nbr(lines):
    s = "\n".join(lines)
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S); s = re.sub(r"//[^\n]*", " ", s)
    s = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', " ", s)
    return s.count("{") - s.count("}")

def hunks(a, b):
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    ops = [list(o) for o in sm.get_opcodes()]
    # merge non-equal regions into hunks [i1,i2,j1,j2]
    hs = []
    for tag, i1, i2, j1, j2 in ops:
        if tag == "equal": continue
        if hs and hs[-1][1] == i1 and hs[-1][3] == j1:
            hs[-1][1] = i2; hs[-1][3] = j2
        else:
            hs.append([i1, i2, j1, j2])
    # grow until brace-balanced on both sides (equal context lines move with both)
    changed = True
    while changed:
        changed = False
        for h in hs:
            while nbr(a[h[0]:h[1]]) != 0 or nbr(b[h[2]:h[3]]) != 0:
                # grow downwards if possible else upwards
                if h[1] < len(a) and h[3] < len(b):
                    h[1] += 1; h[3] += 1
                elif h[0] > 0 and h[2] > 0:
                    h[0] -= 1; h[2] -= 1
                else:
                    raise SystemExit("cannot balance hunk")
                changed = True
        # merge overlapping/adjacent
        hs.sort()
        m = []
        for h in hs:
            if m and h[0] <= m[-1][1]:
                d = m[-1][1] - h[0]
                m[-1][1] = max(m[-1][1], h[1]); m[-1][3] = max(m[-1][3], h[3])
                if d: changed = True
            else:
                m.append(h)
        hs = m
    return hs

def merge_lines(a, b):
    out = []; pa = 0
    for i1, i2, j1, j2 in hunks(a, b):
        out += a[pa:i1]
        out.append("#if TARGET_PC")
        out += b[j1:j2]
        if i2 > i1:
            out.append("#else")
            out += a[i1:i2]
        out.append("#endif")
        pa = i2
    out += a[pa:]
    return out

def do_func(t, sym, host):
    r = find_func(t, sym)
    if not r: raise SystemExit("not found %s" % sym)
    s, an, ap, ob, e = r
    orig = t[s:e]
    hr = find_func(host, sym)
    if not hr: raise SystemExit("host text: no %s" % sym)
    hs, han, hap, hob, he = hr
    # split heads
    o_pre = t[s:an]; h_pre = host[hs:han]          # 'ret name('
    o_par = t[an:ap - 1]; h_par = host[han:hap - 1]  # params
    o_mid = t[ap - 1:ob]; h_mid = host[hap - 1:hob]  # ')' ... before '{'
    o_body = t[ob + 1:e - 1]; h_body = host[hob + 1:he - 1]
    if toks(o_mid) != toks(h_mid): raise SystemExit("%s: head tail differs" % sym)
    out = []
    # return type
    ot, ht = toks(o_pre), toks(h_pre)
    if ot == ht:
        out.append(o_pre)
    else:
        if ht[:len(ot) - 2] != ot[:-2] or ot[-2:] != ht[-2:]:
            raise SystemExit("%s: return type must be original + extra tokens: %s / %s" % (sym, ot, ht))
        extra = ht[len(ot) - 2:-2]
        ret = o_pre[:o_pre.rfind(sym)].rstrip()
        out.append(ret + "\n#if TARGET_PC\n" + " ".join(extra) + "\n#endif\n" + o_pre[o_pre.rfind(sym):])
    if toks(o_par) == toks(h_par):
        out.append(o_par)
    else:
        out.append("\n#if TARGET_PC\n" + h_par.strip() + "\n#else\n" + o_par.strip() + "\n#endif\n")
    out.append(o_mid + "{")
    if toks(o_body) == toks(h_body):
        out.append(o_body)
    else:
        ob_ = o_body; hb_ = h_body
        a = ob_.split("\n"); b = hb_.split("\n")
        # first fragment (same line as '{') and last fragment (before '}')
        lead = ""
        if a[0].strip() or b[0].strip():
            a0, b0 = a[0], b[0]
            if a0.strip() == b0.strip():
                lead = a0; a = a[1:]; b = b[1:]
            else:
                a[0] = a0.strip(); b[0] = b0.strip()
                if not a[0]: a = a[1:]
                if not b[0]: b = b[1:]
                lead = ""
        else:
            a = a[1:]; b = b[1:]
        tail_o = a[-1] if a and not a[-1].strip() else None
        if a and not a[-1].strip(): a = a[:-1]
        if b and not b[-1].strip(): b = b[:-1]
        m = merge_lines(a, b)
        out.append(lead + "\n" + "\n".join(m) + "\n" + (tail_o if tail_o is not None else ""))
    out.append("}")
    new = "".join(out)
    # verify
    if toks(unif(new, False)) != toks(orig):
        raise SystemExit("%s: original tokens differ\n%s" % (sym, new))
    if toks(unif(new, True)) != toks(host[hs:he]):
        raise SystemExit("%s: host tokens differ\n%s\n---\n%s" % (sym, unif(new, True), host[hs:he]))
    return t[:s] + new + t[e:]

def do_dup(t, sym, host):
    r = find_func(t, sym)
    if not r: raise SystemExit("not found %s" % sym)
    s, an, ap, ob, e = r
    new = "#if TARGET_PC\n" + host.strip("\n") + "\n#else\n" + t[s:e] + "\n#endif"
    if toks(unif(new, False)) != toks(t[s:e]): raise SystemExit("dup %s" % sym)
    return t[:s] + new + t[e:]

def do_sub(t, old, new, path):
    k = t.find(old)
    if k < 0: raise SystemExit("%s: sub text not found:\n%s" % (path, old))
    if t.find(old, k + 1) >= 0: raise SystemExit("%s: sub text ambiguous" % path)
    # whole lines
    ls = t.rfind("\n", 0, k) + 1
    le = t.find("\n", k + len(old)); le = len(t) if le < 0 else le
    o = t[ls:le]
    n = o.replace(old, new)
    body = "#if TARGET_PC\n" + n + ("\n#else\n" + o if o.strip() else "") + "\n#endif"
    return t[:ls] + body + t[le:]

def parse(spec):
    ents = []; cur = None
    for l in open(spec).read().split("\n"):
        if l.startswith(("@@func ", "@@sub ", "@@ins ", "@@dup ")):
            if cur: ents.append(cur)
            p = l.split()
            cur = {"kind": p[0][2:], "path": p[1], "sym": p[2] if len(p) > 2 else None, "lines": []}
        elif l.startswith("#") and cur is None:
            continue
        elif cur is not None:
            cur["lines"].append(l)
    if cur: ents.append(cur)
    return ents

def main():
    dry = "--dry" in sys.argv
    files = {}
    for spec in [a for a in sys.argv[1:] if not a.startswith("--")]:
        for en in parse(spec):
            p = en["path"]
            if p not in files: files[p] = open(p).read()
            t = files[p]
            body = "\n".join(en["lines"]).rstrip("\n")
            if en["kind"] == "func":
                t = do_func(t, en["sym"], body)
            elif en["kind"] == "dup":
                t = do_dup(t, en["sym"], body)
            elif en["kind"] == "sub":
                old, new = body.split("\n@@->\n") if "\n@@->\n" in body else (body.split("@@->\n")[0], body.split("@@->\n")[1])
                t = do_sub(t, old.rstrip("\n"), new.rstrip("\n"), p)
            elif en["kind"] == "ins":   # insert host-only lines before the line containing anchor (sym = anchor regex)
                lines = body.split("\n@@at\n")
                anchor, txt = lines[0], lines[1]
                k = t.find(anchor)
                if k < 0: raise SystemExit("%s: anchor not found %r" % (p, anchor))
                ls = t.rfind("\n", 0, k) + 1
                t = t[:ls] + "#if TARGET_PC\n" + txt.rstrip("\n") + "\n#endif\n" + t[ls:]
            files[p] = t
    for p, t in files.items():
        if not dry:
            open(p, "w").write(t)
        print(("would edit " if dry else "edited ") + p)

main()
