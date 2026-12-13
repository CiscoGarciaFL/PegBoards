from __future__ import annotations

import json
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

REQUIRED_BOARD_FIELDS = {
    "id",
    "number",
    "difficulty",
    "axes",
    "par_seconds",
    "base_points",
    "two_player",
    "rows",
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
        self.assertEqual(set(self.catalog), {"format_version", "boards"})
        boards = self.catalog["boards"]
        self.assertIsInstance(boards, list)
        self.assertGreater(len(boards), 0)

        known_ids: set[str] = set()
        known_numbers: set[tuple[str, int]] = set()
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

            self.assertIs(type(number), int)
            self.assertIn(number, range(1, 256))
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
            self.assertIn(len(rows), range(1, 16))
            self.assertIn(len(rows[0]), range(1, 16))
            self.assertTrue(all(len(row) == len(rows[0]) for row in rows))
            self.assertTrue(all(re.fullmatch(r"[ O.]+", row) for row in rows))

    def test_schema_board_properties_track_the_authoring_contract(self) -> None:
        board_schema = self.schema["$defs"]["board"]
        self.assertEqual(set(board_schema["required"]), REQUIRED_BOARD_FIELDS)
        self.assertEqual(set(board_schema["properties"]), REQUIRED_BOARD_FIELDS)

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


if __name__ == "__main__":
    unittest.main()
