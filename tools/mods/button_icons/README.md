# Button Icons (mod `button-icons`)

Replaces the game's Wii button icons (help bar, menus, tutorials, dialogue) with Xbox,
PlayStation or Nintendo Switch icons at 6x resolution (with the 3x size beside it, `_mip1`). Choose in game:
F1 → Textures → "Button icons: Original / Automatic / Xbox / PlayStation / Switch / Keyboard" (applies
at once; Automatic, the default, shows the device you play with, Keyboard your own keys),
or in `settings.ini`:

```
[mods]
button-icons = on              ; off = original icons
button-icons.variant = auto    ; auto | Xbox | PlayStation | Switch | Keyboard
```

## Bindings (the port's default bindings, page "Controls")

By default the port shows the game a GameCube controller (docs/port/INPUT.md): row 1 of the sheet, X = X / Square, Y = Y /
Triangle, Z = RB / R1, L = LT / L2. The table below is for `[input] game_pad = wii`, where the game sees a sideways Wii Remote. The port maps controller buttons by
their Xbox names (A/B/X/Y = bottom/right/left/top). Nintendo controllers are mapped **by
label**: the button labelled A is Confirm even though it sits on the right (as in Nintendo
games). The icons show the labels:

| Wii | Xbox | PlayStation | Switch | Function |
|---|---|---|---|---|
| 2 | A | ✕ (Cross, bottom) | A (right) | Confirm |
| 1 | B | ○ (Circle, right) | B (bottom) | Cancel |
| A | X | □ (Square, left) | X (top) | Wii A (map menu) |
| B | Y | △ (Triangle, top) | Y (left) | Wii B |
| + | Menu (≡) | Options | + | Wii + |
| − | View (⧉) | Create | − | Wii − |
| Home | Xbox button | PS button | Home | no default binding |
| D-Pad | D-Pad | D-Pad | D-Pad | directions (also left stick) |
| Nunchuk stick | left stick | left stick | left stick | |
| Nunchuk C / Z | LB / LT | L1 / L2 | L / ZL | not bound |

**Nintendo controllers:** the port reads the labels through SDL. On a Switch Pro Controller,
A (right) is Confirm, B (bottom) Cancel, X (top) Wii A and Y (left) Wii B. Switch:
F1 → Controls → "Nintendo controllers by label" (`settings.ini [input] pad_labels = label |
position`). With `position` the bottom button is Confirm as on Xbox, and the icons show B for it. Rebinding under "Controls" still works (the Xbox name of the pressed button is
stored, so "south" for A on a Switch controller).

Classic Controller (the game never shows it in the port; listed for completeness) and GameCube controller: a/b/x/y → bottom/right/left/top, L/R → LB/RB (L1/R1, L/R), ZL/ZR → LT/RT
(L2/R2, ZL/ZR), +/− → Start/Back, Home → Guide, sticks → left/right stick; GameCube L/R →
LT/RT, Z → RB, Start → Start, C-Stick → right stick.

If you change a button in the mod menu, the help bars show the button you chose (keyicons.cpp puts its
picture over the default one). Only the pictures of the GameCube controls overview, the d-pad and the
sticks stay as they are.

## Which textures

- `window/icon.cms` image 0 and `window/icon_wide.cms` image 0 (16:9): shared sheet with
  weapon/item icons; rows 1–3 are GameCube, Classic, Wii Remote + Nunchuk. The mod contains
  the whole sheet per style (the other icons come from the HD upscale).
- `window/ctrlinfo.tpl` images 2–6: GameCube controls overview (A/B/X/Y/Z).

Not replaced: "Press the (+)" on the title screen (not from any texture on the disc), the Wii
power icon (row 3, column 4) and the small grey button in `ctrlinfo.tpl` image 7.

The switch is independent of the texture categories and F2 (mod.ini `categories = ignore`);
the other icons on the sheet stay HD then.

Built with `tools/mods/button_icons/build_button_icons.py`; artwork: our own drawings, the Switch buttons by Kenney, both CC0 (see
LICENSE.txt). Mapping in detail: `mapping.tsv` (Wii button → position) and `styles.tsv`
(position → icon per style).
