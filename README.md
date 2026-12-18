# Peg Boards

**Peg Boards** is a retro game for the TI-99/4A and Apple IIe, based on Peg
Solitaire with a two-player twist mode.

## Repository layout

- [`assets/source/`](assets/source/) contains source artwork shared by every
  target.
- [`boards/`](boards/) contains the canonical, platform-neutral board catalog.
- [`shared/runtime/`](shared/runtime/) contains the portable C89 gameplay core.
- [`designer/`](designer/) contains the cross-platform board-design
  application and its tests.
- [`targets/ti994a/`](targets/ti994a/) contains the TI-99/4A cartridge,
  native assets, and build tools.
- [`targets/apple2e/`](targets/apple2e/) is reserved for the Apple IIe game.
- [`docs/`](docs/) contains shared formats, gameplay rules, and product plans.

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
- VGMComp2 playback of `assets/source/audio/title_song.sbf` across the complete
  attract sequence. A key stops and mutes the song before the first menu; if
  the song ends, the music and logo/title sequence restart together.
- VGMComp2 playback of `assets/source/audio/menu_song.sbf` across the
  difficulty and player-count menus.
- Sequential difficulty and player-count menus with keyboard and joystick
  control, full-width dark-red/yellow selection bars, and a selectable Quit
  action that returns to the attract sequence.
- A key/fire-gated board briefing with separate yellow identity/difficulty and
  red statistics windows, followed by the correct one-player or Player 1 HUD.
- Three numbered board geometries, each with solver-validated Beginner,
  Novice, and Expert starting-peg variants.
- A playable one-player board loop backed by the generated compact record:
  mutable peg state, movable-peg navigation, eight-direction jump validation,
  jump application, peg removal, a live elapsed timer, +10 scoring per removed
  peg, and solved/stuck detection.
- A compact shadowed two-row HUD above the centered 32×18 background, plus
  square/cross/triangle wood textures taken directly from the authored TI
  Artist board templates.
- Result actions for retrying the board, advancing to the next numbered board
  at the current difficulty, or returning to the title screen.

The board designer and cartridge share `boards/boards.json` as their handoff.
Each number owns its geometry, description, background, and surface template; its B/N/E records
provide difficulty-specific starting pegs, par, and score. Saving the catalog
and rebuilding regenerates all rotation descriptors, gameplay records,
briefing/HUD metadata, and background-bank assignments.

The cartridge is a conventional 256 KiB `paged378` image. The full title is 12
KiB by itself, so it cannot fit in the TI cartridge's 8 KiB CPU window without
paging. Banks 0–6 contain the resident game, title, splash, attract controller,
and menu. Bank 4 contains Tursi's public-domain VGMComp2 TI player,
title song, and publisher-logo effect tables. Bank 5 contains the compact
scrolling-board rows. Bank 6 contains the setup-menu controller, a second
VGMComp2 player instance, and the menu song. Starting at bank 8, every 32×18
background receives one uncompressed pattern bank and one uncompressed color
bank. Unused banks pad the physical image to 32 banks.

The reusable integration lessons from the title-music and attract-mode work
are recorded in [TI-99/4A VGMComp2 and attract-mode engineering notes](docs/TI99_VGMCOMP2_AND_ATTRACT_NOTES.md).

### Build

Install [xdt99](https://github.com/endlos99/xdt99) at
`~/tools/xdt99`, or set `XDT99` to its directory, then run:

```powershell
python targets/ti994a/tools/build.py
```

The two logo BMP files are the visual masters for this animation. If either TI
Artist instance is changed or regenerated, rebuild the foreground-only masks:

```powershell
python targets/ti994a/tools/rebuild_logo_instances.py
```

The asset build compares every TIAI pixel against its BMP master and stops on
any mismatch. RetroVDP's original TIAI/TIAK pairs were valid and rendered the
logos correctly together, but they selected the visible color with both zero
and one pattern bits on different scanlines. This cartridge deliberately omits
the logo TIAK data so it can recolor each logo with one uniform color-table
value; the rebuild canonicalizes every non-black BMP pixel to a one bit.

Outputs:

- `targets/ti994a/build/pegboards32.bin` — 256 KiB Classic99-compatible
  `paged378` image.
- `targets/ti994a/build/pegboards.rpk` — MAME `paged378` cartridge.
- `targets/ti994a/build/asset_manifest.json` — decoded dimensions, placements, actual logo
  pixel-row bounds, palette choices, and per-VBlank write budgets.
- `targets/ti994a/build/board_manifest.json` — encoded board sizes and solver-validation
  results.
- `targets/ti994a/build/background_manifest.json` — centered screen placement
  and raw pattern/color bank assignments.

Run the board-format contract and golden-record tests with:

```powershell
python -m unittest discover -s designer/tests -v
```

The shared gameplay runtime is strict C89. Build and test it with the same
CMake presets used by Realm Construction Set:

```powershell
Set-Location designer
cmake --preset windows-mingw-debug
cmake --build --preset windows-mingw-debug
ctest --preset windows-mingw-debug
Set-Location ..
```

The build reads the checked-in `.TIAI`/`.TIAK` sources directly. It validates
that both publisher logos are 22×6 tiles, the title is 32×24 tiles, and no
scheduled animated update exceeds 224 sequential VDP data writes in one
vertical blank. Timing currently targets the NTSC console's 60 Hz frame rate.

### Current gameplay controls

- Arrow keys move between pegs that have at least one legal jump. Left/right
  scan across rows and carry to the previous/next row; up/down scan columns and
  carry to the previous/next column, with whole-board wrapping.
- `Q`, `W`, `E`, `A`, `D`, `Z`, `X`, and `C` provide all eight directions.
- Enter or joystick fire selects the highlighted peg; a direction then commits
  a legal jump. Enter/fire again cancels selection. Selecting a peg draws an
  arrow for each legal jump in the empty character cell between holes.
- `FCTN-9` returns to the title as a developer escape.

On solved or stuck results, left/right (or up/down) moves the cyan selector
among `R)ETRY`, `N)EXT`, and `Q)UIT`; Enter/fire activates it. The `R`, `N`,
and `Q` keys remain direct shortcuts.

Difficulty and player menus use a common selection bar sized to their longest
item plus one character cell on each side. The active bar uses yellow text on
dark red; inactive items use black text on a gray box with a checkerboard
shadow along the left and bottom edges. All options share one popup-style
box rather than having separate item boxes. Shortcuts use the compact
`O)ption` style. Moving the selection plays a short noise tick over the menu
song. Confirming plays a three-step rising cue, hides the other labels, and flashes the
chosen row, then holds briefly so the sound and visual can settle before
continuing. `Q` selects the visible Quit action directly. Before a
stuck result, all remaining pegs blink for about four seconds, finish in white,
then move one at a time into a recentered, space-separated row at the bottom of
the board. The completed row holds for two seconds, and the result screen shows
the preserved `PEGS LEFT` count.

When input is idle, the active peg slowly pulses between white and its normal
palette color. Any input immediately restores the white active-peg highlight.

The one-player path is playable end to end. Two-player setup and HUD screens
remain present, but independent two-player board states, clocks, scoring, and
turn changes are not connected yet.

The compact portable record is documented in
[`docs/BOARD_FORMAT.md`](docs/BOARD_FORMAT.md), the planned 50-board mix is in
[`docs/BOARD_CATALOG.md`](docs/BOARD_CATALOG.md), and the
cross-platform authoring application is planned in
[`docs/BOARD_DESIGN_TOOL_PLAN.md`](docs/BOARD_DESIGN_TOOL_PLAN.md).
