# The colours a Kingdoms frame is drawn in

A picture is blended in index space, inside its own palette, and then expanded into the 16-bit frame.

Target `oa-kingdoms-present-palette`, header `oa/kingdoms/present/palette.hpp`, namespace `oa::kingdoms::present::palette`.

## What it does

`bind` points a `Set` at a palette and at the table files already loaded for it, and packs the software ramp. It does not build a table the files do not carry.

`tables_for` selects the ramp and tables for a picture:

- display: the shared ramp and all five tables
- unit: the side ramp, the side blend, darkening and underwater tables, and the display brightening and gray tables
- map: the kingdom ramp and the kingdom gray table
- feature, shadow, logo, cursor, effect: that picture's ramp and no tables (shadows share the effect ramp)
- interface and font: the window colours, no tables, samples with bit 15 set

`blend` looks up alpha, shade or remap. Brightening is the shade lookup with the brightening table. Underwater and gray are the remap lookup. A source index equal to the key is left unwritten. The rectangle is inclusive and is not clipped.

`remap` replaces every index through a 256-byte table, from the right of each row.

`rewrite_build` leaves the key index and rewrites every other index into 0x20 through 0x9F from a 256-entry noise table.

`expand` writes software samples, bit 15 clear, and leaves the key index unwritten. `expand_interface` stores the transparent sample `0x7C1F` for the key and sets bit 15 on every other sample. A font passes one replacement colour, used while the glyphs are expanded.

## Not in this library

- Building the five tables. The palette-set loader copies the files, and a missing file stays unavailable.
- Clipping. The caller keeps the write inside the destination.
- Filling a frame, either as 5 red, 6 green and 5 blue or as 5 red, 5 green and 5 blue.
- Averaging or weighting two 16-bit samples.
- Walking compressed rows.

No routine in this library is left without a body.

The shade and brightening walk is defined for source indices 0x4F through 0x6E. An index outside that range addresses memory outside the 32-row table. A window whose right edge is left of its left edge, or whose bottom edge is above its top edge, is not drawn. A remap of a non-positive width or height is not walked.
