#!/usr/bin/env python3
"""Prepare TI Artist graphics and animation tables for the cartridge."""

from __future__ import annotations

import json
from pathlib import Path

from font import glyph
from tiartist import load_instance, load_monochrome_bmp, load_pair


ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "assets"
BUILD = ROOT / "build"

SCREEN_COLUMNS = 32
SCREEN_ROWS = 24
TABLE_SIZE = 6144
LOGO_COLUMNS = 22
LOGO_ROWS = 6
LOGO_COLUMN = 5
LOGO_ROW = 9

PRESENTS = "P R E S E N T S"
GAME_BY = "a game by"
SOFTWARE_GROUP = "- S O F T W A R E   G R O U P -"
PRESS_ANY_KEY = "- PRESS ANY KEY -"
COPYRIGHT = "COPYRIGHT (C) 2026, CISCO GARCIA"

# TMS9918 palette choices.  The chip has no second magenta, so light red is
# the nearest distinct bright partner for its magenta entry.
EFFECT_COLORS = (
    ("dark red", 6),
    ("red", 8),
    ("dark magenta", 13),
    ("magenta", 9),
    ("dark green", 12),
    ("green", 3),
    ("dark yellow", 10),
    ("yellow", 11),
    ("dark blue", 4),
    ("blue", 5),
)


def pattern_offset(row: int, column: int = 0) -> int:
    """VRAM pattern-table offset for a cell under the identity name table."""
    return (row // 8) * 2048 + (row % 8) * 256 + column * 8


def put_tiles(table: bytearray, data: bytes, columns: int, rows: int,
              screen_column: int, screen_row: int) -> None:
    for tile_row in range(rows):
        source = tile_row * columns * 8
        target = pattern_offset(screen_row + tile_row, screen_column)
        table[target:target + columns * 8] = data[source:source + columns * 8]


def put_text(patterns: bytearray, colors: bytearray | None, row: int,
             text: str, color: int = 0xF1) -> int:
    column = (SCREEN_COLUMNS - len(text)) // 2
    if column < 0:
        raise ValueError(f"text is wider than the screen: {text!r}")
    for index, character in enumerate(text):
        offset = pattern_offset(row, column + index)
        patterns[offset:offset + 8] = glyph(character)
        if colors is not None:
            colors[offset:offset + 8] = bytes((color,)) * 8
    return column


def pixel_row_bounds(patterns: bytes, columns: int, rows: int) -> tuple[int, int]:
    occupied: list[int] = []
    for pixel_row in range(rows * 8):
        tile_row, scanline = divmod(pixel_row, 8)
        for column in range(columns):
            if patterns[(tile_row * columns + column) * 8 + scanline]:
                occupied.append(pixel_row)
                break
    if not occupied:
        raise ValueError("image has no set pixels")
    return occupied[0], occupied[-1]


def byte_lines(label: str, values: list[int] | bytes, width: int = 16) -> str:
    lines = [label]
    for start in range(0, len(values), width):
        chunk = values[start:start + width]
        directive = "       BYTE " + ",".join(f">{value:02X}" for value in chunk)
        if start == 0:
            lines[-1] += directive[len(label):] if len(label) <= 7 else "\n" + directive
        else:
            lines.append(directive)
    return "\n".join(lines)


def effect_tables(first_pixel_row: int, last_pixel_row: int) -> tuple[bytes, bytes]:
    colors = [number << 4 | 1 for _, number in EFFECT_COLORS]
    logo = bytearray()
    text = bytearray()

    # Incrementing phase makes the prior row's color move down one scanline.
    for phase in range(10):
        for pixel_row in range(LOGO_ROWS * 8):
            if first_pixel_row <= pixel_row <= last_pixel_row:
                ordinal = pixel_row - first_pixel_row
                logo.append(colors[(ordinal - phase) % len(colors)])
            else:
                logo.append(0x11)

    visible_ordinal = 0
    text_ordinals: list[int | None] = []
    for character in SOFTWARE_GROUP:
        if character == " ":
            text_ordinals.append(None)
        else:
            text_ordinals.append(visible_ordinal)
            visible_ordinal += 1
    for phase in range(10):
        for ordinal in text_ordinals:
            text.append(0x11 if ordinal is None else colors[(ordinal - phase) % len(colors)])
    return bytes(logo), bytes(text)


def main() -> None:
    BUILD.mkdir(exist_ok=True)

    back_columns, back_rows, back_patterns = load_instance(
        ASSETS / "Back Trek Technologies-Med.TIAI"
    )
    spectra_columns, spectra_rows, spectra_patterns = load_instance(
        ASSETS / "Spectrasoft-Med.TIAI"
    )
    back_bmp = load_monochrome_bmp(ASSETS / "Back Trek Technologies-Med-Black.bmp")
    spectra_bmp = load_monochrome_bmp(ASSETS / "Spectrasoft-Med-Black.bmp")
    if (back_columns, back_rows, back_patterns) != back_bmp:
        raise ValueError(
            "Back Trek TIAI does not exactly match its solid-pixel BMP master; "
            "run tools/rebuild_logo_instances.py"
        )
    if (spectra_columns, spectra_rows, spectra_patterns) != spectra_bmp:
        raise ValueError(
            "Spectrasoft TIAI does not exactly match its solid-pixel BMP master; "
            "run tools/rebuild_logo_instances.py"
        )
    if (back_columns, back_rows) != (LOGO_COLUMNS, LOGO_ROWS):
        raise ValueError(f"Back Trek logo must be 22x6, got {back_columns}x{back_rows}")
    if (spectra_columns, spectra_rows) != (LOGO_COLUMNS, LOGO_ROWS):
        raise ValueError(f"Spectrasoft logo must be 22x6, got {spectra_columns}x{spectra_rows}")

    back_bounds = pixel_row_bounds(back_patterns, back_columns, back_rows)
    spectra_bounds = pixel_row_bounds(spectra_patterns, spectra_columns, spectra_rows)

    back_screen = bytearray(TABLE_SIZE)
    put_tiles(back_screen, back_patterns, back_columns, back_rows, LOGO_COLUMN, LOGO_ROW)
    put_text(back_screen, None, 16, PRESENTS)
    back_start = pattern_offset(9)
    back_end = pattern_offset(17)
    back_block = bytes(back_screen[back_start:back_end])

    spectra_screen = bytearray(TABLE_SIZE)
    put_tiles(
        spectra_screen, spectra_patterns, spectra_columns, spectra_rows,
        LOGO_COLUMN, LOGO_ROW,
    )
    put_text(spectra_screen, None, 7, GAME_BY)
    put_text(spectra_screen, None, 16, SOFTWARE_GROUP)
    spectra_start = pattern_offset(7)
    spectra_end = pattern_offset(17)
    spectra_block = bytes(spectra_screen[spectra_start:spectra_end])

    title_columns, title_rows, title_patterns, title_colors = load_pair(
        ASSETS / "Title-Screen.TIAI", ASSETS / "Title-Screen.TIAK"
    )
    if (title_columns, title_rows) != (SCREEN_COLUMNS, SCREEN_ROWS):
        raise ValueError(
            f"title screen must be 32x24, got {title_columns}x{title_rows}"
        )
    title_patterns = bytearray(title_patterns)
    title_colors = bytearray(title_colors)
    prompt_column = put_text(title_patterns, title_colors, 22, PRESS_ANY_KEY, 0xF1)
    copyright_column = put_text(title_patterns, title_colors, 23, COPYRIGHT, 0xE1)

    splash = back_block + spectra_block
    title = bytes(title_patterns + title_colors)
    (BUILD / "splash.bin").write_bytes(splash)
    (BUILD / "title.bin").write_bytes(title)

    logo_effect, text_effect = effect_tables(*spectra_bounds)
    include = "\n".join((
        "* Generated by tools/build_assets.py; do not edit.",
        byte_lines("EFFTAB ", logo_effect),
        byte_lines("TXTTAB ", text_effect),
        "",
    ))
    (BUILD / "effects.a99").write_text(include, encoding="ascii")

    # Realm measured about 1,285 VDP bytes per 60 Hz field, while only roughly
    # 4.5 ms of that field is vertical blank.  Staying near 256 data writes
    # leaves room for loop and address overhead.
    vblank_writes = {
        "fade_logo_each_frame": LOGO_COLUMNS * 8,
        "effect_frames_1_to_5": 5 * 8 + LOGO_COLUMNS * 8,
        "effect_frame_6": 6 * 8 + LOGO_COLUMNS * 8,
        "title_prompt": len(PRESS_ANY_KEY) * 8,
    }
    if max(vblank_writes.values()) > 256:
        raise ValueError("vertical-blank write budget exceeded")

    manifest = {
        "logos": {
            "back_trek": {
                "tiles": [back_columns, back_rows],
                "screen_cell": [LOGO_COLUMN, LOGO_ROW],
                "occupied_pixel_rows": list(back_bounds),
            },
            "spectrasoft": {
                "tiles": [spectra_columns, spectra_rows],
                "screen_cell": [LOGO_COLUMN, LOGO_ROW],
                "occupied_pixel_rows": list(spectra_bounds),
            },
        },
        "text": {
            "presents": {"row": 16, "column": (32 - len(PRESENTS)) // 2},
            "a_game_by": {"row": 7, "column": (32 - len(GAME_BY)) // 2},
            "software_group": {"row": 16, "column": 0},
            "press_any_key": {"row": 22, "column": prompt_column},
            "copyright": {"row": 23, "column": copyright_column},
        },
        "palette": {name: number for name, number in EFFECT_COLORS},
        "vblank_writes": vblank_writes,
        "outputs": {"splash.bin": len(splash), "title.bin": len(title)},
    }
    (BUILD / "asset_manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(f"build/splash.bin: {len(splash)} bytes")
    print(f"build/title.bin: {len(title)} bytes")
    print(
        "Spectrasoft occupied pixel rows: "
        f"{spectra_bounds[0]}-{spectra_bounds[1]} (within the 48-pixel instance)"
    )
    print(f"maximum VBlank chunk: {max(vblank_writes.values())} VDP data writes")


if __name__ == "__main__":
    main()
