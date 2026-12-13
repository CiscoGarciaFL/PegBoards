# Peg Boards Discovery Document

## Project vision

**Peg Boards** is a retro puzzle game for the TI-99/4A and Apple IIe. It builds on the familiar rules of Peg Solitaire and expands them into a replayable collection of boards with both one-player and two-player play.

The goal is to create a game that feels native to each machine while sharing the same rules, level data, and verified behavior. The initial release should be small enough for a practical cartridge or floppy-disk distribution and should favor clear rules, fast play, and variety over elaborate presentation.

## Player experience

### One-player mode

The player solves a selected board by jumping one peg over another into an empty hole. The jumped peg is removed. Play continues until the board's goal is reached or no legal moves remain.

The classic goal is to finish with one peg, ideally in a designated location. Individual boards may eventually support other goals if they remain easy to understand and inexpensive to store.

### Two-player twist mode

Two players alternate turns on independent copies of the same board. Each has
a separately accumulated thinking-time clock, peg state, and score. A valid
jump ends the active player's turn; both players are allowed to solve or become
stuck before the round result is compared. `GAMEPLAY_PLAN.md` is the canonical
specification for turn order, scoring, and ties.

## Difficulty and board library

The game offers three difficulty levels: **Beginner**, **Novice**, and
**Expert**. Initial peg population and board size matter, but peg count alone
does not determine difficulty; board shape, allowed axes, available jumps,
forced moves, and the number of viable solution paths also matter.

During development, each board should be tested with a solver or move enumerator. Difficulty can then combine initial peg count with measurable characteristics such as minimum solution length, branching factor, forced openings, and the number of losing paths.

The target is a library of up to **50 boards**, provided they fit comfortably within the final cartridge or floppy-disk budget. The library should include:

- A balanced selection across all three difficulty levels.
- Distinct shapes and opening patterns, not merely small variations in peg placement.
- Boards suitable for one-player play and, where practical, tested for two-player balance.
- A stable board identifier so the same level behaves identically on every platform.

Fifty boards is a content goal rather than a fixed requirement. A smaller set of strong, well-tested boards is preferable if storage or testing limits make 50 impractical.

## Shared game architecture

The canonical definition of the game should be a small, strict **C89 reference implementation**. It is an executable specification, not necessarily the code that runs on the retro hardware.

The shared game model needs only a few deterministic elements:

- Hole definitions and board layout.
- Initial peg occupancy.
- Legal jumps represented as `from`, `over`, and `to` hole indices.
- Move validation and application.
- Turn management for one or two players.
- Goal, score, and end-of-game detection.
- Board metadata such as identifier and difficulty.

No dynamic memory allocation or operating-system services should be required. Arrays, integers, bit operations, and deterministic state transitions should be sufficient.

Rather than translating arbitrary C source, build the game around a compact intermediate representation of board data and rules. Tools can generate the tables and constants needed by each target implementation.

## Target platforms

### Apple IIe

The Apple IIe version will use 6502 assembly or a similarly compact native implementation. Its renderer, input handling, sound, and disk packaging will be platform-specific, while its game behavior and board data will conform to the shared specification.

### TI-99/4A

The TI-99/4A version will use TMS9900 assembly or another implementation appropriate to the machine. It will have its own graphics, controls, sound, and cartridge or disk packaging while following the same shared rules and board definitions.

The first implementation should not assume that both platforms have identical display dimensions, input devices, or storage layouts. The rules and board identities must match; presentation may be adapted to suit each machine.

## Board data and storage

A compact binary-compatible level format should be designed before substantial graphics work begins. Each board will likely need:

- A board identifier and difficulty value.
- Hole count and display coordinates.
- Initial occupancy as a bit set.
- A list of legal jump triples.
- Goal information and optional mode flags.

Board data should be measured early on real target formats. The project should estimate fixed engine size, per-board data size, graphics and sound size, and packaging overhead. Those measurements will determine whether 50 boards fit in the chosen cartridge or floppy configuration without bank switching, overlays, or duplicated data.

## Verification strategy

The C89 engine should have an authoritative conformance test suite. Each target implementation should receive the same initial states and move sequences, then produce matching board states, scores, turns, and win or loss results.

Tests should cover:

- Legal and illegal jumps.
- Move application and peg removal.
- No-move and goal-state detection.
- Player alternation and two-player scoring.
- Every bundled board's initial state.
- Complete known solutions where available.

Because board states are small, tools can generate many test cases and compare the retro implementations with the C89 reference in emulators. Any example bit patterns in early planning material are illustrative until they are validated by this suite.

## Development direction

The project should begin with behavior and data rather than graphics:

1. Define Peg Solitaire Core Specification v1.0.
2. Choose and prototype the two-player rules.
3. Define the portable board and level representation.
4. Implement the C89 reference engine and solver-assisted tests.
5. Create a small representative board set across all three difficulties.
6. Measure the board library and engine against Apple IIe and TI-99/4A storage budgets.
7. Implement one playable vertical slice on each target.
8. Expand, test, and balance the library toward the 50-board goal.

## Questions to resolve

- Does every board share the same one-peg goal, or can some boards use a designated finishing hole or score target?
- Should players unlock harder boards, or should the complete library be available from the start?
- What cartridge and floppy formats are the primary release targets for each machine?
- How much presentation data can be afforded after reserving space for the engine and up to 50 boards?

## Guiding principle

**Peg Boards should be one precisely defined game expressed naturally on two classic computers.** Shared rules, portable board data, and automated verification will keep both versions consistent, while platform-specific presentation will let each version feel at home on its hardware.
