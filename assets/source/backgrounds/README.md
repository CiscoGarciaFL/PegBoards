# Landscape backgrounds

Landscape art is authored as a low-color-friendly 2D illustration rather than
as photorealism.  The gameplay area stays quieter than the outer thirds so the
peg board remains readable over the image.

## Resolution contract

- Authoring master: **1024x576** (16:9, 4x native width and height).
- Proposed TI display window: **256x144** (16:9, 32x18 character cells).
- At screen row 0, that window occupies Graphics II rows 0-17: both complete
  eight-row pattern zones and the first two rows of the third zone.
- Screen rows 18-23 remain available as a 256x48 status area.

The authoring master is the durable source.  Target-specific converters should
produce native assets from it; code should not load the 1024x576 PNG directly.

### Graphics II budget warning

With one unique pattern per screen cell, a 32x18 image needs 4,608 pattern
bytes plus 4,608 color bytes, or **9,216 bytes before code or metadata**.  It
does not fit raw in one 8 KiB cartridge bank.

If the intended region is literally only the middle eight screen rows plus the
first two rows of the third zone, the native region is **256x80** (32x10
cells), which is 16:5 rather than 16:9.  That smaller region needs 5,120 raw
pattern/color bytes and can fit in one bank.  Keep this as a separate compact
layout option instead of stretching the 16:9 artwork.

Before runtime integration, choose one of these storage strategies:

1. Tile deduplication and a non-identity name table.
2. A small Graphics II-aware compressor with a VBlank-safe loader.
3. The compact 256x80 display region.
4. A larger cartridge layout with additional banks.

## Preview contract

The `previews/adaptive16` images are optional 256x144 composition thumbnails.
They show whether silhouettes survive at native scale, but they are not the
art masters and are not inputs to the cartridge build.

RetroVDP Studio owns the final palette reduction and Graphics II conversion.
Do not pre-quantize the 1024x576 masters before importing them; their controlled
color families and large shapes are intended to give RetroVDP useful choices.

## Shared art direction

- Broad flat shapes, crisp silhouettes, and restrained hand-painted texture.
- Moderately restrained color families, while retaining enough shading and
  accent colors for RetroVDP Studio to make a strong target conversion.
- Calm, lower-contrast center; stronger biome details around the outer third.
- Readable foreground, midground, and background layers.
- No text, UI, pegs, board, logos, watermark, frame, or border.
- Avoid fine noise, photographic gradients, and muddy near-black detail.
