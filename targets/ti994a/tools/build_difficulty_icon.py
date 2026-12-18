#!/usr/bin/env python3
"""Build a 48x48 TI Graphics II difficulty head/gauge icon."""

from __future__ import annotations

import json
import struct
import zlib
from pathlib import Path

from build_high_score_tee import TMS9918_PALETTE
from tiartist import write_instance


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "targets" / "ti994a" / "assets" / "icons"

WIDTH = 48
HEIGHT = 48
TILE_COLUMNS = 6
TILE_ROWS = 6

BLACK = 1
LIGHT_GREEN = 3
LIGHT_CYAN = 7
LIGHT_RED = 8
LIGHT_YELLOW = 11


def canvas() -> list[list[int]]:
    return [[BLACK for _ in range(WIDTH)] for _ in range(HEIGHT)]


def horizontal_span(
    pixels: list[list[int]], y: int, left: int, right: int, color: int
) -> None:
    for x in range(left, right + 1):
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
        horizontal_span(pixels, y, left, right, color)


def draw_head(pixels: list[list[int]]) -> None:
    # A deliberately stepped profile: skull at the left, face looking right.
    spans = (
        (2, 4, 15, 31),
        (5, 7, 10, 35),
        (8, 10, 7, 38),
        (11, 13, 5, 41),
        (14, 16, 4, 43),
        (17, 18, 4, 44),
        (19, 19, 4, 47),
        (20, 20, 4, 46),
        (21, 21, 4, 43),
        (22, 23, 4, 41),
        (24, 25, 5, 40),
        (26, 26, 6, 43),
        (27, 27, 7, 46),
        (28, 28, 8, 43),
        (29, 29, 9, 40),
        (30, 30, 10, 41),
        (31, 31, 11, 40),
        (32, 32, 12, 39),
        (33, 33, 13, 37),
        (34, 34, 14, 35),
    )
    for top, bottom, left, right in spans:
        for y in range(top, bottom + 1):
            horizontal_span(pixels, y, left, right, LIGHT_CYAN)

    # Neck and shoulder base keep the symbol readable at menu size.
    rectangle(pixels, 16, 35, 29, 43, LIGHT_CYAN)
    for y, (left, right) in enumerate(
        ((15, 30), (14, 31), (13, 32), (12, 33)), start=44
    ):
        horizontal_span(pixels, y, left, right, LIGHT_CYAN)

    # Eye, nostril, and mouth use the same black as the screen background.
    rectangle(pixels, 38, 17, 39, 18, BLACK)
    horizontal_span(pixels, 20, 44, 45, BLACK)
    horizontal_span(pixels, 27, 40, 43, BLACK)
    horizontal_span(pixels, 28, 39, 41, BLACK)


def draw_gauge(pixels: list[list[int]]) -> None:
    # The bars stay inside tile columns 2 and 3. Those columns are solid cyan
    # behind the gauge, so every affected scanline contains exactly two colors.
    rectangle(pixels, 18, 8, 29, 11, LIGHT_RED)
    rectangle(pixels, 17, 14, 30, 17, LIGHT_YELLOW)
    rectangle(pixels, 16, 20, 31, 23, LIGHT_GREEN)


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

                if len(used) == 1:
                    only = next(iter(used))
                    if only == BLACK:
                        foreground = background = BLACK
                        pattern = 0
                    else:
                        foreground, background = only, BLACK
                        pattern = 0xFF
                else:
                    if BLACK in used:
                        background = BLACK
                        foreground = next(color for color in used if color != BLACK)
                    else:
                        # The gauge color is always less common than cyan.
                        ordered = sorted(used, key=lambda color: row.count(color))
                        foreground, background = ordered[0], ordered[1]
                    pattern = 0
                    for bit, color in enumerate(row):
                        if color == foreground:
                            pattern |= 0x80 >> bit

                patterns.append(pattern)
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


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    pixels = canvas()
    draw_head(pixels)
    draw_gauge(pixels)
    patterns, colors = encode_ti(pixels)

    stem = "difficulty-head-gauge"
    write_png(OUTPUT / f"{stem}-48x48.png", pixels, transparent_background=True)
    write_png(OUTPUT / f"{stem}-vdp-preview.png", pixels, transparent_background=False)
    (OUTPUT / f"{stem}-pattern.bin").write_bytes(patterns)
    (OUTPUT / f"{stem}-color.bin").write_bytes(colors)
    write_instance(
        OUTPUT / "DIFFICULTY_HEAD_GAUGE.TIAI",
        TILE_COLUMNS,
        TILE_ROWS,
        patterns,
        "DIFFICON",
    )
    write_instance(
        OUTPUT / "DIFFICULTY_HEAD_GAUGE.TIAK",
        TILE_COLUMNS,
        TILE_ROWS,
        colors,
        "DIFFCOLR",
    )

    manifest = {
        "dimensions": {"pixels": [WIDTH, HEIGHT], "tiles": [6, 6]},
        "graphics_mode": "TMS9918A Graphics II",
        "palette_indices": {
            "black": BLACK,
            "light_green": LIGHT_GREEN,
            "light_cyan": LIGHT_CYAN,
            "light_red": LIGHT_RED,
            "light_yellow": LIGHT_YELLOW,
        },
        "tile_scanline_color_limit": 2,
        "pattern_bytes": len(patterns),
        "color_bytes": len(colors),
        "gauge": ["red/hard", "yellow/medium", "green/easy"],
    }
    (OUTPUT / f"{stem}.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(
        f"{OUTPUT.relative_to(ROOT) / stem}: 48x48, 6x6 tiles, "
        f"{len(patterns)} legal pattern/color scanlines"
    )


if __name__ == "__main__":
    main()
