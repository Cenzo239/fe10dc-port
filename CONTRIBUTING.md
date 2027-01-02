# Contributing

Help is welcome: bug reports, fixes, new features and tests on other computers. Contributions made with AI agents are
welcome too. Most of this project was made with AI coding agents. What counts is quality: a change is well
tested, feels good to play and fits the game.

Matching functions, data and names belong in the
[Radiant Dawn decompilation](https://github.com/Cenzo239/radiant-dawn-decomp), where the game code comes from.

## Reporting a bug

Open an [issue](../../issues) and say:

- your system (Windows, Mac or Linux), your graphics card and the version of the game
- the chapter, what you did and what happened
- whether it also happens with the original look (**F2**) and without your own mods

After a crash, the crash window has a button that fills in the issue for you. Screenshots of the problem are fine. Never
attach your disc image or files from it.

## Ground rules

1. **Use your own copy of the game.** The port needs the US release of *Fire Emblem: Radiant Dawn*, game ID `RFEE01`,
   **revision 1**.
2. **Never commit game data.** That means no disc image, no `main.dol`, no extracted or converted files, no saves, no
   `build/` output, and no textures, sounds or text from the game. Upscaled or edited versions of them don't belong here
   either. Before your first commit, install the guard hooks once per clone:

   ```sh
   sh tools/guard/install.sh
   ```

   The same check runs on every pull request. It doesn't find everything, so look at your files yourself too, and don't
   bypass it with `--no-verify`.
3. **Everything that changes the game is optional.** Anything that changes how it looks or plays gets a switch in the mod
   menu. With everything switched off, the game plays like the original.
4. **Think of all three systems.** Say in the pull request which ones you tested. Nobody expects you to own all of them.

## What makes a good change

It is not enough that something works. Before you open a pull request, ask yourself:

- **Is it well tested?** Play it in the real game, in more than one chapter and also in unusual situations: after loading
  a save, after a rewind, with turbo, with mouse and controller. The rest of the game still works as before.
- **Does it feel good to use?** A player understands it without reading a manual. It looks like a part of the game, has a
  clear name and a short help text in the mod menu, and works with keyboard, mouse and controller. The bigger the
  feature, the more this matters.
- **Does the game need it?** The port should stay lean. A feature has to be worth its place in the menu, and one good
  option is better than five settings. Not every idea gets in, even when it is well made.
- **Is the code clean?** It is easy to read, does only what it has to and doesn't slow the game down.

Code written by an AI agent is held to the same standard. Play it and understand it before you submit it.

## Setup

One script per system builds the game from your disc:

| | |
|---|---|
| **Windows** | `tools\windows\build.ps1 -Disc <disc> …` |
| **Mac** | `tools/macos/build.sh <disc>` |
| **Linux** | `tools/linux/build.sh <disc>` |

Requirements and details are in [docs/port/BUILDING.md](docs/port/BUILDING.md).

A build of your own can use the same folder for saves and settings as the released game. Set the environment variable
`FE10_USER_DIR` to another folder while you test, so your saves are safe.

## Where code goes

- `port/rvl-extra/`: the port itself, such as graphics, sound, input, the mod menu, rewind and saves. Most changes belong
  here
- `src/game/`: the decompiled game code. Put changes for the port inside `#if TARGET_PC`, so the original code stays as
  it is. Check them with `python3 tools/port/ppcheck.py`, which also runs on every pull request
- `src/tu/`: generated from `src/game/`. Don't edit it by hand
- `tools/mods/`: makes the HD pack from the player's disc
- `docs/port/`: how each part works, for example the [mod menu](docs/port/MOD_MENU.md), [mods](docs/port/MODS.md),
  [input](docs/port/INPUT.md) and [rewind](docs/port/REWIND.md). Update the page when you change something it describes

## Pull requests

- Fork the repository, start from the branch `next` and open the pull request against `next`. The next version is
  collected there, while `main` holds the released one.
- Planning a new feature? Open an issue first and describe how it should feel for the player. Then we can agree on it
  before you put work into it.
- Keep pull requests small: one fix or one feature.
- Describe what changes for the player, how you tested it (system, chapter) and which tool or agent you used. Pictures
  before and after help with anything you can see.
- The checks on GitHub only compile the code, because they have no game files. Please play the part you changed.
- Text in the game is in English.
- Use a commit author address you're happy to publish (GitHub's noreply address works).
- Contributions are released under the project's [CC0 1.0](LICENSE) license. Code from other projects keeps its original
  license, so say where it comes from.
