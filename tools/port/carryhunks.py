#!/usr/bin/env python3
"""P4: carry host hunks from one version of a function file to another.

When a function is promoted (wip/equiv -> exact) after the host edits were made, the new file is
a copy of the draft without them. For every `#if TARGET_PC ... #else ORIG #endif` hunk in SRC
whose ORIG text occurs in DST as often as in SRC (and is not already inside a hunk there), DST gets the
same hunk. Hunks whose original text changed are reported for manual work.

Usage: tools/port/carryhunks.py [--write] SRC DST [SRC DST ...]
"""
import re, sys

HUNK = re.compile(r'(#if TARGET_PC[^\n]*\n)(.*?)#else\n(.*?)#endif\n', re.S)


def main():
    write = '--write' in sys.argv
    a = [x for x in sys.argv[1:] if not x.startswith('--')]
    for src, dst in zip(a[0::2], a[1::2]):
        s, d = open(src).read(), open(dst).read()
        n = miss = 0
        for m in HUNK.finditer(s):
            whole, orig = m.group(0), m.group(3)
            if not orig.strip() or whole in d:
                continue
            if d.count(orig) >= 1 and d.count(orig) == s.count(orig):
                pos = 0
                while True:
                    i = d.find(orig, pos)
                    if i < 0:
                        break
                    before = d[:i].rstrip('\n').split('\n')[-1].strip()
                    if before == '#else':
                        pos = i + len(orig)
                        continue
                    d = d[:i] + whole + d[i + len(orig):]
                    pos = i + len(whole)
                    n += 1
            else:
                miss += 1
                print('%s: hunk not carried (original text %s in %s): %s' % (
                    src, 'missing' if orig not in d else 'ambiguous', dst, orig.strip().split('\n')[0][:80]))
        print('%s -> %s: %d hunks carried, %d not' % (src, dst, n, miss))
        if n and write:
            open(dst, 'w').write(d)


if __name__ == '__main__':
    main()
