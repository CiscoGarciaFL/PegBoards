#!/usr/bin/env python3
"""Rebuild solid TI Artist logo masks from their black-background BMP masters."""

from pathlib import Path

from tiartist import load_instance, load_monochrome_bmp, write_instance


TARGET_ROOT = Path(__file__).resolve().parent.parent
REPOSITORY_ROOT = TARGET_ROOT.parent.parent
SHARED_ART = REPOSITORY_ROOT / "assets" / "source" / "branding"
TARGET_ART = TARGET_ROOT / "assets" / "branding"

LOGOS = (
    ("Back Trek Technologies-Med", "BACKTRK_I"),
    ("Spectrasoft-Med", "SPECTRA_I"),
)


def main() -> None:
    for stem, ti_name in LOGOS:
        bmp = SHARED_ART / f"{stem}-Black.bmp"
        instance = TARGET_ART / f"{stem}.TIAI"
        columns, rows, expected = load_monochrome_bmp(bmp)
        write_instance(instance, columns, rows, expected, ti_name)
        actual_columns, actual_rows, actual = load_instance(instance)
        if (actual_columns, actual_rows, actual) != (columns, rows, expected):
            raise RuntimeError(f"{instance}: round-trip mismatch")
        print(
            f"{instance.relative_to(REPOSITORY_ROOT)}: {columns}x{rows} tiles, "
            f"{sum(value.bit_count() for value in actual)} solid foreground pixels"
        )


if __name__ == "__main__":
    main()
