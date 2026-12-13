#!/usr/bin/env python3
"""Render exact TI Artist board-skin pairs for host-side preview.

The Qt designer intentionally does not parse TI Artist files. This small
compatibility build step uses the existing reader and emits pixel-exact PNG
companions whose dimensions preserve the source instance's 8x8 tile grid.
"""

from __future__ import annotations

import struct
import zlib
from pathlib import Path

from tiartist import load_pair


REPOSITORY_ROOT = Path(__file__).resolve().parents[3]
SOURCE = REPOSITORY_ROOT / "targets" / "ti994a" / "assets" / "boards" / "ti99-256x192"
OUTPUT = SOURCE / "native-previews"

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

SKINS = {
    "square": ("board-square-base-pattern.TIAI", "board-square-base-pattern.TIAK"),
    "triangle": ("board-triangle-base-pattern.TIAI", "board-triangle-base-pattern.TIAK"),
    "cross": ("BOARD-CROSS-BASE-PATTERN.TIAI", "BOARD-CROSS-BASE-PATTERN.TIAK"),
}


def png_chunk(kind: bytes, data: bytes) -> bytes:
    checksum = zlib.crc32(kind + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", checksum)


def write_rgb_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    stride = width * 3
    raw = b"".join(
        b"\x00" + pixels[row * stride:(row + 1) * stride]
        for row in range(height)
    )
    payload = (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + png_chunk(b"IDAT", zlib.compress(raw, 9))
        + png_chunk(b"IEND", b"")
    )
    path.write_bytes(payload)


def render_pair(pattern_path: Path, color_path: Path) -> tuple[int, int, bytes]:
    columns, rows, patterns, colors = load_pair(pattern_path, color_path)
    width = columns * 8
    height = rows * 8
    pixels = bytearray(width * height * 3)
    for tile in range(columns * rows):
        tile_x = (tile % columns) * 8
        tile_y = (tile // columns) * 8
        for scanline in range(8):
            bits = patterns[tile * 8 + scanline]
            color = colors[tile * 8 + scanline]
            foreground = TMS9918_PALETTE[color >> 4]
            background = TMS9918_PALETTE[color & 0x0F]
            for pixel in range(8):
                rgb = foreground if bits & (0x80 >> pixel) else background
                offset = ((tile_y + scanline) * width + tile_x + pixel) * 3
                pixels[offset:offset + 3] = bytes(rgb)
    return width, height, bytes(pixels)


def main() -> None:
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, (pattern_name, color_name) in SKINS.items():
        width, height, pixels = render_pair(SOURCE / pattern_name, SOURCE / color_name)
        destination = OUTPUT / f"{name}.png"
        write_rgb_png(destination, width, height, pixels)
        print(
            f"{destination.relative_to(REPOSITORY_ROOT)}: "
            f"{width // 8}x{height // 8} tiles, {width}x{height} pixels"
        )


if __name__ == "__main__":
    main()
