# Releases without game data

A release (Mac app, Linux AppImage, Windows zip) must hold no bytes of the game. The data
generator (`tools/port/gen_data.py`, host mode) used to compile every data object of `main.dol`
(strings, tables, event and process scripts, floats) into the program as templates. Now the
program holds only how to rebuild them (the same method as the Path of Radiance port):

* **Generator.** For every generated object, each piece of the template that is main.dol bytes
  (as on disc, or in host byte order of 2-, 4- or 8-byte units: `u16`, `u32`, `float`,
  `double`, process-script words, and pointer words whose window address equals the word on
  disc) is checked against main.dol at the object's address, zeroed in the template and listed
  as a copy op (window address, Wii address, length, swap width). Contiguous ops are merged
  (about 8,900). Template bytes that differ from main.dol stay (`data_report.txt`:
  `data from disc: N template byte(s) differ`), as do host pointers (pointer tables, vtables,
  pointers to member functions, mixed objects).
* **Program.** `fe10_data_from_disc` (`port/rvl-extra/os_min.cpp`), called right after
  `fe10_host_init`, reads `sys/main.dol` next to the game's `files/` folder, checks the FNV-1a
  hash of every byte the ops read against the build's (`fe10_dol_ops_hash`) and runs the ops.
  A wrong or missing main.dol stops the start with a message (exit code 2); the first-start
  setup (`gamesetup.cpp`) already checks the SHA-1 of main.dol.
* `FE10_DATA_EMBED=1` in the environment of the build gives the old full templates (for
  comparisons; such a build must never be released). `FE10_DUMP_DATA=F` writes every static
  data object as the game sees it at start; an embed build and a disc build differ only in host
  pointers (checked 2026-12-20, Mac arm64: 7,395 objects, 0 bytes outside host-pointer slots).

Check a package before it goes anywhere:

```sh
python3 -I tools/port/check_release.py "dist/Radiant Dawn.app"
```

It looks for every 32-byte run of main.dol's data sections (as on disc and byte-swapped) in
every file. Counted apart, not failing:

* text runs: string literals that the decompiled C itself contains;
* counting sequences (0, 1, 2, ... in 1-, 2- or 4-byte units);
* tables listed in `tools/port/release_allow.txt` by the SHA-1 of the run: standard tables of
  the libraries the port links (Abseil ASCII tables, JPEG zigzag order, GX register ids of
  Aurora, a Dawn default) and tables that the source spells out (NW4R sound envelope and AXFX
  reverb tables in `lib/ogws` / `rvl-extra/snd_*.cpp`, small tables of the decompiled C such as
  `sTev`, `sTexMtx`, `kDef`). `LIB_TABLES` in check_release.py names the symbols; regenerate with
  `python3 -I tools/port/check_release.py --make-allowlist build/port-gfx/fe10_host` on a
  data-from-disc build with symbols and review what changed. The NW4R dB table `kDbSquare` has
  no symbol (clang puts it in `__ustring`): its runs are listed by hand.

Any other run fails the check. Result 2026-12-20 (Mac, arm64): data-from-disc build 0 binary
runs (227 text, 21 sequences, 317 library-table runs); before (templates with game data) 1,295.

Not in a release either: the mods made from the player's disc (sharp font, button icons,
refined props, battle models), the HD texture pack, the Wii SD key, a local app icon.
