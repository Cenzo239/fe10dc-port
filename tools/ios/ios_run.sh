#!/bin/bash
# Install and start the simulator build (docs/port/IOS.md).
#   tools/ios/ios_run.sh [DEVICE] [-- ENV=VALUE ...]
# DEVICE: simulator name or UDID (default: the booted one, else "iPhone Air").
# The game files: simulator apps cannot read ~/Documents on the Mac (privacy protection), so
# orig/RFEE01/{files,sys} are APFS-cloned (no extra disk space) into the app container's
# Documents/, the same place a device copy reads them from. Any ENV=VALUE after -- is passed to the game
# (FE10_TOUCH_SIM, FE10_AUTOPRESS, FE10_SHOT, ...). Log: build/port-ios-sim/run.log.
set -e
cd "$(dirname "$0")/../.."
# CoreSimulator's own simctl: Xcode's wrapper runs `xcodebuild -runFirstLaunch` (admin
# password) when the installed CoreSimulator is older than Xcode expects, and then hangs
SIMCTL=/Library/Developer/PrivateFrameworks/CoreSimulator.framework/Versions/A/Resources/bin/simctl
[ -x "$SIMCTL" ] || SIMCTL="xcrun simctl"
ROOT=$PWD
APP=build/port-ios-sim/fe10_host.app
BUNDLE=local.fe10.host
DEV=
ENVS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --) shift; for e in "$@"; do ENVS+=("SIMCTL_CHILD_$e"); done; break ;;
        *) DEV=$1 ;;
    esac
    shift
done
if [ -z "$DEV" ]; then
    DEV=$($SIMCTL list devices booted | sed -nE 's/.*\(([0-9A-F-]{36})\) \(Booted\).*/\1/p' | head -1)
    [ -n "$DEV" ] || DEV="iPhone Air"
fi
$SIMCTL boot "$DEV" 2>/dev/null || true
$SIMCTL install "$DEV" "$APP"
$SIMCTL terminate "$DEV" $BUNDLE 2>/dev/null || true
DOCS=$($SIMCTL get_app_container "$DEV" $BUNDLE data)/Documents
if [ ! -f "$DOCS/sys/fst.bin" ]; then
    mkdir -p "$DOCS"
    cp -cR orig/RFEE01/files orig/RFEE01/sys "$DOCS/"
    echo "game files cloned into $DOCS"
fi
: > build/port-ios-sim/run.log
env "${ENVS[@]}" $SIMCTL launch --terminate-running-process \
    --stdout="$ROOT/build/port-ios-sim/run.log" --stderr="$ROOT/build/port-ios-sim/run.log" "$DEV" $BUNDLE
echo "launched on $DEV, log build/port-ios-sim/run.log"
