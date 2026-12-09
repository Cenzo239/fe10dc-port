#!/usr/bin/env python3
"""P3 round 3: fix local `T**` variables that walk 32-bit pointer slots (after wstruct.py).

When a struct's pointer members became `FE10_P32(T)` (ptr32<T>, 4 bytes), local variables
that point *at* such slots (`Node** b = &tab.b[i]; *b = n;`) must become `ptr32<T>*`.
This tool compiles a file with the host flags, reads clang's diagnostics

  cannot initialize a variable of type 'T **' with an ... of type 'ptr32<T> *' / 'ptr32<T>[N]'
  assigning to 'T **' from incompatible type 'ptr32<T> *' / 'ptr32<T>[N]'

and rewrites the declaration of that variable (`T** name` / `T **name`) in a TARGET_PC hunk
to `ptr32<T>* name`; repeats until no such diagnostic is left (at most 10 passes).

Also call arguments: `fn(&obj->slot)` where fn takes `T**` -> `fn(fe10_slot(&obj->slot))`, and
`fn(obj->slot)` where fn takes `T*&` -> `fn(fe10_ref(obj->slot))` (endian.h: a temporary host
copy written back at the end of the full expression).

Usage: tools/port/slotfix.py [--write] FILE...
"""
import os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from m2cptr import hunk, in_pc  # noqa: E402
from host_sources import GAME_FLAGS, CXX_FLAGS, ROOT  # noqa: E402

DIAG = re.compile(r"^(.*?):(\d+):(\d+): error: (?:cannot initialize a variable of type|assigning to|incompatible pointer types assigning to|incompatible pointer types initializing) '(.+?) \*\*'.*?(?:from|with an? \w+ of type)(?: incompatible type)? 'ptr32<(.+?)>(?: \*|\[\d+\])'")


CALLERR = re.compile(r"^(.*?):(\d+):(\d+): error: no matching (?:function|member function) for call to '(\w+)'")
CALLNOTE = re.compile(r"note: candidate (?:function|template)? ?.*?not viable: no known conversion from 'ptr32<.+?>( \*)?'(?: \(aka '[^']*'\))? to '.+? (\*\*|\*&)'(?: \(aka '[^']*'\))? for (\d+)\w\w argument")


def calldiags(path):
    cmd = ['clang', '-fsyntax-only'] + CXX_FLAGS + GAME_FLAGS + ['-ferror-limit=0', '-I', os.path.join(ROOT, 'src'),
                                                                '-I', os.path.join(ROOT, 'port', 'include'), path]
    r = subprocess.run(cmd, capture_output=True, text=True)
    out, cur = [], None
    for l in r.stderr.splitlines():
        m = CALLERR.match(l)
        if m:
            cur = (int(m.group(2)), int(m.group(3)), m.group(4)) if os.path.samefile(m.group(1), path) else None
            continue
        m = CALLNOTE.search(l)
        if m and cur:
            out.append(cur + (int(m.group(3)), m.group(2)))
            cur = None
    return out


def split_args(s, i):
    """s[i] == '(' -> (end index, [(start, end) of each argument])"""
    d, st, args = 0, i + 1, []
    j = i
    while j < len(s):
        c = s[j]
        if c in '([{':
            d += 1
        elif c in ')]}':
            d -= 1
            if d == 0:
                args.append((st, j))
                return j, args
        elif c == ',' and d == 1:
            args.append((st, j))
            st = j + 1
        j += 1
    return None, None


def fix_call(path, write):
    ds = calldiags(path)
    if not ds:
        return 0
    lines = open(path).read().split('\n')
    for ln, col, fn, argn, kind in ds:
        inplace = ln >= 2 and lines[ln - 2].strip() == '#if TARGET_PC'
        if in_pc(lines, ln - 1) and not inplace:
            continue
        l = lines[ln - 1]
        k = l.find(fn + '(', max(0, col - 1 - len(fn) - 2))
        if k < 0:
            k = l.find(fn + '(')
        if k < 0:
            print('%s:%d: call to %s not on this line' % (path, ln, fn))
            continue
        e, args = split_args(l, k + len(fn))
        if not args or len(args) < argn:
            continue
        a, b = args[argn - 1]
        arg = l[a:b].strip()
        lead = l[a:b][:len(l[a:b]) - len(l[a:b].lstrip())]
        if kind == '**' and arg.startswith('&'):
            rep = 'fe10_slot(%s)' % arg
        elif kind == '*&':
            rep = 'fe10_ref(%s)' % arg
        else:
            print('%s:%d: argument %d of %s: %s (array of slots?)' % (path, ln, argn, fn, arg))
            continue
        new = l[:a] + lead + rep + l[b:]
        lines[ln - 1:ln] = [new] if inplace else hunk(new, l)
        if write:
            open(path, 'w').write('\n'.join(lines))
        return 1
    return 0


def diags(path):
    cmd = ['clang', '-fsyntax-only'] + CXX_FLAGS + GAME_FLAGS + ['-ferror-limit=0', '-I', os.path.join(ROOT, 'src'),
                                                                '-I', os.path.join(ROOT, 'port', 'include'), path]
    r = subprocess.run(cmd, capture_output=True, text=True)
    out = []
    for l in r.stderr.splitlines():
        m = DIAG.match(l)
        if m:
            out.append((int(m.group(2)), int(m.group(3)), m.group(4), m.group(5)))
    return out


def decl_re(ty, name):
    t = re.escape(ty).replace(r'\ ', r'\s+')
    return re.compile(r'\b(%s)\s*\*\s*\*\s*(%s)\b' % (t, re.escape(name)))


def fix_once(path, write):
    ds = diags(path)
    if not ds:
        return 0
    lines = open(path).read().split('\n')
    done = set()
    n = 0
    for ln, col, ty, inner in ds:
        l = lines[ln - 1]
        ty0 = re.sub(r'^struct\s+', '', ty)
        # variable name: declaration on this line (init) or the lhs of `name = ...`
        m = re.search(r'\b%s\s*\*\s*\*\s*(\w+)\s*=' % re.escape(ty0), l)
        if m:
            name, dl = m.group(1), ln - 1
        else:
            m = re.match(r'\s*(\w+)\s*=', l[:col + 40]) or re.search(r'(\w+)\s*=[^=]', l)
            if not m:
                print('%s:%d: no variable: %s' % (path, ln, l.strip()))
                continue
            name = m.group(1)
            dl = None
            rx = decl_re(ty0, name)
            for j in range(ln - 1, max(-1, ln - 400), -1):
                if rx.search(lines[j]):
                    dl = j
                    break
            if dl is None:
                print('%s:%d: declaration of %s not found' % (path, ln, name))
                continue
        if dl in done or in_pc(lines, dl):
            continue
        rx = decl_re(ty0, name)
        new = rx.sub(lambda mm: 'ptr32<%s>* %s' % (mm.group(1), mm.group(2)), lines[dl], count=1)
        if new == lines[dl]:
            continue
        lines[dl:dl + 1] = hunk(new, lines[dl])
        done.add(dl)
        n += 1
        break  # line numbers shift: re-run the compiler
    if n and write:
        open(path, 'w').write('\n'.join(lines))
    return n


def main():
    write = '--write' in sys.argv
    tot = 0
    for p in [a for a in sys.argv[1:] if not a.startswith('--')]:
        for _ in range(30):
            k = fix_once(p, write) or fix_call(p, write)
            if not k or not write:
                break
            tot += k
            print('%s: fixed' % p)
    print('declarations fixed: %d' % tot, file=sys.stderr)


if __name__ == '__main__':
    main()
