// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_sea.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

namespace oa::kingdoms::app {

namespace {

constexpr uint32_t ring_ticks = 60;
constexpr uint32_t ring_capacity = 128;
constexpr float deck_above_sea = 64;
constexpr float surface_band = 4;
constexpr float map_unit = 65536.0F;
constexpr float cell_pixels = 16;

/// Tells whether a map pixel lies on water: the height cell under it is
/// below the sea.
bool sea_covers(const formats::tnt::Map* map, float x, float z) noexcept {
    if (map == nullptr || map->sea_level == 0 || !(x >= 0) || !(z >= 0))
        return false;
    const auto column = static_cast<uint32_t>(x / cell_pixels);
    const auto row = static_cast<uint32_t>(z / cell_pixels);
    if (column >= map->attribute_width || row >= map->attribute_height)
        return false;
    const auto index = static_cast<std::size_t>(row) * map->attribute_width + column;
    if (index < map->attributes.size())
        return map->attributes[index].height < map->sea_level;
    if (map->kingdoms && index < map->kingdoms->heights.size())
        return map->kingdoms->heights[index] < map->sea_level;
    return false;
}

/// Drops rings older than they are drawn, and keeps a new one with a nearby
/// ring of the same kind that began within a few ticks.
void remember_sea_stir(
    std::vector<oa::app::LiveStir>& stirs, uint32_t now, const oa::app::LiveStir& stir
) {
    std::erase_if(stirs, [&](const oa::app::LiveStir& kept) {
        return kept.birth > now || now - kept.birth >= ring_ticks;
    });
    for (auto& prior : stirs) {
        const float dx = prior.x - stir.x;
        const float dz = prior.z - stir.z;
        if (prior.kind == stir.kind && stir.birth >= prior.birth && stir.birth - prior.birth <= 3 &&
            dx * dx + dz * dz <= 144) {
            prior.strength = std::min(1.0F, prior.strength + stir.strength * 0.25F);
            return;
        }
    }
    if (stirs.size() == ring_capacity)
        stirs.erase(stirs.begin());
    stirs.push_back(stir);
}

/// Copies the Kingdoms height grid onto the map's cells, once.
void copy_sea_heights(formats::tnt::Map& map) {
    if (!map.attributes.empty() || !map.kingdoms || map.attribute_width == 0 ||
        map.attribute_height == 0)
        return;
    const auto cells = static_cast<std::size_t>(map.attribute_width) * map.attribute_height;
    if (map.kingdoms->heights.size() != cells)
        return;
    map.attributes.resize(cells);
    for (std::size_t index = 0; index < cells; ++index)
        map.attributes[index].height = map.kingdoms->heights[index];
}

} // namespace

bool lay_sea_ground(formats::tnt::Map& map, const oa::present::scene::TerrainSource& ground) {
    copy_sea_heights(map);
    const auto cells = static_cast<std::size_t>(map.attribute_width) * map.attribute_height;
    if (map.attribute_width == 0 || map.attribute_height == 0 || map.attributes.size() < cells)
        return false;
    if (map.tile_count != 0)
        return true;
    namespace layout = formats::tnt::layout;
    const auto edge = static_cast<uint32_t>(layout::tile_edge_pixels);
    const auto squares = static_cast<std::size_t>(map.tile_width) * map.tile_height;
    if (map.tile_width == 0 || map.tile_height == 0 || squares / map.tile_width != map.tile_height)
        return false;
    if (ground.cells_x != static_cast<int32_t>(map.tile_width) ||
        ground.cells_y != static_cast<int32_t>(map.tile_height) || ground.cell == nullptr ||
        ground.indices == nullptr || ground.picture_side < static_cast<int32_t>(edge))
        return false;
    const auto side = static_cast<uint32_t>(ground.picture_side);
    // Built aside and published together, so a missing picture leaves the
    // map without tiles and the next picture tries again.
    std::vector<uint8_t> tiles;
    std::vector<uint16_t> indices(squares);
    std::unordered_map<uint64_t, uint32_t> known;
    std::unordered_map<uint32_t, std::vector<uint8_t>> pictures;
    bool read_any = false;
    const auto region = [](uint32_t picture, uint32_t across, uint32_t down) {
        return (static_cast<uint64_t>(picture) << 32) | (static_cast<uint64_t>(across) << 16) |
               down;
    };
    // One blank tile stands for a square whose picture is not there. It is
    // made only when a square needs it. A ground that yields no picture at
    // all is left unpublished, and tried again.
    const auto blank_tile = [&]() -> uint32_t {
        const auto key = region(ground.pictures, 0, 0);
        const auto found = known.find(key);
        if (found != known.end())
            return found->second;
        const auto index = static_cast<uint32_t>(tiles.size() / layout::tile_bytes);
        tiles.resize(tiles.size() + layout::tile_bytes, 0);
        known.emplace(key, index);
        return index;
    };
    for (uint32_t row = 0; row < map.tile_height; ++row) {
        for (uint32_t column = 0; column < map.tile_width; ++column) {
            const auto place = static_cast<std::size_t>(row) * map.tile_width + column;
            const auto cell = ground.cell(
                ground.context, static_cast<int32_t>(column), static_cast<int32_t>(row)
            );
            const auto across = cell.u / edge;
            const auto down = cell.v / edge;
            const bool held = cell.picture < ground.pictures && (across + 1) * edge <= side &&
                              (down + 1) * edge <= side;
            if (!held) {
                indices[place] = static_cast<uint16_t>(blank_tile());
                continue;
            }
            const auto key = region(cell.picture, across, down);
            const auto found = known.find(key);
            if (found != known.end()) {
                indices[place] = static_cast<uint16_t>(found->second);
                read_any = true;
                continue;
            }
            // A square past the last tile a map can number is left blank: the
            // water there keeps its picture and does not ripple. The last
            // number is kept for the blank tile.
            if (tiles.size() / layout::tile_bytes >= 65535) {
                indices[place] = static_cast<uint16_t>(blank_tile());
                continue;
            }
            auto& picture = pictures[cell.picture];
            if (picture.size() != static_cast<std::size_t>(side) * side) {
                const auto* bytes = ground.indices(ground.context, cell.picture);
                if (bytes == nullptr) {
                    indices[place] = static_cast<uint16_t>(blank_tile());
                    continue;
                }
                picture.assign(bytes, bytes + static_cast<std::size_t>(side) * side);
            }
            const auto index = static_cast<uint32_t>(tiles.size() / layout::tile_bytes);
            const auto at = tiles.size();
            tiles.resize(at + layout::tile_bytes);
            for (uint32_t line = 0; line < edge; ++line) {
                const auto from = (static_cast<std::size_t>(down) * edge + line) * side +
                                  static_cast<std::size_t>(across) * edge;
                std::copy_n(
                    picture.begin() + static_cast<std::ptrdiff_t>(from),
                    edge,
                    tiles.begin() +
                        static_cast<std::ptrdiff_t>(at + static_cast<std::size_t>(line) * edge)
                );
            }
            known.emplace(key, index);
            indices[place] = static_cast<uint16_t>(index);
            read_any = true;
        }
    }
    if (!read_any)
        return false;
    map.tile_palette_indices = std::move(tiles);
    map.tile_indices = std::move(indices);
    map.tile_count = static_cast<uint32_t>(map.tile_palette_indices.size() / layout::tile_bytes);
    return map.tile_count != 0;
}

void freshen_sea_stirs(std::vector<oa::app::LiveStir>& stirs, uint32_t now) {
    std::erase_if(stirs, [&](const oa::app::LiveStir& kept) {
        return kept.birth > now || now - kept.birth >= ring_ticks;
    });
}

void note_sea_shot(
    std::vector<oa::app::LiveStir>& stirs,
    const formats::tnt::Map* map,
    uint32_t now,
    bool lava,
    bool swallows,
    int32_t x,
    int32_t y,
    int32_t z,
    uint8_t kind
) {
    if (lava || swallows)
        return;
    const float across = static_cast<float>(x) / map_unit;
    const float height = static_cast<float>(y) / map_unit;
    const float down = static_cast<float>(z) / map_unit;
    if (!sea_covers(map, across, down))
        return;
    const float sea = static_cast<float>(map->sea_level);
    float strength = 0;
    if (kind == 0 || kind == 1) {
        if (height < sea || height > sea + deck_above_sea)
            return;
        strength = kind == 0 ? 0.45F : 1.0F;
    } else if (std::abs(height - sea) > surface_band) {
        return;
    } else {
        strength = 1;
    }
    oa::app::LiveStir stir;
    stir.x = across;
    stir.z = down;
    stir.birth = now;
    stir.strength = strength;
    stir.kind = kind;
    remember_sea_stir(stirs, now, stir);
}

} // namespace oa::kingdoms::app
