# Radiant Dawn.app (macOS)

`tools/macos/build.sh` builds everything from a fresh checkout and ends with
`tools/macos/make_app.sh`, which wraps the game binary into **Radiant Dawn.app**
(default output `dist/`). See README.md for the user-facing steps.

```sh
tools/macos/build.sh <disc image or extracted folder>   # all steps
tools/macos/make_app.sh [-o DIR] [-b BIN] [-d DTK]       # only the app, from build/port-gfx/fe10_host
tools/macos/make_mods.sh [--only font,icons,props,models]  # optional mods into the user folder
```

## Bundle layout

```
Radiant Dawn.app/Contents/
  MacOS/fe10_host            the game (main executable)
  Helpers/dtk                decomp-toolkit, reads the player's disc image on the first start
  Frameworks/*.dylib         SDL3, libpng, zstd, freetype, brotli, abseil (from Homebrew,
                             rewritten to @executable_path/../Frameworks by bundle_dylibs.py)
  Resources/AppIcon.icns     original icon drawn by make_icon.py (a sword before a rising sun)
  Resources/LICENSE.txt, THIRD_PARTY.txt
```

The bundle holds no disc files and no mods. It is signed ad hoc (libraries and dtk, then the
whole bundle) and never written at run time. The game binary contains data tables generated from
the builder's `main.dol` (tools/port/gen_data.py), so a built app is for the builder's own use.

## At run time

When `fe10_host` runs from an `.app` bundle without a files argument (host_main.cpp
`appBundleSetup`), it:

- uses its own user folder **`~/Library/Application Support/Radiant Dawn`** (`$FE10_USER_DIR`):
  saves (`nand/`), `settings.ini`, `mods/`, the extracted game (`game/`), `cache/` (Aurora pipeline
  caches), `crash_reports/`, `save_backups/`, `read_text.bin`, `rewind_uses.txt`;
- finds the game files with `fe10_game_setup` (gamesetup.cpp, below);
- changes into the user folder, so nothing relative ever lands in the bundle.

A bundle that carries `Contents/Resources/game/files` (+ `sys/`) or `Contents/Resources/mods`
uses those instead (private builds only). Environment variables win over everything
(`FE10_USER_DIR`, `FE10_NAND_DIR`, `FE10_MODS_DIR`), and passing a files folder on the command
line skips the bundle setup, so developer and test runs work unchanged.

## First start (gamesetup.cpp)

1. `settings.ini [game] root` (a folder with `files/` and `sys/`) is used when it still exists,
   else `<user dir>/game` from an earlier extraction.
2. Otherwise an alert (CFUserNotification) explains what is needed and offers
   **Choose Disc Image…**, **Choose Extracted Folder…** and **Quit**; the standard open dialog
   comes from `osascript` (`choose file` / `choose folder`).
3. A disc image is checked with `dtk disc info` (game ID `RFEE01`, disc revision 1; other regions
   and revisions get a clear message), free space is checked (~3.2 GB), then `dtk disc extract`
   writes `<user dir>/game.partial` while a "please wait" note is shown; after the check below
   it is renamed to `<user dir>/game`.
4. A folder is accepted as it is (or its `DATA/` partition folder, or the parent of a picked
   `files/`/`sys/` folder) and not copied.
5. Every tree must have `sys/boot.bin` starting with `RFEE01`, `sys/fst.bin`, `files/`, and a
   `sys/main.dol` with SHA-1 `d1b8deabfec5a96bf38945665ffe203867612c1c` (US Rev 1). On success
   `[game] root` and `[game] source` are saved.

Tests: `FE10_DISC=<image or folder>` replaces the dialogs; automated runs (`FE10_OFFSCREEN`,
`FE10_BOT`, `FE10_FAST`, ...) never show a dialog and exit with a message when nothing is
configured. `FE10_DTK` overrides the dtk binary.

Only CoreFoundation, CommonCrypto and libSystem are used there: the host link turns external
names it does not know into stubs (gen_data.py `system_symbols()`), so no Objective-C.

## Saves are never touched by a rebuild

`make_app.sh` only replaces the `.app` itself (it refuses any other path). The game keeps
`save_backups/<date-time>-start|write/` next to `nand/` (nand_host.cpp): a copy of the save files
at every start and before the first save write per 10 minutes, only when they differ from the
newest copy (newest 60 kept). `tools/macos/backup_saves.sh` copies `nand/`, `settings.ini`,
`rewind_uses.txt`, `read_text.bin` to `~/Library/Application Support/Radiant Dawn Backups/`.

## Testing an app build

`sandbox-exec` with a profile that denies reading the checkout, the extracted disc and Homebrew
proves the app is self-contained:

```
(version 1)
(allow default)
(deny file-read* (subpath "/Users/<you>/<checkout>"))
(deny file-read* (subpath "/opt/homebrew"))
```

```sh
HOME=<scratch home> FE10_USER_DIR=<scratch>/user FE10_DISC=<disc image> \
  FE10_OFFSCREEN=1 FE10_SND_OUT=null FE10_FAST=1 FE10_QUIT_FRAME=6000 \
  FE10_SHOT=3600,5800 FE10_SHOT_DIR=<dir> sandbox-exec -f deny.sb "<app>/Contents/MacOS/fe10_host"
```
