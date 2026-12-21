# The colours a Kingdoms frame is drawn in

A picture is blended in index space, inside its own palette, and then expanded into the 16-bit frame.

Target `oa-kingdoms-present-palette`, header `oa/kingdoms/present/palette.hpp`, namespace `oa::kingdoms::present::palette`.

## What the frame holds

The frame is 1-5-5-5 under both software drawers. Each sample is five red bits, five green bits and five blue bits, and bit 15 is the interface mark. A software sample leaves bit 15 clear. An interface sample sets it, except the keyed sample `0x7C1F`, whose bit 15 is clear. Presentation ignores bit 15.

The presenter's packing is separate from the frame. A 5-5-5 display receives the frame as stored. A 5-6-5 display is converted when the frame is presented: red and green move up one bit, the low green bit stays zero, and bit 15 is dropped.

The Software drawer's own fill (`surface::Frame::fill`) packs 5-6-5 into that same frame. A caller must not treat a filled sample as a ramp sample: the fill keeps six green bits, and bit 15 is not the interface mark. The Software MMX fill packs 5-5-5, which matches the ramp's channels. Mixing a 5-6-5 fill with these samples paints the wrong colour.

## What it does

`bind` points a `Set` at a palette and at the table files already loaded for it, and packs the software ramp. It does not build a table the files do not carry. A set whose five files are all present is bound to those bytes.

`tables_for` selects the ramp and tables for a picture:

- display: the shared ramp and all five tables
- unit: the side ramp, the side blend, darkening and underwater tables, and the display brightening and gray tables
- map: the kingdom ramp and the kingdom gray table
- feature, shadow, logo, cursor, effect: that picture's ramp and no tables (shadows share the effect ramp)
- interface and font: the window colours, no tables, samples with bit 15 set

`team_colour_index` is the palette entry a picture index takes in a team's ramp. Index 9 and an index at or past 32 have no colour. An index from 16 to 31 moves by 16 entries for each team. Where the caller asks for a direct sample, an entry past the 256 colours has no colour; otherwise that entry is returned as it is.

`blend` looks up alpha, shade or remap. Brightening is the shade lookup with the brightening table. Underwater and gray are the remap lookup. A source index equal to the key is left unwritten. The rectangle is inclusive. A window with no area is not drawn. The whole call is refused, and nothing is written, when the window is not entirely inside the source plane, when the destination rectangle is not entirely inside its plane, when a pitch is negative, or when the size math would overflow. A darkening or brightening source index outside 0x4F through 0x6E reads no table byte, and that pixel is left as it was. The same happens for a table index past the end of the table.

`remap` replaces every index through the table it is given, from the right of each row. The whole call is refused when the rectangle is not inside the plane.

`rewrite_build` leaves the key index and rewrites every other index into 0x20 through 0x9F from a 256-entry noise table. The whole call is refused when the picture is not covered by its byte count.

`expand` writes software samples, bit 15 clear, for the part of the picture that falls inside the frame, and leaves the key index unwritten. A frame with no samples is not written. The visible rectangle is drawn by `blit::copy_picture`; the row pitch is passed as that picture's width, because `copy_picture` does not clip and steps rows by the picture width. `expand_interface` stores the transparent sample `0x7C1F` for the key and sets bit 15 on every other sample. It uses the same clip and does not call `copy_picture`, because that copy does not write the key or set bit 15. A font passes one replacement colour, used while the glyphs are expanded.

## Not in this library

- Building the five tables. The palette-set loader copies the files, and a missing file stays unavailable.
- Converting the frame for a 5-6-5 display. The presenter does that.
- Averaging or weighting two 16-bit samples.
- Walking compressed rows.

No routine in this library is left without a body.

A window whose right edge is left of its left edge, or whose bottom edge is above its top edge, is not drawn. A remap or a build rewrite of a non-positive width or height is not walked.
