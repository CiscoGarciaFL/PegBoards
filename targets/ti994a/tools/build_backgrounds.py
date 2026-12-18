#!/usr/bin/env python3
"""Validate and stage uncompressed board backgrounds for cartridge banks."""

from __future__ import annotations

import json
import re
from pathlib import Path

from tiartist import load_pair


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
SOURCE_MANIFEST = (
    REPOSITORY_ROOT / "assets" / "source" / "backgrounds" / "underwater" / "manifest.json"
)
NATIVE_ROOT = TARGET_ROOT / "assets" / "backgrounds"
BUILD = TARGET_ROOT / "build"
FIRST_BACKGROUND_BANK = 8
EXPECTED_COLUMNS = 32
EXPECTED_ROWS = 18
TABLE_BYTES = EXPECTED_COLUMNS * EXPECTED_ROWS * 8


def native_stem(asset_id: str) -> str:
    return asset_id.upper().replace("-", "-")


def build_backgrounds() -> dict[str, object]:
    source = json.loads(SOURCE_MANIFEST.read_text(encoding="utf-8"))
    assets = source.get("assets")
    if not isinstance(assets, list) or not assets:
        raise ValueError("background manifest must contain assets")

    reports: list[dict[str, object]] = []
    seen: set[str] = set()
    for index, asset in enumerate(assets):
        asset_id = str(asset.get("id", ""))
        if not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", asset_id):
            raise ValueError(f"invalid background id: {asset_id!r}")
        if asset_id in seen:
            raise ValueError(f"duplicate background id: {asset_id}")
        seen.add(asset_id)

        stem = native_stem(asset_id)
        pattern_path = NATIVE_ROOT / f"{stem}.TIAI"
        color_path = NATIVE_ROOT / f"{stem}.TIAK"
        columns, rows, patterns, colors = load_pair(pattern_path, color_path)
        if (columns, rows) != (EXPECTED_COLUMNS, EXPECTED_ROWS):
            raise ValueError(
                f"{asset_id}: expected {EXPECTED_COLUMNS}x{EXPECTED_ROWS}, "
                f"got {columns}x{rows}"
            )
        if len(patterns) != TABLE_BYTES or len(colors) != TABLE_BYTES:
            raise ValueError(f"{asset_id}: decoded table size is not {TABLE_BYTES}")

        safe_name = asset_id.replace("-", "_")
        pattern_output = BUILD / f"background_{safe_name}_patterns.bin"
        color_output = BUILD / f"background_{safe_name}_colors.bin"
        pattern_output.write_bytes(patterns)
        color_output.write_bytes(colors)
        pattern_bank = FIRST_BACKGROUND_BANK + index * 2
        color_bank = pattern_bank + 1
        reports.append({
            "id": asset_id,
            "tiles": [columns, rows],
            "screen_origin": [0, 3],
            "decoded_bytes": len(patterns) + len(colors),
            "compressed": False,
            "pattern_bank": pattern_bank,
            "color_bank": color_bank,
            "pattern_output": pattern_output.name,
            "color_output": color_output.name,
        })

    result = {
        "format_version": 1,
        "layout": {
            "screen_origin": [0, 3],
            "screen_tiles": [EXPECTED_COLUMNS, EXPECTED_ROWS],
            "middle_pattern_set_rows": [8, 15],
            "storage": "one raw pattern bank and one raw color bank per background",
        },
        "backgrounds": reports,
    }
    (BUILD / "background_manifest.json").write_text(
        json.dumps(result, indent=2) + "\n",
        encoding="utf-8",
    )
    return result


def main() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    result = build_backgrounds()
    total = sum(item["decoded_bytes"] for item in result["backgrounds"])
    print(
        f"background catalog: {len(result['backgrounds'])} raw 32x18 images, "
        f"{total} decoded bytes"
    )


if __name__ == "__main__":
    main()
