# 8-bit surfaces, sprites and palettes

The records every 8-bit draw in the engine works on, and what works on them
alone. Shared modules, the online client's interface and both games' screens
build on these records; a game's display, its lookup tables and its own draws
stay in that game's tree.

Target `oa-present-surface`. The records live in namespace `oa` and the
functions in `oa::present`.

| Header | What it holds |
| --- | --- |
| `oa/present/surface.h` | `Surface`, `Sprite`, `PaletteEntry`, `Palette` and `RenderSink`. Compiles as C11 and as C++20. |
| `oa/present/surface.hpp` | A surface described, clipped, limited to a band of rows, made from a sprite or allocated; a palette from its bytes; pixels to RGB. |
| `oa/present/surface/lines.hpp` | One-colour lines and rectangle outlines on a surface. |
| `oa/present/surface/palette.hpp` | The gamma of a palette's channels and the size of the shade table. |
| `oa/present/surface/polygon.hpp` | Convex polygons on a surface, and depth-tested and shaded ones on a sprite. |
| `oa/present/surface/drawing_access.hpp` | `SurfaceDrawingAccess`, the access that lets the shared drawing code ([oa/present/drawing](../drawing/README.md)) read a `Surface` and a `Sprite`. |

## Tests

`present-surface-c` compiles the records as C11. The draws here are checked
together with the display draws built on them, in `present-surface-band`,
`present-polygon`, `present-polygon-span-ends`, `present-raster` and
`present-palette-tables` of `src/totala/present`.
