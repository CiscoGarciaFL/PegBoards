#!/usr/bin/env python3
"""Build a tile-aligned Graphics II version of the golden high-score tee."""

from __future__ import annotations

import json
import struct
import zlib
from pathlib import Path

from build_high_score_tee import DIGITS, TMS9918_PALETTE
from build_player_icons import one_player_icon
from tiartist import write_instance


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "targets" / "ti994a" / "assets" / "high-score" / "g2-gold"

TILE_COLUMNS = 10
TILE_ROWS = 70
WIDTH = TILE_COLUMNS * 8
HEIGHT = TILE_ROWS * 8

TRANSPARENT = 0
BLACK = 1
DARK_GREEN = 2
LIGHT_GREEN = 3
LIGHT_RED = 8
DARK_YELLOW = 10
LIGHT_YELLOW = 11
WHITE = 15


def canvas() -> list[list[int]]:
    return [[TRANSPARENT for _ in range(WIDTH)] for _ in range(HEIGHT)]


def set_pixel(pixels: list[list[int]], x: int, y: int, color: int) -> None:
    if 0 <= x < WIDTH and 0 <= y < HEIGHT:
        pixels[y][x] = color


def rectangle(
    pixels: list[list[int]],
    left: int,
    top: int,
    right: int,
    bottom: int,
    color: int,
) -> None:
    for y in range(top, bottom + 1):
        for x in range(left, right + 1):
            set_pixel(pixels, x, y, color)


def draw_number(
    pixels: list[list[int]], value: int, left: int, top: int, color: int
) -> None:
    cursor = left
    for character in str(value):
        for glyph_y, row in enumerate(DIGITS[character]):
            for glyph_x, bit in enumerate(row):
                if bit == "1":
                    set_pixel(pixels, cursor + glyph_x, top + glyph_y, color)
        cursor += 4


def draw_player(pixels: list[list[int]]) -> None:
    icon = one_player_icon()
    offset_x = 16
    for y, row in enumerate(icon):
        for x, occupied in enumerate(row):
            if not occupied:
                continue
            screen_x = offset_x + x
            tile_column = screen_x // 8
            if y <= 13 and tile_column >= 6:
                color = LIGHT_YELLOW
            elif tile_column <= 4:
                color = DARK_GREEN
            else:
                color = LIGHT_GREEN
            set_pixel(pixels, screen_x, y, color)


def gold_color_for_column(tile_column: int) -> int:
    if tile_column in (1, 3, 7, 8):
        return DARK_YELLOW
    return LIGHT_YELLOW


def fill_gold_region(
    pixels: list[list[int]], left: int, top: int, right: int, bottom: int
) -> None:
    for y in range(top, bottom + 1):
        for x in range(left, right + 1):
            set_pixel(pixels, x, y, gold_color_for_column(x // 8))


def draw_upper_cup(pixels: list[list[int]]) -> None:
    # Five tile rows hold Boards 50 through 46. Each row narrows toward the
    # shaft, keeping the final five marks outside the narrow stem.
    extents = ((8, 71), (12, 67), (16, 63), (20, 59), (24, 55))
    for offset, (left, right) in enumerate(extents):
        tile_row = 6 + offset
        top = tile_row * 8
        fill_gold_region(pixels, left, top, right, top + 7)

        # The red thermometer column owns a complete tile column.
        rectangle(pixels, 32, top, 39, top + 7, LIGHT_RED)

        board = 50 - offset
        rectangle(pixels, 34, top + 3, 47, top + 4, BLACK)
        if board == 50:
            rectangle(pixels, 28, top + 3, 47, top + 4, BLACK)
            draw_number(pixels, 50, 50, top + 1, BLACK)

    # Separate the trophy platform from the cup on its own black scanline.
    rectangle(pixels, 8, 48, 71, 48, BLACK)


def draw_shaft_row(pixels: list[list[int]], tile_row: int) -> None:
    top = tile_row * 8

    # Each material band owns complete tile columns. That is the critical
    # Graphics II alignment: red/black, gold/black, or two gold shades only.
    rectangle(pixels, 24, top, 31, top + 7, DARK_YELLOW)
    rectangle(pixels, 32, top, 39, top + 7, LIGHT_RED)
    rectangle(pixels, 40, top, 47, top + 7, LIGHT_YELLOW)
    rectangle(pixels, 48, top, 55, top + 7, LIGHT_YELLOW)
    rectangle(pixels, 56, top, 63, top + 7, DARK_YELLOW)

    # Highlights live only on scanlines that never contain ticks or digits.
    for y in (top, top + 6, top + 7):
        set_pixel(pixels, 41, y, WHITE)
        set_pixel(pixels, 54, y, WHITE)

    # Black outline is isolated in the transparent neighboring tile columns.
    rectangle(pixels, 23, top, 23, top + 7, BLACK)
    rectangle(pixels, 64, top, 64, top + 7, BLACK)


def draw_shaft_and_levels(pixels: list[list[int]]) -> list[dict[str, int]]:
    # Boards 45 through 1 use tile rows 11 through 55.
    for tile_row in range(11, 66):
        draw_shaft_row(pixels, tile_row)

    levels: list[dict[str, int]] = []
    for board in range(1, 51):
        tile_row = 6 + (50 - board)
        top = tile_row * 8
        major = board % 5 == 0

        if board <= 45:
            rectangle(
                pixels,
                28 if major else 34,
                top + 3,
                47,
                top + 4,
                BLACK,
            )
            if major:
                draw_number(pixels, board, 50, top + 1, BLACK)

        levels.append(
            {
                "board": board,
                "tile_row": tile_row,
                "pixel_y": top + 3,
                "major": major,
            }
        )

    # A four-row pointed golf-tee tip under the unmarked lower shaft.
    for y in range(66 * 8, HEIGHT):
        progress = (y - 66 * 8) / 31.0
        half_width = max(0, round(16 * (1.0 - progress)))
        left = 43 - half_width
        right = 44 + half_width
        for x in range(left, right + 1):
            set_pixel(pixels, x, y, gold_color_for_column(x // 8))

    return levels


def encode_ti(pixels: list[list[int]]) -> tuple[bytes, bytes]:
    patterns = bytearray()
    colors = bytearray()
    for tile_y in range(TILE_ROWS):
        for tile_x in range(TILE_COLUMNS):
            for scanline in range(8):
                y = tile_y * 8 + scanline
                row = [pixels[y][tile_x * 8 + bit] for bit in range(8)]
                used = set(row)
                if len(used) > 2:
                    raise ValueError(
                        f"tile ({tile_x},{tile_y}) scanline {scanline} "
                        f"uses colors {sorted(used)}"
                    )

                if used == {TRANSPARENT}:
                    patterns.append(0)
                    colors.append(0x11)
                    continue

                if TRANSPARENT in used:
                    foreground = next(color for color in used if color != TRANSPARENT)
                    background = BLACK
                    bits = 0
                    for bit, color in enumerate(row):
                        if color != TRANSPARENT:
                            bits |= 0x80 >> bit
                elif len(used) == 1:
                    foreground = next(iter(used))
                    background = BLACK
                    bits = 0xFF
                else:
                    counts = sorted(
                        ((row.count(color), color) for color in used),
                        reverse=True,
                    )
                    background = counts[0][1]
                    foreground = counts[1][1]
                    bits = 0
                    for bit, color in enumerate(row):
                        if color == foreground:
                            bits |= 0x80 >> bit

                patterns.append(bits)
                colors.append((foreground << 4) | background)

    return bytes(patterns), bytes(colors)


def png_chunk(kind: bytes, data: bytes) -> bytes:
    checksum = zlib.crc32(kind + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", checksum)


def write_png(
    path: Path, pixels: list[list[int]], *, transparent_background: bool
) -> None:
    rows: list[bytes] = []
    for row in pixels:
        encoded = bytearray()
        for color in row:
            red, green, blue = TMS9918_PALETTE[color]
            alpha = 0 if transparent_background and color == TRANSPARENT else 255
            encoded.extend((red, green, blue, alpha))
        rows.append(b"\x00" + bytes(encoded))
    payload = (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 6, 0, 0, 0))
        + png_chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
        + png_chunk(b"IEND", b"")
    )
    path.write_bytes(payload)


def write_pages(patterns: bytes, colors: bytes) -> list[dict[str, int | str]]:
    pages: list[dict[str, int | str]] = []
    start_row = 0
    bytes_per_tile_row = TILE_COLUMNS * 8
    for page, rows in enumerate((24, 24, 22)):
        start = start_row * bytes_per_tile_row
        end = (start_row + rows) * bytes_per_tile_row
        pattern_name = f"HIGH_SCORE_TEE_G2_{page}.TIAI"
        color_name = f"HIGH_SCORE_TEE_G2_{page}.TIAK"
        write_instance(
            OUTPUT / pattern_name,
            TILE_COLUMNS,
            rows,
            patterns[start:end],
            f"HSG2{page}I",
        )
        write_instance(
            OUTPUT / color_name,
            TILE_COLUMNS,
            rows,
            colors[start:end],
            f"HSG2{page}K",
        )
        pages.append(
            {
                "page": page,
                "start_tile_row": start_row,
                "rows": rows,
                "pattern": pattern_name,
                "color": color_name,
            }
        )
        start_row += rows
    return pages


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    pixels = canvas()
    draw_player(pixels)
    draw_upper_cup(pixels)
    levels = draw_shaft_and_levels(pixels)
    patterns, colors = encode_ti(pixels)

    write_png(
        OUTPUT / "high-score-tee-gold-g2-80x560.png",
        pixels,
        transparent_background=True,
    )
    write_png(
        OUTPUT / "high-score-tee-gold-g2-vdp-preview.png",
        pixels,
        transparent_background=False,
    )
    (OUTPUT / "high-score-tee-gold-g2-pattern.bin").write_bytes(patterns)
    (OUTPUT / "high-score-tee-gold-g2-color.bin").write_bytes(colors)
    pages = write_pages(patterns, colors)

    manifest = {
        "format_version": 1,
        "dimensions": {"tiles": [10, 70], "pixels": [80, 560]},
        "graphics_mode": "TMS9918A Graphics II",
        "tile_scanline_color_limit": 2,
        "dithering": "none",
        "level_formula": "tile_row = 6 + (50 - board_number)",
        "top_cup_levels": [46, 47, 48, 49, 50],
        "numbered_levels": list(range(5, 51, 5)),
        "pages": pages,
        "levels": levels,
        "pattern_bytes": len(patterns),
        "color_bytes": len(colors),
    }
    (OUTPUT / "high-score-tee-gold-g2.json").write_text(
        json.dumps(manifest, indent=2) + "\n",
        encoding="utf-8",
    )
    print(
        f"{OUTPUT.relative_to(ROOT)}: 10x70 tiles, no dithering, "
        f"{len(patterns)} pattern bytes, {len(colors)} color bytes"
    )


if __name__ == "__main__":
    main()
