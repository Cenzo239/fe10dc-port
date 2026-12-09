#!/usr/bin/env python3
"""P4: m2c drafts that take a MemStream (or another object) pointer as an `s32` argument.

The save serializers pass the stream object to fn_8008A1A0..fn_8008A820 (MemStream readers and
writers, rD fn_80089AA8.cpp / auto 8008A*); m2c typed it `s32 argN`, which truncates the 64-bit
host pointer. For each auto/*.c definition whose `s32 argN` is the first argument of such a
call, the definition line gets a `#if TARGET_PC` copy with `s8 *argN` (the `{` stays outside).

Usage: tools/port/streamarg.py [--write] FILE...
"""
import re, sys

STREAM = {'fn_8008A1A0', 'fn_8008A1B4', 'fn_8008A1DC', 'fn_8008A22C', 'fn_8008A31C', 'fn_8008A3D8',
          'fn_8008A43C', 'fn_8008A518', 'fn_8008A5AC', 'fn_8008A5C0', 'fn_8008A5E4', 'fn_8008A628',
          'fn_8008A6CC', 'fn_8008A71C', 'fn_8008A780', 'fn_8008A7D0', 'fn_8008A820'}


def main():
    write = '--write' in sys.argv
    n = 0
    for path in [a for a in sys.argv[1:] if not a.startswith('--')]:
        lines = open(path).read().split('\n')
        text = '\n'.join(lines)
        changed = False
        for i, l in enumerate(lines):
            m = re.match(r'^(\w[\w\s\*]*?\b(fn_[0-9A-F]{8})\s*\()(.*)\)\s*\{\s*$', l)
            if not m or (i and lines[i - 1].strip() in ('#else', '#if TARGET_PC')):
                continue
            params = [p.strip() for p in m.group(3).split(',')]
            body = text[text.index(l):]
            body = body[:body.find('\n}') + 2]
            hit = set()
            for f in STREAM:
                for c in re.finditer(r'\b%s\s*\(\s*(arg\d)\b' % f, body):
                    hit.add(c.group(1))
            newp, ch = [], False
            for p in params:
                pm = re.match(r'^(s32|u32|int)\s+(arg\d)$', p)
                if pm and pm.group(2) in hit:
                    newp.append('s8 *%s' % pm.group(2))
                    ch = True
                else:
                    newp.append(p)
            if not ch:
                continue
            host = '%s%s) /* host: stream pointer (tools/port/streamarg.py) */' % (m.group(1), ', '.join(newp))
            lines[i:i + 1] = ['#if TARGET_PC', host, '#else', l.rstrip()[:-1].rstrip(), '#endif', '{']
            changed = True
            n += 1
            print('%s: %s' % (path, m.group(2)))
            break   # one definition per m2c file
        if changed and write:
            open(path, 'w').write('\n'.join(lines))
    print('definitions rewritten: %d%s' % (n, '' if write else ' (dry run)'), file=sys.stderr)


if __name__ == '__main__':
    main()
