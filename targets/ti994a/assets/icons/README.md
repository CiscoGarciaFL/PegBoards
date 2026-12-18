# Player-count icons

Two 48 x 48 pixel (6 x 6 tile) menu icons for TI-99/4A Graphics II mode:

- `player-one-48x48.png`: one restroom-sign-style figure raising one peg.
- `player-two-48x48.png`: two mirrored figures, each raising one peg.

The transparent PNGs are convenient source previews. The `*-vdp-preview.png`
files show the actual black background. Matching `PLAYER_ONE.TIAI` / `.TIAK`
and `PLAYER_TWO.TIAI` / `.TIAK` files contain the 6 x 6 TI Artist pattern and
color instances.

Every tile scanline uses light cyan foreground (TMS9918A color 7) over black
(color 1), encoded as color byte `$71`. The icons therefore obey the Graphics II
two-colors-per-tile-scanline restriction without conversion artifacts.

Regenerate the complete set with:

```powershell
python targets/ti994a/tools/build_player_icons.py
```

## Difficulty icon

`difficulty-head-gauge-48x48.png` is a right-facing cyan head profile with a
three-segment brain gauge: green for easy, yellow for medium, and red for hard.
It uses only five TMS9918A palette entries: black (1), light green (3), light
cyan (7), light red (8), and light yellow (11).

The colored bars are confined to solid interior head tiles. This keeps every
8-pixel tile scanline at no more than two colors, including the background.
Raw 288-byte pattern and color tables, a validation manifest, and the matching
`DIFFICULTY_HEAD_GAUGE.TIAI` / `.TIAK` pair are included. Rebuild them with:

```powershell
python targets/ti994a/tools/build_difficulty_icon.py
```
