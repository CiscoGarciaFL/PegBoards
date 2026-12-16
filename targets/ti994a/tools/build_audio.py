#!/usr/bin/env python3
"""Generate xas99 source for VGMComp2 SBF assets."""

from pathlib import Path


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
BUILD = TARGET_ROOT / "build"
TITLE_SONG = REPOSITORY_ROOT / "assets" / "source" / "audio" / "title_song.sbf"
MENU_SONG = REPOSITORY_ROOT / "assets" / "source" / "audio" / "menu_song.sbf"


def byte_lines(label: str, data: bytes, width: int = 16) -> list[str]:
    lines = [label]
    for offset in range(0, len(data), width):
        values = ",".join(f">{value:02X}" for value in data[offset:offset + width])
        lines.append(f"       BYTE {values}")
    lines.append("       EVEN")
    return lines


def main() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    for source, output_name, label in (
        (TITLE_SONG, "title_song.a99", "TITLESONG"),
        (MENU_SONG, "menu_song.a99", "MENUSONG"),
    ):
        if not source.is_file():
            raise SystemExit(f"missing song: {source}")
        data = source.read_bytes()
        if len(data) < 2:
            raise SystemExit(f"song is not a valid SBF payload: {source}")
        output = BUILD / output_name
        output.write_text(
            "\n".join(byte_lines(label, data)) + "\n",
            encoding="ascii",
        )
        print(f"{output.relative_to(REPOSITORY_ROOT)}: {len(data)} SBF bytes")


if __name__ == "__main__":
    main()
