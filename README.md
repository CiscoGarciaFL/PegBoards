# Peg Boards

**Peg Boards** is a retro game for the TI-99/4A and Apple IIe, based on Peg
Solitaire with a two-player twist mode.

## TI-99/4A cartridge

The current TI cartridge vertical slice implements the complete publisher
splash sequence, title, setup, briefing, and initial board view in TMS9900
assembly:

- Back Trek Technologies color reveal with `P R E S E N T S` following the
  logo through gray, white, and cyan.
- Spectrasoft credits, a four-second 10 Hz vertical/horizontal color-shift effect, white
  hold, and blank transition.
- The full-color Peg Boards title with a 0.75-second-on/0.25-second-off prompt
  and gray copyright line.
- Sequential difficulty and player-count menus with keyboard and joystick
  control.
- A five-second board briefing and the correct one-player or Player 1 HUD.
- Three solver-validated prototype boards: orthogonal, diagonal-only, and
  mixed-axis.

The cartridge is a conventional 32 KiB `paged378` image. The full title is 12
KiB by itself, so it cannot fit in the TI cartridge's 8 KiB CPU window without
paging. This uses only four banks and no GigaCart-specific behavior.

### Build

Install [xdt99](https://github.com/endlos99/xdt99) at
`~/tools/xdt99`, or set `XDT99` to its directory, then run:

```powershell
python tools/build.py
```

The two logo BMP files are the visual masters for this animation. If either TI
Artist instance is changed or regenerated, rebuild the foreground-only masks:

```powershell
python tools/rebuild_logo_instances.py
```

The asset build compares every TIAI pixel against its BMP master and stops on
any mismatch. RetroVDP's original TIAI/TIAK pairs were valid and rendered the
logos correctly together, but they selected the visible color with both zero
and one pattern bits on different scanlines. This cartridge deliberately omits
the logo TIAK data so it can recolor each logo with one uniform color-table
value; the rebuild canonicalizes every non-black BMP pixel to a one bit.

Outputs:

- `build/pegboards8.bin` — 32 KiB Classic99-compatible 378 image. The trailing
  `8` selects the non-inverted 378 layout.
- `build/pegboards.rpk` — MAME `paged378` cartridge.
- `build/asset_manifest.json` — decoded dimensions, placements, actual logo
  pixel-row bounds, palette choices, and per-VBlank write budgets.
- `build/board_manifest.json` — encoded board sizes and solver-validation
  results.

The build reads the checked-in `.TIAI`/`.TIAK` sources directly. It validates
that both publisher logos are 22×6 tiles, the title is 32×24 tiles, and no
scheduled animated update exceeds 224 sequential VDP data writes in one
vertical blank. Timing currently targets the NTSC console's 60 Hz frame rate.

The board display is the current gameplay handoff point. `FCTN-9` returns to
the title as a developer escape while cursor and jump interaction are added.

The compact portable record is documented in [`BOARD_FORMAT.md`](BOARD_FORMAT.md),
the planned 50-board mix is in [`BOARD_CATALOG.md`](BOARD_CATALOG.md), and the
cross-platform authoring application is planned in
[`BOARD_DESIGN_TOOL_PLAN.md`](BOARD_DESIGN_TOOL_PLAN.md).
