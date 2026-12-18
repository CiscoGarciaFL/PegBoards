# Peg Boards Board Format v1

Board data is platform-neutral. The same catalog can generate TMS9900 tables,
6502 tables, and reference-engine fixtures without storing screen positions or
machine-specific tile numbers.

## Logical grid

Every board is authored on the project's 32 by 18 logical grid. Its runtime
record stores the compact occupied bounds, up to 32 by 18 cells. A cell is
either not part of the board, an empty hole, or a hole containing a peg.

The renderer places neighboring logical holes two character cells apart:

```text
screen_x = origin_x + 2 * logical_x
screen_y = origin_y + 2 * logical_y
```

This leaves one character cell between adjacent holes for jump arrows and
selection effects. The spacing is a rendering rule, not board data, so it
costs no cartridge bytes and remains adjustable per target machine.

## Direction mask

The four low bits select undirected jump axes. Both directions on an enabled
axis are automatically legal when the source, jumped hole, and destination
exist.

| Bit | Value | Axis |
| ---: | ---: | --- |
| 0 | `$01` | horizontal |
| 1 | `$02` | vertical |
| 2 | `$04` | diagonal down-right / up-left (`\`) |
| 3 | `$08` | diagonal up-right / down-left (`/`) |

This represents orthogonal-only, diagonal-only, and mixed boards without a
stored jump list. A legal jump is derived as `(x,y)`, `(x+dx,y+dy)`, and
`(x+2dx,y+2dy)`. Board edges never wrap.

## Binary record

All multi-byte integers are big-endian. The fixed header is 12 bytes:

| Offset | Size | Meaning |
| ---: | ---: | --- |
| 0 | 1 | numeric board number |
| 1 | 1 | difficulty: 0 Beginner, 1 Novice, 2 Expert |
| 2 | 1 | logical width |
| 3 | 1 | logical height |
| 4 | 1 | direction mask |
| 5 | 1 | flags; bit 0 means approved for two-player play |
| 6 | 1 | hole count |
| 7 | 1 | initial peg count |
| 8 | 2 | par time in seconds |
| 10 | 2 | base points |

Two bitplanes follow the header. Each is `ceil(width * height / 8)` bytes:

1. Hole plane: 1 means the logical cell is a hole.
2. Initial-peg plane: 1 means the hole starts occupied.

Cells are row-major, top to bottom and left to right. The first cell uses bit
7 of the first byte, followed by bit 6 through bit 0. Unused trailing bits are
zero. A peg bit outside the hole plane is invalid.

The current three records occupy only 60 bytes total. A typical 7x7 board is
26 bytes (12-byte header plus two 7-byte planes), so 50 similarly sized boards
would use about 1.3 KiB before pointer tables.

## Authoring and validation

[`boards/boards.json`](../boards/boards.json) is canonical authoring data. In a
row, `O` is an occupied hole, `.` is an empty hole, and a space is outside the
board.
[`targets/ti994a/tools/build_gameplay.py`](../targets/ti994a/tools/build_gameplay.py)
validates the
dimensions, characters, direction mask, metadata, and a complete path to a
one-peg finish before emitting the cartridge records.

Version 1 intentionally derives every jump from geometry. If a future board
needs portals, asymmetric moves, or exceptions, it should use a new flagged
payload rather than weakening this format's simple rules.
