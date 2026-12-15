# Kingdoms terrain

The ground is a grid of 32-pixel squares. Each square selects a texture
section and a position within it. Include `oa/kingdoms/present/terrain.hpp`
and link `oa-kingdoms-present-terrain` for `oa::kingdoms::present::terrain`.

## Ground sections

`sections_not_implemented()` lists the two outstanding routines.
`render_load_terrain_section` has no declaration yet. Its interface still
needs the section store and the renderer's texture operations. The shared
TNT reader supplies the three grids joined into `KingdomsGraphicCell` entries
for `KingdomsTerrainLoad`. The match keeps a `KingdomsTerrainTileSet` of
sections and a `KingdomsTerrainTexel` per square. Section coordinates store
the row first. The map loader sets the final terrain progress to 100.

K5.terrain.01 (the section loader) owns the ground palette handoff. The
[skirmish view](../../app/src/terrain.cpp) already reads the kingdom's PCX
palette and packs its 256 colours as RGB triples. It passes those 768 bytes
through [Cache::fill](../terrain-cache/src/terrain_cache.cpp) to the shared
JPEG decoder. Keep this one path when loading sections. The device palette
and the grey table in the tile set serve separate drawing operations.

`render_note_terrain_gap` is declared and stops with its name if called.
Its surface is an owned `PictureSurface` block in `ImageBuffers`.
A picture that fits whole 256-pixel sections keeps its block. Otherwise
the new surface receives the picture at (0, 0) relative to its hotspot
and replaces the old block.

`kingdoms-present-terrain` prints and checks the pending names, checks the
section size and indexed copies with two hotspots, and checks the fatal
diagnostic on systems with `fork`.
