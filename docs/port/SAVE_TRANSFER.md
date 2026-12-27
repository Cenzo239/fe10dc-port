# Save export / import (mod menu page "Saves", 2026-11-28)

`port/rvl-extra/savetransfer.cpp`. Mod menu → **Saves** (game-style menu) or the **Saves**
section of the Advanced View. macOS only (the page is hidden on iOS: no file dialogs there yet).

| Row | What it does |
|---|---|
| Export All Saves... | save panel → a new folder with `FE10_US.dat` + `banner.bin`, i.e. the game's Wii data folder as is. Usable in Dolphin (copy both files into Dolphin's save folder of the game while Dolphin is closed) and importable here. |
| Slot 1..6 | save panel → one `.rdsave` file with that slot and its battle save. Empty slots are grey. |
| Import Saves... | open panel → see "Import" below. |
| Import from Dolphin... | only when `~/Library/Application Support/Dolphin/Wii/title/00010000/52464545/data/FE10_US.dat` exists: the same import from Dolphin's copy (read only). |
| Show Backups in Finder / Show Save Folder in Finder | `save_backups/` next to `nand/`, and the game's data folder. |

## Import

Accepted: a `FE10_US.dat` (from an export, Dolphin's save folder, a Wii NAND dump; `banner.bin` next
to it is used when its CRC matches), a folder that contains one, a `.rdsave`, or a Wii SD save export
`data.bin` (Data Management / Dolphin "Export Wii Save"; decrypted with the Wii SD key like
`tools/formats/wiisave.py`, title id must be RFEE). **The SD key and IV are Nintendo's and not
included:** the player puts them into `settings.ini` (`[saves] wii_sd_key = …`, `wii_sd_iv = …`,
32 hex digits each) or sets `FE10_WII_SD_KEY` / `FE10_WII_SD_IV`; without them a data.bin is
refused with a message that says so, everything else works. Other regions (`FE10_EU.dat` ..., other title
ids) and anything else are refused with a message.

Dialogs (CFUserNotification, from a helper thread): for a whole save file first **what** (all
saves, or one of its used slots, each with chapter, difficulty, play time and battle save), then
for one slot **into which slot** (the current six slots are listed). Both say that the current saves
are backed up first and that the game restarts.
On Windows and Linux the list is part of an SDL message box (`listAlert`): every entry is a line of the
text and has its own button ("All saves", "Slot 1" ...).

What is written:
- **All saves:** the file as is. Every used block must pass its CRC (else: refused, import the good
  slots one by one). Banner: the imported `banner.bin` when its CRC is the one in the system block
  (+0x3B0), else the local banner stays and +0x3B0 is set to its CRC (system CRC recomputed) — the
  game checks it at boot.
- **One slot:** save slot and battle-save slot of the source go into slot `to` of the local file
  (header +0x30 = `to`, battle save +0x32 = `to`, CRCs recomputed); a missing battle save clears the
  target's battle save (an old one belonged to another game). System block and the other slots are
  unchanged. Needs an existing local save file.

Safety: before anything is written, `fe10_nand_backup("import")` (nand_host.cpp) copies every save
file to `save_backups/<time>-import` (or names the newest backup when it is identical) and checks
the copies; if that fails nothing is imported. Files are written as `name.fe10tmp` + fsync +
rename. The import runs on the game thread from `fe10_saves_frame` (never while the game has a save
file open, `fe10_nand_busy`). Then the program restarts itself (`execv` of the same executable and
arguments) so the game reads the new saves from the start.

## Tests (offscreen, silent, scratch NAND copies; 2026-11-28)

`FE10_SAVES_AT=F:cmd;...` runs `export_all:PATH`, `export:SLOT:PATH`, `import:PATH:FROM:TO`
(FROM 0 = all), `slots` (prints the slot list) or the menu's path `ask_export_all`, `ask_export:SLOT`, `ask_import`,
`ask_import_dolphin` with `FE10_SAVES_PICK` (file dialog answer) and `FE10_SAVES_ANSWER=from,to`
(import choice) instead of dialogs. `FE10_SAVES_NO_RESTART=1` exits instead of restarting.
`FE10_MENU=1 FE10_TRACE_MENU=1` lists the page's rows.

- prologue_pp1 + import main_ok6 slot 6 into slot 1, restart (execv), Resume Chapter presses: the
  4-4 battle save (turn 4) loads on the map. Only +0x18..1B, +0x30 (+0x32) differ from the source;
  system block and other slots unchanged; `savegame.py` CRCs ok.
- export all = byte copy; `.rdsave` holds both blocks; import of a `.rdsave` into slot 4.
- data.bin (GameFAQs 100% save) → identical to `wiisave.py` output; one slot of it into slot 3.
- FE10_US.dat without banner / with another banner CRC → +0x3B0 patched, CRCs ok.
- damaged slot (CRC) → "all" refused, the undamaged slot 6 imports; `FE10_EU.dat` and random files
  refused; Dolphin's own FE10_US.dat imported byte-identical, Dolphin's file untouched.
- Not tested: the real dialogs (osascript panels, CFUserNotification popups) and the restart with a
  window (only offscreen); they need someone at the screen.

`.rdsave` layout: `RDSAVE01`, +0x0B flags (1 save, 2 battle save), +0x0F source slot, +0x10
description (UTF-8, 48 bytes), +0x40 save block 0x18000, +0x18040 battle-save block 0x18000
(0xFF when absent).
