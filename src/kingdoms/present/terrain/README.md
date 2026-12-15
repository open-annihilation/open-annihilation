# Kingdoms terrain

The ground is a grid of 32-pixel squares. Each square selects a texture
section and a position within it. Include `oa/kingdoms/present/terrain.hpp`
and link `oa-kingdoms-present-terrain` for `oa::kingdoms::present::terrain`.

## Ground sections

`render_load_terrain_section` takes a normalized `KingdomsTerrainLoad`.
The caller joins the shared TNT reader's three grids into `KingdomsGraphicCell`
entries and supplies those cells, the match's tile set, the section array
and a texel per cell through `SectionStorage`. The array has a stable
reference. A full array stops the load. The renderer owner supplies the
holder and device operations.

Each new name tries DDS on capable devices, then JPEG and finally PCX.
`ground_palette` reads the kingdom's PCX palette and packs 256 RGB triples
for the shared JPEG decoder. The [skirmish view](../../app/src/terrain.cpp)
passes the same triples through [Cache::fill](../terrain-cache/src/terrain_cache.cpp)
for just the visible squares. The device palette and grey table are separate.

`render_note_terrain_gap` keeps an aligned `PictureSurface` in its
`ImageBuffers` block. Otherwise it replaces the block and draws the picture
with its hotspot at the origin. The loader uploads 256-pixel squares in
row order, then releases the picture.

Section lookup runs backwards. Each 512-pixel width halves the row and
each 512-pixel height halves the column, even across names. A missing
section clears the texel. A missing picture leaves both the texel and
the terrain progress unchanged. The map loader sets the final 100 percent.

`kingdoms-present-terrain` checks block ownership, hotspots, upload order
and pixels, DDS periods, reuse, missing pictures and progress.
