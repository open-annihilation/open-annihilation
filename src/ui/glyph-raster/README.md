# 1-bit character raster

`oa-ui-glyph-raster` (`oa/ui/glyph_raster.hpp`) draws one line of a 1-bit
font into a frame the caller owns. Target `oa-ui-glyph-raster`, namespace
`oa::ui::glyph_raster`. The only entry point is `draw`.

The caller passes the frame as bytes plus the offsets of its pixel pointer
and its signed row stride, and the font as bytes plus the offsets of its
height, signed baseline, first character code and glyph-offset table, and
the stride of that table. No frame layout and no font layout is built in.
The function keeps no state.

Drawing stops at a NUL or a newline. A code below the first, a glyph offset
of zero, or a stride below two bytes is skipped and the pen does not move.
A set bit takes the foreground colour, a clear bit the background, and
either colour equal to the transparent colour is left. There is no clipping.
A height of 1 to 255 draws that many rows and ignores `empty_height_rows`.
A height of zero does not end the rows: the count steps down after a row and
a zero wraps past the end, so the caller chooses how many rows that height
draws. Passing zero draws none. The pen still advances by the glyph width.
A glyph width of zero draws 256 columns. The pen advances by that width
byte, so the next character starts in the same column, and the next row
starts one stride past the 256th column.

`ui-glyph-raster` draws through two made-up frame shapes whose sizes and
field offsets differ, and through two font field tables, neither of them a
game's records. It checks the stop characters, a skipped code, a missing
glyph, the transparent colour, a signed baseline, a glyph that crosses a
byte, a zero width, and a zero height. The presenter's own call, with its
font layout and with no rows for a zero height, stays in `present-display`
and `present-font-raster`.

The caller supplies a font large enough for the characters it draws, and a
frame whose pixel pointer and stride fit in the size it passes. A glyph
offset is trusted. Rows are not clipped to the frame.
