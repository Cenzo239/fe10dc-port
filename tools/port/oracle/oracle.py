#!/usr/bin/env python3
"""Runtime state oracle: compare the native port's game state with Dolphin RAM.

  oracle.py extract IMAGE [-o state.json]
  oracle.py compare REF OTHER [--ignore PATTERN ...] [--limit N] [--json diff.json]
  oracle.py selftest

IMAGE / REF / OTHER:
  port.fe10dump              port (bot `statedump PATH`, FE10_STATEDUMP_AT=FRAME:PATH)
  mem1.raw[+mem2.raw]        Dolphin Dump MRAM / Dump ExRAM (MEM2 is needed for heap data:
                             give both, joined with '+')
  state.sav / RFEE01.s01     Dolphin save state (LZ4: `pip install lz4` makes it fast)
  state.json                 an earlier `extract` result

Exit status of compare: 0 no differences, 1 differences, 2 error. See docs/port/ORACLE.md.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare as cmp_mod   # noqa: E402
import extract as ex        # noqa: E402
import memimg               # noqa: E402


def state_of(arg):
    if arg.endswith('.json'):
        with open(arg) as f:
            return json.load(f)
    return ex.extract(memimg.load(arg.split('+')))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    a = sub.add_parser('extract')
    a.add_argument('image')
    a.add_argument('-o', '--out')
    c = sub.add_parser('compare')
    c.add_argument('ref')
    c.add_argument('other')
    c.add_argument('--ignore', action='append', default=[], help='fnmatch pattern on field paths, '
                   'e.g. "units.*.raw*" or "gamestate.cursor"')
    c.add_argument('--limit', type=int, default=200)
    c.add_argument('--json', help='write the differences as JSON')
    c.add_argument('--names', default='dolphin,port')
    sub.add_parser('selftest')
    args = ap.parse_args(argv)

    if args.cmd == 'extract':
        st = state_of(args.image)
        s = json.dumps(st, indent=1, sort_keys=True)
        if args.out:
            with open(args.out, 'w') as f:
                f.write(s + '\n')
            print(f'{args.out}: {len(st.get("units", {}))} units, chapter '
                  f'{st.get("gamestate", {}).get("chapter")} turn {st.get("gamestate", {}).get("turn")}')
        else:
            print(s)
        return 0
    if args.cmd == 'compare':
        ref, other = state_of(args.ref), state_of(args.other)
        res = cmp_mod.compare(ref, other, args.ignore)
        print(cmp_mod.report(res, ref, other, tuple(args.names.split(',')), args.limit))
        if args.json:
            with open(args.json, 'w') as f:
                json.dump([{'path': p, 'ref': x, 'other': y} for p, x, y in res.diffs], f, indent=1)
        return 1 if res.diffs else 0
    if args.cmd == 'selftest':
        import selftest
        return selftest.run()


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError) as e:
        print(f'oracle: {e}', file=sys.stderr)
        sys.exit(2)
