# Drawing a Kingdoms battle in software

Target `oa-kingdoms-present-core`, header `oa/kingdoms/present/core.hpp`, namespace `oa::kingdoms::present::core`.

Each unit has a header, a source and a test. The shared drawing library and the Kingdoms surface and blit modules hold the frame fill and most picture draws, clips and copies.

| What it holds | Header | Source |
| --- | --- | --- |
| Indexed pictures, surface views, clips, alternating runs and surface release. | `sprites.hpp` | `src/sprites.cpp` |
| 8-bit rectangle copies and row commands. | `picture_copies.hpp` | `src/picture_copies.cpp` |
| Effect palettes, markers, render settings and frame statistics. | `renderer_resources.hpp` | `src/renderer_resources.cpp` |
| Surface fills, model packing and bounds. | `packed_models.hpp` | `src/packed_models.cpp` |
| Clipped points and polygon tests. | `picture_points.hpp` | `src/picture_points.cpp` |
| GIF frame playback. The file reader is `oa/formats/gif`. | `gif_playback.hpp` | `src/gif_playback.cpp` |
| Marker lines, indicator quads, and the brush. | `interface_drawing.hpp` | `src/interface_drawing.cpp` |
| Image slots. | `image_slots.hpp` | `src/image_slots.cpp` |
| The texture size a renderer accepts. | `texture_size.hpp` | `src/texture_size.cpp` |
| Software textures and the values a software renderer reports. | `software_backend.hpp` | `src/software_textures.cpp` |
| Software picture blending and colour keys. | `software_backend.hpp` | `src/software_backend.cpp` |
| The software backend's sprite draw, surface records, clip, points and lines. | `software_drawing.hpp` | `src/software_drawing.cpp` |
| JPEG and PNG picture files and image slot claims. | `picture_files.hpp` | `src/picture_files.cpp` |
| Indexed picture masks, depth tinting and scaled draws. | `scaled_pictures.hpp` | `src/scaled_pictures.cpp` |
| Animation cursors, frame lookup, scaled draws and row encoding. | `picture_animation.hpp` | `src/picture_animation.cpp` |

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`require_hook` (`oa/kingdoms/present/core/require_hook.hpp`) is the one guard for a service an owner binds: it hands the binding back, or calls the stop function it is given with the service's name when the binding is unset. The presentation modules and the battle display each pass their own `not_implemented`.

`DrawingLock` (`oa/kingdoms/present/core/drawing_lock.hpp`) holds the drawing device for one scope. It asks for the current holder again on release, even when another draw ran inside that scope.

`kingdoms-present-core` checks that `oa::formats::jpeg::decode` refuses an empty picture, checks that `require_hook` returns a bound service and stops on an unset one with its name, and checks that calling `not_implemented` ends the program and writes the name it was given.

## Software picture state

`SoftwareBackend::set_state` selects copy, average or weighted blending independently of colour keying. `set_color8` sets the transparent palette index and `set_color16` packs the transparent RGB sample with five bits per channel and bit 15 clear. Both keys persist when keying is off. `kingdoms-present-core` checks the entire backend record after each operation, including unknown state codes.

## Picture files

The JPEG writer takes RGB triples or palette indices, through the shared JPEG library.

`store_picture` packs RGB rows into a frame. `picture_sample` uses the palette module's 1-5-5-5 colours with bit 15 set for JPEG and clear for PNG. The image cache requires the interface to bind `ImageSlotHooks`.

`kingdoms-present-core` checks the JPEG bytes and diagnostics and the image slots.

## Pictures and surfaces

`render_clear_nonkey_pixels` and `render_remap_picture` use the shared keyed pixel walk to clear or tint a picture in place. The depth limit includes equality. `render_blit_picture_blended` blends the whole tree. It truncates the scaled hotspot and size, clips to the surface, then steps from a whole source pixel in 16.16. The core test checks the resulting indices and row padding. `render_halve_picture` uses the shared downsampler with a blend that keeps the other sample when a pair contains the key.

The 8-bit picture draws go through `PictureAccess`. `render_copy_rect_clipped` preserves the transfer size when pixels overlap. The row decoder uses the length to locate the next row. A literal can cross that boundary within the supplied stream. `kingdoms-present-core` checks the resulting pixels and row padding.

`picture_records.hpp` holds the 8-bit picture (`Picture`) and the surface it is drawn on (`PictureSurface`), both pinned, and `PictureAccess`, through which the shared drawing code (`oa-present-drawing`, `oa/present/drawing/`) reads and writes them. The records hold 32-bit references; the access's caller resolves them.

`kingdoms-present-core-picture-surface` and `kingdoms-present-core-picture-draw` check every byte these calls write against stored cases. The shared shadow draw leaves out a picture wholly outside the clip.

`render_blit_frame_tree` reads only the low byte of the leaf flag. A zero byte lets a composite choose keyed or blended drawing for each child. `CursorDisplay` supplies the alpha, light and gray tables.

`render_alloc_picture_plane` in `picture_plane.hpp` creates a 24-byte indexed picture followed by one raw plane. It leaves the colour key and the plane untouched. `kingdoms-present-core-plane` checks the block and failed allocation.

`create_surface` allocates a named block with a 48-byte header immediately followed by tightly packed pixels. The allocator must supply initialized flag bytes in storage that `release_picture_surface` can free. The shared drawing library sizes the pixels and sets the surface fields without clearing the rows. `kingdoms-present-core-allocation` checks the allocation, header and untouched rows.

## Software cursor

`CursorDisplay` holds the current cursor sample and the surface references of the
display. The pointer service supplies the position in screen pixels and the
picture store supplies the encoded bytes through `CursorHooks`.
`restore_cursor_sample` puts the sample kept before an update back.

`render_blit_span_row` draws alternating runs. Left clipping can consume encoded
bytes during the first transparent run, so a literal can reach the following row.
Reads and writes stop at the supplied buffers. `kingdoms-present-core` checks these
runs and the surface ownership flag against stored cases.

## Surface fills and model pieces

`render_fill_surface` includes each row's padding.
`render_blit_origin_shifted_rect` subtracts signed hotspots before clipping. It can
move four pixels together even from an unaligned source. This transfer width matters
when the input and output overlap.

`render_packed_node_size` and `render_relocate_packed_node` walk a valid loaded
model, packing siblings before children. `render_node_bounds` starts the selection
box at the model origin. `render_accumulate_bounds` visits children at the shifted
position and siblings at the parent position. Pieces with fewer than three vertices
still position their children.

`kingdoms-present-core` checks the packed references and padding, the signed bounds
and the shared picture operations.

## Renderer pictures and effects

Effect palettes and piece surfaces use the combat and script records. The renderer
binds `PictureHooks` for resource changes and marker draws. The caller supplies the
marker texture and the font and file operations for the statistics and settings.

`kingdoms-present-core` checks the resource lifetimes, display settings, statistics
and the marker shape.

## Indexed drawing

`render_draw_point` writes one clipped sample through the caller's picture access.
`render_point_in_polygon` checks every directed edge, excluding the boundary.
`kingdoms-present-core` checks the sample, the winding, wrapped products and
clipping.

## GIF animation

`render_read_gif` appends 16-bit frames to a `Giffile` using the local or global palette.
The graphic control flags clear after each image, while the delay persists.
The LZW reader keeps two bytes across block boundaries. A short interlaced
image stops at the first pass that starts outside it.

`kingdoms-present-core` checks the stream records, dictionary and pixel values.

## Interface shapes

`BrushHandler` reuses freed colours. `ui_hud_draw_cell_quad` fills a battle rectangle
with the smallest texture of the display, and `render_draw_marker_line` draws the
drag marker's line. Both use `HandlerDrawHooks` for the current renderer.

`kingdoms-present-core` checks the draw calls, corners and slot lifetimes.

## Scene pictures

The scene picture draw in `picture_tiles.hpp` uses the frame’s loaded texture binding. Layers share a hotspot. Indexed pictures larger than their texture use the same row-by-row tile upload as the radar.

## Image slots

`ImageHandler` uses the interface's `KingdomsImageHandler` and `ImageBuffers`. Two
case-insensitive names, a tag and the flags identify an image. A new image starts
with two references. A transient image is released when only the cache reference
remains. The interface supplies `ImageLoaderHooks` when a loader is attached.
`kingdoms-present-core` checks the cache and the drawing calls.

## Animated and scaled pictures

The owner resolves each `KingdomsFeatureCursor` sequence for a single animation call.
Selecting a frame leaves its timer unchanged. Completed non-repeating animations
clear the sequence reference. Picture queries use the shared GAF reader's first frame
or first child. Blended children use `render_blit_picture_blended` with the display's
alpha table.

`render_write_gaf_row_lengths` counts the encoded length of each row.
`render_write_picture_key` shares the inclusive depth test with the sprite painter.
The core test checks these operations through the Kingdoms entry points.

## Texture sizes

`render_round_surface_extent` holds the renderer through `HandlerDrawHooks` while it
applies power-of-two, square, dimension and aspect limits in that order.
`kingdoms-present-core` checks the sizes and every renderer query.

## Software drawing

`SoftwareBackend` draws into a `surface::Frame` using its stride and exclusive clip.
Points require the opacity bit. Lines include both ends and take the arrival
vertex’s colour. The fast fill shares weights across pairs on even-width rows and
uses the opposite shading direction from the ordinary fill.

The sprite table selects a picture writer by blend, key, format and scale.
`ImageBuffers` owns texture records and palette ramps. The renderer supplies
the pixel address and reference lookups through `PictureAccess`.
`kingdoms-present-core` checks clipped samples, all 48 sprite slots and
palette bytes.

## Software display

The device lists no display modes, presents no frame and copies no rows to a display:
the window's sizes come from `oa::platform::display_modes` and the frame reaches the
window through the shell's frame conversion (`oa/app/shell/xrgb_conversion.hpp`),
both called by the Kingdoms start (`src/kingdoms/app`). Textures can borrow a plane
or own a copy. The core test checks the texture colours.

## Model faces

`polygon.hpp` maps texture corners, clips a projected face and walks its
edges with the shared drawing code. The first visible line keeps the depth
at the upper vertex when an edge is cut off above the picture. A solid face
can use direct palette indices or a shade row and an optional depth plane.
