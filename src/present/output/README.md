# A frame on its way to the window

Where a frame sits in the window: a letterbox, or whole steps; the colours a 1-5-5-5 sample is shown in; and a snapshot of finished rows as a binary PPM picture.

Target `oa-present-output`, header `oa/present/output.hpp`, namespace `oa::present::output`.

`place` is the window's letterbox, or its whole steps. Whole steps use the greatest whole scale that fits, at least 1, and centre the frame. A letterbox fills the window's width or its height, whichever keeps the frame's shape, and centres the other side. A window that draws a frame through the renderer's logical presentation compares that presentation's rectangle with this place, and draws the frame here itself where they differ.

The colours of a 1-5-5-5 sample (red in bits 10 to 14, green in bits 5 to 9, blue in bits 0 to 4; bit 15 does not change the colour) are defined here once, for the shell's frame conversion (`oa/app/shell/xrgb_conversion.hpp`) and for the games:

| What | Functions |
| --- | --- |
| A five-bit or six-bit channel widened to eight bits by repeating its top bits, so full intensity is 255 | `widen_five_bits`, `widen_six_bits` |
| The colour a window shows: each five-bit channel widened; white is (255, 255, 255) | `rgb1555_display` |
| The sample as a 5-6-5 word: red and green up one bit, the low green bit zero, bit 15 dropped | `rgb1555_as_rgb565` |
| The colour of a 5-6-5 word, and of a sample on a 5-6-5 display; white is (255, 251, 255) | `rgb565_display`, `rgb1555_rgb565_display` |
| The sample's channels with five bits at the top of each byte and the low three zero | `rgb1555_top_bits` |

`write_ppm_snapshot` writes finished rows, RGB bytes or 32-bit words (`SnapshotFormat`), as a binary PPM picture (P6, 255 levels). It converts nothing: a caller holding another format converts its rows first with the shell's frame conversion. Both games' snapshots and the intro player's are written by it.

The test `present-output` places a frame in windows of each shape, in whole steps and letterboxed, and an empty size; checks the widened channels and both colours of a sample against stated values; and checks a snapshot's bytes for each format, the rows' spare bytes left out, an empty picture, and the sizes and the path that write nothing.

No routine in this library is left without a body.
