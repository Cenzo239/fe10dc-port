# Path of Radiance clear data (GameCube memory card)

When a new game starts, the Wii game looks for Path of Radiance's save on a GameCube memory card in
slot A. If the save holds clear data, it asks "Load Fire Emblem: Path of Radiance clear data from the
GameCube Memory Card?", lists the clear data, and copies the chosen file's units into the new game
(stronger allies, Path of Radiance supports in the library). Everything after the card read is the
game's own code.

## Use

**A finished save of the Path of Radiance port needs no import:** a New Game finds it and asks. The port's
save is only read. It is looked for in

| | folder |
|---|---|
| Windows | `%APPDATA%\Path of Radiance\card_a`, then `%APPDATA%\FE9Port\card_a` |
| Linux | `$XDG_DATA_HOME/Path of Radiance/card_a` (default `~/.local/share`), then `FE9Port/card_a` |
| Mac | `~/Library/Application Support/FE9Port/card_a`, then `Fire Emblem Path of Radiance/card_a` |

(`fe9_save_dir` / `profileDir` in the Path of Radiance port's `app_mac.cpp`.)

Game launchers (RecompLauncher, Quiver) give each game a folder of its own, and the port's save is then in
`<game folder>/recompdata/card_a`, whatever the game folder is called. These are searched too, only reading, on a
thread at the start and at most every 30 seconds while a menu asks for the card:

* the folders beside our own, when a launcher started this game too (`RECOMPLAUNCHER_DATA`);
* RecompLauncher's usual library (`%SystemDrive%\Recomp Library`, `~/Games/Recomp Library`) and, from its
  `com.recomplauncher.app/library.json`, `library_dir`, `library_dirs` and the `path` of each game;
* Quiver's `com.quiverlauncher.app/apps` or the folder in its `apps-folder.json`, also one folder deeper (it can sort
  games by console), and the `dir` of each game in `installs.json`.

(Both data folders: `%APPDATA%`, `~/Library/Application Support`, `$XDG_DATA_HOME`, `~/.local/share`, and that of
RecompLauncher's Flatpak.) At most 5000 folder entries are looked at, never a whole drive. Not found: a portable copy
of a launcher, unless it started this game too, and, from inside RecompLauncher's Flatpak, a save outside the folders
that the Flatpak may read. Of several finished saves the one saved last is used (the time in the `.gci` header).

Other saves, mod menu, page **Saves**, "Path of Radiance save...":

* **Import Path of Radiance Save...**: a `.gci` file (Dolphin's Memory Card Manager export, a file
  from Dolphin's GCI folder `GC/USA/Card A`, or the Path of Radiance port's `card_a` folder) or a
  memory card image (`.raw`, e.g. Dolphin's `GC/MemoryCardA.USA.raw`); `.gcs` (GameShark) works too.
* **Import from Path of Radiance port / Dolphin memory card A**: shown when such a save is found on
  this computer (the port's only when it is not offered by itself).
* **Remove Save / Do Not Offer It**: new games start without Path of Radiance data (no card), also when the
  port's save is there (`por_save/off`). **Offer Found Save** or an import takes that back.

An imported save with clear data goes before the port's.

The save is copied to `<user folder>/por_save/01-GFEE-FIREEMBLEM8J.gci`; that file is the card.
A save without clear data (no finished game) is read but the game does not ask (as on the Wii).

## Implementation

* `port/rvl-extra/card_host.cpp`: the CARD functions the game calls (probe, mount, check,
  `CARDGetStatus` to find `GFEE`/`01`/`FIREEMBLEM8J`, `CARDFastOpen`, one `CARDReadAsync` of
  0x26000 bytes, close, unmount; rJ fn_80079BE4..fn_8007A2E0). Read-only, callbacks run
  synchronously. `CARDGetSerialNo` stays NOCARD (the game only uses it once as a seed, before any
  mount). Env: `FE10_POR_SAVE=path|off|auto` (use this file/card/folder instead; automated runs such as `FE10_BOT`
  look for the port's save only with `auto`), `FE10_TRACE_CARD=1`.
* Host fixes in the transfer path (it never ran in the port before):
  * the card data is big-endian: PoR slot headers (rP `FHdr`/`SFile`/`TimeS`, fn_80105B88, the
    validation pass fn_801062C0) read as big-endian;
  * the transfer stream (fn_8026C1C8) and the file menu's stream object (fn_801959A0 state 0x96) use
    the host MemStream layout (vtable at +0x20) and call the generated vtable; the stream's counts
    are big-endian words (fn_8026CA0C, fn_8026CDD0);
  * the runtime ally pair array lbl_803EC418 has native slots in fn_801131D8 / fn_80113274
    (saving crashed as soon as the array was not empty).

## Check

Dolphin (GCI folder in slot A, same `.gci`, same choices) and the port write the same slot: the
PoR block (slot header +0x3C flag, 0x1000 bytes) is byte-identical over its used part (c1, c2 and
the 44 unit records); the rest of the 0x1000 bytes is leftover scratch memory in both. System block
equal except times and CRCs. Raw card import: blocks gathered through the FAT give the same file.

`port/tools/save_test.cpp` parts 3 and 4 check which save becomes the card (made-up saves, no game data).

## Clear data check

The Saves page reads the imported file the way the file menu does (newest chapter slot per save
number, kind 0x20 = cleared) and says when it has no clear data: the game then never asks at a
New Game. Test knob: `FE10_MENU_OPEN_AT=N` opens the mod menu at the N-th file-menu frame
(with `FE10_MENU_PAGE=Saves FE10_TRACE_MENU=1` the rows are printed to stderr).
