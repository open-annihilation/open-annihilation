# The 16-bit picture a Kingdoms frame is drawn into

Target `oa-kingdoms-present-surface`, header `oa/kingdoms/present/surface.hpp`,
namespace `oa::kingdoms::present::surface`.

A frame is a buffer of 16-bit pixels. `stride` is the number of samples from
one row to the next and defaults to the width. A new frame is filled with
zero and its clip rectangle is the whole frame.

`set_clip` stores the four edges it is given. Drawing does not read them; the
caller passes the rectangle that should be painted.
`render_apply_surface_extent` resets the clip to the visible width and height
before drawing the interface. Padding at the end of each row stays outside.

`fill` takes a colour as `0x00RRGGBB` and stores it as 5 bits of red, 6 of
green and 5 of blue. It paints whole groups of four samples. One, two or
three samples left at the end of the buffer stay as they were.

The test `kingdoms-present-surface` checks the stored clip, the packed colour
and the unpainted tail.
