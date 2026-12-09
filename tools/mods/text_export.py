#!/usr/bin/env python3
"""Export the game's messages (Mess/*.m) as editable tables, English next to Japanese.

The US disc carries both languages: e_<name>.m is English, <name>.m (no prefix) is the
Japanese original (docs/formats/text.md). One TSV per message file is written:

    id <TAB> en <TAB> ja

Text uses mess.py's readable tag form (control codes as [TAGS]); line breaks are written
as the two characters "\\n", tabs as "\\t". Messages that exist in only one language leave the
other column empty. A summary (counts per file) goes to OUTDIR/_summary.tsv.

The tables are game data: write them outside the repository or under build/ (gitignored).

Usage: text_export.py [--files DIR] OUTDIR
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools", "formats"))
from mess import MessFile  # noqa: E402


def esc(s):
    return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")


def load(path):
    if not os.path.exists(path):
        return {}
    try:
        return dict(MessFile(path).items("tags"))
    except Exception as e:  # noqa: BLE001
        print("skip", path, e, file=sys.stderr)
        return {}


def main(argv):
    files = os.path.join(ROOT, "orig", "RFEE01", "files")
    if argv[:1] == ["--files"]:
        files, argv = argv[1], argv[2:]
    out = argv[0]
    os.makedirs(out, exist_ok=True)
    mess = os.path.join(files, "Mess")
    names = set()
    for fn in os.listdir(mess):
        if fn.endswith(".m"):
            names.add(fn[2:] if fn.startswith("e_") else fn)
    summary = []
    for name in sorted(names):
        en = load(os.path.join(mess, "e_" + name))
        ja = load(os.path.join(mess, name))
        ids = list(en) + [k for k in ja if k not in en]
        with open(os.path.join(out, name[:-2] + ".tsv"), "w", encoding="utf-8") as f:
            f.write("id\ten\tja\n")
            for k in ids:
                f.write("%s\t%s\t%s\n" % (k, esc(en.get(k, "")), esc(ja.get(k, ""))))
        both = sum(1 for k in ids if k in en and k in ja)
        summary.append((name, len(en), len(ja), both))
    with open(os.path.join(out, "_summary.tsv"), "w") as f:
        f.write("file\ten\tja\tboth\n")
        for row in summary:
            f.write("%s\t%d\t%d\t%d\n" % row)
    te = sum(r[1] for r in summary)
    tj = sum(r[2] for r in summary)
    print("%d files, %d English and %d Japanese messages -> %s" % (len(summary), te, tj, out))


if __name__ == "__main__":
    main(sys.argv[1:])
