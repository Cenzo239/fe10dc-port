#!/bin/sh
# M1 check: build the native host program, run the game's table start-up on the real
# FE10Data.cms and compare persons/jobs/items with tools/formats/fe10data.py.
#   tools/port/m1_check.sh [--sanitize] [FILES_DIR]
# FILES_DIR defaults to orig/RFEE01/files. Needs the MWCC build's asm split
# (build/RFEE01/asm, from `python3 configure.py && ninja`) for the data generator.
set -e
cd "$(dirname "$0")/../.."
BUILD=build/port
FLAGS=
if [ "$1" = "--sanitize" ]; then
    BUILD=build/port-san
    FLAGS=-DFE10_SANITIZE=ON
    export FE10_NO_CRASH_HANDLER=1
    shift
fi
FILES=${1:-orig/RFEE01/files}
[ -d build/RFEE01/asm ] || { echo "build/RFEE01/asm missing: run python3 configure.py && ninja first"; exit 2; }
cmake -S port -B "$BUILD" -G Ninja $FLAGS >/dev/null
ninja -C "$BUILD" >/dev/null
OUT=$BUILD/m1
mkdir -p "$OUT"
status=0
for t in persons jobs items; do
    python3 -I tools/formats/fe10data.py "$FILES/FE10Data.cms" --table $t > "$OUT/$t.reader.jsonl"
    if ! "$BUILD/fe10data_dump" "$FILES" --table $t > "$OUT/$t.dump.jsonl" 2> "$OUT/$t.stderr"; then
        cat "$OUT/$t.stderr"
        echo "FAIL $t (dump crashed)"
        status=1
        continue
    fi
    [ -s "$OUT/$t.stderr" ] && cat "$OUT/$t.stderr"
    python3 -I tools/port/m1_compare.py $t "$OUT/$t.reader.jsonl" "$OUT/$t.dump.jsonl" || status=1
done
exit $status
