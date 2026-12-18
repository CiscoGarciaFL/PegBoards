#!/usr/bin/env python3
"""Build exact 48x48 one-player and two-player TI VDP bitmap icons."""

from __future__ import annotations

import struct
import zlib
from pathlib import Path

from tiartist import write_instance


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "targets" / "ti994a" / "assets" / "icons"

WIDTH = 48
HEIGHT = 48
TILE_COLUMNS = 6
TILE_ROWS = 6

# TMS9918A palette index 7, light cyan. Index 1 is black.
FOREGROUND_RGB = (0x42, 0xEB, 0xF5)
BACKGROUND_RGB = (0x00, 0x00, 0x00)
COLOR_BYTE = 0x71


def canvas() -> list[list[bool]]:
    return [[False for _ in range(WIDTH)] for _ in range(HEIGHT)]


def set_pixel(pixels: list[list[bool]], x: int, y: int) -> None:
    if 0 <= x < WIDTH and 0 <= y < HEIGHT:
        pixels[y][x] = True


def rectangle(
    pixels: list[list[bool]], left: int, top: int, right: int, bottom: int
) -> None:
    for y in range(top, bottom + 1):
        for x in range(left, right + 1):
            set_pixel(pixels, x, y)


def ellipse(
    pixels: list[list[bool]], center_x: int, center_y: int, radius_x: int, radius_y: int
) -> None:
    for y in range(center_y - radius_y, center_y + radius_y + 1):
        for x in range(center_x - radius_x, center_x + radius_x + 1):
            dx = (x - center_x) / radius_x
            dy = (y - center_y) / radius_y
            if dx * dx + dy * dy <= 1.0:
                set_pixel(pixels, x, y)


def thick_line(
    pixels: list[list[bool]],
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    thickness: int = 2,
) -> None:
    dx = abs(x1 - x0)
    sx = 1 if x0 < x1 else -1
    dy = -abs(y1 - y0)
    sy = 1 if y0 < y1 else -1
    error = dx + dy
    radius = thickness // 2
    while True:
        for offset_y in range(-radius, radius + 1):
            for offset_x in range(-radius, radius + 1):
                set_pixel(pixels, x0 + offset_x, y0 + offset_y)
        if x0 == x1 and y0 == y1:
            break
        doubled = 2 * error
        if doubled >= dy:
            error += dy
            x0 += sx
        if doubled <= dx:
            error += dx
            y0 += sy


def draw_peg(
    pixels: list[list[bool]], center_x: int, top: int, scale: int = 1
) -> None:
    ellipse(pixels, center_x, top + 3 * scale, 3 * scale, 3 * scale)
    rectangle(
        pixels,
        center_x - scale,
        top + 6 * scale,
        center_x + scale,
        top + 10 * scale,
    )
    rectangle(
        pixels,
        center_x - 3 * scale,
        top + 10 * scale,
        center_x + 3 * scale,
        top + 11 * scale,
    )


def one_player_icon() -> list[list[bool]]:
    pixels = canvas()

    # One large restroom-sign-style figure raises a single peg in one hand.
    draw_peg(pixels, 33, 1)
    ellipse(pixels, 24, 18, 4, 4)
    thick_line(pixels, 27, 24, 31, 12, 2)
    thick_line(pixels, 21, 24, 17, 32, 2)
    rectangle(pixels, 21, 23, 27, 34)
    thick_line(pixels, 22, 34, 18, 44, 3)
    thick_line(pixels, 26, 34, 30, 44, 3)
    rectangle(pixels, 15, 43, 20, 45)
    rectangle(pixels, 28, 43, 33, 45)
    return pixels


def two_player_figure(
    pixels: list[list[bool]], center_x: int, peg_x: int, facing: int
) -> None:
    draw_peg(pixels, peg_x, 1)
    ellipse(pixels, center_x, 18, 3, 3)

    # The outside arm raises a peg; the inside arm hangs toward the partner.
    outside_shoulder = center_x - (3 * facing)
    inside_shoulder = center_x + (3 * facing)
    thick_line(pixels, outside_shoulder, 24, peg_x, 12, 2)
    thick_line(pixels, inside_shoulder, 24, center_x + (6 * facing), 32, 2)
    rectangle(pixels, center_x - 2, 22, center_x + 2, 33)
    thick_line(pixels, center_x - 1, 33, center_x - 5, 44, 2)
    thick_line(pixels, center_x + 1, 33, center_x + 5, 44, 2)
    rectangle(pixels, center_x - 7, 43, center_x - 3, 45)
    rectangle(pixels, center_x + 3, 43, center_x + 7, 45)


def two_player_icon() -> list[list[bool]]:
    pixels = canvas()
    two_player_figure(pixels, center_x=14, peg_x=6, facing=1)
    two_player_figure(pixels, center_x=34, peg_x=42, facing=-1)
    return pixels


def pattern_bytes(pixels: list[list[bool]]) -> bytes:
    values = bytearray()
    for tile_y in range(TILE_ROWS):
        for tile_x in range(TILE_COLUMNS):
            for scanline in range(8):
                value = 0
                y = tile_y * 8 + scanline
                for bit in range(8):
                    x = tile_x * 8 + bit
                    if pixels[y][x]:
                        value |= 0x80 >> bit
                values.append(value)
    return bytes(values)


def png_chunk(kind: bytes, data: bytes) -> bytes:
    checksum = zlib.crc32(kind + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", checksum)


def write_png(
    path: Path, pixels: list[list[bool]], *, transparent_background: bool
) -> None:
    raw_rows: list[bytes] = []
    for row in pixels:
        encoded = bytearray()
        for occupied in row:
            if occupied:
                encoded.extend((*FOREGROUND_RGB, 0xFF))
            elif transparent_background:
                encoded.extend((0x00, 0x00, 0x00, 0x00))
            else:
                encoded.extend((*BACKGROUND_RGB, 0xFF))
        raw_rows.append(b"\x00" + bytes(encoded))
    payload = (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 6, 0, 0, 0))
        + png_chunk(b"IDAT", zlib.compress(b"".join(raw_rows), 9))
        + png_chunk(b"IEND", b"")
    )
    path.write_bytes(payload)


def emit(stem: str, ti_name: str, pixels: list[list[bool]]) -> None:
    patterns = pattern_bytes(pixels)
    colors = bytes([COLOR_BYTE]) * len(patterns)
    write_png(OUTPUT / f"{stem}-48x48.png", pixels, transparent_background=True)
    write_png(OUTPUT / f"{stem}-vdp-preview.png", pixels, transparent_background=False)
    write_instance(
        OUTPUT / f"{stem.upper().replace('-', '_')}.TIAI",
        TILE_COLUMNS,
        TILE_ROWS,
        patterns,
        ti_name,
    )
    write_instance(
        OUTPUT / f"{stem.upper().replace('-', '_')}.TIAK",
        TILE_COLUMNS,
        TILE_ROWS,
        colors,
        ti_name,
    )


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    emit("player-one", "P1ICON", one_player_icon())
    emit("player-two", "P2ICON", two_player_icon())
    print(f"{OUTPUT.relative_to(ROOT)}: two 48x48 icons, 6x6 tiles each")


if __name__ == "__main__":
    main()
