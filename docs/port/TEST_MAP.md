# Test Map

A small map for looking at animations: any character in any of its classes, with fitting weapons, against enemies
that do not move and whose fights always end the same way. It is part of the normal game, off the beaten path
because it shows every character who ever joins.

**Start:** mod menu, page **Game Rules**, last row **Test Map**. A window warns about the spoilers and asks; it starts on
No. No character is named before the answer. **Leave:** the map menu or the page Test Map, **Leave Test Map**. Closing the
game on the map also works; the next start is the normal game.

Everything comes from the player's own disc: the ground is the south of chapter 1-6 (`bmap0107`, with whatever map mod is
on), the characters, classes and weapons are the game's. The port ships no save, checkpoint or game data for it.

## On the map

| Row of the page "Test Map" | `settings.ini` | |
|---|---|---|
| Character, Class; Choose the character / the class | `testmap.character`, `testmap.class` | 72 characters, every class from the one they join in. Laguz and herons also as "(transformed)" |
| Fights | `testmap.battles = map \| 3d` | on the map (default) or the battle scene |
| Critical hits | `testmap.crit = off \| me \| enemies \| both` | always critical. A miss stays a miss |
| Skills | `testmap.skills = on \| off` | off (default): only what a class needs to be itself (flying, Canto, galdr, transforming, its personal weapon, ...) |
| Enemies attack | `testmap.attack = on \| off` | Hitter, Misser and Weakling attack in their phase when the unit stands in range. They never move |

Keys (page Controls, rebindable, only on this map while no unit is selected): **5 / 6** previous / next character, **7 / 8**
previous / next class. Controller: **left stick click** next character, the Rewind button next class.

| Enemy | You hit | It strikes back |
|---|---|---|
| Dummy | for 8 | never |
| Dodger | never | never |
| Armor | for 0 | never |
| Hitter 1, 2 | for 8 | hits for 8 |
| Misser 1, 2 | for 8 | always misses |
| Weakling 1, 2 | for 8 | hits for 0 |

1 and 2 are the range of the enemy's weapon. Results do not depend on stats, luck or ground. Before every action of the player
everybody is healed, weapons are like new, the unit can act again and a laguz gauge is full. Nobody dies, there are no
experience, events, victory or defeat. The **Wounded Ally** always has 30 of 80 HP, for staves and galdrar.

Weapons: for each weapon type of the class one for 1 range and one for 2 (bows: iron bow and, if the class can, a crossbow),
staves for those who use them, first the personal weapon. All weapon ranks are at the top. Laguz have their natural weapon.

## How it works

`port/rvl-extra/testmap.cpp` (core), `testmap_ui.cpp` (page and windows), `fe10/testmap.h`.

The test map is **a run of its own of the program**. `fe10_testmap_enter` sets `FE10_TESTMAP=1` and restarts it
(`fe10_restart_game`). That run has its own folder for saves, checkpoints, read text and everything else that is the player's
progress: `radiant-dawn-test-map-<pid>` in the system's folder for temporary files (the next test map deletes the folders of
runs that are gone). `fe10_user_dir()` and `FE10_NAND_DIR` point there; `fe10_shared_dir()` is still the real folder, for
`settings.ini`, mods and crash reports. So nothing on the map can reach a save file; only `settings.ini` changes. Rewind,
checkpoints, Restart, iCloud, the update check, Battle Save and the save pages of the menu are off there. Leaving takes the
variables away and restarts again.

Hooks in the game, all without effect elsewhere:

| Function | |
|---|---|
| `fn_800CD920` | "the game was reset": no logos and no opening movie |
| `fn_800CD9AC` | the title process goes straight to the map, like a resumed battle save |
| `fn_80044588` | our units instead of the saved ones |
| `fn_80092A00` | an empty event script |
| `fn_80053490` | the player phase does not end by itself |
| `fn_801243F4` | maximum HP 80 for everybody |
| `fn_800282A0`, `fn_8002A780` | hit, damage and critical of the forecast and of each strike |

## Tests

`FE10_TESTMAP=1` with a scratch `FE10_USER_DIR` starts on the map. `FE10_TRACE_TESTMAP=1` lists the characters and classes and
logs who the unit is and every strike. Bot commands (`bot.cpp`): `testmap C K` (character C in its class K), `setting KEY VALUE`.
The player's unit is unit 10, the enemies are 1 to 9 in the order of the table, the ally is 11.
