#!/usr/bin/env python3
"""Host WF layout for hand-written window views (rI/rS window family).

rI windows are the clang-layout WF family on the host (src/game/rI_801DD7D4/fn_wf.h): 8-byte
vptr, so every Wii offset below 0x3C moves by 4, the Wii word at 0x3C (a3c) is an 8-byte host
pointer, and every derived field after it moves by 8. Many files view windows with Wii offsets
(`struct Wi { u8 p[0xa]; s16 x, y; u8 p2[0x32]; FE10_P32(void) a40; ... }`). This tool finds
structs whose first member is a byte pad of 0xA (the window x0 at Wii 0xA) and writes their host
copy with that rule (clang record layout of the Wii view gives the member offsets):

  * the leading pad grows by 4;
  * a byte array spanning 0x3C grows by 4; a pointer member at 0x3C becomes a native pointer;
    another 4-byte member at 0x3C gets 4 bytes of padding after it.

Structs already inside a `#if TARGET_PC` branch are edited there, others get a
`#if TARGET_PC / host / #else / original / #endif` copy. Report-only by default.

Usage: tools/port/fwview.py [--write] [--names A,B] FILE...
"""
import argparse, os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import layoutdiff as ld  # noqa: E402
from wslot import find_body, strip_comments, cond_depth  # noqa: E402

ROOT = ld.ROOT
FIRST = re.compile(r'^\s*u8\s+(\w+)\s*\[\s*(0x[aA]|10)\s*\]\s*;')


def wii_layout(rel, entries, compat):
    e = entries.get(rel)
    if not e:
        return {}
    host, wii = ld.host_wii_argv(e, compat)
    p = subprocess.run(wii, cwd=e.get('directory', ROOT), capture_output=True, text=True)
    return ld.keyed(ld.parse(p.stdout))


def statements(body):
    clean = strip_comments(body)
    out = []
    depth = 0
    start = 0
    for i, ch in enumerate(clean):
        if ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
        elif ch == ';' and depth == 0:
            out.append((start, i + 1, ' '.join(clean[start:i + 1].split())))
            start = i + 1
    return out


def names_of(stmt):
    s = re.sub(r'\[[^\]]*\]', '', stmt.rstrip(';'))
    s = re.sub(r'\([^()]*\)\s*$', '', s)          # function pointer parameter list
    parts = s.split(',')
    names = []
    for k, p in enumerate(parts):
        m = re.search(r'(\w+)\s*\)?\s*$', p)
        if m:
            names.append(m.group(1))
    return names


def host_body(body, rec):
    """struct body text (between braces) -> new body text, or (None, why)"""
    fields = rec['fields']
    size = rec['size']
    st = statements(body)
    if not st:
        return None, 'empty'
    order = []
    for a, b, s in st:
        nm = names_of(s)
        if not nm or nm[0] not in fields:
            return None, 'member %r not in the layout' % s
        order.append((a, b, s, fields[nm[0]][0], nm))
    edits = []
    a, b, s, off, nm = order[0]
    m = re.search(r'\[\s*(0x[aA]|10)\s*\]', body[a:b])
    if not m or off != 0:
        return None, 'first member is not the 0xA pad'
    edits.append((a + m.start(), a + m.end(), '[0xe]'))
    for k, (a, b, s, off, nm) in enumerate(order):
        nxt = order[k + 1][3] if k + 1 < len(order) else size
        if len(nm) > 1:
            last_off = max(fields[n][0] for n in nm if n in fields)
            if last_off >= 0x3C > off:
                return None, 'multi-declarator crossing 0x3C: %r' % s
        if off < 0x3C < nxt and off != 0x3C:
            m = re.search(r'\[([^\]]*)\]\s*;\s*$', body[a:b])
            if not re.match(r'^(u8|s8|char)\s', s) or not m:
                return None, 'member spanning 0x3C is not a byte array: %r' % s
            edits.append((a + m.start(1), a + m.end(1), '(%s) + 4' % m.group(1)))
            break
        if off == 0x3C:
            if 'FE10_P32' in s:
                mm = re.match(r'^(\s*)FE10_P32\((.*)\)\s+(\w+)\s*;', body[a:b], re.S)
                if not mm:
                    return None, 'pointer at 0x3C: %r' % s
                edits.append((a, b, '%sFE10_P32(%s)* %s_hostptr_fix;' % (mm.group(1), mm.group(2), mm.group(3))))
                # simpler: a native pointer of the pointee type
                edits[-1] = (a, b, '%s%s* %s;' % (mm.group(1), mm.group(2), mm.group(3)))
            elif '*' in s:
                pass                                  # already a native pointer
            else:
                edits.append((b, b, ' u8 fe10_a3c_hi[4];'))
            break
        if off > 0x3C:
            edits.append((a, a, ' u8 fe10_a3c_pad[4]; '))
            break
    out = body
    for a, b, t in sorted(edits, reverse=True):
        out = out[:a] + t + out[b:]
    return out, None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('files', nargs='+')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--names', default='')
    ap.add_argument('--build', default=os.path.join(ROOT, 'build', 'port-gfx'))
    a = ap.parse_args()
    want = set(x for x in a.names.split(',') if x)
    entries = dict(ld.commands(a.build))
    compat = os.path.join(a.build, 'layoutdiff', 'wii_compat.h')
    for f in a.files:
        rel = os.path.relpath(os.path.abspath(f), ROOT)
        text = open(f).read()
        recs = None
        edits = []
        for m in re.finditer(r'(typedef\s+)?struct\s+(\w+)\s*\{', text):
            name = m.group(2)
            if want and name not in want:
                continue
            o, c = find_body(text, m.start())
            body = text[o + 1:c]
            if not FIRST.match(strip_comments(body)):
                continue
            depth = cond_depth(text, m.start())
            in_pc = False
            if depth:
                for l in reversed(text[:m.start()].split('\n')):
                    ls = l.strip()
                    if re.match(r'#\s*(else|elif|endif)', ls):
                        break
                    if re.match(r'#\s*if(def)?\s+TARGET_PC\b', ls):
                        in_pc = True
                        break
                    if re.match(r'#\s*if', ls):
                        break
                if not in_pc:
                    continue
            if recs is None:
                recs = wii_layout(rel, entries, compat)
            rec = recs.get(name)
            if not rec:
                print('%s\t%s\tskip\tno Wii layout' % (rel, name))
                continue
            if rec['size'] <= 0x3C and not depth:
                pass
            new, why = host_body(body, rec)
            if why:
                print('%s\t%s\tskip\t%s' % (rel, name, why))
                continue
            if in_pc:
                edits.append((o + 1, c, new))
            else:
                ls = text.rfind('\n', 0, m.start()) + 1
                le = text.find('\n', c)
                le = len(text) if le < 0 else le + 1
                orig = text[ls:le]
                host = text[ls:o + 1] + new + text[c:le]
                edits.append((ls, le, '#if TARGET_PC   /* WF window, host layout (tools/port/fwview.py) */\n' + host + '#else\n' + orig + '#endif\n'))
            print('%s\t%s\tconvert\t%s' % (rel, name, 'in TARGET_PC branch' if in_pc else 'new split'))
        if edits and a.write:
            for s_, e_, t in sorted(edits, reverse=True):
                text = text[:s_] + t + text[e_:]
            open(f, 'w').write(text)


if __name__ == '__main__':
    main()
