from __future__ import annotations

import json
import copy
import re
import sys
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent.parent
TOOLS = ROOT / "targets" / "ti994a" / "tools"
sys.path.insert(0, str(TOOLS))

import build_gameplay  # noqa: E402


CATALOG_PATH = ROOT / "boards" / "boards.json"
SCHEMA_PATH = ROOT / "boards" / "boards.schema.json"
GOLDEN_PATH = ROOT / "designer" / "tests" / "golden" / "board_records_v1.json"
SOURCE_PROJECT_PATH = ROOT / "targets" / "ti994a" / "skins" / "board-sources.json"

REQUIRED_BOARD_FIELDS = {
    "id",
    "number",
    "origin",
    "description",
    "background_id",
    "surface_id",
    "difficulty",
    "axes",
    "par_seconds",
    "base_points",
    "two_player",
    "rows",
}
OPTIONAL_BOARD_FIELDS = {
    "tile_set_id",
    "surface_tiles",
}
DIFFICULTY_PREFIX = {
    "beginner": "B",
    "novice": "N",
    "expert": "E",
}


def load_json(path: Path) -> dict[str, object]:
    with path.open(encoding="utf-8") as source:
        return json.load(source)


class BoardCatalogContractTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.catalog = load_json(CATALOG_PATH)
        cls.schema = load_json(SCHEMA_PATH)
        cls.golden = load_json(GOLDEN_PATH)

    def test_schema_and_catalog_are_version_one(self) -> None:
        self.assertEqual(
            self.schema["$schema"],
            "https://json-schema.org/draft/2020-12/schema",
        )
        self.assertEqual(self.schema["properties"]["format_version"]["const"], 1)
        self.assertEqual(self.catalog["format_version"], 1)
        self.assertEqual(self.golden["format_version"], 1)

    def test_catalog_matches_the_v1_authoring_contract(self) -> None:
        self.assertEqual(set(self.catalog), {"format_version", "grid", "boards"})
        self.assertEqual(self.catalog["grid"], {"width": 32, "height": 18})
        boards = self.catalog["boards"]
        self.assertIsInstance(boards, list)
        self.assertGreater(len(boards), 0)

        known_ids: set[str] = set()
        known_numbers: set[tuple[str, int]] = set()
        variants_by_number: dict[int, list[dict[str, object]]] = {}
        for board in boards:
            self.assertEqual(set(board), REQUIRED_BOARD_FIELDS)

            board_id = board["id"]
            difficulty = board["difficulty"]
            number = board["number"]
            self.assertRegex(board_id, r"^[BNE][0-9]{2}$")
            self.assertIn(difficulty, DIFFICULTY_PREFIX)
            self.assertEqual(board_id[0], DIFFICULTY_PREFIX[difficulty])
            self.assertEqual(int(board_id[1:]), number)
            self.assertNotIn(board_id, known_ids)
            self.assertNotIn((difficulty, number), known_numbers)
            known_ids.add(board_id)
            known_numbers.add((difficulty, number))
            variants_by_number.setdefault(number, []).append(board)

            self.assertIs(type(number), int)
            self.assertIn(number, range(1, 256))
            self.assertEqual(len(board["origin"]), 2)
            self.assertTrue(all(type(value) is int and value >= 0 for value in board["origin"]))
            self.assertIsInstance(board["description"], str)
            self.assertIn(len(board["description"]), range(1, 30))
            self.assertTrue(all(32 <= ord(character) <= 90 for character in board["description"]))
            self.assertRegex(board["background_id"], r"^[a-z0-9]+(?:-[a-z0-9]+)*$")
            self.assertIn(board["surface_id"], {"square", "cross", "triangle"})
            self.assertIs(type(board["par_seconds"]), int)
            self.assertIn(board["par_seconds"], range(1, 65536))
            self.assertIs(type(board["base_points"]), int)
            self.assertIn(board["base_points"], range(1, 65536))
            self.assertIs(type(board["two_player"]), bool)

            axes = board["axes"]
            self.assertEqual(len(axes), len(set(axes)))
            self.assertGreater(len(axes), 0)
            self.assertLessEqual(len(axes), 4)
            self.assertTrue(set(axes).issubset(build_gameplay.AXIS_BITS))

            rows = board["rows"]
            self.assertIn(len(rows), range(1, 19))
            self.assertIn(len(rows[0]), range(1, 33))
            self.assertTrue(all(len(row) == len(rows[0]) for row in rows))
            self.assertTrue(all(re.fullmatch(r"[ O.]+", row) for row in rows))

        self.assertTrue(all(len(variants) == 3 for variants in variants_by_number.values()))
        for variants in variants_by_number.values():
            self.assertEqual(
                {variant["difficulty"] for variant in variants},
                set(DIFFICULTY_PREFIX),
            )
            reference = variants[0]
            reference_mask = [
                "".join(" " if cell == " " else "." for cell in row)
                for row in reference["rows"]
            ]
            for variant in variants[1:]:
                self.assertEqual(
                    [
                        "".join(" " if cell == " " else "." for cell in row)
                        for row in variant["rows"]
                    ],
                    reference_mask,
                )
                for field in (
                    "origin", "description", "background_id", "surface_id", "axes", "two_player",
                ):
                    self.assertEqual(variant[field], reference[field])

    def test_schema_board_properties_track_the_authoring_contract(self) -> None:
        board_schema = self.schema["$defs"]["board"]
        self.assertEqual(set(board_schema["required"]), REQUIRED_BOARD_FIELDS)
        self.assertEqual(
            set(board_schema["properties"]),
            REQUIRED_BOARD_FIELDS | OPTIONAL_BOARD_FIELDS,
        )

    def test_runtime_records_match_the_v1_golden_bytes(self) -> None:
        expected = {
            record["id"]: bytes.fromhex(record["hex"])
            for record in self.golden["records"]
        }
        actual_records: list[bytes] = []

        self.assertEqual(
            [board["id"] for board in self.catalog["boards"]],
            [record["id"] for record in self.golden["records"]],
        )
        for board in self.catalog["boards"]:
            encoded, report = build_gameplay.validate_and_encode(board)
            self.assertEqual(encoded, expected[board["id"]])
            self.assertEqual(report["encoded_bytes"], len(encoded))
            actual_records.append(encoded)

        combined = b"".join(actual_records)
        self.assertEqual(combined, bytes.fromhex(self.golden["combined_hex"]))
        self.assertEqual(len(combined), self.golden["combined_bytes"])

    def test_three_source_project_compiles_a_deduplicated_atlas(self) -> None:
        source_project = load_json(SOURCE_PROJECT_PATH)
        self.assertEqual(source_project["format_version"], 1)
        self.assertEqual(
            [source["id"] for source in source_project["sources"]],
            ["square", "cross", "triangle"],
        )

        atlas, surface_maps, report = build_gameplay.compile_surface_assets(
            self.catalog["boards"]
        )
        self.assertEqual(report["source_count"], 3)
        self.assertEqual(report["referenced_labels"], 12)
        self.assertEqual(report["unique_pattern_color_tiles"], 12)
        self.assertEqual(len(atlas), 12 * 16)
        self.assertEqual(surface_maps, {})

        painted = copy.deepcopy(self.catalog["boards"])
        for board in painted:
            if board["number"] != 1:
                continue
            width = len(board["rows"][0]) * 2 + 1
            height = len(board["rows"]) * 2 + 1
            board["tile_set_id"] = "ti99-board-sources-v1"
            board["surface_tiles"] = [["" for _ in range(width)] for _ in range(height)]
            board["surface_tiles"][0][0] = "square-r00-c00"
        _, surface_maps, report = build_gameplay.compile_surface_assets(painted)
        self.assertEqual(report["painted_board_numbers"], [1])
        self.assertEqual(len(surface_maps[1]), 9 * 7)
        self.assertNotEqual(surface_maps[1][0], 0)


if __name__ == "__main__":
    unittest.main()
