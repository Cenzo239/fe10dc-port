#!/usr/bin/env python3
"""Read-only: find fn_ calls with fewer args than the definition's params, where the def uses the missing param."""
import json, re, os, sys, shlex, subprocess, concurrent.futures as cf
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..')).replace('\\', '/')
os.chdir(ROOT)
cc = {os.path.normcase(os.path.normpath(e['file'])): e for e in json.load(open('build/port-gfx/compile_commands.json'))}
txt = open('build/port-host/sources.cmake').read()
files = [m.replace('${FE10_ROOT}', ROOT) for m in re.findall(r'"([^"]+\.(?:c|cpp|cc))"', txt)]
generic = None
def cmd_for(f):
    e = cc.get(os.path.normcase(os.path.normpath(f)))
    if not e: return None
    a = shlex.split(e['command'].replace('\\', '/'), posix=True)
    out = []; skip = False
    for x in a[1:]:
        if skip: skip = False; continue
        if x in ('-o',): skip = True; continue
        if x == '-c' or x == '-g' or x.endswith(('.c', '.cpp', '.cc')) : continue
        out.append(x)
    return out
def pp(f):
    c = cmd_for(f)
    if c is None: return f, None, 'nocmd'
    r = subprocess.run(['clang' if any(x.startswith('-std=gnu99') or x.startswith('-std=c') for x in c) else 'clang++'] + c + ['-E', '-P', '-w', f], capture_output=True, text=True, errors='replace')
    return f, r.stdout, r.stderr[:200] if r.returncode else ''
FN = re.compile(r'\bfn_[0-9A-F]{8}\b')
def strip(s):
    s = re.sub(r'"(\\.|[^"\\\n])*"', '""', s)
    return re.sub(r"'(\\.|[^'\\\n])*'", "' '", s)
def split_args(s):
    parts = []; d = 0; cur = ''
    for ch in s:
        if ch in '([{<' and ch != '<': d += 1
        elif ch in ')]}': d -= 1
        if ch == ',' and d == 0: parts.append(cur); cur = ''
        else: cur += ch
    if cur.strip() or parts: parts.append(cur)
    return parts
def match_paren(t, i):
    d = 0
    for j in range(i, len(t)):
        if t[j] == '(': d += 1
        elif t[j] == ')':
            d -= 1
            if d == 0: return j
    return -1
def match_brace(t, i):
    d = 0
    for j in range(i, len(t)):
        if t[j] == '{': d += 1
        elif t[j] == '}':
            d -= 1
            if d == 0: return j
    return -1
def pname(p):
    p = re.sub(r'=.*', '', p).strip()
    m = re.search(r'\(\s*\*\s*(\w+)\s*\)', p)
    if m: return m.group(1)
    m = re.search(r'(\w+)\s*(\[[^\]]*\]\s*)*$', p)
    if not m: return None
    n = m.group(1)
    toks = re.findall(r'\w+|\*|&', p)
    if len(toks) < 2 or toks[-2] in ('*', '&') and False: pass
    # single token => type only
    if len(re.findall(r'\w+', re.sub(r'\[[^\]]*\]', '', p))) < 2: return None
    return n
defs = {}; calls = []
def parse(f, t):
    t = strip(t)
    # definitions + calls
    for m in FN.finditer(t):
        name = m.group(0); i = m.end()
        k = i
        while k < len(t) and t[k].isspace(): k += 1
        if k >= len(t) or t[k] != '(': continue
        e = match_paren(t, k)
        if e < 0: continue
        args = t[k+1:e]
        after = t[e+1:e+200].lstrip()
        pre = t[max(0, m.start()-3):m.start()].rstrip()
        if after.startswith('{') and re.search(r'[\w\*&>]\s*$', t[max(0, m.start()-40):m.start()]) and not re.search(r'\b(return|else)\s*$', t[max(0,m.start()-10):m.start()]):
            # definition
            if '...' in args: continue
            a = args.strip()
            ps = [] if a in ('', 'void') else split_args(a)
            names = [pname(p) for p in ps]
            b0 = e + 1 + (len(t[e+1:]) - len(t[e+1:].lstrip()))
            b1 = match_brace(t, b0)
            body = t[b0:b1]
            used = [bool(n and re.search(r'\b' + re.escape(n) + r'\b', body)) for n in names]
            defs[name] = (f, len(ps), names, used)
        else:
            pv = t[max(0, m.start()-30):m.start()].rstrip()
            if re.search(r'[\w\*&]$', pv) and not re.search(r'\b(return|else|case|do|sizeof)$', pv):
                continue  # declaration
            n = len(split_args(args)) if args.strip() else 0
            line = t.count('\n', 0, m.start()) + 1
            calls.append((f, line, name, n, args.strip()[:60], m.start(), t))
def main():
    with cf.ThreadPoolExecutor(8) as ex:
        res = list(ex.map(pp, files))
    bad = [(f, e) for f, o, e in res if o is None or e]
    print('files', len(files), 'preprocess failures', len(bad), file=sys.stderr)
    per = {}
    for f, o, e in res:
        if o: parse(f, o); per[f] = o
    seen = set(); out = []
    # enclosing function: nearest preceding def-like header; approximate by nearest preceding 'fn_X(...){' definition
    for f, line, name, n, a, pos, t in calls:
        d = defs.get(name)
        if not d or n >= d[1]: continue
        miss = [i for i in range(n, d[1]) if d[3][i]]
        if not miss: continue
        key = (f, name, pos)
        pre = t[:pos]
        mm = None
        for mm in re.finditer(r'\b(fn_[0-9A-F]{8})\s*\([^;{}]*\)\s*\{', pre): pass
        caller = mm.group(1) if mm else '?'
        out.append((os.path.relpath(f, ROOT) if f.startswith(ROOT) else f, line, caller, name, d[1], n, [d[2][i] for i in miss], a))
    out = sorted(set((o[0], o[2], o[3], o[4], o[5], tuple(o[6]), o[7]) for o in out))
    print('defs', len(defs), 'calls', len(calls), 'hits', len(out), file=sys.stderr)
    for o in out: print('\t'.join(map(str, o)))
main()
