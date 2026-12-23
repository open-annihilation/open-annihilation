// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Terrain sampled from a truecolour picture, at one or more texels per map
// pixel. The palette atlas is drawn by its own reader when no picture applies.
#include "oa/present/gpu_world/terrain_pictures.hpp"

#include "oa/present/materials/installed_pack.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

namespace oa::present::gpu_world {
namespace {

/// Opaque black: the ground past the map's edges.
constexpr uint8_t opaque_alpha = 255;

/// The least texels a side a chunk may span: one it draws and one of each
/// neighbour's.
constexpr uint32_t least_chunk_limit = 3;

/// One axis of a chunk: its texture's texels and the part of them drawn.
struct ChunkSpan {
    uint32_t start{};
    uint32_t size{};
    uint32_t drawn_start{};
    uint32_t drawn_size{};
};

/// The picture's texels along a grid side, or 0 when the side does not fit
/// in 32 bits.
uint32_t picture_extent(uint32_t tiles, uint32_t scale) noexcept {
    if (tiles == 0 || scale == 0)
        return 0;
    const uint64_t texels = uint64_t{tiles} * tile_edge * scale;
    if (texels == 0 || texels > 0xffffffffu)
        return 0;
    return static_cast<uint32_t>(texels);
}

/// The whole number of texels per map pixel a covering picture has, or 0
/// when its size is not the grid at a scale from 1 to max_texels_per_map_pixel.
uint32_t covering_scale(
    uint32_t tiles_across, uint32_t tiles_down, uint32_t width, uint32_t height
) noexcept {
    if (tiles_across == 0 || tiles_down == 0 || width == 0 || height == 0)
        return 0;
    const uint64_t across = uint64_t{tiles_across} * tile_edge;
    const uint64_t down = uint64_t{tiles_down} * tile_edge;
    if (across == 0 || down == 0 || width % across != 0 || height % down != 0)
        return 0;
    const uint64_t scale_x = uint64_t{width} / across;
    const uint64_t scale_y = uint64_t{height} / down;
    if (scale_x != scale_y || scale_x == 0 || scale_x > max_texels_per_map_pixel)
        return 0;
    return static_cast<uint32_t>(scale_x);
}

/// Cuts one axis into spans of at most `limit` texels, each drawn part
/// followed by the next, with one texel of each neighbour held beyond a
/// drawn part that meets one.
std::vector<ChunkSpan> cut_axis(uint32_t total, uint32_t limit) {
    if (total <= limit)
        return {{0, total, 0, total}};
    std::vector<ChunkSpan> spans;
    const uint32_t stride = limit - 2U;
    for (uint32_t drawn = 0; drawn < total; drawn += stride) {
        const uint32_t end = drawn + stride < drawn ? total : std::min(total, drawn + stride);
        const uint32_t start = drawn == 0 ? 0U : drawn - 1U;
        const uint32_t stop = end == total ? total : end + 1U;
        spans.push_back({start, stop - start, drawn, end - drawn});
    }
    return spans;
}

/// Writes one opaque texel.
void write_texel(uint8_t* pixel, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) noexcept {
    pixel[0] = red;
    pixel[1] = green;
    pixel[2] = blue;
    pixel[3] = alpha;
}

/// Writes opaque black.
void write_black(uint8_t* pixel) noexcept {
    write_texel(pixel, 0, 0, 0, opaque_alpha);
}

/// A window the frame functions will allocate, or a null frame size.
bool frame_accepted(const TerrainPictureView& view) noexcept {
    if (view.width == 0 || view.height == 0)
        return false;
    if (view.width > max_terrain_frame_edge || view.height > max_terrain_frame_edge)
        return false;
    return uint64_t{view.width} * view.height <= max_terrain_frame_pixels;
}

/// The picture texel under an output pixel, or a negative value when it
/// lies outside the picture.
int64_t picture_texel(int32_t camera, uint32_t pixel, uint32_t scale) noexcept {
    return int64_t{camera} * int64_t{scale} + int64_t{pixel};
}

} // namespace

TerrainPicturePlan plan_terrain_picture(
    uint32_t tiles_across, uint32_t tiles_down, uint32_t texels_per_map_pixel, uint32_t chunk_limit
) {
    TerrainPicturePlan plan;
    if (texels_per_map_pixel == 0 || texels_per_map_pixel > max_texels_per_map_pixel ||
        chunk_limit < least_chunk_limit)
        return plan;
    const uint32_t scale = kept_covering_scale(tiles_across, tiles_down, texels_per_map_pixel);
    if (scale == 0)
        return plan;
    const uint32_t width = picture_extent(tiles_across, scale);
    const uint32_t height = picture_extent(tiles_down, scale);
    if (width == 0 || height == 0)
        return plan;
    const uint32_t stride = chunk_limit - 2U;
    const uint64_t across = (uint64_t{width} + stride - 1U) / stride;
    const uint64_t down = (uint64_t{height} + stride - 1U) / stride;
    if (across == 0 || down == 0 || across > most_terrain_picture_chunks ||
        down > most_terrain_picture_chunks / across)
        return plan;
    const std::vector<ChunkSpan> columns = cut_axis(width, chunk_limit);
    const std::vector<ChunkSpan> rows = cut_axis(height, chunk_limit);
    if (columns.size() * rows.size() > most_terrain_picture_chunks)
        return plan;
    plan.texels_per_map_pixel = scale;
    plan.width = width;
    plan.height = height;
    plan.chunks.reserve(columns.size() * rows.size());
    for (const ChunkSpan& row : rows) {
        for (const ChunkSpan& column : columns) {
            plan.chunks.push_back(
                {column.start,
                 row.start,
                 column.size,
                 row.size,
                 column.drawn_start,
                 row.drawn_start,
                 column.drawn_size,
                 row.drawn_size}
            );
        }
    }
    return plan;
}

uint32_t covering_scale(
    uint32_t tiles_across, uint32_t tiles_down, const materials::Picture& picture
) noexcept {
    if (picture.format != materials::PixelFormat::rgba8)
        return 0;
    const uint32_t scale = covering_scale(tiles_across, tiles_down, picture.width, picture.height);
    const uint64_t bytes = covering_picture_bytes(tiles_across, tiles_down, scale);
    return scale != 0 && picture.pixels.size() == bytes ? scale : 0;
}

void copy_covering_chunk(
    const materials::Picture& picture,
    uint32_t declared,
    const TerrainPicturePlan& plan,
    const TerrainPictureChunk& chunk,
    std::span<uint8_t> out
) noexcept {
    const uint32_t kept = plan.texels_per_map_pixel;
    uint8_t* texel = out.data();
    for (uint32_t y = 0; y < chunk.height; ++y) {
        const std::size_t row =
            std::size_t{reduced_source_texel(chunk.y + y, declared, kept)} * picture.width;
        for (uint32_t x = 0; x < chunk.width; ++x, texel += texel_bytes) {
            const uint8_t* source =
                picture.pixels.data() +
                (row + reduced_source_texel(chunk.x + x, declared, kept)) * texel_bytes;
            write_texel(texel, source[0], source[1], source[2], opaque_alpha);
        }
    }
}

void average_covering_tile(
    const materials::Picture& picture,
    uint32_t declared,
    uint32_t tile_x,
    uint32_t tile_y,
    std::span<uint8_t> out
) noexcept {
    const uint32_t count = declared * declared;
    uint8_t* texel = out.data();
    for (uint32_t y = 0; y < tile_edge; ++y)
        for (uint32_t x = 0; x < tile_edge; ++x, texel += texel_bytes) {
            std::array<uint32_t, 3> sum{};
            for (uint32_t down = 0; down < declared; ++down) {
                const std::size_t row =
                    std::size_t{(tile_y * tile_edge + y) * declared + down} * picture.width;
                const uint8_t* source = picture.pixels.data() +
                                        (row + (tile_x * tile_edge + x) * declared) * texel_bytes;
                for (uint32_t across = 0; across < declared; ++across, source += texel_bytes)
                    for (std::size_t channel = 0; channel < sum.size(); ++channel)
                        sum[channel] += source[channel];
            }
            for (std::size_t channel = 0; channel < sum.size(); ++channel)
                texel[channel] = static_cast<uint8_t>((sum[channel] + count / 2) / count);
            texel[sum.size()] = opaque_alpha;
        }
}

materials::ResolvedTexture
map_terrain_picture(std::string_view name, bool replacements, const materials::Lookup* lookup) {
    if (!replacements || lookup == nullptr)
        return {};
    return lookup->texture(name, {});
}

InstalledTerrainPicture map_terrain_from_packs(
    std::string_view name,
    bool replacements,
    std::span<const std::filesystem::path> folders,
    std::string_view playing_id,
    std::string& error
) {
    InstalledTerrainPicture picture;
    if (!replacements) {
        error.clear();
        return picture;
    }
    const std::unique_ptr<materials::Lookup> lookup =
        materials::lookup_from_installed_folders(folders, true, playing_id, error);
    if (!lookup)
        return picture;
    const materials::ResolvedTexture resolved = map_terrain_picture(name, true, lookup.get());
    if (!resolved.enhanced)
        return picture;
    picture.enhanced = true;
    picture.width = resolved.picture.width;
    picture.height = resolved.picture.height;
    picture.pixels.assign(resolved.picture.pixels.begin(), resolved.picture.pixels.end());
    return picture;
}

TerrainFrame draw_terrain_picture(
    uint32_t tiles_across,
    uint32_t tiles_down,
    const materials::Picture& picture,
    const TerrainPictureView& view
) {
    TerrainFrame frame;
    if (!frame_accepted(view))
        return frame;
    const uint32_t declared =
        covering_scale(tiles_across, tiles_down, picture.width, picture.height);
    if (declared == 0)
        return frame;
    const uint64_t declared_bytes = covering_picture_bytes(tiles_across, tiles_down, declared);
    if (picture.pixels.size() != declared_bytes)
        return frame;
    const uint32_t scale = kept_covering_scale(tiles_across, tiles_down, declared);
    if (scale == 0)
        return frame;
    const uint32_t step = declared / scale;
    frame.width = view.width;
    frame.height = view.height;
    frame.pixels.resize(static_cast<std::size_t>(uint64_t{view.width} * view.height) * texel_bytes);
    for (uint32_t y = 0; y < view.height; ++y) {
        const int64_t kept_y = picture_texel(view.camera_y, y, scale);
        const int64_t texel_y = kept_y < 0 ? kept_y : kept_y * int64_t{step};
        for (uint32_t x = 0; x < view.width; ++x) {
            uint8_t* pixel = frame.pixels.data() + (uint64_t{y} * view.width + x) * texel_bytes;
            const int64_t kept_x = picture_texel(view.camera_x, x, scale);
            const int64_t texel_x = kept_x < 0 ? kept_x : kept_x * int64_t{step};
            if (texel_x < 0 || texel_y < 0 || texel_x >= int64_t{picture.width} ||
                texel_y >= int64_t{picture.height}) {
                write_black(pixel);
                continue;
            }
            const uint64_t offset =
                (static_cast<uint64_t>(texel_y) * picture.width + static_cast<uint64_t>(texel_x)) *
                texel_bytes;
            const uint8_t* texel = picture.pixels.data() + offset;
            write_texel(pixel, texel[0], texel[1], texel[2], texel[3]);
        }
    }
    return frame;
}

TerrainFrame draw_map_terrain(
    std::string_view name,
    uint32_t tiles_across,
    uint32_t tiles_down,
    bool replacements,
    const materials::Lookup* lookup,
    const TerrainPictureView& view
) {
    const materials::ResolvedTexture resolved = map_terrain_picture(name, replacements, lookup);
    if (!resolved.enhanced)
        return {};
    return draw_terrain_picture(tiles_across, tiles_down, resolved.picture, view);
}

TerrainFrame draw_terrain_tiles(const TerrainTileSet& tiles, const TerrainPictureView& view) {
    TerrainFrame frame;
    if (!frame_accepted(view))
        return frame;
    if (tiles.grid_width == 0 || tiles.grid_height == 0 || tiles.texels_per_map_pixel == 0 ||
        tiles.texels_per_map_pixel > max_texels_per_map_pixel)
        return frame;
    if (tiles.grid_height > (std::numeric_limits<uint64_t>::max() / tiles.grid_width))
        return frame;
    const uint64_t cells = uint64_t{tiles.grid_width} * tiles.grid_height;
    if (tiles.grid.size() != cells)
        return frame;
    if (tiles.pictures.size() > std::numeric_limits<uint32_t>::max())
        return frame;
    const auto distinct = static_cast<uint32_t>(tiles.pictures.size());
    const uint64_t bytes = terrain_picture_bytes(distinct, tiles.texels_per_map_pixel);
    if (!terrain_picture_within_budget(bytes))
        return frame;
    const uint32_t edge = tile_edge * tiles.texels_per_map_pixel;
    const uint64_t one = uint64_t{edge} * edge * texel_bytes;
    for (const TerrainTilePicture& picture : tiles.pictures) {
        if (picture.pixels.size() != one)
            return frame;
    }
    const uint32_t scale = tiles.texels_per_map_pixel;
    frame.width = view.width;
    frame.height = view.height;
    frame.pixels.resize(static_cast<std::size_t>(uint64_t{view.width} * view.height) * texel_bytes);
    const int64_t map_texels_across = int64_t{tiles.grid_width} * edge;
    const int64_t map_texels_down = int64_t{tiles.grid_height} * edge;
    for (uint32_t y = 0; y < view.height; ++y) {
        const int64_t texel_y = picture_texel(view.camera_y, y, scale);
        for (uint32_t x = 0; x < view.width; ++x) {
            uint8_t* pixel = frame.pixels.data() + (uint64_t{y} * view.width + x) * texel_bytes;
            const int64_t texel_x = picture_texel(view.camera_x, x, scale);
            if (texel_x < 0 || texel_y < 0 || texel_x >= map_texels_across ||
                texel_y >= map_texels_down) {
                write_black(pixel);
                continue;
            }
            const auto tile_x = static_cast<uint32_t>(texel_x / edge);
            const auto tile_y = static_cast<uint32_t>(texel_y / edge);
            const auto local_x = static_cast<uint32_t>(texel_x % edge);
            const auto local_y = static_cast<uint32_t>(texel_y % edge);
            const uint16_t index = tiles.grid[uint64_t{tile_y} * tiles.grid_width + tile_x];
            if (index >= tiles.pictures.size()) {
                write_black(pixel);
                continue;
            }
            const uint8_t* texel = tiles.pictures[index].pixels.data() +
                                   (uint64_t{local_y} * edge + local_x) * texel_bytes;
            write_texel(pixel, texel[0], texel[1], texel[2], texel[3]);
        }
    }
    return frame;
}

} // namespace oa::present::gpu_world
