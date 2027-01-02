<h1 align="center">Fire Emblem: Radiant Dawn – native port</h1>
<p align="center">A native port of <i>Fire Emblem: Radiant Dawn</i> for Windows, Mac and Linux.<br>
<b>Playable from start to finish.</b> No emulator needed.</p>

## Easy to set up

[Download](#download) the game, start it, and two steps later you are playing:

1. **Choose your disc.** Your own copy of the game, as a disc image.
2. **Press Start.** If you have an HD texture pack or the HD movies, choose their folder first.

**Done.** The game makes its HD pack from your disc once, which takes up to 5 minutes on slower computers. **Skip**
starts right away. Everything can be changed later in the mod menu (**F1**).

## Download

Get the newest version from the [Releases](../../releases/latest) page:

| | File | Start it |
|---|---|---|
| **Windows** (x64) | `ferd-windows-x86_64.zip` | Unpack it, start `fe10_host.exe` |
| **Mac** (Apple Silicon, macOS 26 or later) | `ferd-macOS-arm64.dmg` | Drag the app to Applications, open it |
| **Linux** (x86-64, Vulkan, Ubuntu 24.04 or newer) | `ferd-linux-x86_64.AppImage` | Make it executable, start it |

The first start may show a warning, because the game isn't signed:

- **Windows:** *More info* > *Run anyway*
- **Mac:** *System Settings* > *Privacy & Security* > *Open Anyway*

Later versions install from inside the game: mod menu > **Updates**. Saves, settings and mods stay.

The game also works with **Quiver**.

[![Install With Decomp Buddy](https://decompbuddy.com/install-button.svg)](https://decompbuddy.com/games/fire-emblem-radiant-dawn-wii?install)

## What you need

Your own Wii disc of *Fire Emblem: Radiant Dawn*, **US version, revision 1** (`RFEE01`), as `.iso`, `.wbfs`, `.rvz`,
`.wia`, `.ciso`, `.gcz` or as an extracted folder. The game reads from it at every start, so keep it where it is. If you
move it, the game asks again. Other regions and revisions are not supported.

There is **no game data** in this repository or in the downloads. Don't share the game files, or mods and local builds
made from them.

**Slow on an older PC or with integrated graphics?** Try turning off **Unit shadows** or **Anti-aliasing** (MSAA, needs
a restart) in the mod menu under Graphics.

## Highlights

- **Battle models on the map:** your units appear in full battle detail right on the map, with real shadows and light.
  They are the game's own models, made from your disc
- **Widescreen**, high resolution, sharp text
- **Rewind** a turn or a single action, and **checkpoints** to save at any moment of your turn.
  Both are optional: off at first, switched on and off in the mod menu
- **Mouse and keyboard** like a strategy game, or any **controller** with matching button icons
- **Turbo**, faster battles and enemy phases
- **HD movies** from your own Blu-ray, with English subtitles
- **Your own mods:** texture packs in Dolphin format. **F2** switches to the original look and back

With everything switched off, the game plays like the original.

| | Keyboard | Controller |
|---|---|---|
| **Mod menu** | F1 | Select (Xbox View, PlayStation Create/Share) |
| **Turbo** | F | RT / R2 (right trigger) |
| **Fullscreen or window** | F11 | |

<details>
<summary><b>All features</b></summary>

Almost everything can be switched in the mod menu, which also opens from **Mod Settings** in the map menu. On from the
start are widescreen, the HD pack made on the first start, mouse control, direct movement, the weapon choice in the
battle forecast, 4x MSAA, unit portraits in the base menus, marked hidden items, always finding buried treasure, Hard
mode without a Normal clear and Restart after a Game Over.

**Playing**

- **Rewind** a turn or a single action, with a choice whether the random numbers reroll. Off at first, switched on and
  off in the mod menu (Rewind and Checkpoints)
- **Checkpoints:** save at any moment of your turn and load it again later, even after closing the game, with export
  and import. F5 saves, F9 loads the newest. Off at first, switched on and off on the same page
- **Restart** a chapter from its start, the base or the preparations, also after a Game Over
- **Speed:** turbo, a separate speed for the enemy phase, faster battle animations (hold Confirm), pause in battle,
  instant text
- **Weapon choice in the battle forecast:** change the weapon there and see how many uses it has left
- **Danger zone** for enemy ranges
- **Hidden items** are marked on the map, and buried treasure is always found. Both can be switched off
- **Level-ups:** random as in the original, average or maximum
- **Hard mode** without a Normal clear. **Unlock everything** opens the extras too (off at first)

**Controls**

- **Mouse and keyboard:** the wheel zooms, the edges of the window and WASD move the map, the middle button drags it,
  Q and E turn it. Left click confirms, right click goes back. Every key can be changed in the mod menu (Controls)
- **Mouse on the map:** click a unit and its commands open beside it. Click an enemy to attack. Buttons on the map do
  the rest, such as End Turn, status, next unit, map menu and danger zone
- **Direct movement:** the selected unit walks where you point the stick, no cursor needed
- **Camera** on the right stick (turn and tilt), unit status on one button

**Information**

- **Help that says what a stat does:** the stat help on the status screen uses the unit's own numbers
- **Portraits** of the units in the base menus

**Graphics**

- Higher resolution, MSAA, texture filtering, widescreen, CRT filter (flat monitor or curved TV), black instead of
  ornamental side borders (for OLED screens)
- **Textures:** made from your disc, your own mods (any Dolphin-format pack for this game) or the original, for
  everything at once or for each part
- **Sharp fonts and lettering**
- **Button icons** for Xbox, PlayStation and Switch
- **Rounder map props**
- **HD movies** from your own Blu-ray or your own WebM files ([how to](docs/port/HD_MOVIES.md))

**Files**

- **Saves:** import and export Dolphin saves, and bring over your *Path of Radiance* clear data (a GameCube save or a
  save from the Path of Radiance port)
- **Updates:** the game looks for a new version when you ask it to, or at every start if you switch that on
- **Crash reports:** a window instead of a silent crash, with a button that fills in a GitHub issue for you

</details>

<details>
<summary><b>All keys and buttons</b></summary>

**Keyboard and mouse**

| Input | |
|---|---|
| W A S D, or the mouse at the edge of the window | move the map camera (WASD: directions in menus) |
| Arrow keys, or the mouse | cursor |
| Mouse wheel | zoom; scrolls in lists |
| Middle mouse button | hold and move: drag the map; click: unit status |
| Left click, Space or Return | confirm |
| Right click, Escape or Backspace | back |
| Q / E, Page Up / Page Down | turn the camera, all the way round / tilt it |
| Tab / C / M | next unit / unit status and help / map menu |
| V / R / F | danger zone / rewind / turbo |
| F5 / F9 | save a checkpoint / load the newest (when checkpoints are on) |
| P / Z | conditions, skip / camera distance |
| F11 | window / fullscreen |

**Controller**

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
| Right stick | Right stick | turn the camera, all the way round, and tilt it |
| Menu | Options | conditions, skip |
| View (Select) | Create / Share | **mod menu** |
| LB / RT / R3 | L1 / R2 / R3 | danger zone / turbo / rewind |

In the battle forecast LB and RB (L1 and R1) change the weapon. Nintendo controllers work the same by their
labels. **Controls > Controller layout** brings back the Wii Remote's layout; if you had changed controller
buttons before, you keep it, with your buttons.

If you prefer the arrow keys for the camera and WASD for the cursor, switch **Controls > Camera keys (map)**.
Every key and controller button can be changed in the mod menu under **Controls > Keys and buttons**.

</details>

<details>
<summary><b>More about the extras</b></summary>

Neither is needed to play, and both can be changed later in the mod menu.

| Extra | Space | |
|---|---|---|
| **HD pack** | 300 to 500 MB | Battle models on the map, sharp fonts, button icons and rounder map props. Made from your disc on the first start, only once |
| **Mod folder** | about 900 MB more for the movies | A folder with your HD texture pack (Dolphin format) or your *Fire Emblem HD Movie Collection* Blu-ray ([formats](docs/port/HD_MOVIES.md#from-the-blu-ray), without copy protection) |

</details>

<details>
<summary><b>Where your files are</b></summary>

Saves, settings, mods and crash reports are all in one folder, so updating or deleting the game never deletes them:

- **Windows:** `%APPDATA%\Radiant Dawn`
- **Mac:** `~/Library/Application Support/Radiant Dawn`
- **Linux:** `~/.local/share/Radiant Dawn`, or a `Radiant Dawn Data` folder next to the AppImage if you want it
  portable (your saves still stay in `~/.local/share/Radiant Dawn`)

Started from Quiver, the game keeps everything in the launcher's folder, and the launcher installs the updates.

</details>

<details>
<summary><b>Building it yourself</b></summary>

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

</details>

<details>
<summary><b>Known issues</b></summary>

- A few rarely used code paths are not fully decompiled yet; if one is hit, the crash window says
  what happened and lets you report it on GitHub.
- Intel Macs and Windows on ARM are not supported.

</details>

## Contributing

Bug reports, fixes and new features are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

The game code comes from the [Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp).
The sister project is the Path of Radiance port,
[radiant-path-the-mad-king](https://github.com/Cenzo239/radiant-path-the-mad-king).

- The decompilation and everything it builds on: decomp-toolkit, dtk-template and objdiff by encounter, and the library
  sources in `lib/` from [doldecomp/ogws](https://github.com/doldecomp/ogws),
  [koopthekoopa/wii-ipl](https://github.com/koopthekoopa/wii-ipl),
  [SMGCommunity/Petari](https://github.com/SMGCommunity/Petari),
  [xbret/xenoblade](https://github.com/xbret/xenoblade),
  [Nikman800/wiiplay-pc](https://github.com/Nikman800/wiiplay-pc) and
  [TeamOrre/xd-decomp](https://github.com/TeamOrre/xd-decomp).
- [KronoFox](https://github.com/KronoFox): the mouse and keyboard controls (zoom, scrolling at the edges, dragging the map, unit commands beside the unit, attack by click, buttons on the map), the button icons, faster battles and the pause, the help with the unit's own numbers, the separate danger zone layer, the CRT filter and "Unlock everything", first made for
  the [Path of Radiance port](https://github.com/Cenzo239/radiant-path-the-mad-king).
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

Not affiliated with Nintendo or Intelligent Systems. *Fire Emblem* is a trademark of Nintendo.
