# Play test for the native port

`playtest.py` starts `build/port-gfx/fe10_host`, plays scripted Wii Remote input
(`FE10_AUTOPRESS`), captures frames through Aurora's readback (`FE10_SHOT`) and compares them
with reference screenshots. No game code or port code is involved beyond those two existing
environment hooks in `port/rvl-extra/gx_aurora.cpp`. Pure Python 3, no packages.

    tools/port/playtest/playtest.py                 # all scenarios: PASS/FAIL, exit code 0/1
    tools/port/playtest/playtest.py new_game        # one scenario
    tools/port/playtest/playtest.py --update        # accept the current build's images
    tools/port/playtest/playtest.py --explore 100 --until 7000 new_game
                                                    # every 100th frame as a contact sheet

A run of `new_game` takes about 90 s (the game runs at its normal speed). `--update` plays the
scenario three times (`--runs`). `--fast` runs the game in fast forward without a window
(`FE10_FAST=1 FE10_OFFSCREEN=1`, docs/port/P4_GFX.md "Fast forward"): the same frames reach
the same scenes, about 5 to 9 times faster. `--render-every N` (with `--fast`) draws only every
Nth frame (`FE10_RENDER_EVERY`, docs/port/P4_GFX.md "Render skipping"); capture frames are always
drawn, the game itself still runs every frame.

Each run gets a user folder of its own (`build/playtest/user`: no `settings.ini`, so all
settings are defaults, and `mods/` with symlinks to the HD texture pack and the sharp font from
`~/Library/Application Support/fe10_host/mods`). The references are taken with these two mods
loaded (2026-11-19). `--mods a,b` picks other packs, `--mods ''` uses the normal user folder.

## Where things go

| what | where |
|---|---|
| scenarios | `tools/port/playtest/scenarios/*.scn` (in git) |
| reference images | `<parent of the checkout>/private/playtest_refs/<scenario>/<shot>.ppm` (+ `.mask.pgm`), **outside git**; `--refs dir` or `FE10_PLAYTEST_REFS` |
| results | `build/playtest/<scenario>/`: `report.html` (reference / this run / red difference), `shots/`, `game.log`, its own `nand/` |

Game screenshots must never be committed, which is why the references live in `private/`.
Each run uses a fresh NAND directory inside its result folder, so it neither needs nor touches
the save data in `~/Library/Application Support/fe10_host/nand`. While the game runs, the
upscaler's `upscale/work/gpu_duty.txt` is set to 0 and restored afterwards (`--gpu-duty ''`
leaves it alone). Only the runner's own child process is ever stopped.

## Scenario files

    press FRAME BUTTON[+BUTTON] [READS]   hold for READS KPAD reads (default 10), trigger once
    shot  FRAME NAME [MAXBAD]             capture frame FRAME, compare with the reference NAME
    end   FRAME                           keep running until FRAME (crash check only)
    nand  NAME                            start from the save template NAME (see below)
    resume                                presses: movie, title, Resume Chapter, battle save

Buttons: `A B 1 2 PLUS MINUS HOME UP DOWN LEFT RIGHT` or a hex mask. The game expects the
remote held sideways: `2` = confirm, `1` = cancel; the d-pad names are the raw KPAD bits.
Frames are the port's frame counter (`gFrameNo` in gx_aurora.cpp, the one `FE10_SHOT` and
`FE10_AUTOPRESS` use). With a fresh NAND the port is
deterministic per frame number, so the same input gives the same image every run; shots need
at least 10 frames between them (one readback in flight at a time).

## Start from a save

Replaying the prologue to reach the first player phase takes ~24,500 frames. A save template
skips that: `nand prologue_pp1` + `resume` puts the scenario on the prologue map, turn 1,
start of the player phase, at frame ~2700 (a 4 s run with `--fast`). See
`scenarios/prologue_pp1.scn`; `--nand NAME` sets the template for any scenario.

Templates live outside git (save files are game data and are never committed): one folder per
save under `--saves` (default `<parent of the checkout>/private/saves`, or `$FE10_SAVES`) with
`FE10_US.dat` and `banner.bin`. The port copies them into the run's fresh NAND folder
(`FE10_NAND_TEMPLATE`, see docs/port/SAVE.md), so the template itself never changes.

`prologue_pp1` was made by the port: New Game (Normal), the prologue with press6.txt up to the
last tutorial text (frame 24380), then map menu -> Battle Save -> Yes at frame ~25400.
To make another one, play to the wanted point, use Battle Save, and copy the two files from the
run's NAND folder (`<nand>/title/00010000/52464545/data/`) into a new template folder.

For plain autopress runs (no playtest.py): set `FE10_NAND_DIR` to a scratch folder,
`FE10_NAND_TEMPLATE` to the template folder and start `FE10_AUTOPRESS` with
`830:0x10:5,1230:0x10:5,1600:0x100:5,2000:0x100:5` (the same four presses as `resume`).

## How the comparison works

Both images are box-filtered to 1/4 size (`--scale`), then a pixel counts as changed when a
channel differs by more than 24 (`--tol`). A shot passes when at most 0.2 % of its pixels
changed (`--maxbad`, or a per-shot value after the name). A different image size fails.

Some animations are not locked to the frame counter (the spinning emblem next to the menu
cursor, the arrows on the difficulty screen). `--update` therefore runs the scenario three
times and stores the pixels that varied between the runs as the shot's mask; masked pixels
are ignored (blue in the report's difference image). `--no-mask` compares everything.

## Extending a scenario as the port gets further

1. Add the next presses to the `.scn` file and run with `--explore 100 --until <frame>`; the
   contact sheet `build/playtest/<scenario>/sheet.png` shows which frame shows which screen
   (8 per row, first image = frame 100).
2. Add `shot` lines for frames well inside a stable screen (not during a fade).
3. Run `--update`, look at `report.html` / the images in `private/playtest_refs`, done.

When a change is meant to alter an image (better rendering, a fix), re-run `--update` for that
scenario after checking the report. A crash before the last shot fails the run and prints the
crash handler's backtrace from `game.log`.
