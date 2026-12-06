#!/usr/bin/env python3
"""Build the 32 KiB TI-99/4A paged cartridge and MAME RPK."""

from __future__ import annotations

import os
import subprocess
import sys
import zipfile
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"
BANK_SIZE = 8192


def find_xas99() -> Path:
    base = Path(os.environ.get("XDT99", Path.home() / "tools" / "xdt99"))
    assembler = base / "xas99.py"
    if not assembler.is_file():
        raise SystemExit(f"xas99.py not found at {assembler}; set XDT99 to the xdt99 folder")
    return assembler


def run(*command: str | Path) -> None:
    printable = " ".join(str(part) for part in command)
    print(printable)
    subprocess.run([str(part) for part in command], cwd=ROOT, check=True)


def assemble() -> bytes:
    for old in BUILD.glob("pegboards*.bin"):
        old.unlink()
    run(sys.executable, ROOT / "tools" / "build_assets.py")
    run(sys.executable, ROOT / "tools" / "build_gameplay.py")
    run(
        sys.executable,
        find_xas99(),
        "-b",
        "-R",
        ROOT / "src" / "pegboards.a99",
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
    BUILD.mkdir(exist_ok=True)
    bank_zero = assemble()
    title = (BUILD / "title.bin").read_bytes()
    splash = (BUILD / "splash.bin").read_bytes()
    if len(title) != 12288:
        raise SystemExit(f"title.bin is {len(title)} bytes, expected 12288")
    if len(splash) > BANK_SIZE:
        raise SystemExit(f"splash.bin is {len(splash)} bytes, maximum is {BANK_SIZE}")

    banks = (
        bank_zero,
        title[:BANK_SIZE],
        title[BANK_SIZE:],
        splash,
    )
    image = BUILD / "pegboards8.bin"
    with image.open("wb") as output:
        for bank in banks:
            output.write(bank.ljust(BANK_SIZE, b"\xFF"))
    rpk = write_rpk(image)
    print(f"{image.relative_to(ROOT)}: {image.stat().st_size // 1024} KiB, 4 paged378 banks")
    print(f"{rpk.relative_to(ROOT)}: MAME paged378 cartridge")


if __name__ == "__main__":
    main()
