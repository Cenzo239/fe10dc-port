# Fire Emblem: Radiant Dawn – native port

An unofficial native PC port of *Fire Emblem: Radiant Dawn* (Wii, US release `RFEE01`,
revision 1). The game code comes from the
[Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp), compiled with
clang and linked into one native program. Graphics go through
[Aurora](https://github.com/encounter/aurora) (the Wii's GX on WebGPU), sound through a native
mixer, input through SDL3 (keyboard, mouse, Xbox/PlayStation/Switch controllers).

**Platforms:**

- **macOS on Apple Silicon** (Metal): build script, app bundle and first-start setup.
- **Windows 10/11 x64** (Direct3D 12, WASAPI sound): build, first-start setup and packaging
  scripts, see [Windows](#windows) and [docs/port/WINDOWS.md](docs/port/WINDOWS.md).
- **Linux x86-64** (Vulkan, SDL3 audio): build script and AppImage / folder package, see
  [Linux](#linux) and [docs/port/LINUX.md](docs/port/LINUX.md).

On top of the original game there is an in-game mod menu with optional extras: rewind, turbo
and enemy-phase speed, mouse control, sharper fonts, controller button icons, battle models on
the map and more (see [Features](#features)).

## Bring your own game – no game data included

This repository contains **source code only**: no disc image, no `main.dol`, no textures,
models, audio, video, text or saves, and no prebuilt app. To build and play it you need **your
own, legally obtained copy** of *Fire Emblem: Radiant Dawn* for the Wii (US version, game ID
`RFEE01`, revision 1), dumped from your disc (e.g. with CleanRip on a Wii, as `.iso` or
`.wbfs`). Other regions (`RFEP01`, `RFEJ01`) and other revisions are not supported; the build
and the app check the game ID and the SHA-1 of `main.dol`
(`d1b8deabfec5a96bf38945665ffe203867612c1c`).

The build generates data tables from your `main.dol`, so **a built app is for your own use:
do not share it**, and do not share game files or mods made from them.

This project is not affiliated with, endorsed or sponsored by Nintendo or Intelligent Systems.
*Fire Emblem* is a trademark of Nintendo.

## macOS

### Requirements

- A Mac with Apple Silicon and macOS 13 or later (tested on macOS 26).
- Xcode Command Line Tools (`xcode-select --install`) and [Homebrew](https://brew.sh):

  ```sh
  brew install cmake ninja pkg-config python sdl3 libpng freetype zstd abseil cairo
  ```

  (`cairo` is only needed for the optional controller button icons.)
- About 6 GB of free disk space (extracted disc in the checkout, the build, and the game files
  the app extracts on its first start).
- An internet connection for the first build: it downloads
  [decomp-toolkit](https://github.com/encounter/decomp-toolkit), clones Aurora at a pinned
  commit, and Aurora's CMake configure fetches its dependencies (Dawn, imgui, fmt, ...; about
  250 MB).

### Building

```sh
git clone https://github.com/Cenzo239/fe10dc-port.git
cd fe10dc-port
tools/macos/build.sh "/path/to/Fire Emblem - Radiant Dawn (USA) (Rev 1).wbfs"
```

`build.sh` takes a disc image (`.wbfs`, `.iso`, `.rvz`, ...) or a folder with an already
extracted disc (`files/` and `sys/`). It runs these steps, each skipped when already done:

1. extracts the disc to `orig/RFEE01/` (a folder is linked instead) and checks `main.dol`;
2. `python3 configure.py` and `ninja build/RFEE01/config.json`: downloads decomp-toolkit and
   splits `main.dol` (no CodeWarrior compiler is needed for the port);
3. clones Aurora into `deps/aurora` at the pinned commit and applies `port/aurora-patches/`;
4. `tools/port/host_build.sh --aurora deps/aurora`: compiles the game (`build/port-gfx/fe10_host`,
   a few minutes on the first run);
5. `tools/macos/make_app.sh`: creates `dist/Radiant Dawn.app`.

Move `dist/Radiant Dawn.app` to `/Applications` if you like. The app is self-contained (the
Homebrew libraries are copied into it) and signed ad hoc for your own Mac.

To update later: `git pull`, then run `tools/macos/build.sh` again.

### First start

The app holds no game data. On its first start it asks for your copy of the game:

- **Choose Disc Image…**: your `.wbfs`/`.iso`/`.rvz` file. The app checks it (game ID `RFEE01`,
  revision 1) and extracts it once to `~/Library/Application Support/Radiant Dawn/game`
  (about 3 GB, a minute or two).
- **Choose Extracted Folder…**: a folder with `files/` and `sys/` – for example `orig/RFEE01`
  of your checkout – which is used where it is, without a copy.

The choice is remembered in `~/Library/Application Support/Radiant Dawn/settings.ini`
(`[game] root = ...`); delete that line (and the `game/` folder) to choose again.
Everything the game writes stays in that folder: saves (`nand/`), settings, mods, caches and
crash reports.

## Windows

Windows 10 or 11, x64, with a Direct3D 12 graphics card. The full notes (architecture, checks,
troubleshooting) are in [docs/port/WINDOWS.md](docs/port/WINDOWS.md).

### Requirements

- [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) (the `ucrt-x86_64` zip; it
  provides `clang`, `lld` and the C++ runtime). The port does not build with MSVC.
- [CMake](https://cmake.org), [Ninja](https://ninja-build.org), [Git](https://git-scm.com) and
  [Python 3](https://www.python.org) (from python.org: the `python` that a fresh Windows has on
  `PATH` is only a Microsoft Store placeholder; the scripts notice it and try the `py` launcher).
- `dtk.exe` (v1.8.3, the version `configure.py` uses) from the [decomp-toolkit releases](https://github.com/encounter/decomp-toolkit/releases)
  (splits `main.dol`, extracts disc images). Unlike the macOS script, `build.ps1` does not
  download it: pass its path with `-Dtk`, or put it at `build\tools\dtk.exe`.
- About 6 GB of free disk space and an internet connection for the first build (Aurora, Dawn,
  SDL3, Zydis).

### Building

```powershell
git clone https://github.com/Cenzo239/fe10dc-port.git
cd fe10dc-port
.\tools\windows\build.ps1 -Disc "C:\path\to\Fire Emblem - Radiant Dawn (USA) (Rev 1).wbfs" `
    -LlvmBin C:\llvm-mingw\bin -Dtk C:\tools\dtk.exe
.\tools\windows\package.ps1 -LlvmBin C:\llvm-mingw\bin -DtkExe C:\tools\dtk.exe
```

`build.ps1` takes a disc image or an extracted disc folder, checks `main.dol`, splits it, clones
Aurora at the pinned commit with `port/aurora-patches/`, and builds `build\port-gfx\fe10_host.exe`
(each step is skipped when already done). `package.ps1` puts the game, its DLLs, `dtk.exe`,
`LICENSE` and `THIRD_PARTY.txt` into `dist\Radiant Dawn\`, a folder you can move anywhere.

### First start

Start `fe10_host.exe` in `dist\Radiant Dawn\`. On its first start it asks for your disc image
(or an extracted disc folder), checks it and extracts it once to `%APPDATA%\Radiant Dawn\game`.
Saves (`nand\`), `settings.ini`, mods, caches and crash reports all go to
`%APPDATA%\Radiant Dawn`. A developer run from the checkout uses the extracted disc directly:
`.\build\port-gfx\fe10_host.exe orig\RFEE01\files`.

Not yet tested on Windows: controllers, a full playthrough by hand, and the packaged folder on a
PC that never had the build tools.

## Linux

x86-64 with a Vulkan driver (Mesa or NVIDIA), glibc-based distribution. Tested on Garuda (Arch)
with an NVIDIA RTX 4080. Notes: [docs/port/LINUX.md](docs/port/LINUX.md).

### Requirements

clang and lld, cmake, ninja, python3, git, pkg-config and the SDL3 development files (Arch:
`sudo pacman -S clang lld cmake ninja python git pkgconf sdl3 libpng freetype2 zstd abseil-cpp`;
Debian/Ubuntu 25.04+: `clang lld cmake ninja-build python3 git pkg-config libsdl3-dev libpng-dev
libfreetype-dev libzstd-dev libabsl-dev`). Without a system cmake the script installs one into
`build/venv` with pip. The file choosers (first start, mod menu) are the desktop's own, through
xdg-desktop-portal (present on KDE, GNOME and most desktops).

### Building

```sh
git clone https://github.com/Cenzo239/fe10dc-port.git
cd fe10dc-port
tools/linux/build.sh "/path/to/Fire Emblem - Radiant Dawn (USA) (Rev 1).wbfs"
```

Same steps as on macOS (disc, DOL split, Aurora, game), then `tools/linux/package.sh` puts the game
with its libraries and `dtk` into `dist/Radiant Dawn/` (start `AppRun`); with `--appimage` it also
writes one file, `dist/Radiant_Dawn-x86_64.AppImage`. `--mods DIR` bundles small mods (fonts,
button icons, battle models); big ones like the HD texture pack stay in the user folder.
`tools/linux/install_desktop.sh` (or `Radiant_Dawn-x86_64.AppImage --install-desktop`) adds it to
the application menu. `tools/linux/make_mods.sh` builds the enhancement mods from your game files
(as on macOS); `tools/linux/container_build.sh --appimage` builds the package in an Ubuntu 24.04
container so that it also runs on other distributions (glibc 2.38 or newer). A developer run: `build/port-gfx/fe10_host orig/RFEE01/files`.

### First start

The game opens the desktop's file chooser for your disc image (or `sys/main.dol` of an extracted
disc), extracts an image once to
`~/.local/share/Radiant Dawn/game` and remembers it. Saves (`nand/`), `settings.ini`, mods, caches
and crash reports go to `~/.local/share/Radiant Dawn` (`$XDG_DATA_HOME`). Portable mode: a folder
named `Radiant Dawn Data` next to the AppImage (or the package folder's `usr/bin`) is used instead.
Copy mods into `<user folder>/mods/`; a folder there replaces a bundled mod of the same name.

## Features

Open the **mod menu** with **Select+Start** held for half a second (Wii −/+, Xbox View+Menu,
PlayStation Create/Options), **F1**, the **Mod Settings** entry of the map menu, or **Minus** in
the title's file menu. Everything below is off or set to the original behaviour unless noted.

- **Graphics**: window or fullscreen (F11; the choice is kept in settings.ini), 16:9 widescreen mode (default), 4:3, MSAA, texture filter,
  internal resolution, battle models on the map; HD texture packs (see below).
- **Speed**: turbo (Tab / RB, hold or toggle, 1.5x–4x), a separate speed for the enemy phase,
  instant text, skipping already read conversations, battle animation options.
- **Rewind**: undo actions in the player phase (R / LB or the map menu entry), with a number of
  uses per chapter and a choice whether the RNG rerolls.
- **Map**: danger zone of all enemies (Y), next unit (N / RT), hidden items, always find buried
  treasure.
- **Game rules**: fixed or maximum level-ups, unlock Hard without a Normal clear.
- **Controls**: keyboard and controller bindings, mouse control of the map and menus, Nintendo
  controllers by label or position, touch input.
- **Saves**: export all saves (a folder usable in Dolphin) or one slot (`.rdsave`), and import
  saves from an export, from Dolphin (`FE10_US.dat`) or from a Wii SD export (`data.bin`); the
  current saves are backed up first. Importing a `data.bin` needs the Wii SD key and IV, which are
  Nintendo's and not included: add them to `settings.ini` as `[saves] wii_sd_key = …` and
  `wii_sd_iv = …` (32 hex digits each).
- **Battle saves** and a crash report dialog (a crash writes a report folder and can keep the
  game running when it is safe to continue).

### Enhancement mods (made from your game files)

Some extras need files generated from your own copy. Build them with:

```sh
tools/macos/make_mods.sh               # all; or --only font,icons,props,models
```
```powershell
.\tools\windows\make_mods.ps1 -Files orig\RFEE01\files   # Windows; -Only font,icons,props,models
```

They go to the mods folder (`~/Library/Application Support/Radiant Dawn/mods` on macOS,
`%APPDATA%\Radiant Dawn\mods` on Windows) and can be switched in the mod menu (Textures / Mods
pages):

| mod | what it does | time |
|---|---|---|
| `sharp-font` | the game's fonts redrawn at 4x from a vector font (Linux: `--scale 8` for 4K screens) | ~4 min |
| `button-icons` | Xbox / PlayStation / Switch button glyphs instead of the Wii Remote's | ~10 s |
| `refined-props` | round barrels, wheels and columns on the maps | ~10 min |
| `battle-models` | map animations for "Battle models on the map" | ~1 h |

The battle models can also be made from inside the game: mod menu → **Mods** → **Generate Battle
Models** (or **Regenerate**) runs `tools/mods/build_battle_models.py` from this checkout with
Python 3 in the background (all CPU cores, 5–60 minutes; the game keeps running, restart it
afterwards). If the game was moved away from its source folder, set `[mods] source_dir = <checkout>`
in `settings.ini`.

The script installs Pillow, numpy and cairosvg (Windows: Pillow, numpy, xxhash, resvg_py) into
`build/venv`.

**Font.** The sharp font is drawn from **Palatino as installed with macOS**
(`/System/Library/Fonts/Palatino.ttc`); no font file is shipped. To use another font, pass
`--font /path/Regular.otf[,/path/Bold.otf]` (Windows: `-Font`) or put `.ttf`/`.otf` files in
`~/Library/Application Support/Radiant Dawn/mods/fonts/` (a file with "bold" in its name is
used for the bold variant). If Palatino is missing, the script downloads
[TeX Gyre Pagella](https://www.gust.org.pl/projects/e-foundry/tex-gyre/pagella), a free
Palatino-like font (GUST Font License, ~0.4 MB), from CTAN. Japanese glyphs use Hiragino Sans.
On Windows the script uses Palatino Linotype (`C:\Windows\Fonts\pala.ttf`) and Yu Gothic
(else Meiryo or MS Gothic) the same way.

### HD texture packs

**No texture pack comes with this project** – but you can add your own. The port reads
replacement textures in **Dolphin's format** (`tex1_<w>x<h>_<hash>_<fmt>.png` or `.dds`, also
`tex1_<w>x<h>_<hash>_$_<fmt>` palette wildcards and `_mip<n>` mipmaps), so a Dolphin HD pack for
*Radiant Dawn* (`RFEE01`) works as it is.

- **In the game:** mod menu → **Textures** → **Load HD Textures**, then choose the pack's folder
  (unzip a `.zip` pack first). The folder is used where it is, nothing is copied; **Remove HD
  textures folder** forgets it again.
- **By hand:** put the pack folder into the mods folder,
  `~/Library/Application Support/Radiant Dawn/mods/` or `%APPDATA%\Radiant Dawn\mods\` (**Mods** → **Open mods folder** shows it),
  then **Mods** → **Rescan mods folder** or restart. Any layout works: a Dolphin `RFEE01/` folder
  with subfolders, or a mod folder with `textures/portraits|illustrations|fonts|other/` and an
  optional `mod.ini` (name, description, `default = on|off`).
- **Switching:** each pack is a row on the **Textures** page (on/off), which also switches
  HD/original per category (portraits, illustrations, fonts, other), and **F2** flips everything
  between HD and original at once to compare.

Packs made from the game are game data: keep them to yourself and never commit them (the
game-data guard refuses them).

#### Make your own pack

From your own copy (the disc in `orig/RFEE01`, set up by `build.sh`):

```sh
build/venv/bin/python3 tools/mods/texkeys.py build/mods/texkeys.tsv          # texture keys
build/venv/bin/python3 tools/mods/extract_textures.py build/textures/src     # decode all textures (~20,000 PNGs)
# upscale build/textures/src/*.png 4x with the tool of your choice into build/textures/up/
# keeping the file names (e.g. Upscayl / Real-ESRGAN, or tools/upscale/up_pt.py below)
build/venv/bin/python3 tools/mods/build_pack.py --keys build/mods/texkeys.tsv --copy \
    --out ~/Library/Application\ Support/Radiant\ Dawn/mods --id hd-textures \
    --name "HD textures" build/textures/up
```

`tools/upscale/up_pt.py MODEL.safetensors IN_DIR OUT_DIR` upscales with any
[spandrel](https://github.com/chaiNNer-org/spandrel)-supported model on the Mac's GPU (needs
`pip install torch spandrel numpy pillow`); it fills colour under transparent pixels and
upscales the alpha channel separately, which avoids dark fringes. A full pack of the whole disc
takes many hours. Packs made from the game are game data: keep them to yourself.

## Known issues

- macOS: closing the window while a map is running can crash on exit (the game state is fine;
  the crash happens during shutdown). Not seen on Windows.
- Movies (THP) play at their original resolution.
- Some rarely used code paths still run from functions that are not fully decompiled yet; if
  one is hit, the crash dialog explains what happened and where the report is.
- Supported are macOS on Apple Silicon, Windows x64 and Linux x86-64. Intel Macs, Windows on
  ARM and the iOS build (`docs/port/IOS.md`, experimental) are not supported by the build scripts.

## Repository layout

- `port/`: the native layer (`port/rvl-extra/`: OS, DVD, NAND, sound, input, graphics glue,
  mods, first-start setup), CMake build, Aurora patches
- `src/game/`: decompiled game functions (from the decompilation project; one file per
  function), `src/tu/`: generated translation units
- `lib/`: SDK, NW4R, HOME Button menu and MSL sources from other public decompilations
- `config/RFEE01/`: decomp-toolkit config and symbols
- `tools/macos/`, `tools/windows/`: build, app/package and mod scripts; `tools/port/`: build generators and test tools
  (playtest, bot, oracle); `tools/mods/`: mod generators; `tools/formats/`: file format readers
- `docs/port/`: technical notes on the port (boot, graphics, sound, input, mods, rewind, save
  format, app); `docs/`: notes from the decompilation

Developer runs without the app: `build/port-gfx/fe10_host orig/RFEE01/files` (user folder
`~/Library/Application Support/fe10_host`; on Windows `%APPDATA%\Radiant Dawn`). The game-data guard (`tools/guard/`) checks every
commit and push for game data; install its hooks with `sh tools/guard/install.sh`.

## Credits

- The [Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp).
- [Aurora](https://github.com/encounter/aurora) (MIT), [decomp-toolkit](https://github.com/encounter/decomp-toolkit),
  [dtk-template](https://github.com/encounter/dtk-template) and [objdiff](https://github.com/encounter/objdiff)
  by encounter and contributors.
- Library sources in `lib/` from [doldecomp/ogws](https://github.com/doldecomp/ogws),
  [koopthekoopa/wii-ipl](https://github.com/koopthekoopa/wii-ipl),
  [SMGCommunity/Petari](https://github.com/SMGCommunity/Petari),
  [xbret/xenoblade](https://github.com/xbret/xenoblade),
  [Nikman800/wiiplay-pc](https://github.com/Nikman800/wiiplay-pc),
  [TeamOrre/xd-decomp](https://github.com/TeamOrre/xd-decomp); their license files are kept
  where they have one.
- Controller button glyphs: "Input Prompts" by [Kenney](https://kenney.nl) (CC0 1.0), see
  `tools/mods/button_icons/kenney/License.txt` and `tools/mods/button_icons/LICENSE.txt`.
- Third-party components of the built app: `tools/macos/THIRD_PARTY.txt` and
  `tools/windows/THIRD_PARTY.txt`.
- The Windows x64 port was contributed by [MisterPxl](https://github.com/MisterPxl)
  ([pull request #1](https://github.com/Cenzo239/fe10dc-port/pull/1)).
- Much of the work was done with the help of AI coding agents and checked against the original
  game.

## License

The project's own code is released under [CC0 1.0](LICENSE). Files under `lib/` keep the
license of the project they come from; Aurora and the other dependencies keep theirs.
