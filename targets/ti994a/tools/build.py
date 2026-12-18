#!/usr/bin/env python3
"""Build the TI-99/4A game cartridge plus the standalone audio test."""

from __future__ import annotations

import os
import json
import subprocess
import sys
import zipfile
from pathlib import Path


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
BUILD = TARGET_ROOT / "build"
BANK_SIZE = 8192
CARTRIDGE_BANKS = 32


def find_xas99() -> Path:
    base = Path(os.environ.get("XDT99", Path.home() / "tools" / "xdt99"))
    assembler = base / "xas99.py"
    if not assembler.is_file():
        raise SystemExit(f"xas99.py not found at {assembler}; set XDT99 to the xdt99 folder")
    return assembler


def run(*command: str | Path) -> None:
    printable = " ".join(str(part) for part in command)
    print(printable)
    subprocess.run([str(part) for part in command], cwd=TARGET_ROOT, check=True)


def assemble() -> bytes:
    for old in BUILD.glob("pegboards*.bin"):
        old.unlink()
    for old in BUILD.glob("attract*.bin"):
        old.unlink()
    run(sys.executable, TARGET_ROOT / "tools" / "build_board_skin_previews.py")
    run(sys.executable, TARGET_ROOT / "tools" / "build_assets.py")
    run(sys.executable, TARGET_ROOT / "tools" / "build_backgrounds.py")
    run(sys.executable, TARGET_ROOT / "tools" / "build_gameplay.py")
    run(sys.executable, TARGET_ROOT / "tools" / "build_audio.py")
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        TARGET_ROOT / "src" / "pegboards.a99",
        "-I",
        BUILD,
        "-L",
        BUILD / "pegboards.lst",
        "-o",
        BUILD,
    )
    candidates = (BUILD / "pegboards_b0.bin", BUILD / "pegboards.bin")
    bank_zero = next((path for path in candidates if path.is_file()), None)
    if bank_zero is None:
        raise SystemExit("xas99 did not produce the bank 0 binary")
    data = bank_zero.read_bytes()
    if len(data) > BANK_SIZE:
        raise SystemExit(f"bank 0 is {len(data)} bytes; maximum is {BANK_SIZE}")
    if len(data) < 8 or data[0] != 0xAA:
        raise SystemExit("bank 0 does not begin with a TI cartridge header")
    return data


def assemble_attract() -> bytes:
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        TARGET_ROOT / "src" / "attract.a99",
        "-L",
        BUILD / "attract.lst",
        "-o",
        BUILD,
    )
    path = BUILD / "attract.bin"
    if not path.is_file():
        raise SystemExit("xas99 did not produce the attract bank binary")
    data = path.read_bytes()
    if len(data) > BANK_SIZE:
        raise SystemExit(f"attract bank is {len(data)} bytes; maximum is {BANK_SIZE}")
    return data


def assemble_menu() -> bytes:
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        TARGET_ROOT / "src" / "menu.a99",
        "-L",
        BUILD / "menu.lst",
        "-o",
        BUILD,
    )
    path = BUILD / "menu.bin"
    if not path.is_file():
        raise SystemExit("xas99 did not produce the menu bank binary")
    data = path.read_bytes()
    if len(data) > BANK_SIZE:
        raise SystemExit(f"menu bank is {len(data)} bytes; maximum is {BANK_SIZE}")
    return data


def assemble_attract_variant(output_name: str, define: str) -> bytes:
    output = BUILD / output_name
    if output.is_file():
        output.unlink()
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        TARGET_ROOT / "src" / "attract.a99",
        "-D",
        define,
        "-L",
        BUILD / f"{Path(output_name).stem}.lst",
        "-o",
        output,
    )
    if not output.is_file():
        raise SystemExit(f"xas99 did not produce {output_name}")
    data = output.read_bytes()
    if len(data) > BANK_SIZE:
        raise SystemExit(
            f"{output_name} is {len(data)} bytes; maximum is {BANK_SIZE}"
        )
    return data


def assemble_audio_test() -> Path:
    for old in (
        BUILD / "audio_test.bin",
        BUILD / "title_audio_test.bin",
        BUILD / "title_audio_testC.bin",
    ):
        if old.is_file():
            old.unlink()
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        TARGET_ROOT / "src" / "audio_test.a99",
        "-L",
        BUILD / "audio_test.lst",
        "-o",
        BUILD,
    )
    raw = BUILD / "audio_test.bin"
    if not raw.is_file():
        raise SystemExit("xas99 did not produce the audio test binary")
    data = raw.read_bytes()
    if len(data) > BANK_SIZE:
        raise SystemExit(f"audio test is {len(data)} bytes; maximum is {BANK_SIZE}")
    if len(data) < 8 or data[0] != 0xAA:
        raise SystemExit("audio test does not begin with a TI cartridge header")
    # Classic99's raw-ROM loader uses the trailing C to identify a standard
    # CPU cartridge mapped at >6000.
    image = BUILD / "title_audio_testC.bin"
    image.write_bytes(data.ljust(BANK_SIZE, b"\xFF"))
    return image


def write_rpk(image: Path) -> Path:
    rpk = BUILD / "pegboards.rpk"
    layout = f"""<?xml version="1.0" encoding="utf-8"?>
<romset version="1.0">
  <resources>
    <rom id="romimage" file="{image.name}"/>
  </resources>
  <configuration>
    <pcb type="paged378">
      <socket id="rom_socket" uses="romimage"/>
    </pcb>
  </configuration>
</romset>
"""
    with zipfile.ZipFile(rpk, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("layout.xml", layout)
        archive.write(image, image.name)
    return rpk


def main() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    bank_zero = assemble()
    attract = assemble_attract()
    menu = assemble_menu()
    attract_stage_test = assemble_attract_variant(
        "attract_stage_test.bin", "TITLE_STAGE_TEST"
    )
    attract_scroll_prep_test = assemble_attract_variant(
        "attract_scroll_prep_test.bin", "TITLE_SCROLL_PREP_TEST"
    )
    audio_test = assemble_audio_test()
    title = (BUILD / "title.bin").read_bytes()
    splash = (BUILD / "splash.bin").read_bytes()
    title_board = (BUILD / "title_board.bin").read_bytes()
    if len(title) != 12288:
        raise SystemExit(f"title.bin is {len(title)} bytes, expected 12288")
    if len(splash) > BANK_SIZE:
        raise SystemExit(f"splash.bin is {len(splash)} bytes, maximum is {BANK_SIZE}")
    if len(title_board) > BANK_SIZE:
        raise SystemExit(
            f"title_board.bin is {len(title_board)} bytes; maximum is {BANK_SIZE}"
        )

    banks = [
        bank_zero,
        title[:BANK_SIZE],
        title[BANK_SIZE:],
        splash,
        attract,
        title_board,
        menu,
        b"",
    ]
    background_manifest = json.loads(
        (BUILD / "background_manifest.json").read_text(encoding="utf-8")
    )
    for background in background_manifest["backgrounds"]:
        for bank_key, output_key in (
            ("pattern_bank", "pattern_output"),
            ("color_bank", "color_output"),
        ):
            bank = int(background[bank_key])
            while len(banks) <= bank:
                banks.append(b"")
            payload = (BUILD / str(background[output_key])).read_bytes()
            if len(payload) > BANK_SIZE:
                raise SystemExit(
                    f"{background['id']} {bank_key} is {len(payload)} bytes; "
                    f"maximum is {BANK_SIZE}"
                )
            banks[bank] = payload
    if len(banks) > CARTRIDGE_BANKS:
        raise SystemExit(
            f"cartridge needs {len(banks)} banks; configured for {CARTRIDGE_BANKS}"
        )
    banks.extend([b""] * (CARTRIDGE_BANKS - len(banks)))
    image = BUILD / "pegboards32.bin"
    with image.open("wb") as output:
        for bank in banks:
            output.write(bank.ljust(BANK_SIZE, b"\xFF"))
    rpk = write_rpk(image)

    stage_test_image = BUILD / "title_stage_test8.bin"
    stage_test_banks = [
        bank_zero,
        title[:BANK_SIZE],
        title[BANK_SIZE:],
        splash,
        attract_stage_test,
        title_board,
        menu,
        b"",
    ]
    with stage_test_image.open("wb") as output:
        for bank in stage_test_banks:
            output.write(bank.ljust(BANK_SIZE, b"\xFF"))

    scroll_prep_test_image = BUILD / "title_scroll_prep_test8.bin"
    scroll_prep_test_banks = [
        bank_zero,
        title[:BANK_SIZE],
        title[BANK_SIZE:],
        splash,
        attract_scroll_prep_test,
        title_board,
        menu,
        b"",
    ]
    with scroll_prep_test_image.open("wb") as output:
        for bank in scroll_prep_test_banks:
            output.write(bank.ljust(BANK_SIZE, b"\xFF"))
    print(
        f"{image.relative_to(REPOSITORY_ROOT)}: "
        f"{image.stat().st_size // 1024} KiB, {CARTRIDGE_BANKS} paged378 banks "
        f"({sum(bool(bank) for bank in banks)} used)"
    )
    print(f"{rpk.relative_to(REPOSITORY_ROOT)}: MAME paged378 cartridge")
    print(
        f"{stage_test_image.relative_to(REPOSITORY_ROOT)}: "
        "64 KiB title-stage diagnostic cartridge"
    )
    print(
        f"{scroll_prep_test_image.relative_to(REPOSITORY_ROOT)}: "
        "64 KiB pre-scroll diagnostic cartridge"
    )
    print(
        f"{audio_test.relative_to(REPOSITORY_ROOT)}: "
        "8 KiB standard cartridge, title_song.sbf playback only"
    )


if __name__ == "__main__":
    main()
