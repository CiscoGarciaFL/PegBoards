#!/usr/bin/env python3
"""Read RetroVDP/TI Artist instance files.

The files are DISPLAY/VARIABLE 80 records, optionally wrapped in a 128-byte
TIFILES header.  The first record is ``columns,rows`` and the remaining
records contain eight decimal bytes for each tile in row-major order.
"""

from __future__ import annotations

import re
import struct
from pathlib import Path


TIFILES = b"\x07TIFILES"
HEADER_SIZE = 128


def _text(path: Path) -> str:
    data = path.read_bytes()
    if data[:8] != TIFILES:
        return data.decode("ascii", errors="replace")

    body = data[HEADER_SIZE:]
    records: list[str] = []
    for sector_start in range(0, len(body), 256):
        sector = body[sector_start:sector_start + 256]
        pos = 0
        while pos < len(sector):
            length = sector[pos]
            if length == 0xFF:
                break
            end = pos + 1 + length
            if end > len(sector):
                raise ValueError(f"{path}: truncated DIS/VAR 80 record")
            records.append(sector[pos + 1:end].decode("ascii", errors="replace"))
            pos = end
    return "\n".join(records)


def load_instance(path: str | Path) -> tuple[int, int, bytes]:
    """Return ``(columns, rows, tile_bytes)`` for a TIAI or TIAK file."""
    source = Path(path)
    numbers = [int(value) for value in re.findall(r"\d+", _text(source))]
    if len(numbers) < 2:
        raise ValueError(f"{source}: missing columns,rows header")
    columns, rows = numbers[:2]
    if not (1 <= columns <= 32 and 1 <= rows <= 24):
        raise ValueError(f"{source}: invalid {columns}x{rows} tile dimensions")
    size = columns * rows * 8
    values = numbers[2:2 + size]
    if len(values) != size:
        raise ValueError(f"{source}: expected {size} data bytes, found {len(values)}")
    if any(value > 255 for value in values):
        raise ValueError(f"{source}: value above 255")
    return columns, rows, bytes(values)


def load_pair(pattern_path: str | Path, color_path: str | Path) -> tuple[int, int, bytes, bytes]:
    """Read matching TIAI/TIAK files and return both tables."""
    columns, rows, patterns = load_instance(pattern_path)
    color_columns, color_rows, colors = load_instance(color_path)
    if (color_columns, color_rows) != (columns, rows):
        raise ValueError(
            f"{color_path}: {color_columns}x{color_rows} does not match "
            f"{pattern_path}: {columns}x{rows}"
        )
    return columns, rows, patterns, colors


def load_monochrome_bmp(path: str | Path) -> tuple[int, int, bytes]:
    """Convert a black-background 24/32-bit BMP to TI tile pattern bytes.

    Every non-black pixel is foreground.  This intentionally preserves the
    silhouette instead of luminance-dithering colored artwork.
    """
    source = Path(path)
    data = source.read_bytes()
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError(f"{source}: not a Windows BMP")

    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    dib_size = struct.unpack_from("<I", data, 14)[0]
    if dib_size < 40:
        raise ValueError(f"{source}: unsupported BMP header")
    width, signed_height = struct.unpack_from("<ii", data, 18)
    planes, bits_per_pixel = struct.unpack_from("<HH", data, 26)
    compression = struct.unpack_from("<I", data, 30)[0]
    if width <= 0 or signed_height == 0 or planes != 1:
        raise ValueError(f"{source}: invalid BMP dimensions")
    if bits_per_pixel not in (24, 32) or compression != 0:
        raise ValueError(f"{source}: only uncompressed 24/32-bit BMP is supported")

    height = abs(signed_height)
    if width % 8 or height % 8:
        raise ValueError(f"{source}: {width}x{height} is not tile aligned")
    bytes_per_pixel = bits_per_pixel // 8
    row_stride = ((width * bits_per_pixel + 31) // 32) * 4
    if pixel_offset + row_stride * height > len(data):
        raise ValueError(f"{source}: truncated pixel data")

    pixels: list[list[bool]] = []
    for y in range(height):
        stored_y = height - 1 - y if signed_height > 0 else y
        row_start = pixel_offset + stored_y * row_stride
        row: list[bool] = []
        for x in range(width):
            offset = row_start + x * bytes_per_pixel
            blue, green, red = data[offset:offset + 3]
            row.append(bool(red or green or blue))
        pixels.append(row)

    columns, rows = width // 8, height // 8
    patterns = bytearray()
    for tile_row in range(rows):
        for tile_column in range(columns):
            for scanline in range(8):
                value = 0
                for pixel in range(8):
                    if pixels[tile_row * 8 + scanline][tile_column * 8 + pixel]:
                        value |= 0x80 >> pixel
                patterns.append(value)
    return columns, rows, bytes(patterns)


def write_instance(path: str | Path, columns: int, rows: int, values: bytes,
                   ti_name: str) -> None:
    """Write a TIFILES DISPLAY/VARIABLE 80 TI Artist instance."""
    source = Path(path)
    expected = columns * rows * 8
    if len(values) != expected:
        raise ValueError(f"instance needs {expected} bytes, got {len(values)}")

    records = [f"{columns},{rows}".encode("ascii")]
    for start in range(0, len(values), 8):
        records.append(",".join(str(value) for value in values[start:start + 8]).encode("ascii"))
    if any(len(record) > 80 for record in records):
        raise ValueError("instance record exceeds DISPLAY/VARIABLE 80")

    sectors: list[bytes] = []
    sector = bytearray()
    for record in records:
        encoded = bytes((len(record),)) + record
        if len(sector) + len(encoded) + 1 > 256:
            sector.append(0xFF)
            sectors.append(bytes(sector).ljust(256, b"\x00"))
            sector = bytearray()
        sector.extend(encoded)
    eof_offset = len(sector)
    sector.append(0xFF)
    sectors.append(bytes(sector).ljust(256, b"\x00"))

    sector_count = len(sectors)
    if sector_count > 0xFFFF or eof_offset > 0xFF:
        raise ValueError("instance is too large for a TIFILES header")
    header = bytearray(128)
    header[:8] = TIFILES
    struct.pack_into(">H", header, 8, sector_count)
    header[10] = 0x80  # DISPLAY/VARIABLE
    header[11] = 3     # conventional records-per-sector value for DV80
    header[12] = eof_offset
    header[13] = 80
    struct.pack_into("<H", header, 14, sector_count)
    encoded_name = ti_name.upper().encode("ascii")[:10]
    header[16:16 + len(encoded_name)] = encoded_name
    source.write_bytes(header + b"".join(sectors))
