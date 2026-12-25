# Copying Kingdoms pictures onto a 16-bit frame

Target `oa-kingdoms-present-blit`, header `oa/kingdoms/present/blit.hpp`,
namespace `oa::kingdoms::present::blit`. The library links
`oa::kingdoms::present::surface`.

A picture is either truecolour samples or palette indices. A ramp of 256
colours selects the indices. `copy_picture` copies one source sample onto
each destination pixel. `scale_picture` walks the destination rectangle and
samples with 16.16 steps. `copy_index_runs` and `copy_packed_rows` read a
packed row stream. `scale_packed_rows` leaves the frame unchanged: a packed
picture is not drawn when it is scaled.

Three blends: the source replaces the frame, the two are averaged, or they
are weighted by coverage interpolated from the four corners. Coverage is 0
to 255. A keyed index, compared in its low eight bits, or a keyed truecolour
sample, compared in all sixteen, leaves the destination as it was. An empty
row copies nothing.

A one-pixel-wide truecolour picture with the key off repeats its single
column and ignores the horizontal step. When that column is the sample with
only the high bit set, an average darkens the destination in pairs, and a
weighted blend darkens it from the destination alone.

On a packed stream the shade row is the source row being drawn. On a direct
picture it is the destination row.

`weigh_row` gives the shares of a weighted blend without drawing it: how many
of 32 parts of each pixel of a row are the source's.

The test `kingdoms-present-blit` checks each drawer, each blend, keyed and
unkeyed samples, a scaled picture, a one-pixel-wide column, both packed
streams, the unscaled-only packed draw, and that the shares mix the pixels
recorded for a weighted copy.
