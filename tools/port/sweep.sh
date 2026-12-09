#!/bin/sh
# Wii->Mac bug-pattern sweep (docs/port/PATTERNS.md): run every scan in dry mode over the files
# the host link selects and print how many sites each one still finds. Needs a finished
# `tools/port/host_build.sh --aurora ...` (compile_commands.json, hostgen/selection.tsv).
#   tools/port/sweep.sh [build/port-gfx]
# Each tool also has --write; run them one at a time, then host_build.sh + ppcheck.py + a test.
cd "$(dirname "$0")/../.."
B=${1:-build/port-gfx}
L=$(mktemp -d)
awk -F'\t' 'NR>1 && $2 ~ /^src/ {print $2}' "$B/hostgen/selection.tsv" | sort -u > "$L/live.txt"

echo "== cptr.py --wide   (raw 8-byte reads of 4-byte slots: *(T**)(p + off))"
python3 tools/port/cptr.py --wide $(cat "$L/live.txt") 2>&1 >/dev/null | tail -1
echo "== argptr.py --values   (integers handed to pointer parameters in C files)"
python3 tools/port/argptr.py --values --build "$B" 2>&1 >/dev/null | tail -1
echo "== varscan.py   (ptr32 / be32 / bptr32 passed through ...)"
python3 tools/port/varscan.py --build "$B" 2>&1 >/dev/null | tail -1
echo "== byvalfix.py   (small structs by value vs by address)"
python3 tools/port/byvalfix.py 2>&1 | tail -1
echo "== -Wint-to-pointer-cast in selected functions (explicit (T*)int casts; review by hand)"
grep -h "Wint-to-pointer-cast\]\|Wint-to-void-pointer-cast\]" "$B/build.log" | sort -u > "$L/i2p.txt"
echo "   $(wc -l < "$L/i2p.txt" | tr -d ' ') warnings in the last build log (incremental builds only show recompiled files)"
echo "== layoutdiff.py   (struct layout Wii vs host; MIXED = same object, two layouts)"
python3 tools/port/layoutdiff.py --build "$B" -j 10 | tail -1
grep "^MIXED" "$B/layoutdiff/summary.txt" | grep -v " vptr " | head -20
rm -rf "$L"
