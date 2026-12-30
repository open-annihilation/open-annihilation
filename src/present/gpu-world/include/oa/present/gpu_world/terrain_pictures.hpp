// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A map's terrain drawn from truecolour pictures instead of its 32x32
// palette tiles. A picture may carry more than one texel per map pixel, so
// the ground can be sharper than the palette tiles. The palette atlas is
// what is drawn when no picture applies. Nothing here draws on a card.

#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/present/gpu_world/texel.hpp"
#include "oa/present/materials.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::gpu_world {

/// Texels of one map pixel in a palette tile. The palette tiles are one.
inline constexpr uint32_t palette_texels_per_map_pixel = 1;

/// Most texels a replacement may keep for one map pixel, on each axis.
inline constexpr uint32_t max_texels_per_map_pixel = 4;

/// Most bytes of truecolour terrain one map keeps.
///
/// 192 MiB. The largest terrain atlas a shipped map builds is Crystal
/// Maze's, 11444 slots. Those tiles at two texels per map pixel, each
/// picture 64 by 64 and four bytes a texel, are 178.8 MiB. Four texels per
/// map pixel of that set does not fit. Seven Islands, the largest map
/// shipped with the game, is 640 tiles on a side: one picture of the whole
/// of it at two texels per map pixel is far past this budget, so that map
/// keeps one picture per distinct tile at the scale that fits, not one
/// picture of the whole ground. A 1,020-tile side is larger still, so it
/// keeps no whole-ground picture at any allowed scale.
inline constexpr uint64_t terrain_picture_budget = 192ull * 1024ull * 1024ull;

/// One part in this many of a machine's memory is its map's terrain.
inline constexpr uint64_t terrain_budget_share = 64;

/// Most bytes of terrain pictures one map keeps on a machine, for a game
/// that reads its ground from files as the view needs it.
///
/// terrain_picture_budget, and less where that is more than one part in
/// terrain_budget_share of the memory: 4 MiB of 256 MiB.
///
/// @param physical_memory installed memory in bytes; 0 when not known
/// @return bytes
[[nodiscard]] constexpr uint64_t terrain_budget(uint64_t physical_memory) noexcept {
    const uint64_t share = physical_memory / terrain_budget_share;
    return physical_memory == 0 || share > terrain_picture_budget ? terrain_picture_budget : share;
}

static_assert(terrain_budget(0) == terrain_picture_budget);

/// Most slots a shipped map's terrain atlas holds: Crystal Maze.
inline constexpr uint32_t most_shipped_atlas_slots = 11444;

/// Tiles on a side of the largest map shipped with the game: Seven Islands.
inline constexpr uint32_t largest_shipped_map_tiles = 640;

/// Longest edge of a frame draw_terrain_picture will allocate, in pixels.
inline constexpr uint32_t max_terrain_frame_edge = 4096;

/// Most pixels one terrain frame holds.
inline constexpr uint64_t max_terrain_frame_pixels = 4ull * 1024ull * 1024ull;

/// Most chunks one picture plan holds.
inline constexpr uint32_t most_terrain_picture_chunks = 4096;

/// How many distinct tiles fill the budget at max_texels_per_map_pixel.
inline constexpr uint32_t terrain_picture_budget_tiles = static_cast<uint32_t>(
    terrain_picture_budget / (uint64_t{tile_edge} * max_texels_per_map_pixel * tile_edge *
                              max_texels_per_map_pixel * texel_bytes)
);

/// Bytes of one picture per distinct tile, packed RGBA with no gutter and
/// no mip chain. 0 when either count is 0. The maximum uint64 value when
/// the product does not fit in 64 bits.
///
/// @param distinct_tiles pictures kept, one per distinct tile
/// @param texels_per_map_pixel texels along one map pixel, at least 1
/// @return bytes
[[nodiscard]] constexpr uint64_t
terrain_picture_bytes(uint32_t distinct_tiles, uint32_t texels_per_map_pixel) noexcept {
    if (distinct_tiles == 0 || texels_per_map_pixel == 0)
        return 0;
    const uint64_t edge = uint64_t{tile_edge} * texels_per_map_pixel;
    constexpr uint64_t limit = std::numeric_limits<uint64_t>::max();
    if (edge > (limit / edge) / texel_bytes)
        return limit;
    const uint64_t one = edge * edge * texel_bytes;
    if (one > limit / distinct_tiles)
        return limit;
    return one * distinct_tiles;
}

/// Bytes of one picture that covers a whole tile grid at a scale.
///
/// 0 when a side or the scale is 0. The maximum uint64 value when the
/// product does not fit in 64 bits.
///
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param texels_per_map_pixel texels along one map pixel, at least 1
/// @return bytes
[[nodiscard]] constexpr uint64_t covering_picture_bytes(
    uint32_t tiles_across, uint32_t tiles_down, uint32_t texels_per_map_pixel
) noexcept {
    if (tiles_across == 0 || tiles_down == 0 || texels_per_map_pixel == 0)
        return 0;
    const uint64_t across = uint64_t{tiles_across} * tile_edge * texels_per_map_pixel;
    const uint64_t down = uint64_t{tiles_down} * tile_edge * texels_per_map_pixel;
    constexpr uint64_t limit = std::numeric_limits<uint64_t>::max();
    if (down == 0 || across > (limit / texel_bytes) / down)
        return limit;
    return across * down * texel_bytes;
}

/// Reports whether a picture of `bytes` may be kept.
///
/// @param bytes the picture's bytes, the size a draw would read
/// @return true when the count is above 0 and within terrain_picture_budget
[[nodiscard]] constexpr bool terrain_picture_within_budget(uint64_t bytes) noexcept {
    return bytes > 0 && bytes <= terrain_picture_budget;
}

/// The highest scale in 1 to max_texels_per_map_pixel whose distinct-tile
/// pictures fit in the budget.
///
/// @param distinct_tiles pictures the map would keep
/// @return the scale, or 0 when even one texel per map pixel does not fit
[[nodiscard]] constexpr uint32_t fit_terrain_picture_scale(uint32_t distinct_tiles) noexcept {
    for (uint32_t scale = max_texels_per_map_pixel; scale > 0; --scale) {
        if (terrain_picture_within_budget(terrain_picture_bytes(distinct_tiles, scale)))
            return scale;
    }
    return 0;
}

static_assert(
    terrain_picture_bytes(terrain_picture_budget_tiles, max_texels_per_map_pixel) ==
    terrain_picture_budget
);
static_assert(terrain_picture_within_budget(terrain_picture_bytes(most_shipped_atlas_slots, 2)));
static_assert(!terrain_picture_within_budget(
    terrain_picture_bytes(most_shipped_atlas_slots, max_texels_per_map_pixel)
));
static_assert(fit_terrain_picture_scale(most_shipped_atlas_slots) == 2);
static_assert(!terrain_picture_within_budget(
    covering_picture_bytes(largest_shipped_map_tiles, largest_shipped_map_tiles, 2)
));
static_assert(fit_terrain_picture_scale(slot_limit) == 0);

/// The scale a covering picture is kept at.
///
/// `declared` is the picture's texels per map pixel, from 1 to
/// max_texels_per_map_pixel. The result is the highest scale from 1 to
/// `declared` that divides `declared` and whose covering picture fits in
/// terrain_picture_budget. 0 when `declared` is not an allowed scale, or
/// when no such scale fits. A scale that fits but does not divide
/// `declared` is not used: the store takes the top-left texel of each
/// block of (declared / kept) texels.
///
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param declared the picture's scale
/// @return the scale the store keeps, or 0
[[nodiscard]] constexpr uint32_t
kept_covering_scale(uint32_t tiles_across, uint32_t tiles_down, uint32_t declared) noexcept {
    if (declared == 0 || declared > max_texels_per_map_pixel)
        return 0;
    for (uint32_t scale = declared; scale > 0; --scale) {
        if (declared % scale != 0)
            continue;
        if (terrain_picture_within_budget(covering_picture_bytes(tiles_across, tiles_down, scale)))
            return scale;
    }
    return 0;
}

/// The source texel a kept picture reads for one of its texels.
///
/// The kept picture takes the top-left texel of each block. 0 when `kept`
/// is 0.
///
/// @param kept_texel a texel of the kept picture, along one axis
/// @param declared the picture's declared scale
/// @param kept the scale the store keeps
/// @return the source texel along that axis
[[nodiscard]] constexpr uint32_t
reduced_source_texel(uint32_t kept_texel, uint32_t declared, uint32_t kept) noexcept {
    if (kept == 0 || declared < kept || declared % kept != 0)
        return 0;
    return kept_texel * (declared / kept);
}

static_assert(kept_covering_scale(60, 60, 4) == 2);
static_assert(kept_covering_scale(2, 1, 2) == 2);
static_assert(kept_covering_scale(largest_shipped_map_tiles, largest_shipped_map_tiles, 2) == 0);
// 1,020 tiles is the largest map. No allowed scale of a covering picture fits.
static_assert(kept_covering_scale(1020, 1020, max_texels_per_map_pixel) == 0);
static_assert(kept_covering_scale(1020, 1020, 1) == 0);
static_assert(reduced_source_texel(3, 4, 2) == 6);

/// One chunk of a covering picture: a texture of at most the caller's
/// limit on a side, and the part of it that is drawn. Where a chunk meets
/// another, the texture holds one texel of that neighbour past the part it
/// draws, so a filtered sample reads across the seam.
struct TerrainPictureChunk {
    uint32_t x{};            ///< the texture's first texel across
    uint32_t y{};            ///< the texture's first texel down
    uint32_t width{};        ///< texels across the texture
    uint32_t height{};       ///< texels down the texture
    uint32_t drawn_x{};      ///< the first texel the chunk draws across
    uint32_t drawn_y{};      ///< the first texel the chunk draws down
    uint32_t drawn_width{};  ///< texels across the part the chunk draws
    uint32_t drawn_height{}; ///< texels down the part the chunk draws
};

/// A covering picture cut into chunks the card can hold, without copying
/// the texels. Empty when no dividing scale fits in the budget, the grid
/// or the scale is 0, the scale is past max_texels_per_map_pixel, a side
/// does not fit in 32 bits, the limit is below 3, or the cut would be more
/// than most_terrain_picture_chunks chunks. The scale stored is
/// kept_covering_scale of the scale the caller declared.
struct TerrainPicturePlan {
    uint32_t texels_per_map_pixel{};
    uint32_t width{};  ///< texels across the whole picture
    uint32_t height{}; ///< texels down the whole picture
    std::vector<TerrainPictureChunk> chunks;
};

/// Cuts a covering picture into chunks of at most `chunk_limit` texels a
/// side.
///
/// The picture is the tile grid at `texels_per_map_pixel` texels per map
/// pixel. When that picture's bytes exceed terrain_picture_budget, the
/// plan is the grid at kept_covering_scale: the highest lower scale that
/// divides the declared scale and fits. The picture is not cut when no
/// such scale fits.
///
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param texels_per_map_pixel texels along one map pixel
/// @param chunk_limit the most texels a chunk's texture may span a side, at least 3
/// @return the plan; no chunks when the picture is not kept
[[nodiscard]] TerrainPicturePlan plan_terrain_picture(
    uint32_t tiles_across, uint32_t tiles_down, uint32_t texels_per_map_pixel, uint32_t chunk_limit
);

/// The texels per map pixel of a picture that covers a tile grid.
///
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param picture the picture
/// @return the whole scale, 1 to max_texels_per_map_pixel; 0 for a picture
///     that is not packed rgba8 of the grid's size at such a scale
[[nodiscard]] uint32_t covering_scale(
    uint32_t tiles_across, uint32_t tiles_down, const materials::Picture& picture
) noexcept;

/// Copies the texels a chunk's texture holds, every one opaque: ground has
/// nothing under it to show through.
///
/// @param picture a picture with a covering_scale
/// @param declared that scale
/// @param plan the plan made of it (plan_terrain_picture)
/// @param chunk one of the plan's chunks
/// @param[out] out the chunk's texels, its width times its height times four bytes
void copy_covering_chunk(
    const materials::Picture& picture,
    uint32_t declared,
    const TerrainPicturePlan& plan,
    const TerrainPictureChunk& chunk,
    std::span<uint8_t> out
) noexcept;

/// Writes one tile of a covering picture at one texel a map pixel, each the
/// mean of the texels over that pixel, opaque.
///
/// @param picture a picture with a covering_scale
/// @param declared that scale
/// @param tile_x the tile's column in the grid
/// @param tile_y the tile's row
/// @param[out] out tile_edge rows of tile_edge texels of four bytes
void average_covering_tile(
    const materials::Picture& picture,
    uint32_t declared,
    uint32_t tile_x,
    uint32_t tile_y,
    std::span<uint8_t> out
) noexcept;

/// The picture installed for a map's terrain, or the caller's own bytes
/// when none applies.
///
/// `replacements` is true only when the picture that is drawing claims
/// programmable materials. Otherwise the lookup is not read, and the
/// result is not enhanced. A name matches with ASCII case and `\\` against
/// `/` folded. The result's bytes stay the lookup's until that picture is
/// replaced, removed or the lookup is cleared.
///
/// @param name the map's terrain name
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null reads nothing
/// @return the enhanced picture, or an empty picture when none applies
[[nodiscard]] materials::ResolvedTexture
map_terrain_picture(std::string_view name, bool replacements, const materials::Lookup* lookup);

/// A terrain picture copied out of the pack folders that supplied it.
///
/// The bytes are this value's own. A lookup built only to answer one name
/// does not outlive the call, so the picture cannot be a view into it.
struct InstalledTerrainPicture {
    bool enhanced{false};          ///< true when a pack for this game supplied the picture
    uint32_t width{};              ///< texels across
    uint32_t height{};             ///< texels down
    std::vector<uint8_t> pixels{}; ///< packed pixels, empty when not enhanced
};

/// The picture installed for a map, from every pack folder that is for the
/// game being played.
///
/// A folder whose supportedGames do not share a title with `playing_id` is
/// skipped. The other folders are installed in order; a higher priority
/// wins, and equal priority, the later folder wins. When `replacements` is
/// false the folders are not opened. A folder that cannot be read refuses
/// the whole lookup. When every folder is for another game, the result is
/// not enhanced.
///
/// @param name the map's terrain name
/// @param replacements the picture that is drawing claims programmable materials
/// @param folders installed pack folders, each holding oagfx.yaml
/// @param playing_id the base game being played
/// @param[out] error why a folder for this game was not loaded; cleared when
///             the folders were skipped or read
/// @return the picture, copied; not enhanced when none applies
[[nodiscard]] InstalledTerrainPicture map_terrain_from_packs(
    std::string_view name,
    bool replacements,
    std::span<const std::filesystem::path> folders,
    std::string_view playing_id,
    std::string& error
);

/// A window of the terrain, in output pixels, at one output pixel per
/// picture texel. The camera is in map pixels.
struct TerrainPictureView {
    int32_t camera_x{}; ///< map pixel at the view's left edge
    int32_t camera_y{}; ///< map pixel at the view's top edge
    uint32_t width{};   ///< output pixels across
    uint32_t height{};  ///< output pixels down
};

/// An RGBA frame of a terrain window.
struct TerrainFrame {
    uint32_t width{};
    uint32_t height{};
    /// Packed red, green, blue, alpha, row by row from the top. Empty when
    /// the picture was not drawn.
    std::vector<uint8_t> pixels{};
};

/// Draws a window of a covering picture.
///
/// The picture covers the tile grid. Its width is the grid's map pixels
/// times a whole number of texels per map pixel, from 1 to
/// max_texels_per_map_pixel, and the same down. Output pixel (x, y) is
/// picture texel (camera_x times that scale plus x, camera_y times that
/// scale plus y). A texel outside the picture is opaque black. The picture's
/// own bytes are written, with no palette and no gamma.
///
/// The frame is empty when the picture's bytes are not its width times its
/// height times four, when the size is not the grid at an allowed scale,
/// when no dividing scale fits in the budget, or when the window is empty
/// or larger than max_terrain_frame_edge or max_terrain_frame_pixels.
/// A declared scale that does not fit is drawn at kept_covering_scale.
/// Output pixel (x, y) is then the top-left source texel of the block at
/// the kept coordinate (camera times the kept scale, plus the pixel).
///
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param picture the covering picture
/// @param view the window
/// @return the frame; empty when the picture is not drawn
[[nodiscard]] TerrainFrame draw_terrain_picture(
    uint32_t tiles_across,
    uint32_t tiles_down,
    const materials::Picture& picture,
    const TerrainPictureView& view
);

/// Draws the map's terrain from the picture installed under `name`.
///
/// The same window as draw_terrain_picture. When `replacements` is false,
/// `lookup` is null, or the lookup has no picture for the name, the frame
/// is empty: the caller draws the palette atlas.
///
/// @param name the map's terrain name
/// @param tiles_across tile columns
/// @param tiles_down tile rows
/// @param replacements the picture that is drawing claims programmable materials
/// @param lookup the installed pictures; null leaves the frame empty
/// @param view the window
/// @return the frame; empty when no picture is drawn
[[nodiscard]] TerrainFrame draw_map_terrain(
    std::string_view name,
    uint32_t tiles_across,
    uint32_t tiles_down,
    bool replacements,
    const materials::Lookup* lookup,
    const TerrainPictureView& view
);

/// One tile's truecolour picture. `pixels` is
/// (tile_edge * scale) squared times four bytes when the set is drawn.
struct TerrainTilePicture {
    std::span<const uint8_t> pixels{};
};

/// Distinct tile pictures and the grid that names them. The scale is the
/// pictures' texels per map pixel. A grid value is an index into `pictures`.
struct TerrainTileSet {
    uint32_t grid_width{};
    uint32_t grid_height{};
    uint32_t texels_per_map_pixel{};
    std::span<const uint16_t> grid{};
    std::span<const TerrainTilePicture> pictures{};
};

/// Draws a window from one picture per distinct tile.
///
/// Output pixel (x, y) is the texel of the tile under map pixel
/// (camera_x, camera_y) at (camera times the scale, plus the pixel). A
/// texel outside the map, or a grid value with no picture, is opaque black.
/// The frame is empty when the pictures' bytes at the set's scale exceed
/// the budget, when a picture is not exactly one tile at that scale, when
/// the grid is not the grid's cells, or when the window is empty or too
/// large. The scale is the set's own: a scale the budget does not hold is
/// not reduced here.
///
/// @param tiles the grid and its pictures
/// @param view the window
/// @return the frame; empty when the pictures are not drawn
[[nodiscard]] TerrainFrame
draw_terrain_tiles(const TerrainTileSet& tiles, const TerrainPictureView& view);

} // namespace oa::present::gpu_world
