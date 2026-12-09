#!/bin/sh
# Build the "button-icons" mod (Xbox / PlayStation / Switch button glyphs, Kenney Input Prompts CC0).
#   tools/mods/button_icons/build.sh KENNEY_DIR [OUTDIR]   (default build/mods/button-icons)
# KENNEY_DIR = unpacked kenney_input-prompts_1.5 (https://kenney.nl/assets/input-prompts).
# Needs: texkeys.tsv (tools/mods/texkeys.py), decoded textures (../upscale/work/src/all),
# optional HD upscales (../upscale/work/pt/all), Python with Pillow + cairosvg ($PY).
set -e
cd "$(dirname "$0")/../../.."
KENNEY=${1:?usage: build.sh KENNEY_DIR [OUTDIR]}
OUT=${2:-build/mods/button-icons}
PY=${PY:-python3}
KEYS=${KEYS:-build/mods/texkeys.tsv}
[ -f "$KEYS" ] || KEYS=../fe10-mods/build/mods/texkeys.tsv
SRC=${SRC:-../upscale/work/src/all}
HD=${HD:-../upscale/work/pt/all}
export DYLD_FALLBACK_LIBRARY_PATH=${DYLD_FALLBACK_LIBRARY_PATH:-/opt/homebrew/lib}
mkdir -p "$OUT"
"$PY" tools/mods/button_icons/build_button_icons.py --kenney "$KENNEY" --keys "$KEYS" \
    --src "$SRC" --hd "$HD" --out "$OUT" ${PREVIEW:+--preview "$PREVIEW"}
echo "built $OUT"
