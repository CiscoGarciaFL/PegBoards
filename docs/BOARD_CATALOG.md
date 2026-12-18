# 50-Board Catalog Plan

The production library contains 50 numbered board geometries. A number is the
stable identity shared by its geometry, short description, background, and
native board-surface template.
Difficulty does not select a different geometry: it selects a different
starting-peg position for that number.

Each numbered board therefore has three catalog records:

| Variant | ID | Purpose |
| --- | --- | --- |
| Beginner | `B01`–`B50` | More forgiving starting position |
| Novice | `N01`–`N50` | Intermediate starting position |
| Expert | `E01`–`E50` | Most demanding starting position |

All three records for a number must keep the same non-space hole mask,
movement axes, description, background ID, surface ID, and two-player approval. Their
`O` and `.` cells, par time, and base points may differ. Every starting
position must independently solve to one peg.

The catalog owns a target-independent project grid, initially 32×18 cells.
Each board stores compact gameplay rows plus an `origin` locating that shape on
the project grid. The Designer presents the complete project grid and derives
the compact rows automatically as holes are added or removed. The grid is only
an authoring coordinate system; each target Painter controls how that geometry
is placed and painted on its native display.

All holes must form one connected shape. Adding or removing a hole changes the
shared geometry for Beginner, Novice, and Expert together. Changing a hole
between occupied (`O`) and empty (`.`) changes only the selected difficulty.

Descriptions contain 1–29 uppercase TI-display characters. The TI game renders the
description right-aligned on screen row 23.

## Implemented numbered boards

| Number | Geometry | Surface | Background | Variants |
| ---: | --- | --- | --- | --- |
| 01 | 4×3 orthogonal rectangle | Square wood | Coral reef | B01, N01, E01 |
| 02 | 6×6 diagonal field | Cross wood | Deep-sea bioluminescence | B02, N02, E02 |
| 03 | six-row mixed-axis triangle | Triangle wood | Kelp forest | B03, N03, E03 |

The current positions are solver-validated production scaffolds. Human
playtesting still determines final peg layouts, par times, scores, and
two-player approval.

## Authoring and runtime flow

1. Choose a board number in Peg Boards Designer.
2. Edit the shared geometry and movement axes.
3. Assign its short description, background asset ID, and square/cross/triangle surface.
4. Author B/N/E starting pegs without changing the shared hole mask.
5. Analyze and playtest every variant.
6. Save `boards/boards.json` and rebuild the cartridge.
7. The generator emits per-difficulty rotation tables and compact records.
8. The game keeps the selected difficulty while `NEXT` advances the board
   number and wraps after the last available number.

The TI background loader places a raw 32×18 image at screen rows 3–20. A
two-row status window occupies rows 0–1 and uses row 2 for its checkerboard
shadow. The clock updates once per second, and each legal peg removal adds 10
points. This
centers the image vertically, puts all eight rows of Graphics II set 2 inside
the image, leaves the upper rows for HUD text, and reserves row 23 for the
right-aligned description. Each background uses one raw pattern bank and one
raw color bank; no decompression is performed at runtime.

The surface renderer takes exact 8×8 pattern and color tiles from the authored
TIAI/TIAK square, cross, and triangle templates. A compact native 2×2 sample
is repeated deterministically through the dynamic board silhouette, so the
wood grain remains pixel-exact while one geometry can support different peg
layouts at each difficulty.

## Acceptance pipeline for boards 04–50

1. Reject malformed records, mismatched B/N/E geometry, and missing assets.
2. Reject positions with no one-peg solution.
3. Measure opening choices, branching, forced runs, and losing-path ratio.
4. Tune starting pegs independently for Beginner, Novice, and Expert.
5. Reject trivial rotations, mirrors, and near-duplicates.
6. Human-test par time and two-player suitability.
7. Lock the number, description, background, surface, and generated target records.
