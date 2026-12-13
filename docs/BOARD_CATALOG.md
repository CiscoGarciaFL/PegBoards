# 50-Board Catalog Plan

The target library is 50 strong, solver-validated boards rather than 50 minor
occupancy variations. IDs are grouped by difficulty so the HUD communicates a
board's rotation immediately.

| Difficulty | IDs | Count | Orthogonal | Diagonal | Mixed |
| --- | --- | ---: | ---: | ---: | ---: |
| Beginner | B01-B16 | 16 | 8 | 4 | 4 |
| Novice | N01-N18 | 18 | 6 | 6 | 6 |
| Expert | E01-E16 | 16 | 4 | 4 | 8 |
| Total | | 50 | 18 | 14 | 18 |

The shape mix should include compact rectangles, crosses, diamonds, triangles,
rings, bridges, offset islands, and a small number of recognizable symbols.
No family should dominate a difficulty tier. Mirrored or rotated layouts count
as the same design unless their starting occupancy creates meaningfully
different play.

## Implemented prototypes

| ID | Geometry | Axes | Holes | Pegs | Par | Purpose |
| --- | --- | --- | ---: | ---: | ---: | --- |
| B01 | 4x3 rectangle | horizontal + vertical | 12 | 11 | 1:30 | compact orthogonal tutorial |
| N01 | 6x6 field | both diagonal axes | 36 | 17 | 4:00 | teaches diagonal-only scanning |
| E01 | six-row triangle | horizontal + vertical + `\` | 21 | 20 | 8:00 | dense mixed-axis planning |

All three positions have a verified route to one peg and are currently marked
for both one- and two-player testing. Two-player approval remains provisional
until human play confirms that a board has multiple plausible routes and does
not reduce to copying one forced solution.

## Acceptance pipeline for the remaining 47

1. Author a candidate in [`boards/boards.json`](../boards/boards.json) with an
   axis family, par, and
   base score.
2. Reject malformed records and positions with no one-peg solution.
3. Measure solution length, opening choices, average branching, forced-move
   runs, losing-path ratio, and the number of distinct useful openings.
4. Assign difficulty from those measurements; peg and hole counts are inputs,
   not the entire rating.
5. Reject trivial rotations, mirrors, and near-duplicates.
6. Human-test par time and, separately, two-player suitability.
7. Lock the stable ID and generate identical TI-99/4A, Apple IIe, and C89
   records.

The implemented menu uses B01, N01, or E01 for its respective difficulty until
each rotation contains more boards. Expansion therefore changes catalog data
and selection policy without changing the board renderer.
