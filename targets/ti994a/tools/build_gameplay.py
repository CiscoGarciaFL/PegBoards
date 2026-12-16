#!/usr/bin/env python3
"""Validate the board catalog and generate TI gameplay assembly data."""

from __future__ import annotations

import json
from pathlib import Path

from font import FONT, glyph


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


def validate_and_encode(board: dict[str, object]) -> tuple[bytes, dict[str, object]]:
    rows = board["rows"]
    assert isinstance(rows, list) and rows
    width = len(rows[0])
    if width > 15 or len(rows) > 15 or any(len(row) != width for row in rows):
        raise ValueError(f"{board['id']}: dimensions must be rectangular and at most 15x15")
    if any(character not in " O." for row in rows for character in row):
        raise ValueError(f"{board['id']}: rows may contain only space, O, and .")

    holes = [(x, y) for y, row in enumerate(rows) for x, value in enumerate(row) if value != " "]
    pegs = [(x, y) for y, row in enumerate(rows) for x, value in enumerate(row) if value == "O"]
    if not holes or len(pegs) < 2:
        raise ValueError(f"{board['id']}: board must contain holes and at least two pegs")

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
    text = dict(TEXT)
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


if __name__ == "__main__":
    main()
