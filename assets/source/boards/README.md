# Board Mockups

These full-size RGBA mockups use
[`../branding/title-screen-fullcolor-original.png`](../branding/title-screen-fullcolor-original.png)
as their wood, grain, bevel, and edge-style reference. They intentionally contain
empty holes only: no pegs, move arrows, title lettering, labels, or UI.

| File | Geometry | Hole layout | Tile ideas exposed |
| --- | --- | --- | --- |
| `board-rectangle-4x3-12.png` | compact rectangle | 4 columns x 3 rows (12) | square corners, straight edges, interior grain |
| `board-diagonal-field-18.png` | square field | alternating 3-hole rows on a 6 x 6 logical grid (18) | low-density diagonal spacing |
| `board-triangle-21.png` | six-row triangle | rows 1, 2, 3, 4, 5, 6 (21) | angled sides, apex, angled-to-flat base corners |
| `board-cross-33.png` | classic cross | rows 3, 3, 7, 7, 7, 3, 3 (33) | concave and convex square corners, arm junctions |
| `board-diamond-25.png` | diamond | rows 1, 3, 5, 7, 5, 3, 1 (25) | four angled corners and diagonal edges |
| `board-ring-20.png` | hollow square frame | perimeter of a 6 x 6 grid (20) | inner/outer corners, inner/outer straight edges |

## Normalized hole-size variants

The following regenerated variants use the diamond board's 37-38 pixel black
hole core as the common standard while retaining each original layout:

- `board-rectangle-4x3-12-normalized.png`
- `board-diagonal-field-18-normalized.png`
- `board-triangle-21-normalized.png`
- `board-cross-33-normalized.png`
- `board-ring-20-normalized.png`

## TI-99/4A holeless variants

The target-specific
[`targets/ti994a/assets/boards/ti99-256x192/`](../../../targets/ti994a/assets/boards/ti99-256x192/)
directory contains transparent 256 x 192 PNGs with no peg
holes. Their visible alpha extents are exactly tile-aligned:

| File | Visible bounds | Board construction |
| --- | --- | --- |
| `board-square-no-holes-256x192.png` | x=40, y=8, 176 x 176 | solid square |
| `board-cross-no-holes-256x192.png` | x=40, y=8, 176 x 176 | 80-pixel arms; all concave corners on tile boundaries |
| `board-triangle-no-holes-256x192.png` | x=16, y=8, 224 x 176 | vertices (128,8), (16,184), (240,184) |
| `board-diamond-no-holes-256x192.png` | x=64, y=8, 128 x 176 | vertices (128,8), (192,96), (128,184), (64,96) |

Every listed coordinate and extent is divisible by 8. The reproducible sizing
and clipping step is implemented by
[`targets/ti994a/tools/build_ti99_holeless_boards.ps1`](../../../targets/ti994a/tools/build_ti99_holeless_boards.ps1).

## Generation specification

The images were generated as isolated, straight-on, orthographic game boards
with transparent surroundings. The common material direction was warm
amber-orange carved wood, strong horizontal grain, restrained bevels, and crisp
dark circular holes, matching the title-screen reference. Hole size and spacing
were requested to remain uniform within each board. Perspective, scenery,
shadows outside the silhouette, pegs, arrows, decorative marks, text, and UI were
explicitly excluded.

The three implemented catalog prototypes are represented by the rectangle,
diagonal field, and triangle. The cross, diamond, and ring cover additional shape
families named in [`docs/BOARD_CATALOG.md`](../../../docs/BOARD_CATALOG.md).
