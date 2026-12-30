// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-map-side: the played profile's map side reaches select_map.
// The run layers a mod folder (--mod-dir). The check writes maps/wide.ota
// and maps/wide.tnt there. The header names 1,282 attribute cells, two past
// the side the original games ship. With no profile, select_map returns 0
// and map_refusal gives the larger-than sentence. With --mod naming an
// oamod.yaml whose limits.map-side is 2,040, select_map keeps the map.
//
// --check-largest-map: one map, a match, Whole map, one frame. With a
// profile whose map side is 2,040 the map is that side. With no profile the
// map is the original side, 1,280 cells, so the same check measures what the
// larger map adds. The same writer builds maps/largest.tnt, with a second
// tile in a block at the far corner of the map the player sees. The run
// names a renderer (--renderer=software, hardware-2d or full-3d). It prints
// peak resident memory, the bytes of the grids that grow with the side,
// and the digests of the minimap and battlefield. On macOS the ceiling
// applies to the peak physical footprint, also printed. Elsewhere it
// applies to peak resident memory (peak_ceiling_bytes). At 2,040
// cells software and hardware-2d also stay under the 256 MiB floor on
// small machines. The match reads the prepared map's heights, metal and
// feature words into its canonical plots and releases each grid once read,
// so no copy of them is held once the match stands.

#include "oa/app/far_view.hpp"
#include "oa/present/card_scene/full_terrain.hpp"
#include "oa/app/runtime.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/limits.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/core/map_plot.h"
#include "oa/present/drawing/access.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/present/world_renderer/world_radar.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/sim/spatial_state/spatial.hpp"
#include "oa/sim/visibility_state.hpp"
#include "oa/ui/engine_settings.hpp"

#ifndef _WIN32
#include <sys/resource.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

namespace {

namespace tnt = oa::formats::tnt;
namespace limits = oa::data::limits;

/// The map the check writes into the mod folder.
constexpr std::string_view kStem = "wide";

/// Two cells past the side the original games ship, and a whole tile grid.
constexpr uint32_t kSide = limits::base_map_side + tnt::layout::attribute_cells_per_tile_edge;

/// A two-player schema select_map accepts.
constexpr std::string_view kOta = "[GlobalHeader]\n"
                                  "{\n"
                                  "planet=Green Planet;\n"
                                  "memory=16 mb;\n"
                                  "SCHEMACOUNT=1;\n"
                                  "[Schema 0]\n"
                                  "{\n"
                                  "Type=Network 1;\n"
                                  "SurfaceMetal=9;\n"
                                  "MohoMetal=40;\n"
                                  "[specials]\n"
                                  "{\n"
                                  "[special0]\n"
                                  "{\n"
                                  "specialwhat=StartPos1;\n"
                                  "XPos=256;\n"
                                  "ZPos=256;\n"
                                  "}\n"
                                  "[special1]\n"
                                  "{\n"
                                  "specialwhat=StartPos2;\n"
                                  "XPos=768;\n"
                                  "ZPos=768;\n"
                                  "}\n"
                                  "}\n"
                                  "}\n"
                                  "missionname=Wide;\n"
                                  "missiondescription=A map past 1280 cells.;\n"
                                  "numplayers=2;\n"
                                  "size=1282 x 1282;\n"
                                  "}\n";

/// Throws when a step of the check fails.
///
/// @param ok the step passed
/// @param what what failed
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("map side check: " + std::string(what));
}

/// A block of one tile, in tile columns and rows. An empty block (no columns)
/// leaves the file as one blank tile.
struct MarkerBlock {
    uint32_t column{};
    uint32_t row{};
    uint32_t columns{};
    uint32_t rows{};
    uint8_t index{};
};

/// Writes the map directly so the measurement never includes a second
/// map-sized allocation for the check. A header alone tests refusal before
/// the body is read. A playable map has blank cells and, optionally, a
/// rectangle of a second tile.
///
/// @param path the TNT file in the mod folder
/// @param side attribute cells on a side, a whole number of tiles
/// @param body whether the tile map, the attributes and the tiles are written
/// @param marker the second tile; empty keeps the one blank tile
void write_wide_map(
    const std::filesystem::path& path, uint32_t side, bool body, MarkerBlock marker = {}
) {
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    const uint32_t tiles_across = side / tnt::layout::attribute_cells_per_tile_edge;
    const bool marked = marker.columns != 0 && marker.rows != 0;
    const uint32_t tile_count = marked ? 2U : 1U;
    const std::size_t tile_map_bytes =
        static_cast<std::size_t>(tiles_across) * tiles_across * sizeof(uint16_t);
    const std::size_t attribute_bytes =
        static_cast<std::size_t>(side) * side * tnt::layout::current_attribute_bytes;
    const std::size_t tile_map_at = tnt::layout::header_bytes;
    const std::size_t attributes_at = tile_map_at + tile_map_bytes;
    const std::size_t tiles_at = attributes_at + attribute_bytes;
    const std::size_t features_at = tiles_at + tnt::layout::tile_bytes * tile_count;
    std::array<uint8_t, tnt::layout::header_bytes> header{};
    store_le32(header.data(), static_cast<uint32_t>(tnt::Version::total_annihilation));
    store_le32(header.data() + offsetof(tnt::Header, width), side);
    store_le32(header.data() + offsetof(tnt::Header, height), side);
    if (body) {
        store_le32(header.data() + offsetof(tnt::Header, tile_map_offset), tile_map_at);
        store_le32(
            header.data() + offsetof(tnt::Header, attribute_offset),
            static_cast<uint32_t>(attributes_at)
        );
        store_le32(
            header.data() + offsetof(tnt::Header, tile_pixels_offset),
            static_cast<uint32_t>(tiles_at)
        );
        store_le32(header.data() + offsetof(tnt::Header, tile_count), tile_count);
        store_le32(
            header.data() + offsetof(tnt::Header, feature_offset),
            static_cast<uint32_t>(features_at)
        );
    }

    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(header.data()), header.size());
    if (body) {
        // Keep one row of each kind. The marker rows all have the same indices.
        const std::vector<uint8_t> blank(tiles_across * sizeof(uint16_t));
        auto indices = blank;
        for (uint32_t column = 0; column < marker.columns; ++column)
            store_le16(indices.data() + (marker.column + column) * sizeof(uint16_t), 1);
        for (uint32_t row = 0; row < tiles_across; ++row) {
            const auto& line =
                row >= marker.row && row - marker.row < marker.rows ? indices : blank;
            out.write(
                reinterpret_cast<const char*>(line.data()),
                static_cast<std::streamsize>(line.size())
            );
        }
        const std::vector<char> attributes(side * tnt::layout::current_attribute_bytes);
        for (uint32_t row = 0; row < side; ++row)
            out.write(attributes.data(), static_cast<std::streamsize>(attributes.size()));
        std::array<uint8_t, tnt::layout::tile_bytes> tile{};
        out.write(reinterpret_cast<const char*>(tile.data()), tile.size());
        if (marked) {
            tile.fill(marker.index);
            out.write(reinterpret_cast<const char*>(tile.data()), tile.size());
        }
    }
    out.close();
    require(static_cast<bool>(out), "could not write " + oa::platform::path_to_utf8(path));
}

/// The far corner of the map the player sees, as a 16 by 16 block of tiles.
/// One minimap sample covers several tiles, so the block is larger than that
/// sample. The hidden strip on the right and the bottom is not in that map.
MarkerBlock far_marker(uint32_t side) {
    namespace features = oa::sim::feature_runtime;
    constexpr uint32_t block = 16;
    const uint32_t tiles = side / tnt::layout::attribute_cells_per_tile_edge;
    const auto shown = [](uint32_t cells, int32_t hidden) {
        const auto pixels =
            static_cast<int32_t>(cells) * static_cast<int32_t>(tnt::layout::attribute_cell_pixels);
        return static_cast<uint32_t>(std::max(pixels - hidden, 0)) /
               static_cast<uint32_t>(tnt::layout::tile_edge_pixels);
    };
    const uint32_t across = shown(side, features::hidden_right_edge);
    const uint32_t down = shown(side, features::hidden_bottom_edge);
    require(across >= block && down >= block && across <= tiles && down <= tiles, "no far tiles");
    return {across - block, down - block, block, block, 255};
}

/// The fixed point filter_far_terrain steps a destination pixel by.
constexpr uint32_t far_fixed_one = 65536U;

/// One destination pixel whose samples lie inside a tile rectangle, or
/// (-1, -1). The walk is filter_far_terrain's texel_bounds.
struct PlacedPixel {
    int32_t x = -1;
    int32_t y = -1;
};

PlacedPixel far_pixel_inside(
    int32_t camera_x,
    int32_t camera_y,
    int32_t dest_width,
    int32_t dest_height,
    float zoom,
    uint32_t phase_x,
    uint32_t phase_y,
    uint32_t tile_x0,
    uint32_t tile_y0,
    uint32_t tile_x1,
    uint32_t tile_y1
) {
    if (dest_width <= 0 || dest_height <= 0 || !(zoom > 0.0F))
        return {};
    const uint32_t level = far_terrain_level(zoom);
    const uint32_t edge = static_cast<uint32_t>(tnt::layout::tile_edge_pixels) >> level;
    auto scale = static_cast<uint32_t>(std::lround(static_cast<double>(zoom) * far_fixed_one));
    if (scale == 0)
        scale = 1;
    const auto bounds = [&](int32_t start, int32_t count, uint32_t phase) {
        std::vector<uint32_t> out(static_cast<std::size_t>(count) + 1U);
        const int64_t half = int64_t{1} << (level - 1U);
        int64_t position = start;
        uint32_t fraction = phase % scale;
        for (auto& bound : out) {
            bound = static_cast<uint32_t>(std::max<int64_t>((position + half - 1) >> level, 0));
            fraction += far_fixed_one;
            while (fraction >= scale) {
                fraction -= scale;
                ++position;
            }
        }
        return out;
    };
    const auto columns = bounds(camera_x, dest_width, phase_x);
    const auto rows = bounds(camera_y, dest_height, phase_y);
    const uint32_t x0 = tile_x0 * edge;
    const uint32_t y0 = tile_y0 * edge;
    const uint32_t x1 = tile_x1 * edge;
    const uint32_t y1 = tile_y1 * edge;
    for (int32_t y = 0; y < dest_height; ++y) {
        const uint32_t top = rows[static_cast<std::size_t>(y)];
        const uint32_t bottom = rows[static_cast<std::size_t>(y) + 1U];
        if (top >= bottom || top < y0 || bottom > y1)
            continue;
        for (int32_t x = 0; x < dest_width; ++x) {
            const uint32_t left = columns[static_cast<std::size_t>(x)];
            const uint32_t right = columns[static_cast<std::size_t>(x) + 1U];
            if (left >= right || left < x0 || right > x1)
                continue;
            return {x, y};
        }
    }
    return {};
}

/// A minimap pixel whose four samples, the radar's two-by-two blend, all
/// fall in a tile rectangle.
PlacedPixel minimap_pixel_inside(
    int32_t map_width,
    int32_t map_height,
    int32_t picture_width,
    int32_t picture_height,
    uint32_t tile_x0,
    uint32_t tile_y0,
    uint32_t tile_x1,
    uint32_t tile_y1
) {
    const int32_t temp_width = picture_width * 2;
    const int32_t temp_height = picture_height * 2;
    if (temp_width <= 0 || temp_height <= 0 || map_width <= 0 || map_height <= 0)
        return {};
    constexpr int32_t tile = oa::present::world_renderer::radar_tile_pixels;
    for (int32_t y = 0; y < picture_height; ++y) {
        for (int32_t x = 0; x < picture_width; ++x) {
            bool inside = true;
            for (int32_t dy = 0; dy < 2 && inside; ++dy) {
                for (int32_t dx = 0; dx < 2 && inside; ++dx) {
                    const int32_t map_x = map_width * (2 * x + dx) / temp_width;
                    const int32_t map_y = map_height * (2 * y + dy) / temp_height;
                    const auto column = static_cast<uint32_t>(map_x / tile);
                    const auto row = static_cast<uint32_t>(map_y / tile);
                    inside =
                        column >= tile_x0 && column < tile_x1 && row >= tile_y0 && row < tile_y1;
                }
            }
            if (inside)
                return {x, y};
        }
    }
    return {};
}

/// The map the largest-map check writes. Its header names the highest side.
constexpr std::string_view kLargestStem = "largest";

/// The resident memory a 256 MiB machine can give the process. This check
/// prints it beside the peak.
constexpr uint64_t xp_floor_bytes = 256ull * 1024ull * 1024ull;

/// Returns the memory budget for four drawing threads.
///
/// Each limit is the highest measured peak plus room for run-to-run variation.
/// Full 3D includes the card's textures, which hold the larger level-1 mosaic
/// at 1,280 cells and the smaller level-2 picture at 2,040.
///
/// @param renderer the renderer the run asked for
/// @param side the map side, in cells
/// @return the ceiling in bytes, or 0 for a renderer the check does not measure
uint64_t peak_ceiling_bytes(oa::ui::engine_settings::Renderer renderer, uint32_t side) noexcept {
    using enum oa::ui::engine_settings::Renderer;
    const bool base_side = side == limits::base_map_side;
#ifdef SDL_PLATFORM_MACOS
    // Peak physical footprints on an arm64 Mac Studio, macOS 26. A fresh
    // mod folder and one still holding the last map differed by up to
    // 12 MB. Keep the higher peak and the same 6 MiB margin as before.
    constexpr uint64_t slack = 6ull * 1024ull * 1024ull;
    const uint64_t software_peak = base_side ? 178242424 : 282805112;
    const uint64_t hardware_peak = base_side ? 178422552 : 284591016;
    const uint64_t full_peak = base_side ? 1351714976 : 830211560;
#else
    // The farm measured 10 runs at 1,280 cells and 30 at 2,040 cells.
    // The widest spread was 2.2 MB. Both 2D peaks include the whole map
    // and leave room for the allowance under 256 MiB.
    constexpr uint64_t slack = 4ull * 1024ull * 1024ull;
    const uint64_t software_peak = base_side ? 176672768 : 259260416;
    const uint64_t hardware_peak = base_side ? 176693248 : 259059712;
    const uint64_t full_peak = base_side ? 1221779456 : 790593536;
#endif
    switch (renderer) {
    case software:
        return software_peak + slack;
    case hardware_2d:
        return hardware_peak + slack;
    case full_3d:
        return full_peak + slack;
    }
    return 0;
}

/// Tells whether this build runs under the address sanitizer, whose shadow
/// memory raises the resident peak; the check then asserts no ceiling.
constexpr bool address_sanitizer_build() noexcept {
#if defined(__SANITIZE_ADDRESS__)
    return true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
    return true;
#else
    return false;
#endif
#else
    return false;
#endif
}

/// The minimap and the far view, as this check draws them. The three
/// renderers write the same pictures. The two sides do not.
constexpr std::string_view minimap_digest_1280 =
    "5f6dc84ece18e811d4ff58699f08ad654e58fcec289fd386e5bec78cd7ef0122";
constexpr std::string_view far_view_digest_1280 =
    "319265dd217c60781153d55ca2293e340dada8f24bb06a4c6736e3b55c794bd4";
constexpr std::string_view minimap_digest_2040 =
    "662dabff326c3587a0cc0aa3d5b7c92ec0a68ef11e71aa84ad34fcb0e9b780d7";
constexpr std::string_view far_view_digest_2040 =
    "8040cc1310bc05fd089253a9ad08865dbf0c5d6f54409e63287da6b81e721f29";

/// Bytes of the simulation grids that grow with the side, from the
/// product's own sizes. MovementMap packs 16 cells into one word. Each map
/// cell has one spatial plot (the spatial layer's occupant words) and one
/// canonical plot, the 13-byte saved image that holds the cell's heights,
/// metal and feature word; nothing of the canonical plot is repeated in the
/// spatial one. The prepared map's terrain values, height ranges and feature
/// plots are released once the match has read them, so `loader` is zero.
/// Altitude sight keeps one cell for every half-side cell.
struct SideGrids {
    uint64_t plots{};
    uint64_t map_plots{};
    uint64_t buckets{};
    uint64_t sight{};
    uint64_t coverage{};
    uint64_t metal{};
    uint64_t movement{};
    uint64_t attributes{};
    uint64_t tile_index{};
    uint64_t altitude{};
    uint64_t loader{};

    [[nodiscard]] uint64_t total() const noexcept {
        return plots + map_plots + buckets + sight + coverage + metal + movement + attributes +
               tile_index + altitude + loader;
    }
};

SideGrids side_grids(uint32_t side, uint64_t movement_classes, uint64_t other_coverages) noexcept {
    constexpr uint32_t cells_per_word = 16;
    const uint64_t cells = uint64_t{side} * side;
    const uint64_t tiles = side / tnt::layout::attribute_cells_per_tile_edge;
    const uint64_t sight_cells = uint64_t{tiles} * tiles;
    // occupancy_shared::bucket_span: 128 world units a bucket, 16 a plot.
    constexpr uint32_t plots_per_bucket = 8;
    const uint64_t buckets = (uint64_t{side} + plots_per_bucket - 1U) / plots_per_bucket;
    const uint64_t word_rows = (uint64_t{side} + cells_per_word - 1U) / cells_per_word;
    return {
        cells * sizeof(oa::sim::spatial_state::Plot),
        cells * sizeof(oa::MapPlot),
        uint64_t{buckets} * buckets * sizeof(oa::sim::spatial_state::Bucket),
        sight_cells * 2U * sizeof(uint16_t),
        other_coverages * sight_cells * sizeof(uint16_t),
        cells * sizeof(oa::sim::visibility_state::TerrainCell),
        movement_classes * uint64_t{side} * word_rows * sizeof(uint32_t),
        cells * sizeof(oa::formats::tnt::Attribute),
        sight_cells * sizeof(uint16_t),
        sight_cells * sizeof(oa::sim::visibility_state::AltitudeCell),
        0,
    };
}

/// The OTA select_map accepts for the largest map: the wide map's schema,
/// with this side in the size line and two start positions on the map.
std::string largest_ota(uint32_t side) {
    return std::string(
               "[GlobalHeader]\n"
               "{\n"
               "planet=Green Planet;\n"
               "memory=16 mb;\n"
               "SCHEMACOUNT=1;\n"
               "[Schema 0]\n"
               "{\n"
               "Type=Network 1;\n"
               "SurfaceMetal=9;\n"
               "MohoMetal=40;\n"
               "[specials]\n"
               "{\n"
               "[special0]\n"
               "{\n"
               "specialwhat=StartPos1;\n"
               "XPos=256;\n"
               "ZPos=256;\n"
               "}\n"
               "[special1]\n"
               "{\n"
               "specialwhat=StartPos2;\n"
               "XPos=768;\n"
               "ZPos=768;\n"
               "}\n"
               "}\n"
               "}\n"
               "missionname=Largest;\n"
               "missiondescription=The largest map.;\n"
               "numplayers=2;\n"
               "size="
           ) +
           std::to_string(side) + " x " + std::to_string(side) + ";\n}\n";
}

/// Returns the process's peak resident memory in bytes, or 0 if unavailable.
uint64_t peak_memory_bytes() {
#ifdef _WIN32
    return 0;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        return 0;
#ifdef __APPLE__
    return static_cast<uint64_t>(usage.ru_maxrss);
#else
    return static_cast<uint64_t>(usage.ru_maxrss) * 1024U;
#endif
#endif
}

/// Hashes only the visible bytes of each row, without copying the picture.
std::string digest_rows(
    const uint8_t* pixels, int32_t width, int32_t height, int32_t pitch, std::size_t channels
) {
    const auto row_bytes = static_cast<std::size_t>(width) * channels;
    oa::base::sha256::Hasher hasher;
    for (int32_t row = 0; row < height; ++row)
        oa::base::sha256::update(
            hasher, {pixels + static_cast<std::ptrdiff_t>(row) * pitch, row_bytes}
        );
    const auto text = oa::base::sha256::to_hex(oa::base::sha256::finish(hasher));
    return std::string(text.data(), text.size());
}

void write_text(const std::filesystem::path& path, std::string_view text) {
    std::ofstream out(path, std::ios::binary);
    out << text << '\n';
    require(static_cast<bool>(out), "could not write " + oa::platform::path_to_utf8(path));
}

} // namespace

void Runtime::check_map_side() {
    require(plays_mod(), "the run plays no mod folder (--mod-dir)");
    const bool raised = options_.mod_profile != nullptr;
    if (raised) {
        require(
            options_.mod_profile->limits.map_side.cells == limits::highest_map_side,
            "the profile's map side is not 2040"
        );
        require(
            played_map_side() == limits::highest_map_side,
            "select_map would not play the profile's side"
        );
    } else {
        require(
            played_map_side() == limits::base_map_side, "a run with no profile plays past 1280"
        );
    }

    const std::filesystem::path maps = played_mod_folder() / "maps";
    std::error_code failure;
    std::filesystem::create_directories(maps, failure);
    require(!failure, "the mod folder's maps directory was not created");
    {
        std::ofstream ota(maps / "wide.ota", std::ios::binary);
        ota << kOta;
        require(static_cast<bool>(ota), "could not write maps/wide.ota");
    }
    write_wide_map(maps / "wide.tnt", kSide, raised);
    assets_.mark_loose_shadows();

    if (raised) {
        require(select_map(kStem) == 1, "select_map refused a map the profile allows");
        require(!map_refusal(kStem), "a kept map still has a refusal");
        std::cout << "map side check: select_map kept " << kStem << " at "
                  << limits::highest_map_side << "\n";
        return;
    }
    require(select_map(kStem) == 0, "select_map kept a map past 1280 with no profile");
    const std::optional<std::string> refusal = map_refusal(kStem);
    require(
        refusal && *refusal == limits::oversized_map_sentence,
        "map_refusal did not give the larger-than sentence"
    );
    std::cout << "map side check: select_map returned 0; \"" << *refusal << "\"\n";
}

void Runtime::check_largest_map() {
    namespace settings = oa::ui::engine_settings;
    namespace wr = oa::present::world_renderer;
    namespace pictures = oa::present::gpu_world;
    require(plays_mod(), "the run plays no mod folder (--mod-dir)");
    const bool raised = options_.mod_profile != nullptr;
    const uint32_t side = raised ? limits::highest_map_side : limits::base_map_side;
    if (raised) {
        require(
            options_.mod_profile->limits.map_side.cells == limits::highest_map_side,
            "the profile's map side is not 2040"
        );
        require(
            played_map_side() == limits::highest_map_side,
            "select_map would not play the profile's side"
        );
    } else {
        require(
            played_map_side() == limits::base_map_side, "a run with no profile plays past 1280"
        );
    }
    require(options_.renderer.has_value(), "no renderer was named (--renderer)");
    const settings::Renderer asked = *options_.renderer;
    const MarkerBlock marker = far_marker(side);
    const uint32_t tiles = side / tnt::layout::attribute_cells_per_tile_edge;

    const std::filesystem::path maps = played_mod_folder() / "maps";
    std::error_code failure;
    std::filesystem::create_directories(maps, failure);
    require(!failure, "the mod folder's maps directory was not created");
    {
        std::ofstream ota(maps / "largest.ota", std::ios::binary);
        ota << largest_ota(side);
        require(static_cast<bool>(ota), "could not write maps/largest.ota");
    }
    write_wide_map(maps / "largest.tnt", side, true, marker);
    assets_.mark_loose_shadows();

    require(seat_two_people(kLargestStem), "the map was refused, or does not hold two players");
    require(!map_refusal(kLargestStem), "a kept map still has a refusal");
    apply_skirmish_players();
    if (match_ && !altitude_sight_blocked_)
        enter_match_view();
    require(screen_ == Screen::match && match_ && selected_tnt_, "the match did not start");
    // The pinned pictures show the commander selected.
    select_run_commander();
    require(
        selected_tnt_->tile_width == tiles && selected_tnt_->tile_height == tiles,
        "the match is not the map that was written"
    );

    follow_window_output();
    settings::EngineSettings chosen = engine_settings();
    chosen.max_zoom_out = settings::ZoomOutLimit::whole_map;
    apply_engine_settings(chosen);
    // Whole map's fit is the battlefield over the map the player sees. A
    // hidden strip stays on the right and the bottom, so the fit is nearer
    // than furthest_battlefield_zoom, and the floor still holds.
    const float whole = least_match_zoom();
    match_zoom_ = match_zoom_target_ = whole;
    require(match_layout_.battlefield_height() == 416, "the battlefield is not 416 pixels down");
    require(!(whole < furthest_battlefield_zoom), "Whole map passed the far-view floor");
    require(far_view_frame(), "Whole map is not the far view");

    renderer::Surface presented;
    capture_frame_ = &presented;
    render();
    capture_frame_ = nullptr;
    require(!presented.rgb.empty(), "the frame was not read");
    if (asked == settings::Renderer::software)
        require(
            !accelerated_presentation() && !full_presentation(), "software drew another renderer"
        );
    else if (asked == settings::Renderer::hardware_2d)
        require(
            accelerated_presentation() && !full_presentation(), "hardware-2d did not draw the frame"
        );
    else if (asked == settings::Renderer::full_3d)
        require(full_presentation(), "full did not draw the frame");
    else
        require(false, "the largest map is not checked on this renderer");

    const ::oa::Surface* minimap = radar_state_.surfaces.picture;
    require(minimap != nullptr && minimap->pixels != nullptr, "the minimap was not drawn");
    // The picture fits the map the match plays, which keeps a hidden strip
    // on the right and the bottom, into the radar's square.
    const auto& game = match_->state().game;
    require(game.map_pixel_width > 0 && game.map_pixel_height > 0, "the match map has no pixels");
    const auto fit = oa::present::drawing::fit_radar(
        game.map_pixel_width, game.map_pixel_height, wr::radar_picture_size, wr::radar_picture_size
    );
    require(
        minimap->width == fit.width && minimap->height == fit.height &&
            minimap->pitch >= minimap->width,
        "the minimap is " + std::to_string(minimap->width) + " by " +
            std::to_string(minimap->height) + ", and the map fits in " + std::to_string(fit.width) +
            " by " + std::to_string(fit.height)
    );
    const int field_x = match_layout_.battlefield_x();
    const int field_y = match_layout_.battlefield_y();
    const int field_w = match_layout_.battlefield_width();
    const int field_h = match_layout_.battlefield_height();
    require(field_w > 0 && field_h > 0, "the battlefield is empty");
    require(
        presented.width >= static_cast<uint32_t>(field_x + field_w) &&
            presented.height >= static_cast<uint32_t>(field_y + field_h),
        "the presented frame does not hold the battlefield"
    );
    const std::string minimap_hex =
        digest_rows(minimap->pixels, minimap->width, minimap->height, minimap->pitch, 1);
    const auto* field =
        presented.rgb.data() +
        (static_cast<std::size_t>(field_y) * presented.width + static_cast<std::size_t>(field_x)) *
            3U;
    const std::string far_hex =
        digest_rows(field, field_w, field_h, static_cast<int32_t>(presented.width * 3U), 3);
    write_text("largest-map-minimap.sha256", minimap_hex);
    write_text("largest-map-far-view.sha256", far_hex);

    const auto& spatial = match_->spatial();
    const auto cells = spatial.plots.size();
    const uint64_t plot_bytes = cells * sizeof(oa::sim::spatial_state::Plot);
    const uint64_t map_plot_bytes = spatial.map_plots.size() * sizeof(oa::MapPlot);
    const uint64_t bucket_bytes = spatial.buckets.size() * sizeof(oa::sim::spatial_state::Bucket);
    const auto& sight = match_->sight();
    const uint64_t sight_bytes =
        sight.coverage.size() * sizeof(uint16_t) + sight.player_bits.size() * sizeof(uint16_t);
    // The other players' grids made so far, and the zero grid the rest read.
    const uint64_t coverage_bytes = match_->coverage_grid_bytes();
    const uint64_t metal_bytes = cells * sizeof(oa::sim::visibility_state::TerrainCell);
    const uint64_t movement_bytes = match_->movement_grid_bytes();
    const uint64_t attribute_bytes =
        selected_tnt_->attributes.size() * sizeof(oa::formats::tnt::Attribute);
    const uint64_t index_bytes = selected_tnt_->tile_indices.size() * sizeof(uint16_t);
    const uint64_t pyramid_bytes = far_terrain_.pyramid.rgb.size();
    const uint64_t radar_bytes =
        static_cast<uint64_t>(minimap->width) * static_cast<uint64_t>(minimap->height);
    const uint64_t mosaic_level_1 =
        full_terrain::mosaic_picture_bytes(tiles, tiles, full_terrain::first_mosaic_level);
    const uint64_t mosaic_level_2 = full_terrain::mosaic_picture_bytes(tiles, tiles, 2);
    const uint64_t covering =
        pictures::kept_covering_scale(tiles, tiles, 1) == 0 &&
                pictures::kept_covering_scale(tiles, tiles, pictures::max_texels_per_map_pixel) == 0
            ? 0
            : pictures::terrain_picture_budget;
    // What the prepared map still holds of the grids the match has read:
    // none, once each is released.
    const uint64_t loader_bytes =
        prepared_map_
            ? prepared_map_->terrain_values.size() *
                      sizeof(oa::sim::visibility_state::TerrainCell) +
                  prepared_map_->plot_heights.size() * sizeof(oa::sim::map_runtime::PlotHeights) +
                  prepared_map_->feature_plots.size() * sizeof(oa::sim::map_runtime::FeaturePlot)
            : 0;
    const uint64_t altitude_bytes =
        altitude_cells_.size() * sizeof(oa::sim::visibility_state::AltitudeCell);
    // MovementMap packs 16 cells into one word. The class count and the
    // number of other players' coverage grids come from the live sizes, and
    // the same counts size the 1,280-cell side: neither depends on the map.
    constexpr uint32_t cells_per_word = 16;
    const uint64_t sight_cells = uint64_t{tiles} * tiles;
    const uint64_t sight_grid = sight_cells * sizeof(uint16_t);
    const uint64_t word_rows = (uint64_t{side} + cells_per_word - 1U) / cells_per_word;
    const uint64_t per_class = uint64_t{side} * word_rows * sizeof(uint32_t);
    const uint64_t movement_classes =
        per_class == 0 || movement_bytes % per_class != 0 ? 0 : movement_bytes / per_class;
    const uint64_t other_coverages =
        sight_grid == 0 || coverage_bytes % sight_grid != 0 ? 0 : coverage_bytes / sight_grid;
    const SideGrids played = side_grids(side, movement_classes, other_coverages);
    const SideGrids origin = side_grids(limits::base_map_side, movement_classes, other_coverages);
    const uint64_t ceiling = peak_ceiling_bytes(asked, side);

    const auto scaling = world_scaling();
    const auto [camera_x, camera_y] = view_camera();
    const auto phase = scene_phase(scaling);
    const PlacedPixel marker_far = far_pixel_inside(
        camera_x,
        camera_y,
        scaling.scene_width,
        scaling.scene_height,
        scaling.draw_scale,
        phase[0],
        phase[1],
        marker.column,
        marker.row,
        marker.column + marker.columns,
        marker.row + marker.rows
    );
    // The blank tile covers the map up to the marked block. A destination
    // pixel averages more than one tile, and the view is held on the map, so
    // the pixel lies in that blank field rather than in the block's first
    // sixteen tiles alone.
    const PlacedPixel field_far = far_pixel_inside(
        camera_x,
        camera_y,
        scaling.scene_width,
        scaling.scene_height,
        scaling.draw_scale,
        phase[0],
        phase[1],
        0,
        0,
        marker.column,
        marker.row
    );
    const PlacedPixel marker_mini = minimap_pixel_inside(
        game.map_pixel_width,
        game.map_pixel_height,
        minimap->width,
        minimap->height,
        marker.column,
        marker.row,
        marker.column + marker.columns,
        marker.row + marker.rows
    );
    const PlacedPixel field_mini = minimap_pixel_inside(
        game.map_pixel_width,
        game.map_pixel_height,
        minimap->width,
        minimap->height,
        0,
        0,
        marker.columns,
        marker.rows
    );

    const uint64_t resident = peak_memory_bytes();
    require(resident != 0, "peak resident memory was not reported");
#ifdef SDL_PLATFORM_MACOS
    // The resident set includes clean pages of the executable and libraries.
    // Charge the lifetime physical footprint, including memory compressed
    // before this frame. A sample of the current heap would miss load peaks.
    oa::platform::MemorySample memory{};
    require(
        oa::platform::sample_process_memory(nullptr, &memory) && memory.peak_mapped != 0,
        "peak physical footprint was not reported"
    );
    const uint64_t peak = memory.peak_mapped;
    std::cout << "largest map: peak resident " << resident << " bytes\n"
              << "largest map: budget uses peak physical footprint\n";
#else
    const uint64_t peak = resident;
#endif
    std::cout << std::setprecision(std::numeric_limits<float>::max_digits10);
    std::cout << "largest map: renderer " << settings::renderer_info(asked).word << "\n"
              << "largest map: side " << side << "\n"
              << "largest map: zoom " << whole << "\n"
              << "largest map: peak memory " << peak << " bytes\n"
              << "largest map: floor " << xp_floor_bytes << " bytes\n"
              << "largest map: plots " << plot_bytes << " bytes\n"
              << "largest map: buckets " << bucket_bytes << " bytes\n"
              << "largest map: sight " << sight_bytes << " bytes\n"
              << "largest map: coverage " << coverage_bytes << " bytes\n"
              << "largest map: metal " << metal_bytes << " bytes\n"
              << "largest map: movement " << movement_bytes << " bytes\n"
              << "largest map: attributes " << attribute_bytes << " bytes\n"
              << "largest map: tile index " << index_bytes << " bytes\n"
              << "largest map: map plots " << map_plot_bytes << " bytes\n"
              << "largest map: loader grids " << loader_bytes << " bytes\n"
              << "largest map: altitude " << altitude_bytes << " bytes\n"
              << "largest map: pyramid " << pyramid_bytes << " bytes\n"
              << "largest map: radar " << radar_bytes << " bytes\n"
              << "largest map: mosaic level 1 " << mosaic_level_1 << " bytes\n"
              << "largest map: mosaic level 2 " << mosaic_level_2 << " bytes\n"
              << "largest map: covering " << covering << " bytes\n"
              << "largest map: grids " << played.total() << " bytes, "
              << played.total() - origin.total() << " more than at " << limits::base_map_side
              << " cells\n"
              << "largest map: ceiling " << ceiling << " bytes\n"
              << "largest map: minimap " << minimap_hex << "\n"
              << "largest map: far view " << far_hex << "\n"
              << std::flush;
    require(played.total() >= origin.total(), "the played side's grids are under the baseline");
    require(plot_bytes == played.plots, "plots are not one spatial plot a cell");
    require(map_plot_bytes == played.map_plots, "map plots are not one canonical plot a cell");
    require(
        bucket_bytes == played.buckets &&
            spatial.buckets.size() == static_cast<std::size_t>(spatial.bucket_width) *
                                          static_cast<std::size_t>(spatial.bucket_height),
        "buckets are not one 8-plot block of the side"
    );
    require(sight_bytes == played.sight, "sight is not the two half-side grids");
    require(coverage_bytes == played.coverage, "coverage is not whole half-side grids");
    // The match's two players: the other player's grid and the zero grid,
    // not one for each of the ten player slots.
    require(other_coverages == 2, "coverage holds a grid for a player with no stamp");
    require(metal_bytes == played.metal, "metal is not one terrain cell a cell");
    require(movement_bytes == played.movement, "movement is not whole class grids");
    require(attribute_bytes == played.attributes, "attributes are not one record a cell");
    require(index_bytes == played.tile_index, "the tile index is not one word a tile");
    require(loader_bytes == played.loader, "the prepared map still holds a grid the match read");
    require(altitude_bytes == played.altitude, "altitude cells are not the half-side grid");
    require(marker_mini.x >= 0, "the minimap has no pixel of the far tiles");
    require(field_mini.x >= 0, "the minimap has no pixel of the first tile");
    const auto mini_at = [&](const PlacedPixel& at) {
        return minimap->pixels
            [static_cast<std::size_t>(at.y) * minimap->pitch + static_cast<std::size_t>(at.x)];
    };
    const uint8_t* alpha = display_.context.alpha_table;
    require(alpha != nullptr, "the palette blend table is not loaded");
    const auto blended = [alpha](uint8_t index) {
        constexpr auto row = oa::present::drawing::table_row_bytes;
        const auto pair = alpha[static_cast<std::size_t>(index) * row + index];
        return alpha[static_cast<std::size_t>(pair) * row + pair];
    };
    require(
        mini_at(marker_mini) == blended(marker.index),
        "the far minimap pixel is " + std::to_string(mini_at(marker_mini)) + " at " +
            std::to_string(marker_mini.x) + "," + std::to_string(marker_mini.y)
    );
    require(
        mini_at(field_mini) == blended(0),
        "the near minimap pixel is " + std::to_string(mini_at(field_mini)) + " at " +
            std::to_string(field_mini.x) + "," + std::to_string(field_mini.y)
    );
    require(marker_far.x >= 0, "the far view has no pixel of the far tiles");
    require(field_far.x >= 0, "the far view has no pixel of the first tile");
    const auto cache_at = [&](const PlacedPixel& at) {
        const auto* pixel = match_terrain_cache_.rgb.data() +
                            (static_cast<std::size_t>(at.y) * match_terrain_cache_.width +
                             static_cast<std::size_t>(at.x)) *
                                3U;
        return std::array<uint8_t, 3>{pixel[0], pixel[1], pixel[2]};
    };
    const auto palette_at = [&](uint8_t index) {
        const auto entry = static_cast<std::size_t>(index) * 4U;
        return std::array<uint8_t, 3>{
            match_palette_[entry], match_palette_[entry + 1U], match_palette_[entry + 2U]
        };
    };
    require(
        cache_at(marker_far) == palette_at(marker.index),
        "the far-view pixel at " + std::to_string(marker_far.x) + "," +
            std::to_string(marker_far.y) + " is not the far tile"
    );
    require(
        cache_at(field_far) == palette_at(0),
        "the far-view pixel at " + std::to_string(field_far.x) + "," + std::to_string(field_far.y) +
            " is not the blank tile"
    );
    const bool base_side = side == limits::base_map_side;
    const std::string_view expect_minimap = base_side ? minimap_digest_1280 : minimap_digest_2040;
    const std::string_view expect_far = base_side ? far_view_digest_1280 : far_view_digest_2040;
    require(minimap_hex == expect_minimap, "the minimap digest is " + minimap_hex);
    require(far_hex == expect_far, "the far-view digest is " + far_hex);
    // The sanitizer's shadow memory raises the resident peak, so a
    // sanitizer build reports the peak and asserts no ceiling.
    if (address_sanitizer_build()) {
        std::cout << "largest map: ceiling not asserted under the sanitizer\n" << std::flush;
        return;
    }
    require(ceiling != 0, "the renderer has no ceiling");
    require(
        peak < ceiling,
        "peak memory " + std::to_string(peak) + " bytes passed the ceiling " +
            std::to_string(ceiling)
    );
#ifndef SDL_PLATFORM_MACOS
    // The 256 MiB target is for small machines. Both 2D renderers exceed
    // it on macOS even on an idle machine.
    if (asked != settings::Renderer::full_3d && !base_side)
        require(peak < xp_floor_bytes, "peak memory passed the 256 MiB floor");
#endif
}

} // namespace oa::app
