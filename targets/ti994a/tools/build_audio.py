#!/usr/bin/env python3
"""Generate xas99 source for VGMComp2 SBF assets."""

from pathlib import Path


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
BUILD = TARGET_ROOT / "build"
TITLE_SONG = REPOSITORY_ROOT / "assets" / "source" / "audio" / "title_song.sbf"


def byte_lines(label: str, data: bytes, width: int = 16) -> list[str]:
    lines = [label]
    for offset in range(0, len(data), width):
        values = ",".join(f">{value:02X}" for value in data[offset:offset + width])
        lines.append(f"       BYTE {values}")
    lines.append("       EVEN")
    return lines


def main() -> None:
    if not TITLE_SONG.is_file():
        raise SystemExit(f"missing title song: {TITLE_SONG}")
    data = TITLE_SONG.read_bytes()
    if len(data) < 2:
        raise SystemExit(f"title song is not a valid SBF payload: {TITLE_SONG}")

    BUILD.mkdir(parents=True, exist_ok=True)
    output = BUILD / "title_song.a99"
    output.write_text("\n".join(byte_lines("TITLESONG", data)) + "\n", encoding="ascii")
    print(f"{output.relative_to(REPOSITORY_ROOT)}: {len(data)} SBF bytes")


if __name__ == "__main__":
    main()
