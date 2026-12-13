# Drawing a Kingdoms battle in software

Target `oa-kingdoms-present-core`, header `oa/kingdoms/present/core.hpp`, namespace `oa::kingdoms::present::core`.

153 routines are named and have no body yet. `pending_name_count` returns that number. Sixteen units each have a header, a source and a test. Each source that has names registers them. Routines that are not named yet are absent from these lists. Many of the subsystem's picture draws, surface records, clip helpers and picture-row encoders are drawn by engine code this library does not link yet, so they are not registered here: the unit that holds the 8-bit copies registers none. The software backend's frame fill and its 16-bit picture copies are drawn by the Kingdoms surface and blit modules, so they are not registered here either.

| What it holds | Header | Source | Names |
| --- | --- | --- | --- |
| A span row and an image block; the unit's other picture draws are engine code this library does not link yet. | `render_core_01.hpp` | `src/render-core-01.cpp` | 2 |
| 8-bit picture copies drawn by engine code this library does not link yet. This unit registers no name. | `render_core_02.hpp` | `src/render-core-02.cpp` | 0 |
| Cached pictures, a packed sprite sample, and palette ramps. | `render_core_03.hpp` | `src/render-core-03.cpp` | 14 |
| A loaded-surface log, packed nodes and bounds, and palette runs. | `render_core_04.hpp` | `src/render-core-04.cpp` | 7 |
| Lines, rectangles, and a point-in-polygon test. | `render_core_05.hpp` | `src/render-core-05.cpp` | 6 |
| GIF frames and the LZW decode. | `render_core_06.hpp` | `src/render-core-06.cpp` | 18 |
| The graphics handler, the cursor, and the brush. | `render_core_07.hpp` | `src/render-core-07.cpp` | 17 |
| Image slots and the fire surface. | `render_core_08.hpp` | `src/render-core-08.cpp` | 13 |
| Renderer-factory construction, tile averages, and a surface extent. | `render_core_14.hpp` | `src/render-core-14.cpp` | 5 |
| The renderer factory and the software backend's mode, present, and row copies. | `render_core_15.hpp` | `src/render-core-15.cpp` | 19 |
| The software backend's draw state and 16-bit colour. | `render_core_16.hpp` | `src/render-core-16.cpp` | 2 |
| The software backend's sprite draw, surface records, clip, points and lines. | `render_core_17.hpp` | `src/render-core-17.cpp` | 19 |
| Locked bits, clipped pixels, and the MMX software backend. | `render_core_18.hpp` | `src/render-core-18.cpp` | 13 |
| JPEG and PNG picture files. | `render_core_19.hpp` | `src/render-core-19.cpp` | 9 |
| Halved, blended, and stretched pictures. | `render_core_20.hpp` | `src/render-core-20.cpp` | 3 |
| A held palette, a frame index, a picture header and load, and a picture-or-children draw. | `render_core_21.hpp` | `src/render-core-21.cpp` | 6 |

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

Two shared calls are already usable from a test of this library. `oa::formats::jpeg::decode` takes the picture bytes and an optional palette. `oa::formats::palette_sets::build_tables` takes a palette of 1024 bytes. An empty picture is refused, and a palette of any other size is refused.

`kingdoms-present-core` prints every registered name, checks each unit's list, checks those two calls, and checks that calling `not_implemented` ends the program and writes the name it was given.
