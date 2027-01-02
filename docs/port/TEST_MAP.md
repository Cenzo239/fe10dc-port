# Test Map

A small map for looking at animations: any character in any of its classes, with fitting weapons, against enemies
that do not move and whose fights always end the same way. It is part of the normal game, off the beaten path
because it shows every character who ever joins.

**Start:** mod menu, page **Game Rules**, last row **Test Map**. A window warns about the spoilers and asks; it starts on
No. No character is named before the answer. **Leave:** **Leave Map** in the map menu or **Leave Test Map** on the page Test Map. Closing the
game on the map also works; the next start is the normal game.

Everything comes from the player's own disc: the ground is the south of chapter 1-6 (`bmap0107`, with whatever map mod is
on), the characters, classes and weapons are the game's. The port ships no save, checkpoint or game data for it.

## On the map

| Row of the page "Test Map" | `settings.ini` | |
|---|---|---|
| Character, Class; Choose the character / the class | `testmap.character`, `testmap.class` | 73 characters (everybody who can join, as in `FE10Epilogue.bin`, and the Black Knight), every class from the one they join in. Laguz and herons also as "(transformed)" |
| Fights | `testmap.battles = map \| 3d` | on the map (default) or the 3D battle scene, whatever the animation options of the game and the mod menu say; they are not touched. The choice is kept, like the others of this page |
| Critical hits | `testmap.crit = off \| me \| enemies \| both` | always critical. A miss stays a miss |
| Skills | `testmap.skills = on \| off` | off (default): only what a class needs to be itself (flying, Canto, galdr, transforming, its personal weapon, ...). On: all skills of the character and the class, and those with a chance set in every time, see below |
| Enemies attack | `testmap.attack = on \| off` | Hitter, Misser and Weakling attack in their phase when the unit stands in range. They never move |

Only on this map, while no unit is selected, these controls change the unit. They are the controls of the page Controls, with
whatever keys and buttons the player has given them; nothing about them is saved or changed for the normal game.

| | Control | Controller layout GameCube (default): Xbox, PlayStation | Layout Wii | Keyboard |
|---|---|---|---|---|
| Skills on / off | Next unit | X, Square | RT, R2 (X is the map menu there) | Tab |
| Fights: map / 3D scene | Start / skip | Start, Options | the same | P |
| Previous character | Danger zone; Previous character | LB, L1 | Y, Triangle | V; 5 |
| Next character | Next character | left stick click | the same | 6 |
| Next class | Rewind; Next class | right stick click | LB, L1 | R; 8 |
| Previous class | Previous class | - | - | 7 |

A line at the top says "Skills: On" / "Skills: Off", "Fights: 3D Scene" / "Fights: Map" or the new character and class for 2 seconds. The help bar and the on-screen
buttons name what the buttons do here. With a unit selected, in the forecast (LB: the weapon before), in fights (X: pause) and in
menus the buttons are the normal ones.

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
experience, events, victory or defeat. All enemies carry a weapon, also those who never strike: the game shows a fight with
somebody unarmed on the map, never in the 3D scene. The **Wounded Ally** always has 30 of 80 HP, for staves and galdrar.

**Skills = on:** every roll for a skill of the player's unit succeeds, whatever its level and stats say, on the map and in
the battle scene. The other conditions of the skill stay:

- The blow has to hit; against Dodger no mastery shows. Armor still takes no damage.
- The shields of some laguz (Volug, Kyza, Naesala, Vika) answer only an enemy 2 tiles away, Counter and the others any.
  Cancel works only for the attacker, so the enemy then never strikes back.
- From 2 tiles the game drops the masteries of melee classes: thrown weapons and the sword beam of Ragnell show none.
  Bows and magic keep theirs.
- Miracle, Wrath and Resolve need little HP or a deadly blow. Everybody is healed all the time, so they do not show.
  Guard needs a friend with a bond next to the unit, so it does not either.

Everybody has the mastery skill of the class: beorc in the last one, laguz in both forms, though it shows only transformed. In the
game a laguz learns it from level 30 on; the class record names it (+0xB4): Roar (lions, tigers), Rend (cats), Savage
(wolves), Tear (hawks, ravens), Ire (dragons). The game has none for the herons (Rafiel, Leanne, Reyson).

Adept and Astra of one unit (Zihark) exclude each other in the game: they take turns, Astra in the 1st, 3rd, ... fight after
the character was chosen, Adept in the others. All other skills of a unit show in the same fight. A deadly skill leaves the
enemy 1 HP; a second one in the same fight then shows 0 damage. Sleep, stun and the like end before the next action.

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
| `fn_80052B64` | on the free cursor, Next unit switches the skills, Danger zone takes the previous character, Start switches the fights |
| `fn_8002ED4C` | Dummy, Dodger and Armor: armed, but their weapon never reaches (`fe10_testmap_harmless`) |
| `fn_800282A0`, `fn_8002A780` | hit, damage and critical of the forecast and of each strike |

## Tests

`FE10_TESTMAP=1` with a scratch `FE10_USER_DIR` starts on the map. `FE10_TRACE_TESTMAP=1` lists the characters and classes and
logs who the unit is and every strike. Bot commands (`bot.cpp`): `testmap C K` (character C in its class K), `setting KEY VALUE`.
The player's unit is unit 10, the enemies are 1 to 9 in the order of the table, the ally is 11.
