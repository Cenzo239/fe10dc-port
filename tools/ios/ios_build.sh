#!/bin/bash
# iOS/iPadOS build of fe10_host with Aurora (docs/port/IOS.md).
#   tools/ios/ios_build.sh [--device] [--win-base ADDR] [-j N]
# Default: iOS Simulator (arm64), build dir build/port-ios-sim -> fe10_host.app.
# --device: iPhone/iPad (build/port-ios); signing see IOS.md "Real devices".
# --win-base ADDR: host address of the 4 GB game window (fe10/host.h FE10_WIN_BASE).
#           Default: simulator 0x500000000000 like the Mac, device 0x800000000 (32 GB,
#           below the iOS address-space ceiling).
# Dependencies (deps/ next to the worktrees, never committed):
#   deps/aurora                Aurora checkout (as for the Mac build)
#   deps/ios/dawn-dl           dawn-ios-arm64 (encounter/dawn release, as Aurora pins it)
#   deps/ios/dawn-sim          the same, retagged for the simulator (tools/ios/macho_sim.py)
#   SDL3                       built from source by Aurora (provider vendor, static)
# Run in the simulator: tools/ios/ios_run.sh
set -e
cd "$(dirname "$0")/../.."
ROOT=$PWD
DEPS=$(cd .. && pwd)/deps
JOBS=10
SDK=iphonesimulator
BUILD=build/port-ios-sim
WINBASE=
while [ $# -gt 0 ]; do
    case "$1" in
        --device) SDK=iphoneos; BUILD=build/port-ios ;;
        --win-base) WINBASE=$2; shift ;;
        -j) JOBS=$2; shift ;;
        -j*) JOBS=${1#-j} ;;
        *) echo "usage: $0 [--device] [-j N]"; exit 2 ;;
    esac
    shift
done
[ -d build/RFEE01/asm ] || { echo "build/RFEE01/asm missing (clone it from a worktree with an MWCC build)"; exit 2; }
SYSROOT=$(xcrun --sdk $SDK --show-sdk-path)
if [ $SDK = iphonesimulator ]; then
    PLATFORM=iPhoneSimulator; SUFFIX=-simulator
    [ -f "$DEPS/ios/dawn-sim/lib/libwebgpu_dawn.a" ] || { echo "missing $DEPS/ios/dawn-sim (IOS.md, Dawn)"; exit 2; }
    DAWN=(-DAURORA_DAWN_PROVIDER=system "-DDawn_DIR=$DEPS/ios/dawn-sim/lib/cmake/Dawn")
else
    PLATFORM=iPhoneOS; SUFFIX=
    [ -n "$WINBASE" ] || WINBASE=0x800000000
    if [ -f "$DEPS/ios/dawn-dl/lib/libwebgpu_dawn.a" ]; then   # already downloaded once
        DAWN=(-DAURORA_DAWN_PROVIDER=system "-DDawn_DIR=$DEPS/ios/dawn-dl/lib/cmake/Dawn")
    else
        DAWN=(-DAURORA_DAWN_PROVIDER=package)
    fi
fi
# reuse the Mac build's small FetchContent sources if they are there (no new downloads)
FC=()
for d in fmt imgui nlohmann_json tracy xxhash; do
    for w in fe10-port fe10-mods; do
        s=$(cd .. && pwd)/$w/build/port-gfx/_deps/$d-src
        if [ -d "$s" ]; then
            FC+=("-DFETCHCONTENT_SOURCE_DIR_$(echo $d | tr a-z A-Z)=$s"); break
        fi
    done
done
mkdir -p "$BUILD"
# Homebrew packages are macOS builds: never let the cross build pick them up (IGNORE_PREFIX_PATH)
python3 -I tools/port/host_sources.py --out "$BUILD/sources.cmake" -j "$JOBS"
SDKROOT=$SYSROOT cmake -S port -B "$BUILD" -G Ninja \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$SYSROOT" -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH -DCMAKE_IGNORE_PREFIX_PATH="/opt/homebrew;/usr/local" -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON -DFE10_IOS_PLATFORM=$PLATFORM -DFE10_IOS_TRIPLE_SUFFIX=$SUFFIX \
    -DFE10_WIN_BASE="$WINBASE" -DFE10_HOST=ON -DFE10_HOST_SOURCES_FILE="$ROOT/$BUILD/sources.cmake" \
    -DFE10_AURORA_DIR="$DEPS/aurora" -DAURORA_SDL3_PROVIDER=vendor -DAURORA_SDL3_LINKAGE=static \
    -DAURORA_DAWN_LINKAGE=static "${DAWN[@]}" "${FC[@]}" > "$BUILD/configure.log" 2>&1 \
    || { tail -30 "$BUILD/configure.log"; echo "CONFIGURE FAILED"; exit 1; }
set +e
SDKROOT=$SYSROOT nice -n 10 ninja -C "$BUILD" -j "$JOBS" fe10_host > "$BUILD/build.log" 2>&1
rc=$?
set -e
grep -E "^(objects compiled|game functions|weakened|data:|stubs:)" "$BUILD/build.log" || true
printf 'warnings: %s, errors: %s (details in %s)\n' \
    "$(grep -c ' warning: ' "$BUILD/build.log" || true)" "$(grep -c ' error: ' "$BUILD/build.log" || true)" "$BUILD/build.log"
[ $rc -eq 0 ] || { tail -30 "$BUILD/build.log"; echo "BUILD FAILED"; exit $rc; }
# simulator apps only need an ad-hoc signature
[ $SDK = iphonesimulator ] && codesign -f -s - "$BUILD/fe10_host.app" >/dev/null 2>&1
echo "built $BUILD/fe10_host.app"
