# A Kingdoms frame on its way to the window

Target `oa-kingdoms-present-output`, header `oa/kingdoms/present/output.hpp`, namespace `oa::kingdoms::present::output`.

The frame is 1-5-5-5: red in bits 10 to 14, green in bits 5 to 9, blue in bits 0 to 4. Bit 15 does not change the colour.

| What | Functions |
| --- | --- |
| A picture drawn into a frame, clipped, through the shared drawing code (`oa-present-drawing`) | `FrameAccess`, `draw_picture` |
| The colour the window shows: each five-bit channel widened by repeating its top three bits, so full intensity is 255 | `display_colour` |
| A battle desktop shown on a 5-6-5 display, with its six-bit green channel widened to eight bits | `display_rgb565` |
| The picture file a run without a window ends with: window pixels, or a frame in the window's colours, handed to the shared writer | `write_picture`, `write_snapshot` |

Each of the two colour functions is the shared definition in `oa-present-output` (`oa/present/output.hpp`) under the name the Kingdoms code calls it by. The window's texture is filled from a rectangle of the frame by the shell's frame conversion (`convert_frame_xrgb_rect` and `convert_frame_rgb565_rect` in `oa/app/shell/xrgb_conversion.hpp`, format `rgb1555_display` or `rgb1555_rgb565`), and every picture file is written by `oa::present::output::write_ppm_snapshot`: `write_picture` and `write_snapshot` only hand it their pixels, and keep their names so that a frame capture outside the engine can stand in for those two calls. The Kingdoms start (`src/kingdoms/app`) hands the texture to the shell's renderer, which places and scales it as it does the other game's 640x480 screens.

The test `kingdoms-present-output` checks the stored cases of a 5-6-5 copy and a picture file, the window's colours, the clip and the snapshot's bytes against stated values.
