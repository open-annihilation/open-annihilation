# A Kingdoms frame on its way to the window

Target `oa-kingdoms-present-output`, header `oa/kingdoms/present/output.hpp`, namespace `oa::kingdoms::present::output`.

The frame is 1-5-5-5: red in bits 10 to 14, green in bits 5 to 9, blue in bits 0 to 4. Bit 15 does not change the colour.

| What | Functions |
| --- | --- |
| A picture drawn into a frame, clipped, through the shared drawing code (`oa-present-drawing`) | `FrameAccess`, `draw_picture` |
| The colour the window shows: each five-bit channel widened by repeating its top three bits, so full intensity is 255 | `display_colour`, `convert_xrgb` |
| The game's own copy to a 5-6-5 display: red and green up one bit, the low green bit zero, bit 15 dropped | `sample_as_rgb565`, `convert_rgb565` |
| A battle desktop shown on a 5-6-5 display, with its six-bit green channel widened to eight bits | `display_rgb565` |
| The game's own picture file of its frame: five bits at the top of each byte, the low three zero | `expand_sample` |
| A binary PPM picture of window pixels, or of a frame in the window's colours | `write_picture`, `write_snapshot` |

`convert_xrgb` and `convert_rgb565` fill the window's texture from a rectangle of the frame; the Kingdoms start (`src/kingdoms/app`) hands that texture to the shell's renderer, which places and scales it as it does the other game's 640x480 screens.

The test `kingdoms-present-output` checks `sample_as_rgb565` and `expand_sample` against cases recorded from the game, and the window's colours, the rectangles, the clip and the snapshot's bytes against stated values.

No routine in this library is left without a body.
