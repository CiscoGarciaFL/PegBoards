# Peg Boards Designer

This directory owns the cross-platform desktop board-design application. It
uses the C++20, Qt, QML, CMake, and CTest stack established by Realm
Construction Set and RetroVDP Studio.

The designer edits the canonical catalog in `../boards/`, links the portable
runtime in `../shared/runtime/`, and previews or exports data through target
modules under `../targets/`. It must not acquire a private board format or a
second implementation of the gameplay rules.

The current implementation establishes the Qt/QML application shell, CMake
build, catalog schema and golden-record tests, and shared runtime integration.
The shell previews the Catalog, Design, Test, and Targets workflow while the
catalog model is connected in the next product slice.

## Test

From this directory:

```powershell
cmake --preset windows-mingw-debug
cmake --build --preset windows-mingw-debug
ctest --preset windows-mingw-debug
python -m unittest discover -s tests -v
```

After building, launch the preview shell with:

```powershell
.\build\windows-mingw-debug\bin\PegBoardsDesigner.exe
```

On Windows, the build automatically runs `windeployqt` so the executable can
start directly from PowerShell with its Qt runtime and QML modules beside it.
PowerShell may return to its prompt immediately because the designer is a GUI
application; the designer window continues as a separate process.

The current shell loads all boards from the canonical `boards/boards.json`
catalog, switches their geometry and metadata into the design workspace, and
supports undoable cell, metadata, and movement-axis edits. Save uses
`QSaveFile` for atomic catalog replacement. Open/Save As and unsaved-change
protection provide the initial document workflow. A persistent issues drawer
reports stable validation codes for board identity, ranges, opening moves, and
TI display bounds while still allowing draft edits. Undoable grid operations
cover rotation, mirroring, crop-to-content, padding, centered resize, and
content movement. Legal-opening overlays and bounded background solution
analysis call the shared C89 gameplay core for move validation and report
solution, search, branching, and forced-run metrics. Target display profiles
are loaded from each target directory and calculate rendered bounds and legal
one- or two-player HUD placement from data. An interactive shared-core playtest
dialog now supports peg selection, legal destinations, hints, reset, solved and
stuck results, plus independent alternating two-player states through the C89
runtime. Playtest clocks and scoring use that same core, including independent
two-player clocks. The Targets preview now lowers the logical board to a
tile-aligned TI surface with placeholder solid fill and crude 90/45-degree
edge patterns. It also verifies the aligned RetroVDP TIAI/TIAK reference art
and reports the distinct pattern counts that the final rich wood skin must
replace. The RetroVDP CLI bridge and richer semantic tile roles are the next
implementation layer.
