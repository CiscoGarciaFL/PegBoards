#!/usr/bin/env python3
"""Build the 10x70-tile scrolling high-score trophy tee."""

from __future__ import annotations

import json
import struct
import zlib
from pathlib import Path

from build_player_icons import one_player_icon
from tiartist import write_instance


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "targets" / "ti994a" / "assets" / "high-score"

TILE_COLUMNS = 10
TILE_ROWS = 70
WIDTH = TILE_COLUMNS * 8
HEIGHT = TILE_ROWS * 8

BLACK = 0
LIGHT_GREEN = 3
LIGHT_CYAN = 7
LIGHT_RED = 8
DARK_YELLOW = 10
LIGHT_YELLOW = 11
GRAY = 14

TMS9918_PALETTE = (
    (0x00, 0x00, 0x00), (0x00, 0x00, 0x00),
    (0x21, 0xC8, 0x42), (0x5E, 0xDC, 0x78),
    (0x54, 0x55, 0xED), (0x7D, 0x76, 0xFC),
    (0xD4, 0x52, 0x4D), (0x42, 0xEB, 0xF5),
    (0xFC, 0x55, 0x54), (0xFF, 0x79, 0x78),
    (0xD4, 0xC1, 0x54), (0xE6, 0xCE, 0x80),
    (0x21, 0xB0, 0x3B), (0xC9, 0x5B, 0xBA),
    (0xCC, 0xCC, 0xCC), (0xFF, 0xFF, 0xFF),
)

DIGITS = {
    "0": ("111", "101", "101", "101", "111"),
    "1": ("010", "110", "010", "010", "111"),
    "2": ("111", "001", "111", "100", "111"),
    "3": ("111", "001", "111", "001", "111"),
    "4": ("101", "101", "111", "001", "001"),
    "5": ("111", "100", "111", "001", "111"),
    "6": ("111", "100", "111", "101", "111"),
    "7": ("111", "001", "010", "010", "010"),
    "8": ("111", "101", "111", "101", "111"),
    "9": ("111", "101", "111", "001", "111"),
}


def canvas() -> list[list[int]]:
    return [[BLACK for _ in range(WIDTH)] for _ in range(HEIGHT)]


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
    text = str(value)
    cursor = left
    for character in text:
        glyph = DIGITS[character]
        for glyph_y, row in enumerate(glyph):
            for glyph_x, bit in enumerate(row):
                if bit == "1":
                    set_pixel(pixels, cursor + glyph_x, top + glyph_y, color)
        cursor += 4


def draw_player_trophy(pixels: list[list[int]]) -> None:
    icon = one_player_icon()
    offset_x = 16
    for y, row in enumerate(icon):
        for x, occupied in enumerate(row):
            if occupied:
                # The raised peg and hand are gold; the player is light green.
                color = LIGHT_YELLOW if y <= 13 else LIGHT_GREEN
                set_pixel(pixels, offset_x + x, y, color)

    # Wide golf-tee cup supporting the player like a trophy.
    rectangle(pixels, 8, 48, 71, 50, LIGHT_YELLOW)
    rectangle(pixels, 12, 51, 67, 55, DARK_YELLOW)
    for y in range(56, 64):
        inset = ((y - 56) // 2) * 4
        rectangle(pixels, 16 + inset, y, 63 - inset, y, LIGHT_YELLOW)


def draw_thermometer(pixels: list[list[int]]) -> list[dict[str, int]]:
    # The thermometer occupies a complete tile column. Gray is the tile
    # background and the red center is its foreground, keeping each scanline
    # legal in Graphics II mode.
    rectangle(pixels, 40, 64, 47, 527, GRAY)
    rectangle(pixels, 43, 64, 44, 527, LIGHT_RED)

    levels: list[dict[str, int]] = []
    for board in range(1, 51):
        tile_row = 8 + (50 - board)
        top = tile_row * 8
        major = board % 5 == 0 or board in (1, 50)
        color = LIGHT_YELLOW if major else LIGHT_CYAN
        label_left = 1 if board >= 10 else 3
        draw_number(pixels, board, label_left, top + 1, color)
        rectangle(pixels, 16 if major else 24, top + 3, 39, top + 4, color)
        levels.append(
            {
                "board": board,
                "tile_row": tile_row,
                "pixel_y": top + 3,
            }
        )

    # Long lower shaft and pointed golf-tee tip.
    for y in range(528, 560):
        progress = (y - 528) / 31.0
        half_width = max(0, round(8 * (1.0 - progress)))
        left = 43 - half_width
        right = 44 + half_width
        color = LIGHT_YELLOW if y < 544 else DARK_YELLOW
        rectangle(pixels, left, y, right, y, color)

    return levels


def encode_ti(pixels: list[list[int]]) -> tuple[bytes, bytes]:
    patterns = bytearray()
    colors = bytearray()
    for tile_y in range(TILE_ROWS):
        for tile_x in range(TILE_COLUMNS):
            for scanline in range(8):
                y = tile_y * 8 + scanline
                row = [pixels[y][tile_x * 8 + bit] for bit in range(8)]
                visible = {color for color in row if color != BLACK}

                if BLACK in row:
                    if len(visible) > 1:
                        raise ValueError(
                            f"tile ({tile_x},{tile_y}) scanline {scanline} "
                            f"uses black plus colors {sorted(visible)}"
                        )
                    foreground = next(iter(visible), GRAY)
                    background = 1
                    bits = 0
                    for bit, color in enumerate(row):
                        if color == foreground:
                            bits |= 0x80 >> bit
                else:
                    if len(visible) > 2:
                        raise ValueError(
                            f"tile ({tile_x},{tile_y}) scanline {scanline} "
                            f"uses colors {sorted(visible)}"
                        )
                    counts = sorted(
                        ((row.count(color), color) for color in visible),
                        reverse=True,
                    )
                    background = counts[0][1]
                    foreground = counts[-1][1] if len(counts) == 2 else background
                    bits = 0
                    if foreground == background:
                        bits = 0xFF
                        background = 1
                    else:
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
            alpha = 0 if transparent_background and color == BLACK else 255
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
    page_rows = (24, 24, 22)
    pages: list[dict[str, int | str]] = []
    start_row = 0
    bytes_per_tile_row = TILE_COLUMNS * 8
    for page_index, rows in enumerate(page_rows):
        start = start_row * bytes_per_tile_row
        end = (start_row + rows) * bytes_per_tile_row
        stem = f"HIGH_SCORE_TEE_{page_index}"
        pattern_name = f"{stem}.TIAI"
        color_name = f"{stem}.TIAK"
        write_instance(
            OUTPUT / pattern_name,
            TILE_COLUMNS,
            rows,
            patterns[start:end],
            f"HSTEE{page_index}I",
        )
        write_instance(
            OUTPUT / color_name,
            TILE_COLUMNS,
            rows,
            colors[start:end],
            f"HSTEE{page_index}K",
        )
        pages.append(
            {
                "page": page_index,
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
    draw_player_trophy(pixels)
    levels = draw_thermometer(pixels)
    patterns, colors = encode_ti(pixels)

    write_png(
        OUTPUT / "high-score-tee-80x560.png",
        pixels,
        transparent_background=True,
    )
    write_png(
        OUTPUT / "high-score-tee-vdp-preview.png",
        pixels,
        transparent_background=False,
    )
    (OUTPUT / "high-score-tee-pattern.bin").write_bytes(patterns)
    (OUTPUT / "high-score-tee-color.bin").write_bytes(colors)
    pages = write_pages(patterns, colors)

    manifest = {
        "format_version": 1,
        "dimensions": {
            "tiles": [TILE_COLUMNS, TILE_ROWS],
            "pixels": [WIDTH, HEIGHT],
        },
        "banner_region_tiles": [32, 5],
        "trophy_rows": [0, 7],
        "level_rows": [8, 57],
        "tail_rows": [58, 69],
        "level_formula": "tile_row = 8 + (50 - board_number)",
        "tile_order": "row-major; 8 scanline bytes per tile",
        "pattern_bytes": len(patterns),
        "color_bytes": len(colors),
        "pages": pages,
        "levels": levels,
    }
    (OUTPUT / "high-score-tee.json").write_text(
        json.dumps(manifest, indent=2) + "\n",
        encoding="utf-8",
    )

    print(
        f"{OUTPUT.relative_to(ROOT)}: {TILE_COLUMNS}x{TILE_ROWS} tiles, "
        f"{WIDTH}x{HEIGHT} pixels, {len(levels)} numbered marks"
    )


if __name__ == "__main__":
    main()
