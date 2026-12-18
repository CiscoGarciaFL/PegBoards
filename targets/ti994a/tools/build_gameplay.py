#!/usr/bin/env python3
"""Validate the board catalog and generate TI gameplay assembly data."""

from __future__ import annotations

import json
import re
from pathlib import Path

from font import FONT, glyph
from build_board_skin_previews import TMS9918_PALETTE, write_rgb_png
from tiartist import load_pair


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
BUILD = TARGET_ROOT / "build"
CATALOG = REPOSITORY_ROOT / "boards" / "boards.json"

AXIS_BITS = {
    "horizontal": 0x01,
    "vertical": 0x02,
    "diagonal_down": 0x04,
    "diagonal_up": 0x08,
}
DIFFICULTIES = {"beginner": 0, "novice": 1, "expert": 2}
SURFACES = {
    "square": (
        "board-square-base-pattern.TIAI",
        "board-square-base-pattern.TIAK",
    ),
    "cross": (
        "BOARD-CROSS-BASE-PATTERN.TIAI",
        "BOARD-CROSS-BASE-PATTERN.TIAK",
    ),
    "triangle": (
        "board-triangle-base-pattern.TIAI",
        "board-triangle-base-pattern.TIAK",
    ),
}
SURFACE_ROOT = TARGET_ROOT / "assets" / "boards" / "ti99-256x192"
SURFACE_PROJECT = TARGET_ROOT / "skins" / "board-sources.json"
TILE_REFERENCE = re.compile(
    r"^(?P<source>[a-z0-9]+(?:-[a-z0-9]+)*)-r(?P<row>[0-9]{2})-c(?P<column>[0-9]{2})$"
)

TEXT = {
    "DTTLE": "SELECT DIFFICULTY",
    "DBEG": "B)EGINNER",
    "DNOV": "N)OVICE",
    "DEXP": "E)XPERT",
    "DHELP": "ARROWS / FIRE OR B/N/E",
    "PTTLE": "SELECT PLAYERS",
    "PONE": "1)ONE PLAYER",
    "PTWO": "2)TWO PLAYERS",
    "MQUIT": "Q)UIT",
    "PHELP": "ARROWS / FIRE OR 1-2",
    "BBTIT": "PEG BOARD B01",
    "BNTIT": "PEG BOARD N01",
    "BETIT": "PEG BOARD E01",
    "BBDIF": "DIFFICULTY  BEGINNER",
    "BNDIF": "DIFFICULTY  NOVICE",
    "BEDIF": "DIFFICULTY  EXPERT",
    "BBHOL": "HOLES  12",
    "BNHOL": "HOLES  36",
    "BEHOL": "HOLES  21",
    "BBPEG": " PEGS  11",
    "BNPEG": " PEGS  17",
    "BEPEG": " PEGS  20",
    "BBPAR": "PAR TIME  01:30",
    "BNPAR": "PAR TIME  04:00",
    "BEPAR": "PAR TIME  08:00",
    "BHELP": "SPACE OR FIRE TO START",
    "H1B1": "BOARD B01   TIME 00:00",
    "H1B2": "PEGS 11/11  SCORE 002000",
    "H1N1": "BOARD N01   TIME 00:00",
    "H1N2": "PEGS 17/17  SCORE 004000",
    "H1E1": "BOARD E01   TIME 00:00",
    "H1E2": "PEGS 20/20  SCORE 008000",
    "H2B1": "BOARD B01       TURN P1",
    "H2B2": "P1> T00:00 P11/11 S2000",
    "H2B3": "P2  T00:00 P11/11 S2000",
    "H2N1": "BOARD N01       TURN P1",
    "H2N2": "P1> T00:00 P17/17 S4000",
    "H2N3": "P2  T00:00 P17/17 S4000",
    "H2E1": "BOARD E01       TURN P1",
    "H2E2": "P1> T00:00 P20/20 S8000",
    "H2E3": "P2  T00:00 P20/20 S8000",
    "GSOLVE": "BOARD SOLVED!",
    "GSTUCK": "NO LEGAL MOVES",
    "PLEFT": "PEGS LEFT",
    "GRSLT": "  R)ETRY    N)EXT   Q)UIT",
    "CURON": ">",
    "CUROFF": " ",
}


def byte_lines(label: str, values: bytes, width: int = 16) -> list[str]:
    result: list[str] = []
    for start in range(0, len(values), width):
        prefix = f"{label:<7}" if start == 0 else "       "
        chunk = values[start:start + width]
        result.append(prefix + "BYTE " + ",".join(f">{value:02X}" for value in chunk))
    return result


def load_surface_sources() -> tuple[dict[str, object], dict[str, dict[str, object]]]:
    """Load and validate every coordinate-addressable board-art source."""
    project = json.loads(SURFACE_PROJECT.read_text(encoding="utf-8"))
    if project.get("format_version") != 1:
        raise ValueError("board-art source project must use format version 1")
    source_root = SURFACE_PROJECT.parent
    sources: dict[str, dict[str, object]] = {}
    for item in project.get("sources", []):
        source_id = str(item.get("id", ""))
        if not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", source_id):
            raise ValueError(f"invalid board-art source ID {source_id!r}")
        if source_id in sources:
            raise ValueError(f"duplicate board-art source ID {source_id}")
        pattern_path = source_root / str(item["pattern_path"])
        color_path = source_root / str(item["color_path"])
        columns, rows, patterns, colors = load_pair(pattern_path, color_path)
        expected = (int(item["columns"]), int(item["rows"]))
        if (columns, rows) != expected:
            raise ValueError(
                f"{source_id}: manifest says {expected[0]}x{expected[1]} tiles, "
                f"but TI Artist files contain {columns}x{rows}"
            )
        sources[source_id] = {
            "columns": columns,
            "rows": rows,
            "patterns": patterns,
            "colors": colors,
            "pattern_path": pattern_path,
            "color_path": color_path,
        }
    if not sources:
        raise ValueError("board-art source project contains no sources")
    return project, sources


def source_tile(
    sources: dict[str, dict[str, object]], reference: str
) -> tuple[bytes, bytes, dict[str, int | str]]:
    """Resolve one ``source-rNN-cNN`` label to exact pattern and color bytes."""
    match = TILE_REFERENCE.fullmatch(reference)
    if match is None:
        raise ValueError(f"invalid surface tile reference {reference!r}")
    source_id = match.group("source")
    if source_id not in sources:
        raise ValueError(f"surface tile references unknown source {source_id!r}")
    row = int(match.group("row"))
    column = int(match.group("column"))
    source = sources[source_id]
    columns = int(source["columns"])
    rows = int(source["rows"])
    if column >= columns or row >= rows:
        raise ValueError(
            f"{reference}: coordinate is outside the {columns}x{rows} source"
        )
    offset = (row * columns + column) * 8
    patterns = source["patterns"]
    colors = source["colors"]
    assert isinstance(patterns, bytes) and isinstance(colors, bytes)
    return (
        patterns[offset:offset + 8],
        colors[offset:offset + 8],
        {"source": source_id, "row": row, "column": column},
    )


def compile_surface_assets(
    boards: list[dict[str, object]],
) -> tuple[bytes, dict[int, bytes], dict[str, object]]:
    """Compile only tiles referenced anywhere in the complete board project.

    The first twelve entries retain the legacy 2x2 fallback for square, cross,
    and triangle. Painted coordinate references are then added in catalog order
    and deduplicated by their exact eight pattern and eight color bytes.
    """
    project, sources = load_surface_sources()
    atlas_entries: list[tuple[bytes, bytes]] = []
    index_by_bytes: dict[tuple[bytes, bytes], int] = {}
    index_by_reference: dict[str, int] = {}
    reference_details: dict[str, dict[str, int | str]] = {}

    def add_reference(reference: str) -> int:
        patterns, colors, details = source_tile(sources, reference)
        signature = (patterns, colors)
        if signature not in index_by_bytes:
            index_by_bytes[signature] = len(atlas_entries)
            atlas_entries.append(signature)
        index = index_by_bytes[signature]
        index_by_reference[reference] = index
        reference_details[reference] = details | {"atlas_index": index}
        return index

    # Preserve the current renderer's four center tiles per surface as the
    # value-zero fallback used by unpainted surface-map cells.
    for source_id in SURFACES:
        source = sources[source_id]
        columns = int(source["columns"])
        rows = int(source["rows"])
        left = max(0, columns // 2 - 1)
        top = max(0, rows // 2 - 1)
        for dy, dx in ((0, 0), (0, 1), (1, 0), (1, 1)):
            reference = f"{source_id}-r{top + dy:02d}-c{left + dx:02d}"
            patterns, colors, details = source_tile(sources, reference)
            index = len(atlas_entries)
            atlas_entries.append((patterns, colors))
            index_by_bytes.setdefault((patterns, colors), index)
            index_by_reference[reference] = index
            reference_details[reference] = details | {"atlas_index": index}

    maps_by_number: dict[int, bytes] = {}
    for board in boards:
        surface_rows = board.get("surface_tiles")
        if surface_rows is None:
            continue
        if board.get("tile_set_id") != project.get("tileset_id"):
            raise ValueError(
                f"{board['id']}: tile_set_id does not match {SURFACE_PROJECT.name}"
            )
        rows = board["rows"]
        assert isinstance(rows, list) and rows
        expected_width = len(str(rows[0])) * 2 + 1
        expected_height = len(rows) * 2 + 1
        if (not isinstance(surface_rows, list)
                or len(surface_rows) != expected_height
                or any(not isinstance(row, list) or len(row) != expected_width
                       for row in surface_rows)):
            raise ValueError(
                f"{board['id']}: surface_tiles must be "
                f"{expected_width}x{expected_height}"
            )
        encoded = bytearray()
        for surface_row in surface_rows:
            for value in surface_row:
                reference = str(value)
                if not reference:
                    encoded.append(0)
                    continue
                index = index_by_reference.get(reference)
                if index is None:
                    index = add_reference(reference)
                if index >= 255:
                    raise ValueError(
                        "the shared surface atlas exceeds 255 tiles; "
                        "split it into cartridge banks"
                    )
                encoded.append(index + 1)
        number = int(board["number"])
        existing = maps_by_number.get(number)
        if existing is not None and existing != bytes(encoded):
            raise ValueError(
                f"board {number:02d}: difficulty variants disagree on surface_tiles"
            )
        maps_by_number[number] = bytes(encoded)

    atlas = b"".join(patterns + colors for patterns, colors in atlas_entries)
    report: dict[str, object] = {
        "format_version": 1,
        "source_project": str(SURFACE_PROJECT.relative_to(REPOSITORY_ROOT)),
        "tileset_id": project["tileset_id"],
        "source_count": len(sources),
        "referenced_labels": len(index_by_reference),
        "unique_pattern_color_tiles": len(atlas_entries),
        "atlas_bytes": len(atlas),
        "painted_board_numbers": sorted(maps_by_number),
        "map_bytes": sum(len(value) for value in maps_by_number.values()),
        "references": {
            reference: reference_details[reference]
            for reference in sorted(reference_details)
        },
    }
    return atlas, maps_by_number, report


def surface_texture_atlas() -> bytes:
    """Compatibility helper used by host-side tests and older callers."""
    return compile_surface_assets([])[0]


def write_surface_atlas_preview(path: Path, atlas: bytes) -> None:
    """Write a human-inspectable PNG of the generated raw tile dictionary."""
    if len(atlas) % 16:
        raise ValueError("surface atlas is not a sequence of 16-byte tiles")
    tile_count = len(atlas) // 16
    columns = min(16, max(1, tile_count))
    rows = max(1, (tile_count + columns - 1) // columns)
    width = columns * 8
    height = rows * 8
    pixels = bytearray(width * height * 3)
    for tile in range(tile_count):
        tile_x = (tile % columns) * 8
        tile_y = (tile // columns) * 8
        base = tile * 16
        for scanline in range(8):
            pattern = atlas[base + scanline]
            color = atlas[base + 8 + scanline]
            foreground = TMS9918_PALETTE[color >> 4]
            background = TMS9918_PALETTE[color & 0x0F]
            for pixel in range(8):
                rgb = foreground if pattern & (0x80 >> pixel) else background
                offset = ((tile_y + scanline) * width + tile_x + pixel) * 3
                pixels[offset:offset + 3] = bytes(rgb)
    write_rgb_png(path, width, height, bytes(pixels))


def validate_and_encode(board: dict[str, object]) -> tuple[bytes, dict[str, object]]:
    rows = board["rows"]
    assert isinstance(rows, list) and rows
    width = len(rows[0])
    if width > 32 or len(rows) > 18 or any(len(row) != width for row in rows):
        raise ValueError(f"{board['id']}: dimensions must be rectangular and at most 32x18")
    if any(character not in " O." for row in rows for character in row):
        raise ValueError(f"{board['id']}: rows may contain only space, O, and .")

    holes = [(x, y) for y, row in enumerate(rows) for x, value in enumerate(row) if value != " "]
    pegs = [(x, y) for y, row in enumerate(rows) for x, value in enumerate(row) if value == "O"]
    if not holes or len(holes) > 255 or len(pegs) < 2 or len(pegs) > 255:
        raise ValueError(
            f"{board['id']}: board must contain 1-255 holes and 2-255 pegs"
        )

    axes = board["axes"]
    axis_mask = sum(AXIS_BITS[name] for name in axes)
    directions: list[tuple[int, int]] = []
    for name, direction in (
        ("horizontal", (1, 0)),
        ("vertical", (0, 1)),
        ("diagonal_down", (1, 1)),
        ("diagonal_up", (1, -1)),
    ):
        if name in axes:
            directions.extend((direction, (-direction[0], -direction[1])))

    index = {position: ordinal for ordinal, position in enumerate(holes)}
    moves: list[tuple[int, int, int]] = []
    for x, y in holes:
        for dx, dy in directions:
            over = (x + dx, y + dy)
            destination = (x + 2 * dx, y + 2 * dy)
            if over in index and destination in index:
                moves.append((index[(x, y)], index[over], index[destination]))

    state = sum(1 << index[position] for position in pegs)
    rejected: set[int] = set()

    def solve(value: int) -> bool:
        if value.bit_count() == 1:
            return True
        if value in rejected:
            return False
        for source, over, destination in moves:
            if value & (1 << source) and value & (1 << over) and not value & (1 << destination):
                if solve(value ^ (1 << source) ^ (1 << over) ^ (1 << destination)):
                    return True
        rejected.add(value)
        return False

    if not solve(state):
        raise ValueError(f"{board['id']}: initial position cannot finish with one peg")

    cells = width * len(rows)
    plane_bytes = (cells + 7) // 8

    def plane(predicate: str) -> bytes:
        result = bytearray(plane_bytes)
        for y, row in enumerate(rows):
            for x, character in enumerate(row):
                enabled = character != " " if predicate == "hole" else character == "O"
                if enabled:
                    ordinal = y * width + x
                    result[ordinal // 8] |= 0x80 >> (ordinal & 7)
        return bytes(result)

    difficulty = DIFFICULTIES[board["difficulty"]]
    flags = 1 if board["two_player"] else 0
    par = int(board["par_seconds"])
    base = int(board["base_points"])
    header = bytes((
        int(board["number"]), difficulty, width, len(rows), axis_mask, flags,
        len(holes), len(pegs), par >> 8, par & 0xFF, base >> 8, base & 0xFF,
    ))
    encoded = header + plane("hole") + plane("peg")
    report = {
        "id": board["id"],
        "difficulty": board["difficulty"],
        "dimensions": [width, len(rows)],
        "axes": axes,
        "holes": len(holes),
        "pegs": len(pegs),
        "par_seconds": par,
        "encoded_bytes": len(encoded),
        "solver_rejected_states": len(rejected),
    }
    return encoded, report


def main() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    by_difficulty: dict[str, dict[str, object]] = {}
    for board in catalog["boards"]:
        difficulty = str(board["difficulty"])
        if difficulty in by_difficulty:
            raise ValueError(
                f"the current TI rotation supports one {difficulty} board; "
                "add cartridge selection before adding another"
            )
        by_difficulty[difficulty] = board
    missing = set(DIFFICULTIES) - set(by_difficulty)
    if missing:
        raise ValueError(f"TI catalog is missing difficulties: {', '.join(sorted(missing))}")

    ordered_boards = [by_difficulty[name] for name in DIFFICULTIES]
    shared_text_labels = {
        "DTTLE", "DBEG", "DNOV", "DEXP", "DHELP",
        "PTTLE", "PONE", "PTWO", "MQUIT", "PHELP",
        "BHELP", "GSOLVE", "GSTUCK", "PLEFT", "GRSLT",
        "CURON", "CUROFF",
    }
    text = {label: TEXT[label] for label in shared_text_labels}
    label_tags = (("B", "BB"), ("N", "BN"), ("E", "BE"))
    for (hud_tag, metadata_tag), board in zip(label_tags, ordered_boards, strict=True):
        rows = board["rows"]
        assert isinstance(rows, list)
        holes = sum(character != " " for row in rows for character in row)
        pegs = sum(character == "O" for row in rows for character in row)
        board_id = str(board["id"])
        difficulty = str(board["difficulty"]).upper()
        minutes, seconds = divmod(int(board["par_seconds"]), 60)
        maximum_score = min(int(board["base_points"]) * 2, 999999)
        text[f"{metadata_tag}TIT"] = f"PEG BOARD {board_id}"
        text[f"{metadata_tag}DIF"] = f"DIFFICULTY  {difficulty}"
        text[f"{metadata_tag}HOL"] = f"HOLES  {holes:02d}"
        text[f"{metadata_tag}PEG"] = f" PEGS  {pegs:02d}"
        text[f"{metadata_tag}PAR"] = f"PAR TIME  {minutes:02d}:{seconds:02d}"
        text[f"H1{hud_tag}1"] = f"BOARD {board_id}   TIME 00:00"
        text[f"H1{hud_tag}2"] = f"PEGS {pegs:02d}/{pegs:02d}  SCORE {maximum_score:06d}"
        text[f"H2{hud_tag}1"] = f"BOARD {board_id}       TURN P1"
        text[f"H2{hud_tag}2"] = f"P1> T00:00 P{pegs:02d}/{pegs:02d} S{maximum_score:04d}"
        text[f"H2{hud_tag}3"] = f"P2  T00:00 P{pegs:02d}/{pegs:02d} S{maximum_score:04d}"

    lines = [
        "* Generated by targets/ti994a/tools/build_gameplay.py; do not edit.",
        "",
    ]
    for label, value in text.items():
        lines.extend(byte_lines(label, value.encode("ascii")))
    # A fixed ASCII-indexed table keeps runtime text compact.  Unsupported
    # punctuation is deliberately blank rather than requiring a lookup table.
    font_table = b"".join(
        glyph(chr(code)) if chr(code) in FONT else glyph(" ")
        for code in range(32, 128)
    )
    lines.extend(("",))
    lines.extend(byte_lines("FONTAB", font_table))
    lines.extend(("", "BDTAB DATA BDBEG,BDNOV,BDEXP", ""))

    reports = []
    labels = ("BDBEG", "BDNOV", "BDEXP")
    total = 0
    for label, board in zip(labels, ordered_boards, strict=True):
        encoded, report = validate_and_encode(board)
        reports.append(report)
        total += len(encoded)
        lines.extend(byte_lines(label, encoded))
        lines.append("       EVEN")

    lines.extend(byte_lines("PEGPAT", bytes((0x00, 0x3C, 0x7E, 0xFF, 0xFF, 0x7E, 0x3C, 0x00))))
    lines.extend(byte_lines("HOLPAT", bytes((0x00, 0x3C, 0x42, 0x81, 0x81, 0x42, 0x3C, 0x00))))
    lines.extend(byte_lines("BLKPAT", bytes(8)))
    lines.extend(byte_lines("SHDPAT", bytes((0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55))))
    arrow_patterns = (
        (0xF0, 0xC0, 0xA0, 0x90, 0x08, 0x04, 0x02, 0x01),  # northwest
        (0x00, 0x08, 0x1C, 0x3E, 0x08, 0x08, 0x08, 0x08),  # north
        (0x0F, 0x03, 0x05, 0x09, 0x10, 0x20, 0x40, 0x80),  # northeast
        (0x00, 0x00, 0x10, 0x30, 0x7F, 0x30, 0x10, 0x00),  # west
        (0x00, 0x00, 0x08, 0x0C, 0xFE, 0x0C, 0x08, 0x00),  # east
        (0x01, 0x02, 0x04, 0x08, 0x90, 0xA0, 0xC0, 0xF0),  # southwest
        (0x08, 0x08, 0x08, 0x08, 0x3E, 0x1C, 0x08, 0x00),  # south
        (0x80, 0x40, 0x20, 0x10, 0x09, 0x05, 0x03, 0x0F),  # southeast
    )
    for index, pattern in enumerate(arrow_patterns):
        lines.extend(byte_lines(f"AR{index}PAT", bytes(pattern)))
    lines.append("")
    (BUILD / "gameplay.a99").write_text("\n".join(lines), encoding="ascii")
    (BUILD / "board_manifest.json").write_text(json.dumps({
        "format_version": catalog["format_version"],
        "axis_bits": AXIS_BITS,
        "header_bytes": 12,
        "boards": reports,
        "catalog_payload_bytes": total,
    }, indent=2) + "\n", encoding="utf-8")
    print(f"targets/ti994a/build/gameplay.a99: {len(lines)} assembly lines")
    print(f"board catalog: {len(reports)} validated boards, {total} encoded bytes")


def main_catalog_rotation() -> None:
    """Generate all numbered boards and per-difficulty descriptor rotations."""
    BUILD.mkdir(parents=True, exist_ok=True)
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    boards = catalog["boards"]
    by_difficulty: dict[str, list[dict[str, object]]] = {
        name: [] for name in DIFFICULTIES
    }
    for board in boards:
        difficulty = str(board["difficulty"])
        if difficulty not in by_difficulty:
            raise ValueError(f"{board['id']}: unknown difficulty {difficulty}")
        description = str(board.get("description", ""))
        if (not 1 <= len(description) <= 29
                or any(ord(character) < 32 or ord(character) > 90
                       for character in description)):
            raise ValueError(
                f"{board['id']}: description must be 1-29 uppercase TI characters"
            )
        surface_id = str(board.get("surface_id", ""))
        if surface_id not in SURFACES:
            raise ValueError(f"{board['id']}: unknown surface template {surface_id}")
        by_difficulty[difficulty].append(board)
    for values in by_difficulty.values():
        values.sort(key=lambda item: int(item["number"]))
    number_sets = {
        difficulty: [int(board["number"]) for board in values]
        for difficulty, values in by_difficulty.items()
    }
    expected_numbers = number_sets["beginner"]
    if not expected_numbers or any(
        numbers != expected_numbers for numbers in number_sets.values()
    ):
        raise ValueError(
            "beginner, novice, and expert must contain the same ordered board numbers"
        )
    for slot, number in enumerate(expected_numbers):
        variants = [
            by_difficulty[difficulty][slot]
            for difficulty in DIFFICULTIES
        ]
        reference = variants[0]
        reference_rows = reference["rows"]
        reference_mask = [
            "".join(" " if cell == " " else "." for cell in row)
            for row in reference_rows
        ]
        for variant in variants[1:]:
            variant_mask = [
                "".join(" " if cell == " " else "." for cell in row)
                for row in variant["rows"]
            ]
            if variant_mask != reference_mask:
                raise ValueError(
                    f"board {number:02d}: difficulty variants must share one hole mask"
                )
            for field in (
                "description", "background_id", "surface_id", "axes", "two_player",
            ):
                if variant[field] != reference[field]:
                    raise ValueError(
                        f"board {number:02d}: difficulty variants disagree on {field}"
                    )
            for field in ("tile_set_id", "surface_tiles"):
                if variant.get(field) != reference.get(field):
                    raise ValueError(
                        f"board {number:02d}: difficulty variants disagree on {field}"
                    )

    surface_atlas, surface_maps, surface_report = compile_surface_assets(boards)

    background_manifest = json.loads(
        (BUILD / "background_manifest.json").read_text(encoding="utf-8")
    )
    background_banks = {
        item["id"]: (int(item["pattern_bank"]), int(item["color_bank"]))
        for item in background_manifest["backgrounds"]
    }

    ordered = [
        board
        for difficulty in DIFFICULTIES
        for board in by_difficulty[difficulty]
    ]
    shared_text_labels = (
        "DTTLE", "DBEG", "DNOV", "DEXP", "DHELP",
        "PTTLE", "PONE", "PTWO", "MQUIT", "PHELP",
        "BHELP", "GSOLVE", "GSTUCK", "PLEFT", "GRSLT",
        "CURON", "CUROFF",
    )
    text = {label: TEXT[label] for label in shared_text_labels}
    descriptors: list[dict[str, object]] = []
    reports: list[dict[str, object]] = []
    encoded_records: list[tuple[str, bytes]] = []
    for index, board in enumerate(ordered):
        tag = f"{index:02X}"
        rows = board["rows"]
        holes = sum(character != " " for row in rows for character in row)
        pegs = sum(character == "O" for row in rows for character in row)
        board_id = str(board["id"])
        difficulty = str(board["difficulty"]).upper()
        minutes, seconds = divmod(int(board["par_seconds"]), 60)
        labels = {
            "title": f"T{tag}A",
            "difficulty": f"T{tag}B",
            "holes": f"T{tag}C",
            "pegs": f"T{tag}D",
            "par": f"T{tag}E",
            "h1a": f"T{tag}F",
            "h1b": f"T{tag}G",
            "h2a": f"T{tag}F",
            "h2b": f"T{tag}G",
            "h2c": f"T{tag}G",
            "description": f"T{tag}K",
        }
        text[labels["title"]] = f"PEG BOARD {board_id}"
        text[labels["difficulty"]] = f"DIFFICULTY  {difficulty}"
        text[labels["holes"]] = f"HOLES  {holes:02d}"
        text[labels["pegs"]] = f" PEGS  {pegs:02d}"
        text[labels["par"]] = f"PAR TIME  {minutes:02d}:{seconds:02d}"
        text[labels["h1a"]] = f"BOARD {int(board['number']):02d}    TIME 00:00"
        text[labels["h1b"]] = f"PEGS {pegs:02d}/{pegs:02d}  SCORE 000000"
        text[labels["description"]] = str(board["description"])
        encoded, report = validate_and_encode(board)
        reports.append(report | {
            "description": board["description"],
            "background_id": board["background_id"],
            "surface_id": board["surface_id"],
        })
        record_label = f"R{tag}"
        encoded_records.append((record_label, encoded))
        background_id = str(board["background_id"])
        if background_id not in background_banks:
            raise ValueError(f"{board_id}: unknown background {background_id}")
        pattern_bank, color_bank = background_banks[background_id]
        descriptors.append({
            "label": f"D{tag}",
            "record": record_label,
            "labels": labels,
            "description_length": len(str(board["description"])),
            "pattern_selector": 0x6000 + pattern_bank * 2,
            "color_selector": 0x6000 + color_bank * 2,
            "surface_index": list(SURFACES).index(str(board["surface_id"])),
            "surface_map": (
                f"SM{int(board['number']):02X}"
                if int(board["number"]) in surface_maps else "0"
            ),
            "difficulty": str(board["difficulty"]),
        })

    # Intern identical generated strings. Board geometry metadata, descriptions,
    # and some HUD lines are intentionally shared by the three difficulty
    # variants, keeping the resident gameplay bank compact as the rotation grows.
    canonical_by_value: dict[str, str] = {}
    label_aliases: dict[str, str] = {}
    deduplicated_text: dict[str, str] = {}
    for label, value in text.items():
        canonical = canonical_by_value.get(value)
        if canonical is None:
            canonical_by_value[value] = label
            deduplicated_text[label] = value
            label_aliases[label] = label
        else:
            label_aliases[label] = canonical
    text = deduplicated_text
    for descriptor in descriptors:
        descriptor["labels"] = {
            key: label_aliases[label]
            for key, label in descriptor["labels"].items()
        }

    lines = [
        "* Generated by targets/ti994a/tools/build_gameplay.py; do not edit.",
        "",
    ]
    for label, value in text.items():
        lines.extend(byte_lines(label, value.encode("ascii")))
    font_table = b"".join(
        glyph(chr(code)) if chr(code) in FONT else glyph(" ")
        for code in range(32, 91)
    )
    lines.extend(("",))
    lines.extend(byte_lines("FONTAB", font_table))
    table_labels = {
        "beginner": "BTBEG",
        "novice": "BTNOV",
        "expert": "BTEXP",
    }
    lines.extend((
        "",
        "BDTAB  DATA BTBEG,BTNOV,BTEXP",
        f"BDCNT  DATA {len(expected_numbers)},{len(expected_numbers)},{len(expected_numbers)}",
    ))
    for difficulty in DIFFICULTIES:
        entries = [
            descriptor["label"]
            for descriptor in descriptors
            if descriptor["difficulty"] == difficulty
        ]
        lines.append(f"{table_labels[difficulty]:<7}DATA " + ",".join(entries))
    lines.append("")
    for descriptor in descriptors:
        labels = descriptor["labels"]
        lines.extend((
            f"{descriptor['label']:<7}DATA {descriptor['record']},{labels['title']},"
            f"{labels['difficulty']},{labels['holes']},{labels['pegs']},{labels['par']}",
            f"       DATA {labels['h1a']},{labels['h1b']},{labels['h2a']},"
            f"{labels['h2b']},{labels['h2c']},{labels['description']}",
            f"       DATA {descriptor['description_length']},"
            f">{descriptor['pattern_selector']:04X},>{descriptor['color_selector']:04X},"
            f"{descriptor['surface_index']},{descriptor['surface_map']}",
        ))
    lines.append("")
    for label, encoded in encoded_records:
        lines.extend(byte_lines(label, encoded))
        lines.append("       EVEN")

    lines.extend(byte_lines("PEGPAT", bytes((0x00, 0x3C, 0x7E, 0xFF, 0xFF, 0x7E, 0x3C, 0x00))))
    lines.extend(byte_lines("HOLPAT", bytes((0x00, 0x3C, 0x42, 0x81, 0x81, 0x42, 0x3C, 0x00))))
    lines.extend(byte_lines("SURTEX", surface_atlas))
    for number, surface_map in sorted(surface_maps.items()):
        lines.extend(byte_lines(f"SM{number:02X}", surface_map))
    lines.extend(byte_lines("BLKPAT", bytes(8)))
    lines.extend(byte_lines("SHDPAT", bytes((0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55))))
    arrow_patterns = (
        (0xF0, 0xC0, 0xA0, 0x90, 0x08, 0x04, 0x02, 0x01),
        (0x00, 0x08, 0x1C, 0x3E, 0x08, 0x08, 0x08, 0x08),
        (0x0F, 0x03, 0x05, 0x09, 0x10, 0x20, 0x40, 0x80),
        (0x00, 0x00, 0x10, 0x30, 0x7F, 0x30, 0x10, 0x00),
        (0x00, 0x00, 0x08, 0x0C, 0xFE, 0x0C, 0x08, 0x00),
        (0x01, 0x02, 0x04, 0x08, 0x90, 0xA0, 0xC0, 0xF0),
        (0x08, 0x08, 0x08, 0x08, 0x3E, 0x1C, 0x08, 0x00),
        (0x80, 0x40, 0x20, 0x10, 0x09, 0x05, 0x03, 0x0F),
    )
    for index, pattern in enumerate(arrow_patterns):
        lines.extend(byte_lines(f"AR{index}PAT", bytes(pattern)))
    lines.append("")
    (BUILD / "gameplay.a99").write_text("\n".join(lines), encoding="ascii")
    (BUILD / "surface_tile_atlas.bin").write_bytes(surface_atlas)
    write_surface_atlas_preview(BUILD / "surface_tile_atlas.png", surface_atlas)
    (BUILD / "surface_tile_manifest.json").write_text(
        json.dumps(surface_report, indent=2) + "\n", encoding="utf-8"
    )
    (BUILD / "board_manifest.json").write_text(json.dumps({
        "format_version": catalog["format_version"],
        "axis_bits": AXIS_BITS,
        "header_bytes": 12,
        "rotation_board_numbers": expected_numbers,
        "boards": reports,
        "catalog_payload_bytes": sum(len(encoded) for _, encoded in encoded_records),
    }, indent=2) + "\n", encoding="utf-8")
    print(
        f"board catalog: {len(reports)} difficulty variants, "
        f"{len(expected_numbers)} numbered boards"
    )
    print(
        f"surface atlas: {surface_report['referenced_labels']} coordinate labels, "
        f"{surface_report['unique_pattern_color_tiles']} unique tiles, "
        f"{surface_report['atlas_bytes']} raw bytes"
    )


if __name__ == "__main__":
    main_catalog_rotation()
