# Peg Boards Designer Plan

## 1. Product direction

**Peg Boards Designer** is the working name for a cross-platform desktop tool
for creating, validating, previewing, testing, and exporting Peg Boards board
definitions.

The designer will edit the same board catalog consumed by the games. It will
not introduce an editor-only level representation. The checked-in
`boards/boards.json` file remains the canonical authoring source, and the
12-byte header plus two-bitplane record in `BOARD_FORMAT.md` remains the first
runtime output contract.

The tool has four primary responsibilities:

1. Author board geometry, starting occupancy, movement axes, and metadata.
2. Generate a common tile-based drawing plan and preview it for each target.
3. Validate and play a board with the authoritative Peg Boards game rules.
4. Generate deterministic target data and test fixtures from the canonical
   board catalog.

RetroVDP Studio remains the art and native-format tool. Peg Boards Designer
uses its files and automation interfaces; it does not duplicate RetroVDP's
pixel editor, conversion algorithms, hardware rules, or native file writers.

## 2. Confirmed technology and product boundaries

The application should use the same cross-platform stack as Realm
Construction Set and RetroVDP Studio:

- C++20
- Qt 6.8 or newer
- Qt Quick Controls 2 and QML
- CMake 3.24 or newer
- CTest and Qt Test
- Windows and Linux as first-class hosts, with no design that prevents a later
  macOS build

The application architecture should follow the same useful boundary already
established by Realm Construction Set:

```text
boards/boards.json
        |
        v
 BoardCatalog -- BoardValidator -- Solver/metrics
        |               |
        |               +-- display-profile validation
        |
        +-- Peg Boards runtime core -- Playtest session
        |
        +-- Board renderer -- semantic tile plan -- target preview/compiler
        |                                             |
        |                                             +-- generated game data
        |
        +-- RetroVdpRunner -- retrovdp-cli -- native art files
        |
        +-- Qt/QML authoring workspaces
```

The core layers must remain usable without QML. QML owns presentation and
transient tool state, not the authoritative catalog, gameplay state, solver
state, or generated output.

## 3. Architectural invariants

These rules should be treated as design constraints rather than optional
implementation details:

- A board is authored once. Host previews and all target builds consume the
  same logical record.
- Runtime screen coordinates and machine-specific tile numbers never enter the
  canonical board definition.
- Generated binary, assembly, preview, and solver files are disposable build
  artifacts, never independent sources of truth.
- The designer's Play mode calls the authoritative gameplay core directly. It
  does not reimplement move rules in QML.
- The solver may use a faster internal search representation, but every move it
  reports must also be accepted by the gameplay core.
- RetroVDP Studio owns native art decoding, legality, and format conversion.
  Integration uses a typed process boundary with JSON results and explicit
  argument arrays, never constructed shell commands.
- Saving the catalog is atomic. Export is blocked by errors, but draft boards
  with validation errors may still be saved so unfinished work is not lost.
- Target output must be reproducible: the same catalog, art inputs, target
  profile, and tool versions produce byte-identical output.

## 4. Data contracts

### 4.1 Canonical board catalog

The designer initially supports Board Format v1 exactly as documented in
`BOARD_FORMAT.md`:

- stable string ID such as `B01`, `N01`, or `E01`
- numeric board number and assigned difficulty
- target-independent 32 by 18 project grid with compact runtime bounds
- outside, occupied-hole, and empty-hole cell states
- four undirected movement-axis flags
- par time, base points, and two-player approval
- compact hole and initial-peg bitplanes

The first data-contract task is to add a JSON Schema for the current
`boards/boards.json` structure and a round-trip test. Loading and saving the
three existing boards must preserve their meaning and must continue to produce
the current 60-byte combined runtime payload.

Fields needed only by the designer should not be mixed into the binary board
record. A small, versioned project manifest may hold relative paths to the
catalog, board skin, target profiles, RetroVDP executable, and build output.
That manifest references the canonical catalog; it does not duplicate board
rows or metadata.

### 4.2 Board Format v1 stability

Format v1 should stay deliberately small. Portals, asymmetric moves, special
holes, and alternate win conditions require a flagged extension payload or a
new format version. They should not weaken the simple geometry-derived rules
that make the present record compact.

The desktop model should preserve unknown future fields where safe and report
an unsupported-version diagnostic instead of silently rewriting them.

### 4.3 Display profiles

Each target/mode has a data-driven display profile containing:

- stable target and mode IDs
- character-cell pixel dimensions
- screen columns and rows
- allowed HUD placements and reserved rectangles for one- and two-player play
- logical-hole spacing, initially two character cells on each axis
- tile, color, name-table, bank, and other relevant capacity limits
- accepted RetroVDP asset formats
- compiler/export strategy ID

The TI-99/4A Graphics II profile is the first complete profile. The Apple IIe
profile follows the same semantic contract even if its final native encoding
is different.

### 4.4 Board skin and tile roles

A versioned board-skin manifest references artwork created by RetroVDP Studio
and maps native assets to semantic roles. Initial roles should cover:

- background and board fill
- outside and inside corners
- horizontal, vertical, and diagonal edges or connectors
- occupied peg and empty hole
- selection cursor
- eight jump arrows
- valid, invalid, solved, and stuck feedback where the target uses distinct
  tiles

The manifest stores stable role names, source paths, target/mode identity,
dimensions, and content hashes. It does not store arbitrary tile numbers as
game meaning. Tile numbers are assigned by the target compiler.

## 5. Common tile-based rendering method

The current TI implementation already decodes the compact two-bitplane record
and places holes two character cells apart. The designer should extend that
idea instead of replacing it with full-screen board bitmaps.

Rendering proceeds through three explicit stages:

1. **Logical board:** holes, occupancy, axes, and metadata from the canonical
   catalog.
2. **Semantic draw plan:** target-independent cells and drawing operations such
   as board fill, edge/corner role, hole, peg, cursor, and arrow. Neighbor masks
   determine edge and connector roles. Dynamic peg and cursor state is kept
   separate from the static board surface.
3. **Target lowering:** a display profile and board skin resolve semantic roles
   to target tiles, colors, memory regions, and a compact runtime draw stream.

The semantic draw plan should normally cover the doubled logical grid:

```text
render_width  = 2 * logical_width  - 1
render_height = 2 * logical_height - 1
```

The spacer cells are available for board connectors and jump arrows. A target
compiler may lower the plan to row runs, tile commands, a compact name table,
or another native representation. That optimization is derived output; the
board author never edits it.

This design gives every target the same board silhouette and interaction
meaning while allowing a TI-99/4A implementation to exploit pattern tiles and
an Apple IIe implementation to use the closest efficient native form.

The designer needs two preview modes:

- **Design preview:** fast semantic rendering suitable for editing and zooming.
- **Target preview:** generated from the lowered artifact and native art, so it
  reveals real palette, tile, placement, and capacity behavior.

## 6. Shared gameplay core

The repository's discovery plan calls for a small C89 reference engine. That
engine should become the authoritative gameplay library used by the designer.
It remains independent of Qt, filesystems, clocks, rendering, and input APIs.

The runtime API should cover:

- load a Board Format v1 record
- initialize one- and two-player state
- enumerate and validate legal jumps
- apply a jump
- count remaining pegs
- detect solved and stuck states
- find selectable pegs and legal directions
- perform scan-and-wrap cursor navigation
- calculate scores with the documented integer rounding and clamps
- advance deterministic turn and result state

The designer links this C89 library into the C++ application and uses it for
Play mode. Target builds compile the same source where practical. Assembly
targets that cannot link the source consume the same board records and must
pass generated conformance vectors against it. This is the practical meaning
of using the same core logic across a Qt desktop application, TMS9900 code, and
6502 code.

Timers should be injected as integer ticks by the host. The core decides clock
ownership and scoring boundaries but does not read a wall clock. Playtest input
is normalized to the same neutral/direction/fire events specified in
`GAMEPLAY_PLAN.md`.

## 7. RetroVDP Studio integration

Peg Boards Designer should treat RetroVDP as a companion tool and service:

- Open or reveal the board-skin asset in RetroVDP Studio for editing.
- Invoke `retrovdp-cli` asynchronously with `QProcess`, argument arrays, and
  `--json`.
- Capture stdout, stderr, exit code, generated-file manifest, warnings, and
  stable diagnostic codes.
- Watch referenced native files and refresh previews after an external edit.
- Stage generated output and require explicit approval before replacing files.
- Record the RetroVDP version and input hashes in generated manifests.

The current RetroVDP CLI can perform deterministic screen conversion and can
load TI Artist instance pairs, while selected-region TI Artist instance export
is still primarily a desktop operation. Before the designer depends on native
instance automation, RetroVDP should expose a small headless contract for:

1. inspecting a native asset and reporting dimensions, format, target, and
   companion files;
2. rendering a target-faithful PNG preview without reconverting the art; and
3. exporting a selected tile region as `.TIAI/.TIAK` when needed.

Those additions belong in RetroVDP Studio. The Peg Boards product must not grow
a second TI Artist parser/writer merely to avoid that dependency. Existing
Peg Boards Python readers may remain as build compatibility fixtures until the
CLI contract is available, but they are not the long-term application layer.

## 8. Desktop experience

### 8.1 Main workspaces

The first useful application should have four workspaces:

1. **Catalog** — filter and select boards by difficulty, axes, validation
   status, two-player approval, shape family, and target compatibility.
2. **Design** — edit geometry and starting occupancy on a zoomable logical
   grid, with board metadata and axis controls beside it.
3. **Test** — play the selected board in one- or two-player mode with the real
   gameplay core, or step through a known solver route.
4. **Targets** — compare TI-99/4A and Apple IIe layout, native-art preview,
   memory use, warnings, and generated output.

A persistent issues drawer should group catalog, board, gameplay, art, and
target diagnostics. Double-clicking an issue should select the affected board,
field, or cell.

### 8.2 Design tools

The MVP tools are:

- paint occupied hole, empty hole, or outside cell
- rectangular selection and fill
- move, crop, pad, resize, rotate, and mirror
- choose enabled axes
- edit ID, number, difficulty, par, score, and two-player approval
- show logical coordinates, rendered bounds, hole count, and peg count
- overlay legal jump lines, opening moves, unreachable navigation cells, and
  solver route
- undo/redo through command objects

Transforms must update the logical grid only. They never bake screen positions
or target tiles into the board.

### 8.3 Playtest tools

Play mode should support:

- one-player and two-player rules from `GAMEPLAY_PLAN.md`
- keyboard and game-controller input mapped through a common action layer
- deterministic pause, retry, next-board, and reset
- current move count, peg count, time, and score
- optional developer controls for single-step, restart, solver hint, and state
  dump; these are visibly separate from release gameplay behavior
- export of a compact replay containing Board ID, catalog hash, input events,
  and timer ticks

Replays become valuable conformance fixtures for the TI-99/4A and Apple IIe
implementations.

## 9. Validation and analysis

Validation should run in layers and return structured diagnostics with stable
codes, severity, location, and suggested action.

### Structural validation

- schema and version
- unique stable ID and valid difficulty/number pairing
- compact geometry no larger than the 32 by 18 project grid
- legal cell characters and nonempty geometry
- peg plane contained by hole plane
- range checks for par, score, counts, axes, and flags

### Gameplay validation

- at least one legal opening
- one-peg solution exists
- every reported solver move is accepted by the gameplay core
- navigation can reach every selectable peg in relevant states
- known solution/replay remains valid after edits
- two-player approval requires the ordinary one-player checks and a recorded
  human-review state

### Difficulty and catalog analysis

- minimum solution length
- opening choice count and useful openings
- average and peak branching
- longest forced-move run
- explored and rejected state counts
- losing-path ratio or a bounded approximation
- rotational, mirrored, and near-duplicate warnings

Solver analysis runs on immutable snapshots off the GUI thread, supports
cancellation, and publishes a result only if it still matches the board
revision that requested it.

### Display and target validation

- doubled logical bounds fit a legal HUD placement
- one- and two-player modes checked independently
- every required semantic tile role resolves for the chosen skin
- referenced native pairs are complete and dimensionally valid
- tile, pattern, color, name-table, bank, and output-size budgets
- generated drawing commands remain within target limits

## 10. Deterministic build outputs

The board compiler should generate all target and verification artifacts from
one catalog load:

- canonical normalized catalog report
- Board Format v1 binary records and pointer/index tables
- TI TMS9900 assembly include or binary payload
- Apple IIe 6502 assembly include or binary payload
- C89 fixtures for the reference engine
- semantic draw-plan fixtures
- per-target draw streams and memory reports
- board manifest containing input hashes, tool versions, validation results,
  encoded sizes, and solver metrics
- replay/conformance vectors for legal, illegal, solved, stuck, scoring, cursor,
  and two-player state transitions

The existing `targets/ti994a/tools/build_gameplay.py` remains the initial
golden oracle. The
new compiler must reproduce its three existing records byte-for-byte before
the game build switches to the new output. During migration, CI should compare
both generators rather than replacing the Python path in one step.

## 11. Proposed repository structure

The designer can live in this repository because its canonical data and target
generators are part of the Peg Boards product. A reasonable destination is:

```text
assets/source/          source artwork shared by all targets
boards/                 canonical catalog and schema
designer/
  CMakeLists.txt
  CMakePresets.json
  app/                   future C++/QML application
  tests/                 designer contracts and golden records
docs/                    shared rules, formats, and plans
shared/runtime/
  include/               C89 gameplay API
  src/                   portable gameplay implementation
  tests/                 runtime conformance tests
targets/
  ti994a/
    assets/              only TI-native and TI-specific working art
    src/                 TMS9900 cartridge source
    tools/               TI build and conversion helpers
  apple2e/
    assets/              future Apple-native art
    src/                 future 6502 implementation
    tools/               future Apple build helpers
```

Shared meaning flows inward from `boards/`, `assets/source/`, and
`shared/runtime/`. Target-specific encodings and build assumptions stay under
their target directory, while the designer remains a separate product that
consumes those shared contracts.

## 12. Delivery phases

### Phase 0 — contracts and integration spike

Deliverables:

- record the decisions in this plan
- add JSON Schema and golden fixtures for the three existing boards
- define the C89 runtime API, display-profile schema, semantic draw-plan
  contract, board-skin manifest, and generated-manifest contract
- verify the current Windows and Linux Qt/CMake presets from Realm
  Construction Set are suitable
- prove a `QProcess` call to `retrovdp-cli --json`
- specify the missing RetroVDP native-asset inspect/render operations

Exit criterion: all current boards round-trip without semantic change and the
current 60-byte payload is locked by a golden test.

### Phase 1 — headless core and compiler

Deliverables:

- Qt-free C89 gameplay core
- C++ catalog model, schema loader, validator, solver, and metrics
- headless `pegboards-cli` commands for validate, solve, analyze, and compile
- deterministic TI output matching `build_gameplay.py`
- conformance vectors for the rules already fixed in `GAMEPLAY_PLAN.md`

Exit criterion: CI proves byte parity for current records and behavior parity
for core move, navigation, scoring, and two-player tests.

### Phase 2 — application shell and board editing

Deliverables:

- C++20/Qt/QML desktop shell with Windows and Linux presets
- project/catalog open, create, save, save-as, close, dirty-state protection,
  recent files, and atomic persistence
- Catalog and Design workspaces
- cell painting, metadata editing, transforms, undo/redo, and issues drawer
- background validation with revision filtering

Exit criterion: a user can create, repair, save, close, and reopen a valid
Board Format v1 board without hand-editing JSON.

### Phase 3 — common renderer and RetroVDP art bridge

Deliverables:

- semantic tile-plan generator
- TI-99/4A display profile and board-skin manifest
- fast design preview and artifact-derived target preview
- RetroVDP executable preference, JSON process runner, version check, file
  watching, and open-in-RetroVDP workflow
- target fit and native-asset diagnostics

Exit criterion: editing a logical board immediately updates both the semantic
preview and a target-faithful TI preview built from RetroVDP-authored assets.

### Phase 4 — full in-tool playtesting

Deliverables:

- Test workspace driven directly by the C89 gameplay core
- one-player and two-player sessions, timer injection, scoring, cursor rules,
  Jump Mode, transitions, and end states
- solver route playback and replay export
- regression fixtures from real editor sessions

Exit criterion: every first-vertical-slice acceptance item in
`GAMEPLAY_PLAN.md` can be exercised in the designer and represented by a
repeatable test vector.

### Phase 5 — Apple IIe target and production export

Deliverables:

- Apple IIe display profile, board-skin mapping, target preview, and compiler
- side-by-side target comparison
- TI and Apple output manifests, capacity reports, and build integration
- clean handoff from generated files to both game builds

Exit criterion: the same Board ID and replay produces matching logical states,
scores, and results on the designer, TI implementation, and Apple IIe
implementation.

### Phase 6 — catalog production and release hardening

Deliverables:

- bulk catalog analysis, duplicate detection, and difficulty reports
- human playtest status and two-player approval workflow
- packaging, crash-safe recovery, accessibility pass, documentation, and CI
  release builds
- workflow for growing the catalog toward 50 solver-validated boards

Exit criterion: the tool can be used as the normal production path for adding
and approving boards without manual JSON, native-data, or assembly edits.

## 13. Test strategy

The minimum automated suite should include:

- schema and catalog round trips
- Board Format v1 golden bytes and malformed-record rejection
- every legal direction and representative illegal jumps
- move application, peg counts, solved/stuck detection, cursor wrapping, and
  nearest-cursor restoration
- one- and two-player turn, timer-ownership, scoring, clamp, and tie cases
- solver solutions replayed through the runtime core
- semantic tile plans for representative rectangle, cross, diamond, triangle,
  ring, and disconnected/invalid shapes
- TI and Apple target fit at boundary sizes
- missing, orphaned, mismatched, and changed native asset cases
- RetroVDP JSON success, warning, error, timeout, cancellation, and version
  mismatch using a fixture executable
- atomic-save and overwrite-preflight behavior
- stale background validation/solver results never replacing newer edits
- game-target conformance replays in emulators when those harnesses are ready

Golden image tests should compare decoded target artifacts, not only QML
screenshots. QML tests remain focused on selection, commands, and workspace
behavior.

## 14. Principal risks and mitigations

| Risk | Mitigation |
| --- | --- |
| Designer gameplay drifts from target gameplay | Put rules in the C89 core and generate conformance replays for assembly targets. |
| TI-first rendering assumptions leak into every target | Keep semantic tile roles and display profiles target-independent; lower them in target modules. |
| RetroVDP integration requires code duplication | Add missing inspect/render/export commands to `retrovdp-cli`; keep conversion out of this repository. |
| Solver work freezes the editor | Run cancellable searches on immutable revisions and discard stale results. |
| Draft work becomes unsavable | Permit saving drafts with issues; block only approval and target export. |
| Generated output becomes a second source of truth | Rebuild from catalog, skin, profile, and hashes; never edit generated data in the designer. |
| Existing TI build changes unexpectedly | Require byte-for-byte parity with the Python generator before switching producers. |
| The 50-board catalog fills with cosmetic variants | Measure symmetry, near-duplicates, branching, forced runs, and useful openings before approval. |

## 15. Recommended first implementation backlog

The first work package should be deliberately headless:

1. Add `boards/boards.schema.json` for the current catalog.
2. Extract golden bytes and normalized reports for B01, N01, and E01.
3. Define the C89 runtime header and behavioral conformance-vector format.
4. Implement catalog load, validation, and Board Format v1 encoding in C++.
5. Reproduce the current 60-byte payload and compare it with Python output.
6. Implement move enumeration/application and replay the three known solutions.
7. Define the semantic tile roles and generate a simple plan for the rectangle,
   diagonal field, and triangle.
8. Define the TI display profile and validate one- and two-player HUD fit.
9. Build a fixture `retrovdp-cli` process test and write the proposed native
   inspect/render JSON contract.
10. Only after those contracts pass, create the Qt/QML application shell.

## 16. Decisions to confirm before Phase 1 closes

The plan uses these recommended defaults, but they should be made explicit
before the file formats are treated as stable:

- The tool's product name is **Peg Boards Designer**.
- `boards/boards.json` remains the catalog source of truth.
- One peg anywhere remains the only v1 win condition.
- A board may be saved as a draft with errors, but cannot be approved or
  exported until valid.
- The C89 gameplay core is authoritative; target assembly ports prove parity
  through conformance vectors when they cannot link it.
- Board artwork is selected by a catalog/project-level skin, not embedded in
  each v1 board record.
- Windows and Linux are the initial supported host platforms; macOS follows
  once packaging is needed.
- RetroVDP Studio changes needed for headless native-asset inspection and
  preview are accepted as an upstream dependency rather than reimplemented
  locally.
