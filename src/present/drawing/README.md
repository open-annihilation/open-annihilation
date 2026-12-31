# Drawing over the caller's records

Surfaces, clips, rectangle copies, row-command sprites, sprite draws and a
display's draw target, written once for every game. The caller passes an
access object that reads and writes its own surface, sprite and display
records; `oa/present/drawing/access.hpp` lists what it must provide. The
pixel type, the record layouts, the tables a draw reads and the first index
of a light ramp are the caller's. No record layout, pixel size, table or
palette index is fixed here.

Target `oa-present-drawing` (header only), namespace
`oa::present::drawing`.

## Headers

| Header | What it holds |
| --- | --- |
| `access.hpp` | The access a caller provides; `Rows`, `every_row`, `table_row_bytes`, `pixel_at`. |
| `surface.hpp` | `init_surface`, `reset_clip`, `surface_clip`, `set_surface_clip`, `surface_from_sprite`, `trim_to_clip`, `trim_to_surface`. |
| `copy.hpp` | `Plane`, `copy_plane_rows` and `copy_plane_clipped` (the two planes may hold different pixel types), `copy_surface_clipped`, `copy_surface_keyed`, `copy_rect`, `copy_rect_keyed`, `blit_rect`, `copy_tile`. These move whole pixels of any width. |
| `cursor.hpp` | The software cursor both games draw. `oa::present::CursorSet` and `CursorPicture`: a game's cursor frames, hot spots and clear key. `paint_cursor` stamps one frame on a picture of any pixel type. `save_under` and `restore_under` keep and put back the pixels under a cursor on a frame that is not drawn again, and `CursorOverlay` is the record of one such cursor. |
| `lines.hpp` | `clip_line_to_extent`, `clip_segment_to_extent`, `clip_line_to_rect`, `clip_rect`, `clip_outcode`, `clip_segment_outcode`, `fill_line`, `remap_line` (through a table policy such as `TableRow`), `xor_line`, `fill_rect`, `xor_rect`, `outline_rect`, `xor_rect_outline`, `remap_rows`, `draw_line_outcode`. Templated on the plane's pixel type. |
| `indexed.hpp` | Clipped table lines, rectangle edges, gray and signed shade or light remaps, and phased checker clears over byte planes. |
| `contours.hpp` | `contour_triangle`, `contour_quad`: the height contours both games trace over the ground. The caller supplies the line draw and the ink for a band, and checks the step first. |
| `cell_grid.hpp` | `walk_cells` and `CellWindow`: the walk of the map cells on screen that both games' debug views share, with the marks they draw alike: `cell_edges`, `cell_cross`, `cell_inset`, `step_arrow`, `sight_box`, `occupant_fill`. The caller supplies its table of views, the corner heights of a cell, where a cell's corners go when the view is turned, the contour draw, and its own line, box and polygon draws and colours. |
| `rings.hpp` | Solid and dashed circle chords passed to the caller's line draw. |
| `rle.hpp` | The row-command decoders (plain, blended, shaded, remapped), the encoder (`emit_literal_runs`, `emit_repeat_runs`, `encode_rle_row`, `encode_rle_sprite`) and the keyed table copies (`copy_rect_blended`, `remap_under_mask`, `copy_rect_shaded`). 8-bit pixels. |
| `sprite.hpp` | `place_sprite`, `draw_sprite`, `draw_sprite_blended`, `draw_sprite_lit`, `draw_sprite_shadow`, `draw_sprite_opaque`, `draw_sprite_gray`, `erase_sprite_dithered`. |
| `display.hpp` | `lock_display_surface`, `unlock_display_surface`, `set_active_surface`, `clear_surface`, `with_target`. |
| `glyph_raster.hpp` | The 1-bit glyph loop over the caller’s frame and font fields. |
| `fnt.hpp` | Single-line FNT widths, display colours, width limits and whole-line clipping over the shared glyph raster. |
| `caption_layout.hpp` | `GlyphSource`, `WrappableGlyphSource`, `resolve_span_align`, `align_span`, `measure_caption`, `fit_caption_line`, `wrap_caption_in_place`, `wrapped_caption_height`, `layout_caption_box`, `fit_glyph_prefix`, `fit_glyph_tail`, `wrap_glyph_rows`. |
| `health_shade.hpp` | `health_shade`: the five shades of ui.health-bar-colours. Each game paints them in its own colours. |
| `radar.hpp` | The radar both games compose over a `scene::MinimapSource`: `fit_radar`, `place_radar_picture`, `map_radar_picture`, `RadarProjection`, `radar_view_box`, `radar_view_outline`, `plot_radar_units`, `compose_radar_frame`, `release_radar_surfaces`. |
| `poster_tiles.hpp` | `poster_tiles`: a poster drawn as view-sized tiles, strip by strip, over the caller's scene (`enter`, `view`, `tile`, `strip`, `leave`). `PosterStep` gives the tile width, the strip's rows and the rows the next strip draws again. The pixels, the camera and the file are the scene's. |

## What a caller chooses

- The record layouts, through the access. A record whose surface has no
  band returns `every_row()`.
- The pixel. The copies, the clip and surface functions, the dithered erase,
  the clear and the lock work for any pixel width; the table draws and the
  row commands need 8-bit pixels.
- What a lock copies when the display is not drawing on its active surface:
  the access's `idle_surface`, which may be null to copy nothing.
- Whether a surface may be cleared (`clear_allowed`).
- The tables each draw reads, passed as arguments, and the light ramp's
  first index for the shaded draws.
- For `draw_sprite`: whether a composite is drawn from its own data
  (`as_leaf`), and a draw for a sprite form that is neither raw pixels nor
  row commands.

## Callers

[oa/present/surface](../surface/README.md) gives the access for the engine's
`Surface` and `Sprite`. The presenter (`src/totala/present`) adds its
`DisplayContext` to it. Its own functions of the same names test its display
flags, find the display's target for a null surface and keep their band
checks, then call these.

## Tests

`present-drawing` runs every function here on a made-up surface, sprite
and display whose fields are in another order, padded, with rows wider than
the surface, in 8-bit and 16-bit pixels. Each draw runs on the presenter's
records through the presenter's own functions and on the made-up records
through the shared code from the same pixels; the results must agree, and
16-bit pixels keep their high byte.

`present-contours` sends the same recorded triangles through both games'
contour draws and checks every line and ink.

The cell walk and its marks are checked through their two callers:
`world-overlays` holds every line, box, polygon and label Total
Annihilation's debug grid draws for each view, window and turned view, and
`kingdoms-ui-hud-footprints` the recorded draws of Kingdoms' path, occupancy
and sight views.

## Polygon edges

`drawing/polygon.hpp` walks a projected outline in both directions and fills
solid spans in an indexed picture with an optional depth plane. The game
supplies the edge rounding rule and chooses whether a clipped edge advances
depth along with the texture position. Equal depths replace earlier solid
pixels.
