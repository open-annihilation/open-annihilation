# The window's place for a frame

Where a frame sits in the window: a letterbox, or whole steps.

Target `oa-present-output`, header `oa/present/output.hpp`, namespace `oa::present::output`.

`place` is the window's letterbox, or its whole steps. Whole steps use the greatest whole scale that fits, at least 1, and centre the frame. A letterbox fills the window's width or its height, whichever keeps the frame's shape, and centres the other side. A window that draws a frame through the renderer's logical presentation compares that presentation's rectangle with this place, and draws the frame here itself where they differ.

The test `present-output` places a frame in windows of each shape, in whole steps and letterboxed, and an empty size.

No routine in this library is left without a body.
