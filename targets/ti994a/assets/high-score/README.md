# High-score trophy tee

The master art is `high-score-tee-80x560.png`: an exact 80 x 560 pixel,
10 x 70 tile vertical strip for the TI-99/4A high-score sequence.

## Layout

| Tile rows | Purpose |
| --- | --- |
| 0-5 | colored one-player trophy figure |
| 6-7 | gold golf-tee cup |
| 8-57 | board marks 50 down to 1, one mark per tile row |
| 58-65 | unmarked lower thermometer shaft |
| 66-69 | pointed golf-tee base |

The lookup formula is:

```text
tile_row = 8 + (50 - board_number)
```

Therefore Board 50 is tile row 8 and Board 1 is tile row 57. Exact pixel
coordinates for every mark are recorded in `high-score-tee.json`.

## Graphics II data

`high-score-tee-pattern.bin` and `high-score-tee-color.bin` each contain 5,600
bytes in tile-row-major order, with eight scanline bytes per tile. The artwork
obeys the Graphics II two-colors-per-tile-scanline restriction.

Because one Graphics II screen is only 24 tile rows high, the TI Artist files
are split into three vertically consecutive pages:

- `HIGH_SCORE_TEE_0.TIAI` / `.TIAK`: rows 0-23
- `HIGH_SCORE_TEE_1.TIAI` / `.TIAK`: rows 24-47
- `HIGH_SCORE_TEE_2.TIAI` / `.TIAK`: rows 48-69

`high-score-tee-vdp-preview.png` shows the exact TMS9918A colors over black.

Regenerate all files with:

```powershell
python targets/ti994a/tools/build_high_score_tee.py
```

## Full-color gold master

`high-score-tee-fullcolor-gold-80x560.png` is the revised full-color source for
future palette reduction and dithering. It keeps the red thermometer fill but
uses polished gold for the cup, shaft, and point, with black ticks and labels.

This version uses a short mark for each board and labels only the multiples of
five: 5, 10, 15, 20, 25, 30, 35, 40, 45, and 50. Marks 46-50 climb through the
wide upper cup outside the narrow shaft, and 50 is the topmost labeled mark.

The high-resolution concept source is stored at
`assets/source/high-score/high-score-tee-fullcolor-gold-concept.png`. Rebuild
the exact 80 x 560 master with:

```powershell
& targets/ti994a/tools/build_high_score_tee_fullcolor.ps1
```

The full-color master is intentionally not yet constrained to the Graphics II
two-colors-per-tile-scanline rule. It should be treated as the source for a
separate controlled TMS9918A palette and dithering pass.

## Golden Graphics II edition

The `g2-gold` directory contains the first hardware-legal adaptation of the
golden tee. It is 80 x 560 pixels (10 x 70 tiles), uses the TMS9918A palette,
and limits every eight-pixel tile scanline to at most two colors. No diffusion
dithering is used in this pass, so material and color boundaries remain easy
to translate into reusable character patterns.

The red thermometer occupies one complete tile column. Gold bands, black
marks, outlines, and number labels change only where the Graphics II color
table can represent them cleanly. Boards 50 through 46 occupy the five tile
rows in the wide cup; Board 45 begins the narrow shaft. Only multiples of five
are numbered.

The lookup formula for this edition is:

```text
tile_row = 6 + (50 - board_number)
```

The folder includes transparent and black-background PNG previews, raw 5,600
byte pattern and color streams, a JSON layout manifest, and three consecutive
TI Artist page pairs. Rebuild them with:

```powershell
python targets/ti994a/tools/build_high_score_tee_g2.py
```
