# Started by a game launcher

RecompLauncher and Quiver install the game from the releases on GitHub and start it. Both read
`recomplauncher.json` (`port/recomplauncher.json`) at the top of the download: which disc is needed, which
program starts the game, which settings the launcher shows, what it backs up. Since 0.7.1. The Path of
Radiance port does it the same way.

## What is different in the game

Only when a launcher starts it. `port/rvl-extra/launcher.cpp` reads the signs, `fe10_launched()` tells the rest.

| sign | meaning |
|---|---|
| `RECOMPLAUNCHER=1` | a launcher started the game and keeps it up to date |
| `RECOMPLAUNCHER_DATA=DIR` or `--data=DIR` | the folder for everything the game writes (becomes `FE10_USER_DIR`) |
| `RECOMPLAUNCHER_VERSION` | only RecompLauncher sets it: the menu names it, otherwise it names both |
| `--game=PATH` | the disc, also without a launcher. Not `FE10_DISC`, which stands for an automated run without pages |

The arguments are needed beside the environment: Quiver starts a Mac app through `open`, which hands on no
environment.

- Saves, save backups, checkpoints, settings, mods, logs and shader caches are all in the launcher's folder.
  Without a launcher the saves never lie beside the program, not even in portable mode.
- The disc of the launcher is checked and taken over at every start. When it does not fit (revision 0, a file
  that is gone), the game goes on with the one it knows, else its first page says why and asks.
- The first start shows the page of the setup once, with the disc already found: the mod folder is chosen
  there, and **Start** builds the HD pack. Nothing is downloaded.
- No update check, download or swap of the game (`update.cpp`). The page *Updates* says that the launcher does it.
- *Saves*, *Import Older Saves*: takes over the saves of the game as it was played without a launcher. Only
  there when such saves exist; it only reads them, and the saves in the launcher's folder are backed up first.

A start without these signs is as before.

## Packages

| system | file for the launcher | place of recomplauncher.json |
|---|---|---|
| Windows | `ferd-windows-x86_64.zip` | `Radiant Dawn`, next to `fe10_host.exe` |
| Linux | `ferd-linux-x86_64.AppImage`, started unpacked | top of the AppImage |
| Mac | `ferd-macOS-arm64.zip` | next to the app |

The Mac's `.zip` is extra: the update in the game goes on using the `.dmg`, which does not hold the file.

On Linux both launchers unpack the AppImage and start `AppRun` without `APPIMAGE`. `AppRun` takes its own folder
as `APPDIR` and drops an `APPIMAGE` that belongs to another AppImage.

## Handing the game in

- **Quiver** asks for the disc of `recomplauncher.json` only when the file has a `prepare` step or `games`, and
  this one has neither. Without more it starts the game with `--data` alone and the game's own page asks. So the
  entry in Quiver's catalog needs the disc under `setupFiles`, linked with `"portInput": "game"`, with the endings
  `wbfs`, `iso`, `rvz`, `wia`, `ciso`, `gcz`. Then Quiver asks before the first start.
- **RecompLauncher** asks for the disc by itself.

## When something changes

- Settings in `recomplauncher.json` use the keys and values of `settings.ini` (`section/key`). A key or value that
  changes in the game has to change there too.
- The label of the disc names every ending with its dot: RecompLauncher refuses a compressed disc whose ending is
  not in the label.
- `settings.ini` is not under `saves`: it holds paths and the state of the first start, wrong on another computer.
- Check the file against https://recomplauncher.com/schema/recomplauncher.json.
