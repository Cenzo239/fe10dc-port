# Fire Emblem: Radiant Dawn – native port

**Playable start to finish**, from the prologue to the ending.

[![Install With Decomp Buddy](https://decompbuddy.com/install-button.svg)](https://decompbuddy.com/games/fire-emblem-radiant-dawn-wii?install)

Radiant Dawn, running natively on Mac, Linux and Windows. No emulator: the game code comes from
the [Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp) and is compiled
into a regular program, with modern graphics, sound and controller support.

It's the sister project of the Path of Radiance port
([fe9-port](https://github.com/Cenzo239/fe9-port)).

## You need your own copy

There is **no game data** in this repository. You need your own Wii disc of *Fire Emblem:
Radiant Dawn* (US version, `RFEE01`, revision 1) as a disc image
(`.iso`, `.wbfs`, `.rvz`, `.wia`, `.ciso`, `.gcz`) or as an extracted disc folder. On the first start the game asks for it and unpacks it once into its own
folder. Other regions and revisions are not supported.

The downloads contain no game data either: the game reads it from your disc files at every start.
Don't share the game files, or mods and local builds made from them.

Not affiliated with Nintendo or Intelligent Systems. *Fire Emblem* is a trademark of Nintendo.

## Getting it

Grab the latest version from the [Releases](../../releases) page:

| | |
|---|---|
| **Mac** (Apple Silicon, macOS 13 or later) | `ferd-macOS-arm64.dmg`: drag *Radiant Dawn* to Applications. The first start is blocked because the app isn't signed by Apple: *System Settings* > *Privacy & Security* > *Open Anyway*. |
| **Windows** (x64) | `ferd-windows-x86_64.zip`: unzip it and run `fe10_host.exe`. On an "unknown publisher" warning: *More info* > *Run anyway*. |
| **Linux** (x86-64, Vulkan, Ubuntu 24.04 or newer) | `ferd-linux-x86_64.AppImage`: `chmod +x`, then start it. |

To build it yourself instead, see [below](#building-it-yourself).

On the first start one window asks for everything, then **Start** does the rest:

- **Your game:** ISO, WBFS, RVZ, WIA, CISO, GCZ or an extracted disc folder.
- **Generate HD Pack:** battle models on the map, so your units appear in full battle detail right on the map, plus
  sharp fonts, button icons and other improved 3D models. Takes 10 to 25 minutes, once,
  and 300 to 500 MB of disk space. You can turn it off in the mod menu at any time to play the original.
- **Mod folder** (optional): in this folder you can put your mods, for example
  - an HD texture pack (Dolphin format): used right from this folder, no extra disk space
  - your *Fire Emblem HD Movie Collection* Blu-ray (ISO, BDMV folder, M2TS, MKV, MP4 or ZIP, without copy
    protection): the game's movies are cut out and converted, which needs about 900 MB of extra disk space

**F11** switches between window and fullscreen.

### Keyboard

| Keys | |
|---|---|
| W A S D | cursor |
| X, Space or Return | confirm |
| Z, Backspace or Escape | back |
| Arrow keys | move the map camera (directions in menus) |
| C / E / M | next unit / unit status and help / map menu |
| V / R / Tab | danger zone / rewind / turbo |
| P / Q | conditions, skip / camera mode |
| J L I K | turn and tilt the camera |

Every key and controller button can be changed in the mod menu under **Controls > Button Bindings**.

## What's new compared to the original

Everything is optional and can be switched in the mod menu. A few things are on from the start:
the HD pack made on the first start, mouse control, marked hidden items, always finding buried
treasure, and Hard mode without a Normal clear. With everything off, the game plays like the
original.
Open the mod menu with **F1**, by holding **Select+Start** (Xbox View+Menu, PlayStation
Create/Options), or from **Mod Settings** in the map menu.

- **Rewind** a turn or a single action, with a choice whether the RNG rerolls
- **Speed:** turbo, a separate speed for the enemy phase, faster battle animations, instant text,
  skipping conversations you already read
- **Mouse control** on the map and in menus, **keyboard controls** with your own keys
- **Danger zone** for enemy ranges, next unit, hidden items
- **Camera** on the right stick (turn and tilt), unit status on one button
- **Graphics:** widescreen, higher resolution, MSAA, texture filtering
- **HD textures** (any Dolphin-format pack), **sharper font**, **button icons** for
  Xbox / PlayStation / Switch, **rounder map props**
- **Your own HD movies:** your Blu-ray *Fire Emblem HD Movie Collection* is converted for you, or put WebM
  videos in a mod folder and they replace the cutscenes, picture and sound ([how to](docs/port/HD_MOVIES.md))
- **Battle models on the map** instead of the small map models
- **Game rules:** fixed level-ups, Hard mode without a Normal clear
- **Saves:** import and export Dolphin saves, and bring over your *Path of Radiance* clear data
  (a GameCube save or a save from the Path of Radiance port)
- A crash report window instead of a silent crash

## Where your files go

Saves, settings, mods and crash reports all go to one folder, so updating or deleting the game
never deletes them:

- **Mac:** `~/Library/Application Support/Radiant Dawn`
- **Windows:** `%APPDATA%\Radiant Dawn`
- **Linux:** `~/.local/share/Radiant Dawn`, or a `Radiant Dawn Data` folder next to the AppImage
  if you want it portable (your saves still stay in `~/.local/share/Radiant Dawn`)

## Building it yourself

One script per platform builds the game from this repository. It needs your disc image, a few
developer tools and an internet connection the first time:

| | |
|---|---|
| **Mac** | `tools/macos/build.sh <disc>` makes `dist/Radiant Dawn.app`. |
| **Linux** | `tools/linux/build.sh <disc>`, then `tools/linux/package.sh --appimage` makes `dist/Radiant_Dawn-x86_64.AppImage`. |
| **Windows** | `tools\windows\build.ps1 -Disc <disc> …`, then `tools\windows\package.ps1` makes the folder `dist\Radiant Dawn\`; start `fe10_host.exe`. |

Everything else is in [docs/port/BUILDING.md](docs/port/BUILDING.md): requirements, the build on
each platform, the enhancement mods and HD texture packs. Platform notes:
[docs/port/MAC_APP.md](docs/port/MAC_APP.md), [docs/port/LINUX.md](docs/port/LINUX.md),
[docs/port/WINDOWS.md](docs/port/WINDOWS.md).

A guard (`tools/guard/`, hooks and CI) keeps game files out of the repository.

## Known issues

- Movies play at their original resolution.
- A few rarely used code paths are not fully decompiled yet; if one is hit, the crash window says
  what happened and where the report is.
- Intel Macs and Windows on ARM are not supported.

## Credits

- The [Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp) and
  everything it builds on: decomp-toolkit, dtk-template and objdiff by encounter, and the library
  sources in `lib/` from [doldecomp/ogws](https://github.com/doldecomp/ogws),
  [koopthekoopa/wii-ipl](https://github.com/koopthekoopa/wii-ipl),
  [SMGCommunity/Petari](https://github.com/SMGCommunity/Petari),
  [xbret/xenoblade](https://github.com/xbret/xenoblade),
  [Nikman800/wiiplay-pc](https://github.com/Nikman800/wiiplay-pc) and
  [TeamOrre/xd-decomp](https://github.com/TeamOrre/xd-decomp).
- [Aurora](https://github.com/encounter/aurora) by encounter, with Dawn, SDL3 and Dear ImGui
  (licenses in [tools/macos/THIRD_PARTY.txt](tools/macos/THIRD_PARTY.txt),
  [tools/windows/THIRD_PARTY.txt](tools/windows/THIRD_PARTY.txt) and
  [tools/linux/THIRD_PARTY.txt](tools/linux/THIRD_PARTY.txt)).
- Button icons from Kenney's Input Prompts (CC0).
- The Windows port was contributed by [MisterPxl](https://github.com/MisterPxl)
  ([pull request #1](https://github.com/Cenzo239/fe10dc-port/pull/1)).
- A lot of this was written together with AI coding agents and checked against the real game
  in Dolphin.

## License

Our own code is [CC0 1.0](LICENSE). Files under `lib/` and other code from other projects keep
their original license.
