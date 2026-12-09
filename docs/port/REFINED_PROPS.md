# Refined props (mod "refined-props", menu name "Refined Map Props")

Faceted map props made round, generated from the disc data: barrels, wagon/cart wheels and
column shafts, on battle maps (`zmap/<map>/map.cmp`) and battle backgrounds
(`zbg/<bg>/bf.cmp|bf.pak`). Texture layout, vertex colours and sizes stay the original ones;
only the number of sides around changes. Served by the disc file overlay (dvd_rvl.cpp), so no
port build is needed (restart the game after installing).

    tools/mods/refined_props.py ORIG_FILES MODDIR [--segments 16] [--rows 2] [--kinds barrel,column,wheel]
                              [--maps a,b] [--no-bg] [--report TSV] [--dump-gs DIR] [--dump-obj DIR]
    tools/mods/propview.py MAP_CMP NAME.gs OUT.png [--gs NEW.gs] [--wire]   offline preview
    tools/mods/frametime.py --nand SAVE --compare MODS_A MODS_B [--bot SCRIPT] frame-time benchmark

Output `MODDIR/files/...` + `mod.ini` is game data: never commit it. Installed copy:
`~/Library/Application Support/fe10_host/mods/refined-props` (default on; toggle in the mod
menu or delete the folder).

## What is rounded

Every connected component of every `.gs` is checked:

| kind | shape test | rebuild | segments |
|---|---|---|---|
| barrel | vertical 6-sided prism, 4 rings, lid on top (any model, also inside map/scene models) | `Barrel`: Catmull-Rom profile through the rings (`--rows` sub-rings per span, ~3 % belly), lid fan, smooth normals | 18 (r <= 1.2), 24 (bigger) |
| column | vertical 8-sided shaft without lids, >= 3 rings, r <= 0.8 (prop models only) | `Prism`: rings kept, corners -> circle | 16 |
| wheel | 8..12-sided annulus (rim) around a non-vertical axis; axis X/Z or PCA for tilted wheels (prop models only) | `Prism` | 16 (r <= 1.2), 24 (bigger) |

Battle backgrounds get 1.5x segments for barrels and wheels (seen close up): 24 / 36.
Segment counts are rounded up to a multiple of the original side count so every original
corner stays on the new circle. UVs/colours are interpolated inside the original face each new
vertex lies on (texture mirroring and seams unchanged); normals keep their axial/radial part.
Map/scene models (`bmap*`, `emap*`, `indr*`, ...) only get barrels rounded. Models whose mesh
would exceed one GX triangle list (21845 triangles) stay original (only the huge balustrade
model `HEI_00` of three bg0204 backgrounds).

Survey of all 128 map packs (round prop candidates, by placed instances):

| prop | maps | what | status |
|---|---|---|---|
| brrl01 / brrl_day01 / brrl_sand01 | 29 | barrel cluster (4 hex barrels) | rounded |
| mrkt_day04, emap_dayT, emap_garK, bg taru*/house*/OBJ_* | 2-4 + 20 bgs | barrels inside market stalls / scene models | rounded |
| cart01 / cart02 | 35 | hand cart, 2 octagonal wheels | rounded |
| cbwg01/02, cbwg_beg01/02 | 25 | covered wagon, 4-6 wheels | rounded |
| parts01 / parts02 / parts_sand01 | 37 | wheel leaning on a wall (tilted axis), crates + wheel | rounded |
| wall_crm09/10, wall_beg08/09/10/14/15, wall_snw06/09/14/16, bg wall_*/WALL_* | 8 + bgs | castle balustrade / colonnade shafts (8-sided) | rounded (16) |
| fntn_crm01 | 2 | fountain basin (8-sided) | not changed: the water surface is a separate octagon, a round rim would leave gaps |
| torh01 | 16 | brazier (6-sided cup on crossed legs) | not changed: cup with inner wall, not a simple prism |
| thkt* / reed* | 14 | thicket / reed clumps (8-sided cards) | not changed: foliage, many instances (700+) |
| tent_day01 / tent01 | 17 | tents (6-sided) | not changed: polygonal by design (poles) |
| cndl*, deco01, town_sand02 | 1-3 | candelabra, urn, jug (already 16-sided or tiny) | not changed |
| fnce_beg03, fort_day01 | 9 | 6-sided fence posts (r 0.2-0.3) | not changed: too thin to see, 490 instances |

## Cost

Triangles drawn per map (all placed instances, map model included; `--report`):

| | before | after | |
|---|---|---|---|
| median over 51 changed maps | | | +5.8 % |
| bmap0101 (1-P, most barrels/carts) | 56,549 | 66,455 | +17.5 % |
| bmap0204 (2-3, 42 colonnades) | 65,441 | 70,943 | +8.4 % |
| bmap0310 (largest absolute increase) | 84,769 | 101,267 | +19.5 % |
| emapCbeg02 (largest map) | 159,542 | 169,730 | +6.4 % |
| median over changed battle backgrounds | | | +9 % |
| bg0310twn (balustrades, largest) | 85,599 | 120,503 | +41 % |

Prototype (24 segments, 4 sub-rings) had 2784 triangles per barrel cluster; now 936 (original
210).

Frame time (`frametime.py`, fast forward offscreen 2560x1660 with HD pack + sharp font, frames
4500-9500 on a still map, 6 runs each alternating, Apple M3 Max with another port instance
running in parallel, so noisy):

| map | without | with round props |
|---|---|---|
| 1-P (prologue_pp1) | median 3.10 ms (best 2.33) | median 3.26 ms (best 2.79) |
| 2-3 (ch2_4_late, cursor at the colonnades) | median 2.55 ms (best 2.38) | median 2.54 ms (best 2.43) |

The difference is inside the run-to-run noise (single runs ranged 2.3-8.6 ms); both stay far
below the 16.7 ms of a 60 Hz frame. On the iPhone the added geometry is at most ~35k triangles
in one battle background, ~16k on a map; both are small for the A-series GPUs (no new textures,
no new draw calls: the rounded parts stay in their original meshes).

## Tests

Before/after with HD pack + sharp font (`playtest.py --fast --sound --mods ... --mods-from
<absolute dir>`; a relative `--mods-from` gives broken symlinks and silently runs without mods):
prologue map (barrels, carts, market), prologue battle (background bg0101twn: carts, wheel,
barrels), 2-3 from `ch2_4_late` (bot `cursor 17 17`, colonnades). No crashes, no visual
glitches. Images: `../private/refined_props/` (one folder per scene, `fuer_chat/`
summary).
