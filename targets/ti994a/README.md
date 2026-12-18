# TI-99/4A Target

This directory contains only TI-99/4A-specific source code, native graphics,
conversion helpers, and cartridge build output. It consumes the canonical
catalog from `../../boards/` and shared source artwork from
`../../assets/source/`.

Build from the repository root with:

```powershell
python targets/ti994a/tools/build.py
```

Generated files are written to `targets/ti994a/build/` and are ignored by
Git.

`display_profiles/graphics2.json` defines the TI screen grid, logical spacing,
HUD layouts, capacity limits, RetroVDP asset formats, and compiler strategy
consumed by the board designer.

`skins/classic.json` is the first board-skin contract. The designer and
cartridge use the aligned square, triangle, and cross TIAI/TIAK instances as
the native wood-texture sources. The designer center-crops their exact tiles
through the dynamic board mask; the cartridge embeds a compact 2×2 native tile
sample for each surface and repeats it through the same mask.

The cartridge build runs `tools/build_board_skin_previews.py` to regenerate
pixel-exact PNG views of those native instances. Their output dimensions are
the instance tile dimensions multiplied by 8; source PNG geometry is never
used to place or rescale the native art.
