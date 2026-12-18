# Board surface source-art authoring

The Board Designer paints with stable, human-readable tile IDs. Those labels exist only in the JSON authoring files and desktop tools. The TI-99 build step resolves them to numeric character indices and packed VDP pattern/color bytes; the cartridge does not parse or store the labels.

## Source project

The artwork remains in three independent, normally sized source images. The source project connects each PNG preview to its exact TI Artist pattern/color pair:

```json
{
  "format_version": 1,
  "tileset_id": "ti99-board-sources-v1",
  "display_name": "TI-99 Board Source Art",
  "sources": [
    {
      "id": "square",
      "display_name": "Square source",
      "preview_path": "square.png",
      "pattern_path": "square.TIAI",
      "color_path": "square.TIAK",
      "columns": 22,
      "rows": 22
    }
  ]
}
```

Paths are relative to the project file. Every 8×8 cell is automatically available; there is no hand-maintained tile list. The designer creates stable labels from the source ID and zero-based coordinates:

- `square-r03-c12`
- `cross-r08-c05`
- `triangle-r14-c09`

Source IDs use lowercase kebab-case. Physical files may be renamed as long as the manifest is updated, but source IDs must remain stable after boards reference them.

## Painting a board

Open a board in **Design** and toggle **Painter**. The selected project target
chooses the embedded Painter; the current implementation opens the TI-99/4A
Graphics II Painter. Select Square, Cross, or Triangle and paint from that
source image. The TI paint grid is `(compact board width × 2 + 1)` by
`(compact board height × 2 + 1)`, matching the surface grid used by the TI
renderer. A board may mix coordinates from any of the three sources. Painting
any difficulty variant automatically paints all Beginner, Novice, and Expert
variants with the same board number. Peg placement remains unique to each
difficulty. Future targets supply their own Painter without changing the
target-independent hole grid.

The catalog stores the selected `tile_set_id` and a rectangular `surface_tiles` array. Empty strings are intentionally unpainted cells. Undo and redo treat one shared paint action as one operation.

## Build-time output

The TI asset compiler processes the complete catalog project in one pass:

1. Read the board's string tile IDs.
2. Validate the source and coordinate against the three source images.
3. Collect only tiles referenced by any numbered board.
4. Deduplicate tiles with identical pattern and color bytes.
5. Assign compact numeric atlas indices.
6. Emit `surface_tile_atlas.bin`, a visual `surface_tile_atlas.png`, `surface_tile_manifest.json`, and the numeric maps embedded in the cartridge assembly.

The TI runtime receives a numeric map pointer in each board descriptor. It never parses source names, coordinate labels, JSON, or filenames. Empty paint cells continue using the existing four-tile fallback for that board's square, cross, or triangle template, so partially painted boards remain renderable.
