#!/usr/bin/env bash
# Puts the built game into a self-contained folder and, with --appimage, one AppImage file
# (docs/port/LINUX.md "Packaging").
#
#   tools/linux/package.sh [-o OUTPUT_DIR] [--appimage] [--mods DIR] [--icon PNG] [--release]
#
#   OUTPUT_DIR/Radiant Dawn/           AppDir: AppRun, usr/bin/fe10_host, usr/lib (bundled libraries),
#                                      usr/libexec/radiant-dawn/dtk, usr/share/radiant-dawn/mods,
#                                      radiant-dawn.desktop + icon; start it with ./AppRun
#   OUTPUT_DIR/Radiant_Dawn-x86_64.AppImage   with --appimage (appimagetool is downloaded once into
#                                      build/tools)
#
# --mods DIR: every mod folder in DIR is copied into the package (small mods: sharp font, button
#             icons, battle models, round props). Big ones (the HD texture pack) stay in the user's
#             mods folder; a folder of the same name there replaces the bundled one.
# --icon PNG: the icon (default: tools/macos/make_icon.py draws one; no game artwork).
# --release:  for a package that leaves this machine: refuses --mods (mods are made from the
#             player's disc) and fails if any packaged file names this checkout or $HOME
#             ($FE10_HOST_HOME in the build container)
#             (fe10_host is always stripped of debug info and its build-tree RUNPATH).
#
# The package holds fe10_host, whose data tables were generated from YOUR main.dol: it is for your
# own use only. Do not share it (README.md "Bring your own game").
#
# Bundled: every library fe10_host needs except the base system (glibc, the GPU driver and Vulkan
# loader, X11/Wayland/ALSA/PulseAudio/PipeWire, which SDL loads from the system at run time). The
# package runs on distributions with this machine's glibc version or newer.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
OUT="$ROOT/dist"
APPIMAGE=0
RELEASE=0
MODS=""
ICON=""
while (( $# )); do
  case "$1" in
    -o) OUT="$(realpath -m "$2")"; shift ;;
    --appimage) APPIMAGE=1 ;;
    --release) RELEASE=1 ;;
    --mods) MODS="$(realpath -m "$2")"; shift ;;
    --icon) ICON="$(realpath -m "$2")"; shift ;;
    -h|--help) sed -n '2,25p' "$0"; exit 0 ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
  esac
  shift
done
EXE="$(realpath -m "${FE10_EXE:-$ROOT/build/port-gfx/fe10_host}")"
# FE10_LIB_PATH: where ldd finds libraries the build made itself (a build without RUNPATH)
[[ -n "${FE10_LIB_PATH:-}" ]] && export LD_LIBRARY_PATH="$(realpath -m "$FE10_LIB_PATH")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
DTK="$ROOT/build/tools/dtk"
[[ -x "$EXE" ]] || { echo "error: $EXE missing: run tools/linux/build.sh first" >&2; exit 1; }
[[ -x "$DTK" ]] || { echo "error: $DTK missing (python3 configure.py && ninja build/tools/dtk)" >&2; exit 1; }
(( RELEASE )) && [[ -n "$MODS" ]] && { echo "error: --release packages no mods (they are made from the player's disc)" >&2; exit 2; }

A="$OUT/Radiant Dawn"
rm -rf "$A"
mkdir -p "$A/usr/bin" "$A/usr/lib" "$A/usr/libexec/radiant-dawn" "$A/usr/share/radiant-dawn/mods" \
         "$A/usr/share/applications" "$A/usr/share/icons/hicolor/256x256/apps"
cp "$EXE" "$A/usr/bin/fe10_host"
# no DWARF (it names every source path of this machine) and no RUNPATH into the build tree
strip --strip-debug "$A/usr/bin/fe10_host"
if readelf -d "$A/usr/bin/fe10_host" | grep -qE 'R(UN)?PATH'; then
  if command -v patchelf >/dev/null; then patchelf --remove-rpath "$A/usr/bin/fe10_host"
  else echo "note: fe10_host has a RUNPATH into the build tree (install patchelf to remove it)"; fi
fi
cp "$DTK" "$A/usr/libexec/radiant-dawn/dtk"
cp "$ROOT/LICENSE" "$A/usr/share/radiant-dawn/LICENSE"
cp "$ROOT/tools/linux/THIRD_PARTY.txt" "$A/usr/share/radiant-dawn/THIRD_PARTY.txt"

# libraries: everything ldd resolves, minus the base system (AppImage "excludelist" idea)
EXCLUDE='^(linux-vdso|ld-linux|libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|libresolv\.so|libutil\.so|libmvec\.so|libGL|libEGL|libGLX|libGLdispatch|libOpenGL|libvulkan|libdrm|libgbm|libX|libxcb|libwayland|libxkbcommon|libasound|libpulse|libpipewire|libjack|libdbus|libudev|libsystemd|libgcc_s|libstdc\+\+)'
# (paths may contain spaces: take what lies between "=> " and " (0x")
ldd "$EXE" | sed -n 's/^[[:space:]]*\([^ ]*\) => \(\/.*\) (0x[0-9a-f]*)$/\1\t\2/p' | while IFS=$'\t' read -r name path; do
  name="$(basename "$name")"
  [[ "$name" =~ $EXCLUDE ]] && continue
  cp -L "$path" "$A/usr/lib/$name"
done
# libstdc++/libgcc_s: bundled too, but AppRun only uses them when the system's are older
mkdir -p "$A/usr/lib/compat"
for n in libstdc++.so.6 libgcc_s.so.1; do
  p="$(ldd "$EXE" | sed -n "s/^[[:space:]]*$n => \(\/.*\) (0x[0-9a-f]*)\$/\1/p")"
  [[ -n "$p" ]] && cp -L "$p" "$A/usr/lib/compat/$n"
done
echo "   bundled $(ls "$A/usr/lib" | grep -c '\.so') libraries"

# small mods
if [[ -n "$MODS" ]]; then
  for m in "$MODS"/*/; do
    [[ -f "$m/mod.ini" ]] || continue
    n="$(basename "$m")"
    cp -a "$m" "$A/usr/share/radiant-dawn/mods/$n"
    echo "   bundled mod $n ($(du -sh "$m" | cut -f1))"
  done
fi

# icon + desktop entry
if [[ -z "$ICON" ]]; then
  ICON="$ROOT/build/linux_icon.png"
  if [[ ! -f "$ICON" ]]; then
    PY=python3
    [[ -x "$ROOT/build/venv/bin/python3" ]] && "$ROOT/build/venv/bin/python3" -c "import numpy, PIL" 2>/dev/null && PY="$ROOT/build/venv/bin/python3"
    "$PY" -c "import numpy, PIL" 2>/dev/null || { [[ -x "$ROOT/build/venv/bin/pip" ]] && "$ROOT/build/venv/bin/pip" -q install numpy pillow && PY="$ROOT/build/venv/bin/python3"; }
    "$PY" tools/macos/make_icon.py "$ICON"
  fi
fi
python3 - "$ICON" "$A/usr/share/icons/hicolor/256x256/apps/radiant-dawn.png" <<'EOF' 2>/dev/null || cp "$ICON" "$A/usr/share/icons/hicolor/256x256/apps/radiant-dawn.png"
import sys
from PIL import Image
Image.open(sys.argv[1]).convert('RGBA').resize((256, 256), Image.LANCZOS).save(sys.argv[2])
EOF
cp "$A/usr/share/icons/hicolor/256x256/apps/radiant-dawn.png" "$A/radiant-dawn.png"
ln -s radiant-dawn.png "$A/.DirIcon"
cat > "$A/radiant-dawn.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Radiant Dawn
Comment=Fire Emblem: Radiant Dawn, native port (needs your own game disc)
Exec=AppRun
Icon=radiant-dawn
Categories=Game;StrategyGame;
Terminal=false
StartupWMClass=fe10_host
EOF
cp "$A/radiant-dawn.desktop" "$A/usr/share/applications/radiant-dawn.desktop"
cp "$ROOT/tools/linux/AppRun" "$A/AppRun"
chmod 755 "$A/AppRun" "$A/usr/bin/fe10_host" "$A/usr/libexec/radiant-dawn/dtk"
echo "== folder: $A (start ./AppRun)"

# a release must not name this machine: the checkout path or the home folder
if (( RELEASE )); then
  leaks=0
  for pat in "$ROOT" "${FE10_HOST_HOME:-$HOME}/"; do
    while IFS= read -r -d '' f; do
      if grep -qaF -- "$pat" "$f"; then
        echo "error: $f contains \"$pat\":" >&2
        strings -a "$f" | grep -F -- "$pat" | head -5 | sed 's/^/         /' >&2
        leaks=1
      fi
    done < <(find "$A" -type f -print0)
  done
  (( leaks )) && { echo "error: local paths in the package (see above)" >&2; exit 1; }
  echo "   path check: no local paths"
fi

if (( APPIMAGE )); then
  TOOL="$ROOT/build/tools/appimagetool-x86_64.AppImage"
  if [[ ! -x "$TOOL" ]]; then
    mkdir -p "$ROOT/build/tools"
    curl -fL -o "$TOOL.part" "https://github.com/AppImage/appimagetool/releases/download/1.9.0/appimagetool-x86_64.AppImage"
    chmod 755 "$TOOL.part"
    mv "$TOOL.part" "$TOOL"
  fi
  F="$OUT/Radiant_Dawn-x86_64.AppImage"
  rm -f "$F"
  ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$TOOL" --no-appstream "$A" "$F" >"$OUT/appimagetool.log" 2>&1 ||
    { tail -20 "$OUT/appimagetool.log"; echo "error: appimagetool failed" >&2; exit 1; }
  echo "== AppImage: $F ($(du -h "$F" | cut -f1))"
fi
