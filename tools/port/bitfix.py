#!/usr/bin/env python3
"""P4: MWCC bit-field structs -> host copies with the Wii layout.

MWCC allocates bit-fields from the most significant bit of their storage unit, clang from the
least significant one, so the same declaration puts the fields at mirrored bit positions (and
code reading the byte as a whole, or the other compiler's objects, disagrees). For every
struct without nested braces that has bit-fields, this writes a `#if TARGET_PC` copy where each
run of bit-fields of one storage type is declared in reverse order (same bits as on the Wii),
and pointer members become FE10_P32 slots (as wstruct.py, which skips bit-field structs).
A run must fill its storage unit exactly, except a run that ends the struct: there an unnamed
filler takes the unused low bits (MWCC leaves them free too). Any other partial run is reported
and the struct left alone (a following member could be packed into the free bits).

Usage: tools/port/bitfix.py [--write] FILE...
"""
import re, sys

SIZES = {'u8': 8, 's8': 8, 'char': 8, 'unsigned char': 8, 'signed char': 8, 'u16': 16, 's16': 16, 'short': 16,
         'unsigned short': 16, 'u32': 32, 's32': 32, 'int': 32, 'unsigned int': 32, 'unsigned': 32, 'BOOL': 32, 'u64': 64}
STRUCT = re.compile(r'(?m)^([ \t]*)((?:typedef\s+)?struct\s+(\w+)\s*\{)([^{}]*)(\}\s*\w*\s*;)[ \t]*$')
BF = re.compile(r'^\s*((?:unsigned\s+|signed\s+)?\w+)\s+(\w*)\s*:\s*(\d+)\s*$')
PTR = re.compile(r'^\s*((?:const\s+)?(?:struct\s+)?\w+)\s*(\*+)\s*(\w+)\s*((?:\[[^\]]*\])*)\s*$')


def convert(body):
    """struct body -> host body, or (None, reason)"""
    members = body.split(';')
    tail = members.pop()            # text after the last ';' (whitespace / comments)
    out, run, rtype, rbits = [], [], None, 0

    def flush(last=False):
        nonlocal run, rtype, rbits
        if run:
            if rbits != SIZES[rtype]:
                if not last:
                    raise ValueError('bit-field run of %d bits in %s' % (rbits, rtype))
                # last member of the struct: MWCC still fills from the MSB, so an unnamed
                # filler takes the unused low bits and the fields keep their Wii positions
                # (nothing follows that could be packed into the free bits on either compiler)
                lead = run[0][:len(run[0]) - len(run[0].lstrip())]
                out.append('%s%s : %d' % (lead, rtype, SIZES[rtype] - rbits))
            out.extend(reversed(run))
        run, rtype, rbits = [], None, 0

    for m in members:
        code = re.sub(r'/\*.*?\*/|//[^\n]*', '', m, flags=re.S)
        b = BF.match(code.strip().replace('\n', ' '))
        if b:
            t = ' '.join(b.group(1).split())
            if t not in SIZES:
                raise ValueError('bit-field type %s' % t)
            if rtype and (t != rtype or rbits + int(b.group(3)) > SIZES[t]):
                flush()
            rtype = t
            rbits += int(b.group(3))
            run.append(m)
            continue
        flush()
        p = PTR.match(code.strip().replace('\n', ' '))
        if p:
            lead = m[:len(m) - len(m.lstrip())]
            stars = p.group(2)
            out.append('%sFE10_P32(%s%s) %s%s' % (lead, p.group(1), stars[:-1], p.group(3), p.group(4)))
        else:
            out.append(m)
    flush(last=True)
    return ';'.join(out + [tail])


def main():
    write = '--write' in sys.argv
    n = 0
    for path in [a for a in sys.argv[1:] if not a.startswith('--')]:
        text = open(path).read()
        edits = []
        # lines inside a TARGET_PC conditional (either branch): already handled by hand
        inpc, stack = [], []
        for l in text.split('\n'):
            t = l.strip()
            if t.startswith('#if'):
                stack.append('TARGET_PC' in t)
            elif t.startswith('#endif') and stack:
                stack.pop()
            inpc.append(any(stack))
        for m in STRUCT.finditer(text):
            if inpc[text.count('\n', 0, m.start())]:
                continue
            body = m.group(4)
            if not re.search(r':\s*\d+\s*;', body):
                continue
            line_no = text.count('\n', 0, m.start()) + 1
            before = text[:m.start()].rstrip('\n').split('\n')[-1].strip()
            if before in ('#else', '#if TARGET_PC') or 'FE10_P32' in body:
                continue
            try:
                hb = convert(body)
            except ValueError as e:
                print('%s:%d %s: skip (%s)' % (path, line_no, m.group(3), e))
                continue
            orig = m.group(0)
            host = m.group(1) + m.group(2) + hb + m.group(5)
            if host == orig:
                continue
            edits.append((m.start(), m.end(), '#if TARGET_PC\n%s  /* host: Wii bit-field order (tools/port/bitfix.py) */\n#else\n%s\n#endif' % (host, orig)))
            print('%s:%d %s: converted' % (path, line_no, m.group(3)))
        for s, e, rep in sorted(edits, reverse=True):
            text = text[:s] + rep + text[e:]
        if edits:
            n += len(edits)
            if write:
                open(path, 'w').write(text)
    print('structs converted: %d%s' % (n, '' if write else ' (dry run)'))


if __name__ == '__main__':
    main()
