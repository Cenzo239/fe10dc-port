# Fire Emblem: Radiant Dawn – native port

Radiant Dawn, running natively on Mac, Linux and Windows. No emulator: the game code comes from
the [Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp) and is compiled
into a regular program, with modern graphics, sound and controller support.

It's the sister project of the Path of Radiance port
([fe9-port](https://github.com/Cenzo239/fe9-port)). The game has been played through from the
prologue to the ending on it.

## You need your own copy

There is **no game data** in this repository. You need your own Wii disc of *Fire Emblem:
Radiant Dawn* (US version, `RFEE01`, revision 1) as a `.wbfs`, `.iso` or `.rvz` image or as an
extracted disc folder. On the first start the game asks for it and unpacks it once into its own
folder. Other regions and revisions are not supported.

A build makes data tables from your own disc, so keep what you build to yourself and don't share
it, the game files or mods made from them.

Not affiliated with Nintendo or Intelligent Systems. *Fire Emblem* is a trademark of Nintendo.

## Getting it

There are no ready-made downloads yet: you build the game from this repository with one script.
It needs your disc image, a few developer tools and an internet connection the first time.

| | |
|---|---|
| **Mac** (Apple Silicon) | `tools/macos/build.sh <disc>` makes `dist/Radiant Dawn.app`. Drag it to Applications. |
| **Linux** (x86-64) | `tools/linux/build.sh <disc>`, then `tools/linux/package.sh --appimage` makes `dist/Radiant_Dawn-x86_64.AppImage`. |
| **Windows** (x64) | `tools\windows\build.ps1 -Disc <disc> …`, then `tools\windows\package.ps1` makes the folder `dist\Radiant Dawn\`; start `fe10_host.exe`. |

The tools each platform needs and every step in detail are in
[docs/port/BUILDING.md](docs/port/BUILDING.md).

On the first start you pick your disc. After that you can build the extras that come from your
own disc (sharper font, controller button icons, rounder map props, battle models on the map) and
point the game to an HD texture pack if you have one. **F11** switches between window and
fullscreen.

## What's new compared to the original

Everything is optional and off by default; with it all off, the game plays like the original.
Open the mod menu with **F1**, by holding **Select+Start** (Xbox View+Menu, PlayStation
Create/Options), or from **Mod Settings** in the map menu.

- **Rewind** a turn or a single action, with a choice whether the RNG rerolls
- **Speed:** turbo, a separate speed for the enemy phase, faster battle animations, instant text,
  skipping conversations you already read
- **Mouse control** on the map and in menus
- **Danger zone** for enemy ranges, next unit, hidden items
- **Camera** on the right stick (turn and tilt), unit status on one button
- **Graphics:** widescreen, higher resolution, MSAA, texture filtering
- **HD textures** (any Dolphin-format pack), **sharper font**, **button icons** for
  Xbox / PlayStation / Switch, **rounder map props**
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

Everything is in [docs/port/BUILDING.md](docs/port/BUILDING.md): requirements, the build on
each platform, the enhancement mods and HD texture packs. Platform notes:
[docs/port/MAC_APP.md](docs/port/MAC_APP.md), [docs/port/LINUX.md](docs/port/LINUX.md),
[docs/port/WINDOWS.md](docs/port/WINDOWS.md).

A guard (`tools/guard/`, hooks and CI) keeps game files out of the repository.

## Known issues

- Mac: closing the window while a map is running can crash on exit (the game state is fine).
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
