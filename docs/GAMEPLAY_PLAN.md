# Peg Boards Gameplay Plan

## 1. Purpose

This document is the gameplay specification for the first playable release of **Peg Boards**. The Apple IIe, TI-99/4A, reference engine, tests, and board tools should all implement the behavior defined here.

The design goals are:

- Make the rules understandable after watching one move.
- Keep setup to two choices: player count and difficulty.
- Make time important without ending a game because a clock expired.
- Make two-player mode a direct competition on independent copies of the same board.
- Keep every rule practical for both target machines.

## 2. Core move rule

A move consists of selecting an occupied hole, jumping its peg over one adjacent occupied peg, and landing in the empty hole immediately beyond it. Jumps may use any of eight directions: north, northeast, east, southeast, south, southwest, west, or northwest.

For direction `(dx, dy)`, where each component is `-1`, `0`, or `1` and they are not both zero, a jump is legal when:

- The source at `(x, y)` contains a peg.
- The adjacent logical hole at `(x + dx, y + dy)` exists and contains a peg.
- The landing hole at `(x + 2*dx, y + 2*dy)` exists and is empty.

Board edges do not wrap for jumps. Wrapping is a cursor-navigation behavior only.

After a legal move:

1. The moving peg occupies the destination hole.
2. The starting hole becomes empty.
3. The jumped peg is removed.
4. The number of pegs left decreases by exactly one.

Illegal moves do not change the board, player, clock ownership, or score.

## 3. Game setup

Setup uses two sequential screens after the title screen's key or fire press:

1. **Difficulty:** Beginner, Novice, or Expert
2. **Players:** 1 or 2

Arrow keys or joystick directions move the visible selector. Enter or joystick
fire accepts it; number keys make a direct selection.

Starting a game selects a board from the chosen difficulty's rotation. There is no public board-selection menu. The game avoids an immediate repeat when at least two eligible boards are available.

Before play, a black briefing screen shows `PEG BOARD nn`, difficulty, hole
count, initial peg count, and par time. It advances after five seconds or when
Space, Enter, or joystick fire is pressed. The game then draws the board and
the one-player HUD or Player 1 two-player HUD.

Board selection may use a title-screen timing seed, but the selected board is fully identified by its Board ID. A non-public developer option may force a Board ID for testing.

## 4. Board difficulty

Difficulty is assigned to each board, not calculated during play. It should be based on solver-assisted testing rather than peg count alone.

Boards also carry an allowed-axis mask. This permits orthogonal-only,
diagonal-only, and mixed puzzles under one move rule. See
[`BOARD_FORMAT.md`](BOARD_FORMAT.md) and [`BOARD_CATALOG.md`](BOARD_CATALOG.md).

- **Beginner:** Few plausible choices, forgiving openings, and short solutions.
- **Novice:** More branching, some traps, and a moderate solution length.
- **Expert:** Deceptive choices, longer planning chains, and a high proportion of losing paths.

Each board record includes at least:

- Board ID
- Difficulty
- Logical width and height
- Hole coordinates on the logical grid
- Initial peg count
- Base points
- Par time in seconds
- One-player validation data
- Whether the board is approved for two-player play

Only two-player-approved boards enter the two-player rotation. Two-player boards should have multiple plausible paths so that the players are not simply copying one obvious solution.

Board validation must also confirm that the hole layout is navigable with the eight-direction scan-and-wrap rules. Solver-reachable states should not leave a movable peg unreachable solely because of cursor navigation.

## 5. One-player mode

### Objective

Finish with exactly one peg anywhere on the board.

### End states

- **Solved:** One peg remains. The timer stops and the final score is awarded.
- **Stuck:** More than one peg remains and no legal move exists. The timer stops and the score is zero.

### Flow

1. Show the board and a short `READY` cue.
2. Start the clock when the board becomes interactive.
3. Allow the player to make legal jumps until the board is solved or stuck.
4. Show the result screen.
5. Offer **Retry**, **Next Board**, and **Quit**.

Retry restarts the same board with a fresh timer and score. Next Board selects the next board in the current difficulty rotation. Quit returns to setup.

## 6. Two-player mode

### Objective

Both players receive independent copies of the same Board ID and starting layout. They alternate making one legal jump on their own copy. When the active player changes, the displayed peg layout changes to that player's saved board state.

Each player is trying to solve the board to one remaining peg in less active thinking time than the opponent. A move made by one player never changes the other player's pegs.

### Turn sequence

1. Player 1 starts the first board of a session.
2. Display Player 1's saved peg layout and start Player 1's clock.
3. The active player makes exactly one legal jump on their board.
4. As soon as the move is accepted, the active player's clock stops and their board state is saved.
5. Detect whether that player's board is solved, stuck, or still active.
6. If the other player is still active, show a brief player-change cue, load that player's saved layout, and start that player's clock when input becomes active.
7. Continue until both players' boards have reached a solved or stuck state.

An invalid jump or cancelled Jump Mode does not end the turn. There is no pass action.

If one player's board finishes before the other player's board, the finished player's clock and layout remain locked. The remaining player continues taking moves until their own board is solved or stuck; the game does not waste time switching to the finished player.

The starting player alternates on each subsequent board in the same session. The winner is based on independent performance rather than who happened to make the first move.

### Determining the round winner

Compare the results in this order:

1. A solved board beats a stuck board.
2. If both boards are solved, the higher final score wins.
3. If both solved scores are equal, the lower internal elapsed tick count wins.
4. If both boards are stuck, the player with fewer pegs remaining wins.
5. If both stuck players have the same number of pegs, the lower elapsed tick count wins.
6. If all relevant values are equal, the round is a draw.

Both players must be allowed to finish because every successful Peg Solitaire path removes the same number of pegs. Ending the round immediately when Player 1 solves would give the starting player an automatic one-turn advantage.

### Two-player result

Each player receives their own time-adjusted score for a solved board. A stuck board scores zero. The result screen shows:

- Winner
- Each player's solved or stuck result
- Each player's active thinking time
- Each player's pegs remaining
- Each player's board score
- Player 1 and Player 2 session totals

Each player's board score is added to their own session total. The next board keeps the same player and difficulty settings and alternates the starting player. Quit returns to setup and clears both session totals. There is no fixed match length; each board is a complete round, and the players decide when to end the session.

## 7. Clock behavior

The clock counts upward. It is not a countdown and reaching par does not stop play.

### One player

One clock measures the full attempt.

### Two players

Each player has an independent accumulated clock. Only the active player's clock runs. Each player's own elapsed time is used to calculate that player's score; time spent waiting for the opponent is never charged.

### Timing rules

- Clocks start after `READY`, when input becomes active.
- A valid move stops the active clock when the move is accepted; move and player-change animation time is not charged.
- The next active player's clock starts after their saved layout is visible and input becomes active.
- Pausing stops all gameplay clocks.
- Result, transition, and loading time never count.
- The display uses `MM:SS`; internal scoring may retain sub-second ticks.
- At `99:59`, the display remains capped, but the internal clock may continue if storage permits.

Par time is a board benchmark used for scoring, not a deadline. The same board par applies independently to both players, which makes their scores directly comparable.

## 8. Scoring

Each board has **Base Points** and a **Par Time**. A completed one-player board, or either player who solves their board in two-player mode, receives:

`score = Base Points * Par Time / Elapsed Time`

The result is clamped to this range:

- Maximum: `2 * Base Points`
- Minimum: `Base Points / 4`

Elapsed Time is never treated as less than one second. Scores are rounded to the nearest whole point.

For identical cross-platform results, scoring uses completed timer ticks rounded up to the next whole second, followed by this integer calculation:

`raw_score = (Base Points * Par Seconds + Elapsed Seconds / 2) / Elapsed Seconds`

The division is integer division, so adding half the divisor rounds to the nearest whole point. Clamp `raw_score` after the division. The multiplication must use a value wide enough for the maximum board data; the C89 reference uses `unsigned long` for the intermediate value.

Examples for a 1,000-point board:

| Completion time | Final score |
| --- | ---: |
| Half of par or faster | 2,000 |
| At par | 1,000 |
| Twice par | 500 |
| Four times par or slower | 250 |

A failed or stuck board awards zero. There are no move-by-move points because every legal jump removes exactly one peg and would add little strategic value.

During play, the HUD score is the score that would be awarded if the board ended successfully at that moment. It begins at the maximum and falls as time passes. The result screen locks the final value.

## 9. Game HUD

The HUD always prioritizes the same four facts:

- **Board:** stable Board ID
- **Time:** elapsed time in one-player; each player's own accumulated time in two-player
- **Pegs:** initial total and current pegs left for the displayed board
- **Score:** current time-adjusted score value for the displayed board

Example one-player layout:

```text
BOARD B07   TIME 01:24
PEGS 24/11  SCORE 001250
```

Example two-player layout:

```text
BOARD N12       TURN P1
P1> T00:31 P18/07 S1640
P2  T00:26 P18/08 S1880
```

In two-player mode the main board always shows the active player's saved layout. The compact player rows preserve both players' time, peg count, and current score for comparison.

The active player must be indicated by more than color alone. Use an arrow, underline, inverse text, or animation so the turn remains obvious on monochrome displays and imperfect televisions. A brief `PLAYER 1` or `PLAYER 2` transition should appear before the newly active layout accepts input.

## 10. Board interaction

The interaction model has two momentary states: **Navigate Mode** and **Jump Mode**.

### Navigate Mode

Navigate Mode is active whenever Fire is not held.

- The cursor rests only on an occupied peg that currently has at least one legal jump.
- Directional input supports all eight directions.
- Moving in a direction searches along that direction for the next selectable peg.
- Empty holes, unused board positions, and pegs with no legal jump are skipped.
- Moving past the board's navigation boundary wraps to the opposite side and continues the search.
- If the search returns to its starting coordinate without finding another selectable peg, the cursor remains where it is.

Navigation wrapping uses the board's logical bounding rectangle, not the full screen and not the HUD rectangle. For a board with logical width `W` and height `H`, each navigation step applies:

`next_x = (x + dx + W) % W`

`next_y = (y + dy + H) % H`

The search repeats those steps until it finds an occupied peg with a legal jump or returns to the starting coordinate. Wrapping never changes peg occupancy and never makes a jump legal across an edge.

When a board first appears, the initial cursor uses the selectable peg nearest the logical center of the board; ties use top-to-bottom, then left-to-right order. Each player has a separately saved cursor position in two-player mode.

If a saved cursor no longer points to a movable peg, restore the cursor to the selectable peg nearest its saved position, using the same distance and tie rules. If no selectable peg exists, the board is stuck and input does not resume.

### Jump Mode

Jump Mode is active only while Fire is held. It is a momentary modifier, not a latched toggle.

1. Holding Fire on the selected peg displays an arrow for every legal jump from that peg.
2. While Fire remains held, pressing one of the eight directions performs the jump indicated by the arrow in that direction.
3. A direction without an arrow does not move the peg or end the turn; it gives brief invalid-input feedback.
4. Releasing Fire before choosing a valid direction cancels Jump Mode and returns to Navigate Mode.
5. After a legal jump is accepted, further input is locked until Fire and the direction control return to neutral. This prevents button carry-over from causing a move on the next player's board.

A direction must transition from neutral while Fire is held before it can trigger a jump. This makes entering Jump Mode deliberate and prevents a direction already held for navigation from immediately committing a move.

A legal move provides a brief sound and clear animation. The moving peg travels to the landing hole and the jumped peg visibly disappears. In two-player mode, the active layout is then saved before the other player's layout is restored.

### Hole and arrow spacing

The renderer uses an 8-by-8-pixel character-cell grid. Each hole or peg occupies one 8-by-8 cell. Logical hole coordinates are rendered every second character cell on both axes:

`render_x = board_origin_x + 2 * logical_x`

`render_y = board_origin_y + 2 * logical_y`

This leaves the eight immediately surrounding character cells free of other holes. The spacer cell in a jump direction can therefore hold an arrow without covering a hole or peg. For example, the east arrow for a peg at render coordinate `(x, y)` occupies `(x + 1, y)`.

Holes must never be placed in immediately adjacent character cells, including diagonally. Boards should use the doubled logical grid above unless a target-specific renderer can prove an equivalent clear spacing rule.

For a board whose logical bounding rectangle is `W` holes wide by `H` holes high, its minimum rendered board area is:

`board_width_cells = 2 * W - 1`

`board_height_cells = 2 * H - 1`

An optional one-cell visual margin may be added around that rectangle, but it is not part of the board coordinates.

### Board and HUD placement

The renderer may place the HUD above, below, to the left, or to the right of the board. Placement is selected independently on each target platform according to the available character-cell dimensions.

- The board bounding rectangle, arrows, and optional margin must not overlap the HUD.
- The board should be centered within the remaining play area where practical.
- A board approved for two-player play must fit with the larger two-player HUD.
- If no supported HUD placement leaves enough room, that board is invalid for the platform or mode.
- Board-authoring tools should validate the rendered dimensions against both target display profiles.

The maximum board size is therefore not a single universal hole count. It is the largest logical `W` by `H` rectangle whose `(2*W - 1)` by `(2*H - 1)` rendered cells fit beside one of the allowed HUD placements.

## 11. Pause, retry, and assistance

- Pause freezes all clocks and obscures or replaces the board so it cannot be studied for free.
- Retry is available from the one-player result screen.
- Two-player boards cannot be restarted by one player during an active round.
- Undo and hints are out of scope for the first release. They complicate score integrity and two-player fairness.

These features can be reconsidered later as a clearly marked practice mode.

## 12. Feedback and results

The game should communicate these events distinctly:

- Movable-peg navigation
- Jump Mode entered or cancelled
- Invalid jump direction
- Legal jump
- Player turn change
- One-player solve
- One-player stuck state
- Player change and board-state swap
- Each player's solve or stuck result
- Two-player round winner or draw
- New personal or session best, if best-score storage is implemented

The result screen should explain the score with a compact breakdown:

```text
BASE       1000
PAR        02:00
TIME       01:36
TIME RATE  x1.25
FINAL      1250
```

Persistent high scores are optional for the first release. The game should at least retain the best score for each played Board ID during the current session.

## 13. Rules that must be deterministic

The shared reference implementation and both platform versions must agree on:

- Legal move detection
- Move application
- Pegs-left count
- One-player solved and stuck detection
- Player alternation
- Independent Player 1 and Player 2 board states
- Two-player result comparison and winner detection
- Eight-direction jump validation
- Selectable-peg filtering and navigation wrapping
- Jump Mode arrow directions and input-neutral requirements
- Timer ownership boundaries
- Score calculation and rounding
- Board ID, base points, par, and difficulty metadata

Board-selection randomness and presentation timing do not need to match between platforms, but once a Board ID is selected its initial state and gameplay behavior must match.

## 14. Initial tuning targets

These are content targets, not permanent rules:

| Difficulty | Typical initial pegs | Initial par target | Base-point range |
| --- | ---: | ---: | ---: |
| Beginner | 8-14 | 1-3 minutes | 500-1,000 |
| Novice | 12-22 | 3-6 minutes | 1,000-2,500 |
| Expert | 18+ | 6-12 minutes | 2,500-5,000 |

Real pars should be set from median successful playtest times, then rounded to an easy-to-read interval. Base points should reflect solver-measured difficulty and be rounded to a display-friendly value.

## 15. Acceptance criteria for the first vertical slice

The gameplay slice is complete when it can:

1. Choose 1 or 2 players and one of the three difficulties.
2. Load a board from the eligible rotation and show its Board ID.
3. Select movable pegs, enter or cancel Jump Mode, validate directions, and apply jumps.
4. Navigate in eight directions, skip non-movable pegs, and wrap at board navigation edges.
5. Enter Jump Mode while Fire is held and show only valid directional arrows.
6. Maintain the required 8-by-8-cell hole and arrow spacing without HUD overlap.
7. Maintain correct peg counts.
8. Save and restore two independent player board states and cursor positions after every turn.
9. Track one clock or two turn-owned clocks correctly.
10. Detect all one-player and two-player end states.
11. Calculate the same final score in the C89 reference and both target implementations.
12. Compare two-player results and determine the same winner or draw on every implementation.
13. Retry or advance without returning to setup.
14. Pass scripted tests for timing boundaries, scoring clamps, state swaps, wrapping, input neutralization, player changes, and no-move states.

## 16. Post-v1 ideas

The following are deliberately excluded from the first build contract:

- Alternate one-player goals or required final holes
- Hard turn deadlines
- Hints and undo
- Campaign unlocking
- Player-selectable boards
- Custom match lengths
- Network or simultaneous play
- Persistent profiles

They should be added only if playtesting reveals a clear need and the storage and interface costs are acceptable.
