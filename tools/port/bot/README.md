# FE10_BOT: closed-loop test driver

`FE10_BOT=script` makes the host build (port/rvl-extra/bot.cpp) press Wii Remote buttons based on
game memory instead of fixed frames (FE10_AUTOPRESS): map cursor and phase from lbl_803CAB38,
units from the 0x3F0-byte table at lbl_804CB810, move cost layer Map.cost at lbl_803EC898+0x710E (-1 outside the range).
Commands are listed at the top of bot.cpp; the most useful:

- `act U RMIN RMAX`: select unit U, attack the nearest enemy from a reachable tile in weapon range,
  else move toward it and Wait (answers the Using Items tutorial offer with No).
- `nextturn`: end of the player phase until the next one (OK during enemy-phase dialogs).
- `dump`, `shot`, `costs X Y R`, `mem OFF LEN`: inspection.

`turns.py N "6 1 1;7 2 2"` writes a script that plays N turns with those units (prologue: 5 Micaiah,
6 Edward, 7 Leonardo; enemies 1..4). Example from the prologue_pp1 save:

    python3 tools/port/bot/turns.py 10 "6 1 1;7 2 2" > /tmp/bot.txt
    FE10_BOT=/tmp/bot.txt FE10_NAND_TEMPLATE=private/saves/prologue_pp1 FE10_FAST=1 FE10_OFFSCREEN=1 \
      FE10_AUTOPRESS=830:0x10:5,1230:0x10:5,1600:0x100:5,2000:0x100:5 build/port-gfx/fe10_host orig/RFEE01/files

Limits: approach is greedy by straight-line distance (no path finding), so units can stall
behind walls; a unit that cannot commit a move stays where it was.
