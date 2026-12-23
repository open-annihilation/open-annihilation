# Drawing a Kingdoms battle in software

Target `oa-kingdoms-present-core`, header `oa/kingdoms/present/core.hpp`, namespace `oa::kingdoms::present::core`.

9 routines are named and have no body yet. `pending_name_count` returns that number. Sixteen units each have a header, a source and a test. Each source that has names registers them. Routines that are not named yet are absent from these lists. Many of the subsystem's picture draws, surface records, clip helpers and picture-row encoders are drawn by engine code this library does not link yet, so they are not registered here. The software backend's frame fill and its 16-bit picture copies are drawn by the Kingdoms surface and blit modules, so they are not registered here either.

| What it holds | Header | Source | Names |
| --- | --- | --- | --- |
| Indexed pictures, surface views, clips, rectangle copies, cursor updates and surface release. | `render_core_01.hpp` | `src/render-core-01.cpp` | 3 |
| 8-bit picture copies, row commands and the shared line, clip and XOR rectangle draws. The text skip colour awaits shared access. | `render_core_02.hpp` | `src/render-core-02.cpp` | 1 |
| Cached pictures, team colours, palette ramps, markers and frame statistics. | `render_core_03.hpp` | `src/render-core-03.cpp` | 0 |
| Draw targets, saved surfaces, model packing and bounds, and display palette updates. | `render_core_04.hpp` | `src/render-core-04.cpp` | 1 |
| Pixel sampling, clipped points, polylines, table lines and rectangles, checker clears, rings, XOR rectangles, polygon tests and text. | `render_core_05.hpp` | `src/render-core-05.cpp` | 0 |
| GIF frame playback. The file reader is `oa/formats/gif`. | `render_core_06.hpp` | `src/render-core-06.cpp` | 0 |
| The graphics handler, the cursor, and the brush. | `render_core_07.hpp` | `src/render-core-07.cpp` | 0 |
| Image slots and the fire surface. | `render_core_08.hpp` | `src/render-core-08.cpp` | 0 |
| Renderer factories, draw state, tile averages, surface sizes and vector lengths. | `render_core_14.hpp` | `src/render-core-14.cpp` | 0 |
| The renderer factory and the software backend's mode, present, and row copies. | `render_core_15.hpp` | `src/render-core-15.cpp` | 0 |
| Software picture blending and colour keys. | `render_core_16.hpp` | `src/render-core-16.cpp` | 0 |
| The software backend's sprite draw, surface records, clip, points and lines. | `render_core_17.hpp` | `src/render-core-17.cpp` | 0 |
| Software cursor, locked frames, wide pixel transfers and texture levels. | `render_core_18.hpp` | `src/render-core-18.cpp` | 0 |
| JPEG and PNG picture files and image slot claims. | `render_core_19.hpp` | `src/render-core-19.cpp` | 0 |
| Indexed picture masks, depth tinting and scaled draws. | `render_core_20.hpp` | `src/render-core-20.cpp` | 0 |
| Held palettes, animation cursors, picture files, scaled draws and row encoding. | `render_core_21.hpp` | `src/render-core-21.cpp` | 4 |

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`require_hook` (`oa/kingdoms/present/core/require_hook.hpp`) is the one guard for a service an owner binds: it hands the binding back, or calls the stop function it is given with the service's name when the binding is unset. The presentation modules and the battle display each pass their own `not_implemented`.

`DrawingLock` (`oa/kingdoms/present/core/drawing_lock.hpp`) holds the drawing device for one scope. It asks for the current holder again on release, even when another draw ran inside that scope.

Two shared calls are already usable from a test of this library. `oa::formats::jpeg::decode` takes the picture bytes and an optional palette. `oa::formats::palette_sets::build_tables` takes a palette of 1024 bytes. An empty picture is refused, and a palette of any other size is refused.

`kingdoms-present-core` prints every registered name, checks each unit's list, checks those two calls, checks that `require_hook` returns a bound service and stops on an unset one with its name, and checks that calling `not_implemented` ends the program and writes the name it was given.

## Software picture state

`SoftwareBackend::set_state` selects copy, average or weighted blending independently of colour keying. `set_color8` sets the transparent palette index and `set_color16` packs the transparent RGB sample with five bits per channel and bit 15 clear. Both keys persist when keying is off. `kingdoms-present-core` checks the entire backend record after each operation, including unknown state codes.

## Picture files

`JPGFile::load` and `pngfile::read_image` consume a counted path from `ImageBuffers` and read the mounted game files. The JPEG reader accepts an optional diagnostic hook. The JPEG writer takes RGB triples or palette indices. Both use the shared JPEG library.

`store_picture` packs RGB rows into a frame. `picture_sample` uses the palette module's 1-5-5-5 colours with bit 15 set for JPEG and clear for PNG. Indexed PNG pictures keep their indices and expand them only on first use. A short palette leaves the previous colours intact. The image cache requires the interface to bind `ImageSlotHooks`.

`kingdoms-present-core` checks the handler calls, file loads, JPEG bytes and diagnostics, counted names, row pitches, palette and cached samples.

## Pictures and surfaces

`render_clear_nonkey_pixels` and `render_remap_picture` use the shared keyed pixel walk to clear or tint a picture in place. The depth limit includes equality. `render_stretch_keyed_sprite` lets each child select blending. `render_blit_picture_blended` blends the whole tree. Both draws truncate the scaled hotspot and size, clip to the surface, then step from a whole source pixel in 16.16. The core test checks the resulting indices and row padding. `render_halve_picture` uses the shared downsampler with a blend that keeps the other sample when a pair contains the key.

Unit 02 draws 8-bit pictures through `PictureAccess`. Keyed copies, masks, blends and light ramps use the shared drawing code. Clipped, region and 32-pixel tile copies preserve the transfer size when pixels overlap. The four row decoders use the length to locate the next row. A literal can cross that boundary within the supplied stream. `kingdoms-present-core` checks the resulting pixels and row padding.

`picture_records.hpp` holds the 8-bit picture (`Picture`) and the surface it is drawn on (`PictureSurface`), both pinned, and `PictureAccess`, through which the shared drawing code (`oa-present-drawing`, `oa/present/drawing/`) reads and writes them. The records hold 32-bit references; the access's caller resolves them. Through it this library can call the shared clip, surface, rectangle copy, row-command and picture draws: `trim_to_clip`, `init_surface`, `surface_from_sprite`, `reset_clip`, `set_surface_clip`, `surface_clip`, `clear_surface` (a surface without `picture_surface_in_memory` is not cleared), `copy_surface_clipped`, `blit_rect`, `draw_sprite` (the leaf flag is the low byte of its fifth argument; alternating runs go to the caller's own draw), `draw_sprite_opaque`, `draw_sprite_blended`, `draw_sprite_lit`, `draw_sprite_gray`, `erase_sprite_dithered` and `draw_sprite_shadow` (the caller tests the display flag first and passes `picture_light_ramp_base`). A lock and the active surface take the display record's own access, whose idle surface is null: a lock while the display does not draw on its active surface copies nothing.

`kingdoms-present-core-picture-surface` and `kingdoms-present-core-picture-draw` run those calls on the game's own cases and check every byte the game changed. A picture wholly outside the clip is not drawn by the shared shadow draw; the game's own shadow draw does not return for it.

The first unit draws keyed, opaque, lit, blended, gray and dithered pictures through the shared drawing library. `render_blit_frame_tree` reads only the low byte of the leaf flag. A zero byte lets a composite choose keyed or blended drawing for each child. Both the cursor and opaque composites use this path, including alternating runs on keyed children. `CursorDisplay` supplies the alpha, light and gray tables. The core test checks the pictures, clips, surface records and rectangle copies through the Kingdoms entry points.

`render_alloc_picture_plane` in `picture_plane.hpp` creates a 24-byte indexed picture followed by one raw plane. It leaves the colour key and the plane untouched. `kingdoms-present-core-plane` checks the block and failed allocation.

`create_surface` allocates a named block with a 48-byte header immediately followed by tightly packed pixels. The allocator must supply initialized flag bytes in storage that `release_picture_surface` can free. The shared drawing library sizes the pixels and sets the surface fields without clearing the rows. `kingdoms-present-core-allocation` checks the allocation, header and untouched rows.

Three operations await support in the shared drawing library (`src/present/drawing`).

- `draw_sprite_shadow` needs to pass inverted rectangles on to shading when the display enables shadows.
- `composite_depth_sprite` needs the entire source extent even past the target's far edges.
- `capture_under_sprite` needs to copy from the surface into the picture at its hotspot.

## Software cursor

`CursorDisplay` holds the current sample and three surface references for the saved background, the new background and the composed picture. The display supplies a writable `CursorUpdate::target` before drawing. The update records areas with exclusive far edges. The pointer service supplies the position in screen pixels and the picture store supplies the encoded bytes through `CursorHooks`.

The pixels under a cursor are kept, put back and moved by the shared `save_under`, `restore_under` and `move_cursor` (`oa/present/drawing/cursor.hpp`), and a cursor is stamped by the shared `paint_cursor`. This module keeps what is the display's own: `draw_software_cursor`, the update bracket, and for the 16-bit frame `frame_plane`, `drawn_extent`, `cursor_reaches_columns`, the row copy `copy_sample_pairs` and the two clear tests `put_cached_sample` and `put_opaque_sample`. The video worker (`video_draw_cursor_thread`) is the caller of `move_cursor`; `SoftwareBackend::lock_frame` and `unlock_frame` are the callers of the 16-bit save, restore and paint.

`render_blit_span_row` draws alternating runs. Left clipping can consume encoded bytes during the first transparent run, so a literal can reach the following row. Reads and writes stop at the supplied buffers. `kingdoms-present-core` checks these runs, the cursor gates and the surface ownership flag, and holds the recorded overlapping moves and saved pixels against the shared functions.

## Saved surfaces, model pieces and the display palette

`PaletteDisplay` starts with the same `CursorDisplay` that holds the active surface, colour tables and cursor state. A lock copies the selected descriptor or leaves the output alone when idle. A fill includes each row’s padding.

The two origin-relative draws subtract signed hotspots before clipping. The opaque draw can move four pixels together even from an unaligned source. A packed 32 by 32 tile always moves in groups of four. These transfer widths matter when the input and output overlap.

`render_log_loaded_surface` rewinds the open bank blob and reads a picture into one block in `ImageBuffers`. A short row releases the block. The caller supplies the picture reference mapping.

`render_packed_node_size` and `render_relocate_packed_node` walk a valid loaded model, packing siblings before children. `render_node_bounds` starts the selection box at the model origin. `render_accumulate_bounds` visits children at the shifted position and siblings at the parent position. Pieces with fewer than three vertices still position their children.

`render_copy_palette_run` holds the main display lock while updating the stored colours. Scaling leaves those colours intact. The display owner supplies the exchange, wait and signal operations. `render_build_alpha_table` reserves a new table in the image store.

`render_closest_palette_index` is pending. It needs a shared search over all 256 palette entries, keeping the first entry at the smallest squared RGB distance. The brightness window used to build the other colour tables can exclude that entry.

`kingdoms-present-core` checks the saved rows and cursor, packed references and padding, signed bounds, display updates and shared picture and palette operations.

## Renderer pictures and effects

`render_upload_cached_image` keys JPEG handles by lower-case path. Release cached pictures while the renderer is live, then free the map at shutdown. Effect palettes and piece surfaces use the combat and script records. The renderer binds `PictureHooks` for resource changes and marker draws. The caller supplies the marker texture and the font and file operations for the statistics and settings.

`render_pack_tmpsurf_edges` and `render_average_tmpsurf_block` draw a frame into caller-owned scratch space and refresh four textures in order. The direct draw has a 32 by 34 pixel limit. Each path fills the surface with the frame key and draws the picture tree at its hotspot. The picture store supplies a bounded span for each encoded part. A literal can extend past the declared row length within that span. All three write opaque 1-5-5-5 samples, skipping index 9 and indices above 31. The edge palettes must cover the selected team's whole ramp. The caller supplies padding for any negative destination origin.

`kingdoms-present-core` checks the samples, clipping, resource lifetimes, display settings, statistics and both marker shapes.

## Indexed drawing

`render_read_surface_pixel` uses the signed pitch and ignores the clip.
`render_point_in_polygon` checks every directed edge, excluding the boundary.
The two open path draws visit adjacent vertices in order. Even a path of
length zero consumes a vertex in `render_draw_polylines`.

Clipped edges, alpha lines and XOR rectangles draw through the shared
drawing library over the caller's picture access. The alpha line uses the
display palette's alpha table. The XOR draw clips a copy and uses the
target's bitmap prefix: the low width word as its stride and the height
word as its pixel reference.
`kingdoms-present-core` checks the sample, winding, wrapped products,
clipping, table selection, checker padding and circle chords. Shade and light
rectangles step by width and read signed indices. The caller supplies the
bytes before the selected table for row zero. Gray rectangles step by pitch.

`render_set_text_colours` changes the foreground and background independently.
`render_measure_line` stops at a newline and skips missing glyphs.
`render_draw_text` uses the selected font and colours on a picture or the active
surface. It shortens over-wide lines on a 299-byte copy. The whole box through
the baseline plus the font height must fit the clip. The core test checks
the four edges and the resulting pixels, including transparent bits.

## GIF animation

`render_read_gif` appends 16-bit frames to a `Giffile` using the local or global palette.
The graphic control flags clear after each image, while the delay persists.
The LZW reader keeps two bytes across block boundaries. A short interlaced
image stops at the first pass that starts outside it.
`Giffile::step_frame` advances only after the current delay has elapsed.
`clear` keeps the frame storage for reuse and `destroy` releases it.

`kingdoms-present-core` checks the stream records, dictionary, pixel values,
frame ownership and playback timing.

## Interface shapes and cursor art

`GraphicsHandler` draws grey fills and two-pixel frames. Only a frame needs the open flag. `BrushHandler` reuses freed colours and draws a solid texture with the chosen opacity, then restores copy drawing. Both use `HandlerDrawHooks` for the current renderer. `CursorHandler` shares 32 animations by file and sequence name and releases their images at the last reference. The interface supplies `CursorImageHooks` when images are bound and owns the handlers' `ImageBuffers` and call tables.

`kingdoms-present-core` checks the draw calls, texture pixels, corners, slot lifetimes and stream entries. Each counted cursor name must fit in 512 bytes including the terminator.

## Scene pictures

The scene picture draw in `picture_tiles.hpp` uses the frame’s loaded texture binding. Layers share a hotspot. Indexed pictures larger than their texture use the same row-by-row tile upload as the radar.

## Image slots and fire surfaces

`ImageHandler` uses the interface's `KingdomsImageHandler` and `ImageBuffers`.
Two case-insensitive names, a tag and the flags identify an image. A new
image starts with two references. A transient image is released when only
the cache reference remains. The save stream stores both names by length,
so spaces in a name survive a round trip. Names in a save must fit in
255 bytes each.

The interface supplies `ImageLoaderHooks` when a loader is attached.
`SurfaceHandler::init` gives each fire image its own empty circular list.
`FireSurfHandler::destroy` uses the renderer's `FireDeviceHooks` to release
owned surfaces before freeing the list heads in reverse order.
`kingdoms-present-core` checks the cache, save entries, drawing calls and
surface lifetime.

## Display palettes and scaled pictures

Unit 21 replaces the held palette under the renderer lock. The display binds
`HeldPaletteHooks` and supplies the main palette lock. The owner resolves each
`KingdomsFeatureCursor` sequence for a single animation call. Selecting a
frame leaves its timer unchanged. Completed non-repeating animations clear
the sequence reference. Picture queries use the shared
GAF reader's first frame or first child. The picture and its raw samples have
separate references in `ImageBuffers`. A short final read keeps the available
bytes. Scaled opaque copies clip before sampling. Blended children use
`render_blit_picture_blended` with the display's alpha table.

The picture encoder uses the caller's `RleEncoder` for literals and byte
counts. A null destination measures the same stream, including row lengths.
The core test checks these operations through the Kingdoms entry points.

`render_write_picture_key` shares the inclusive depth test with the sprite painter.

`render_alloc_two_plane_picture` keeps both planes next to the header in one
named allocation. Like `render_alloc_picture_plane`, it preserves the key and
the pixel bytes and returns null on failure. `render_fill_picture_plane`
fills raw pixels and zeroes any second plane. `render_blit_nonkey_pixels`
stamps the destination key under opaque pixels. A stamp starting to the
right of column zero can cross a row boundary, so the caller must provide
space for the overhang.

## Renderer setup and texture sizes

Startup supplies free factory records and binds `RendererFactoryHooks::initialize`.
`DrawBackend::construct` initializes the common draw prefix and leaves the last two
stored words alone. `render_round_surface_extent` holds the renderer through
`HandlerDrawHooks` while it applies power-of-two, square, dimension and aspect
limits in that order.

`render_average_tiles` averages the complete tiles of a tightly packed texture
into rows with a signed byte pitch. `kingdoms-present-core` checks all four
pixel formats, padding, factory allocation, draw state, renderer queries and
the order of the sums in `render_float3_length`.

## Software cursor and texture levels

The software backend saves the visible background at the cursor hotspot
and draws the cached cursor while the frame is marked. The display owner
supplies the cursor lock and binds `FrameHooks` for locked surfaces,
picture references and pixel access. Wide drawing starts with the common
software constructor and its worker. Frame pitch counts pixels.
The locked surface pitch counts bytes and can be negative.

The MMX backend clears complete groups of four pixels across the frame.
`render_init_texture_metrics` stores the levels in `ImageBuffers`.
The device supplies the size query through `TextureHooks`. Each level samples
the full picture with `render_average_tiles`.
`kingdoms-present-core` checks cursor clipping, masks, lock transitions,
partial groups, texture formats and level placement.

## Software drawing

`SoftwareBackend` draws into a `surface::Frame` using its stride and exclusive clip.
Points require the opacity bit. Lines include both ends and take the arrival
vertex’s colour. The fast fill shares weights across pairs on even-width rows and
uses the opposite shading direction from the ordinary fill.

The sprite table selects a picture writer by blend, key, format and scale.
`ImageBuffers` owns texture records and palette ramps. The renderer supplies
the pixel address and reference lookups through `PictureAccess`, and
the display owner supplies mode configuration and frame creation.
`kingdoms-present-core` checks clipped samples, all 48 sprite slots, texture
counts and peaks, palette bytes and frame setup.

## Software display

Unit 15 opens a display through `RendererFactory`. The selected mode
supplies the text and full-screen flag. `SoftwareBackend` changes modes and
reads packed rectangles of the frame. The shared bitmap writer saves
unpadded bottom-up frames. Textures can borrow a plane or own a copy. The
display owner supplies `FactoryHooks` and a common `SoftwareHooks` for
device operations, cursor updates and synchronization. The device lists no
display modes, presents no frame and copies no rows to a display: the
window's sizes come from `oa::platform::display_modes` and the frame reaches
the window through the shell's frame conversion
(`oa/app/shell/xrgb_conversion.hpp`), both called by the Kingdoms start
(`src/kingdoms/app`).
The core test checks those calls, texture colours and frame bytes.

## Model faces

`polygon.hpp` maps texture corners, clips a projected face and walks its
edges with the shared drawing code. The first visible line keeps the depth
at the upper vertex when an edge is cut off above the picture. A solid face
can use direct palette indices or a shade row and an optional depth plane.
