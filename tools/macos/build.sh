#!/bin/zsh
# One-step build of the macOS port from a fresh checkout (README.md "Building").
#
#   tools/macos/build.sh DISC_IMAGE_OR_FOLDER [-o OUTPUT_DIR] [-j N]
#
# DISC_IMAGE_OR_FOLDER: your own Fire Emblem: Radiant Dawn disc (US, RFEE01, Rev 1), as an
# image (.wbfs/.iso/.rvz/...) or an extracted folder (with files/ and sys/). The build needs the
# game's main.dol: the port's data tables are generated from it at build time.
#
# Steps (each is skipped when already done):
#   1. orig/RFEE01      the extracted disc (image: dtk disc extract; folder: a symlink)
#   2. build/RFEE01     decomp configure + DOL split (python3 configure.py; ninja build/RFEE01/config.json)
#   3. deps/aurora      Aurora at the pinned commit + port/aurora-patches/*.patch
#   4. build/port-gfx   the game (tools/port/host_build.sh --aurora deps/aurora)
#   5. OUTPUT_DIR       Radiant Dawn.app (tools/macos/make_app.sh), default dist/
#
# Network: step 2 downloads decomp-toolkit (dtk) and nod from GitHub, step 3 clones Aurora, and Aurora's
# first CMake configure downloads its dependencies (Dawn/WebGPU prebuilt, imgui, fmt, ...).
# Extra CMake arguments for step 4 can be passed in FE10_CMAKE_ARGS.
set -euo pipefail

AURORA_URL="https://github.com/encounter/aurora.git"
AURORA_COMMIT="f77492f74b0a81895511220bafa6bdc7e8bb9734"

ROOT="${0:A:h:h:h}"
cd "$ROOT"
SRC=""
OUT="$ROOT/dist"
JOBS="$(sysctl -n hw.ncpu)"
while (( $# )); do
  case "$1" in
    -o) OUT="${2:A}"; shift ;;
    -j) JOBS="$2"; shift ;;
    -h|--help) sed -n '2,20p' "$0"; exit 0 ;;
    -*) echo "unknown option $1" >&2; exit 2 ;;
    *) SRC="${1:A}" ;;
  esac
  shift
done

need() { command -v "$1" >/dev/null 2>&1 || { echo "error: $1 not found. Install the requirements first (README.md): $2" >&2; exit 1; }; }
need python3 "brew install python"
need cmake "brew install cmake"
need ninja "brew install ninja"
need git "xcode-select --install"
need clang "xcode-select --install"
need pkg-config "brew install pkg-config"

DOL_SHA1="d1b8deabfec5a96bf38945665ffe203867612c1c"

# --- 1. game files ----------------------------------------------------------------------------
if [[ ! -f orig/RFEE01/sys/main.dol ]]; then
  [[ -n "$SRC" ]] || { echo "error: pass your disc image or extracted disc folder (see README.md)" >&2; exit 2; }
  mkdir -p orig
  if [[ -d "$SRC" ]]; then
    root="$SRC"
    for c in "$SRC" "$SRC/DATA" "${SRC:h}"; do
      [[ -f "$c/sys/main.dol" && -d "$c/files" ]] && { root="$c"; break; }
    done
    [[ -f "$root/sys/main.dol" ]] || { echo "error: $SRC has no sys/main.dol" >&2; exit 1; }
    echo "== 1. orig/RFEE01 -> $root"
    ln -sfn "$root" orig/RFEE01
  else
    echo "== 1. extracting $SRC to orig/RFEE01 (about 3 GB)"
    if [[ ! -x build/tools/dtk ]]; then   # (ninja cannot run before orig/ exists: its split step needs it)
      DTK_TAG="$(sed -n 's/^config.dtk_tag = "\(.*\)"/\1/p' configure.py)"
      mkdir -p build/tools
      python3 tools/download_tool.py dtk build/tools/dtk --tag "$DTK_TAG"
    fi
    info="$(build/tools/dtk disc info "$SRC" 2>/dev/null || true)"
    [[ "$info" == *"Game ID: RFEE01"* ]] || { echo "error: $SRC is not the US version of Fire Emblem: Radiant Dawn (RFEE01)" >&2; exit 1; }
    rm -rf orig/RFEE01.partial
    build/tools/dtk disc extract -q "$SRC" orig/RFEE01.partial
    mv orig/RFEE01.partial orig/RFEE01
  fi
fi
sum="$(shasum -a 1 orig/RFEE01/sys/main.dol | cut -d' ' -f1)"
if [[ "$sum" != "$DOL_SHA1" ]]; then
  echo "error: orig/RFEE01/sys/main.dol is not the US Rev 1 executable (SHA-1 $sum)." >&2
  echo "       Only Fire Emblem: Radiant Dawn US (RFEE01) revision 1 is supported." >&2
  exit 1
fi
echo "== 1. game files: orig/RFEE01 (main.dol = US Rev 1)"

# --- 2. decomp configure + DOL split ----------------------------------------------------------
if [[ ! -d build/RFEE01/asm ]]; then
  echo "== 2. configure + DOL split"
  python3 configure.py
  ninja build/RFEE01/config.json
fi
[[ -d build/RFEE01/asm ]] || { echo "error: the DOL split did not produce build/RFEE01/asm" >&2; exit 1; }
echo "== 2. DOL split: build/RFEE01/asm"

# --- the library that reads disc images -------------------------------------------------------
[[ -f build/tools/nod/libnod.dylib ]] || python3 -I tools/port/fetch_nod.py

# --- 3. Aurora ----------------------------------------------------------------------------------
A="deps/aurora"
# Every patch is checked on every build (git apply -R --check): if the checkout is not at the
# pinned commit or any patch is missing, Aurora is reset to the pinned commit and all patches
# are applied again.
aurora_ok() {
  [[ -d "$A/.git" ]] || return 1
  [[ "$(git -C "$A" rev-parse HEAD 2>/dev/null)" == "$AURORA_COMMIT" ]] || return 1
  local p
  for p in port/aurora-patches/*.patch; do
    git -C "$A" apply -R --check "$ROOT/$p" >/dev/null 2>&1 || { echo "   ${p:t} is not applied"; return 1; }
  done
  return 0
}
if ! aurora_ok; then
  echo "== 3. Aurora $AURORA_COMMIT + patches"
  if [[ ! -d "$A/.git" ]]; then
    mkdir -p deps
    git init -q "$A"
    git -C "$A" remote add origin "${FE10_AURORA_URL:-$AURORA_URL}"
  fi
  git -C "$A" cat-file -e "$AURORA_COMMIT^{commit}" 2>/dev/null || git -C "$A" fetch -q --depth 1 origin "$AURORA_COMMIT"
  git -C "$A" checkout -q --force "$AURORA_COMMIT"
  git -C "$A" reset -q --hard
  git -C "$A" clean -q -fd
  for p in port/aurora-patches/*.patch; do
    git -C "$A" apply "$ROOT/$p"
    echo "   applied ${p:t}"
  done
  aurora_ok || { echo "error: Aurora patches could not be applied" >&2; exit 1; }
fi
echo "== 3. Aurora: $A"

# --- 4. the game ----------------------------------------------------------------------------------
echo "== 4. building the game (several minutes on the first run)"
tools/port/host_build.sh --aurora "$A" -j "$JOBS"

# --- 5. the app -------------------------------------------------------------------------------------
echo "== 5. Radiant Dawn.app"
# the app icon is drawn by make_icon.py (Pillow + numpy): set up build/venv once if needed
if ! "$ROOT/build/venv/bin/python3" -c "import numpy, PIL" >/dev/null 2>&1 && ! python3 -c "import numpy, PIL" >/dev/null 2>&1; then
  tools/macos/make_mods.sh --venv-only || echo "note: no Python venv; the app gets the default icon"
fi
tools/macos/make_app.sh -o "$OUT"
echo
echo "Done. Start \"$OUT/Radiant Dawn.app\" (or move it to /Applications first)."
echo "Optional enhancement mods (sharp font, button icons, battle models, round props):"
echo "  tools/macos/make_mods.sh"
