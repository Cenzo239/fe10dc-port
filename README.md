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
(`.iso`, `.wbfs`, `.rvz`, `.wia`, `.ciso`, `.gcz`) or as an extracted disc folder. On the first
start the game asks for it and then plays straight from it, so leave the file where it is.
If you move it, the game asks again. Other regions and revisions are not supported.

The downloads contain no game data either: the game reads it from your disc files at every start.
Don't share the game files, or mods and local builds made from them.

Not affiliated with Nintendo or Intelligent Systems. *Fire Emblem* is a trademark of Nintendo.

## Getting it

**Easy setup in two steps:**

1. **Download and open the release** for your system from the [Releases](../../releases) page.
2. **Choose your disc image** in the window that opens, optionally set your mod folder, and press
   **Start**.

The game plays straight from your disc image. Nothing gets unpacked.

| Download | Opening it the first time |
|---|---|
| **Mac** (Apple Silicon, tested on macOS 26, older versions untested) | `ferd-macOS-arm64.dmg`: drag *Radiant Dawn* to Applications. The first start is blocked because the app isn't signed by Apple: *System Settings* > *Privacy & Security* > *Open Anyway*. |
| **Windows** (x64) | `ferd-windows-x86_64.zip`: unzip it and run `fe10_host.exe`. On an "unknown publisher" warning: *More info* > *Run anyway*. |
| **Linux** (x86-64, Vulkan, Ubuntu 24.04 or newer) | `ferd-linux-x86_64.AppImage`: `chmod +x`, then start it. |

To build it yourself instead, see [below](#building-it-yourself).

The game also works with **RecompLauncher** and **Quiver**. Started from one of them, it keeps its saves, settings and mods
in the launcher's folder, and the launcher installs the updates ([details](docs/port/LAUNCHERS.md)).

### Optional extras

Neither is needed to play, and both can be changed later in the mod menu.

- **HD pack**, made on the first start (**Skip** starts the game right away): battle models on the map, so your
  units appear in full battle detail right on the map, plus sharp fonts, button icons and rounder
  map props. Made only once: this can take up to 5 minutes on slower computers. It needs 300 to 500 MB of disk space.
- **Mod folder**, chosen in the same window: a folder with your HD texture pack (Dolphin format) or your
  *Fire Emblem HD Movie Collection* Blu-ray ([formats](docs/port/HD_MOVIES.md#from-the-blu-ray),
  without copy protection). The movies need about 900 MB of extra disk space.

### Keyboard and mouse

| Input | |
|---|---|
| W A S D, or the mouse at the edge of the window | move the map camera (WASD: directions in menus) |
| Arrow keys, or the mouse | cursor |
| Mouse wheel | zoom; scrolls in lists |
| Middle mouse button | hold and move: drag the map; click: unit status |
| Left click, Space or Return | confirm |
| Right click, Escape or Backspace | back |
| Q / E, Page Up / Page Down | turn / tilt the camera |
| Tab / C / M | next unit / unit status and help / map menu |
| V / R / F | danger zone / rewind / turbo |
| F5 / F9 | save a checkpoint / load the newest (when checkpoints are on) |
| P / Z | conditions, skip / camera distance |
| F11 | window / fullscreen |

### Controller

The game runs as if you held a GameCube controller, which leaves a few buttons of today's controllers free
for the port's own controls.

| Xbox | PlayStation | |
|---|---|---|
| Left stick, D-pad | the same | cursor |
| A / B | Cross / Circle | confirm / back |
| X | Square | next unit; in battle: pause |
| Y | Triangle | unit status and help |
| RB | R1 | map menu |
| LT | L2 | camera distance |
| Right stick | Right stick | turn and tilt the camera |
| Menu | Options | conditions, skip |
| View (Select) | Create / Share | **mod menu** |
| LB / RT / R3 | L1 / R2 / R3 | danger zone / turbo / rewind |

In the battle forecast LB and RB (L1 and R1) change the weapon. Nintendo controllers work the same by their
labels. **Controls > Controller layout** brings back the Wii Remote's layout; if you had changed controller
buttons before, you keep it, with your buttons.

If you prefer the arrow keys for the camera and WASD for the cursor, switch **Controls > Camera keys (map)**.
Every key and controller button can be changed in the mod menu under **Controls > Keys and buttons**.

## What's new compared to the original

Everything is optional and can be switched in the mod menu. A few things are on from the start:
the HD pack made on the first start, direct movement, the weapon change in the battle forecast, mouse
control, 4x MSAA, unit portraits in the base menus, marked hidden items, always finding buried treasure,
and Hard mode without a Normal clear. With everything off,
the game plays like the original.

Open the mod menu with **F1**, **Select** (Xbox View, PlayStation Create/Share), or from **Mod Settings** in the map menu.

- **Checkpoints**: save at any moment of your turn and load it again later, even after closing the game; export and import as files
- **Rewind** a turn or a single action, with a choice whether the RNG rerolls
- **Restart** the chapter from the map menu: from its start, the base or the preparations
- **Direct movement**: the selected unit walks where you point the stick, no cursor needed
- **Battle forecast**: change the weapon and see how many uses it has left
- **Speed:** turbo, a separate speed for the enemy phase, faster battle animations (hold Confirm), pause in battle, instant text
- **Mouse control** on the map and in menus: zoom, commands beside the unit, attack by clicking an enemy, buttons on the map; **keyboard controls** with your own keys
- **Danger zone** for enemy ranges, next unit, hidden items, stat help with the unit's own numbers
- **Camera** on the right stick (turn and tilt), unit status on one button
- **Graphics:** widescreen, higher resolution, MSAA, texture filtering, CRT filter, black instead of ornamental side borders (for OLED screens)
- **HD textures** (any Dolphin-format pack), **sharp fonts and lettering**, **button icons** for
  Xbox / PlayStation / Switch, **rounder map props**
- **HD movies** from your own Blu-ray or your own WebM files, with English subtitles
  ([how to](docs/port/HD_MOVIES.md))
- **Battle models on the map** instead of the small map models, with real shadows and light
- **Game rules:** average or maximum level-ups, Hard mode without a Normal clear
- **Saves:** import and export Dolphin saves, and bring over your *Path of Radiance* clear data
  (a GameCube save or a save from the Path of Radiance port)
- **Updates** from the mod menu: looks for a new version when you ask it to (or at every start, if
  you switch that on), installs it and restarts
- A crash report window instead of a silent crash, with a button that fills in a GitHub issue for you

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

- A few rarely used code paths are not fully decompiled yet; if one is hit, the crash window says
  what happened and lets you report it on GitHub.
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
- [KronoFox](https://github.com/KronoFox): the mouse and keyboard controls (zoom, scrolling at the edges, dragging the map, unit commands beside the unit, attack by click, buttons on the map), the button icons, faster battles and the pause, the help with the unit's own numbers, the separate danger zone layer, the CRT filter and "Unlock extras", first made for
  the [Path of Radiance port](https://github.com/Cenzo239/fe9-port).
- ATMachine/Forerunner, [Four Riders](https://github.com/ATMachine1/Four-Riders): "Direct movement" and "Weapon in the forecast" follow that mod, with permission.
- EagleEye: the quality-of-life patches behind "Biorhythm bonus".
- [Aurora](https://github.com/encounter/aurora) by encounter, with Dawn, SDL3 and Dear ImGui,
  and FFmpeg, libvpx and Opus for the HD movies (licenses in [tools/macos/THIRD_PARTY.txt](tools/macos/THIRD_PARTY.txt),
  [tools/windows/THIRD_PARTY.txt](tools/windows/THIRD_PARTY.txt) and
  [tools/linux/THIRD_PARTY.txt](tools/linux/THIRD_PARTY.txt)).
- Button icons: Xbox, PlayStation and the keys drawn for these ports (CC0), Switch from Kenney's Input Prompts (CC0).
- The Windows port was contributed by [MisterPxl](https://github.com/MisterPxl)
  ([pull request #1](https://github.com/Cenzo239/fe10dc-port/pull/1)).
- A lot of this was written together with AI coding agents and checked against the real game
  in Dolphin.

## License

Our own code is [CC0 1.0](LICENSE). Files under `lib/` and other code from other projects keep
their original license.
