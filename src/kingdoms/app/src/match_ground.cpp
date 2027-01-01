// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's ground: its textured sections, uploaded all at once or as the
// camera draws them, the terrain source over them, and the height and feature
// at a map pixel.

#include "match_setup.hpp"

#include "match_radar.hpp"
#include "terrain.hpp"

#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>

namespace oa::kingdoms::app {

namespace {

/// Device operations that upload one indexed ground section.
present::terrain::TerrainHooks ground_texture_hooks(Setup& state) {
    return {
        .context = &state,
        .state =
            [](void* context, oa_ref32 device, int32_t selector, int32_t value) {
                software_render_property(
                    display_backend(*static_cast<Setup*>(context), device).record, selector, value
                );
            },
        .upload =
            [](void* context,
               oa_ref32 device,
               int32_t format,
               int32_t width,
               int32_t height,
               std::span<const uint8_t> indices,
               uint32_t flags,
               oa_ref32 palette) {
                auto& owner = *static_cast<Setup*>(context);
                auto& backend = display_backend(owner, device);
                const auto& access = backend.hooks.pixels;
                if (!palette || palette != owner.terrain.tile_set.palette || !owner.ground.set.ramp)
                    records::not_implemented("ground texture palette");
                const auto source = access.refer(access.context, indices.data());
                const auto colours = access.refer(access.context, owner.ground.set.ramp);
                return backend.track_create(
                    format, width, height, source, static_cast<int32_t>(flags), colours
                );
            },
        .parts = load_parts()
    };
}

/// Same window map_draw_terrain walks: one extra cell past the view edge.
int32_t ground_cell(int32_t value) noexcept {
    constexpr int32_t mask = 31;
    constexpr int32_t shift = 5;
    return (value + (value >> 31 & mask)) >> shift;
}

int32_t ground_view_pixels(float value) noexcept {
    int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

/// Names the picture that is read last when each is read at its first square.
std::optional<uint32_t> last_picture(std::span<const KingdomsGraphicCell> cells) {
    std::unordered_set<uint32_t> read;
    std::optional<uint32_t> last;
    for (const auto& cell : cells)
        if (read.insert(cell.texture_name).second)
            last = cell.texture_name;
    return last;
}

} // namespace

namespace match_calls {

void load_sections(
    void* owner,
    const KingdomsTerrainLoad& load,
    std::span<const KingdomsGraphicCell> cells,
    std::span<const formats::tnt::TileAttr>,
    KingdomsTerrainTileSet& tiles,
    std::span<KingdomsTerrainTexel> texels
) {
    namespace cache = present::terrain_cache;
    auto& active = match(owner);
    // The tile field of a terrain texel is a zero-based 16-bit index.
    constexpr std::size_t section_capacity = std::size_t{1} << 16;
    constexpr oa_ref32 section_base = 1;
    // The castle check plays the smallest machine, or one with room for any map.
    constexpr uint64_t smallest_machine = uint64_t{256} << 20;
    const auto budget = active.castle_whole ? std::numeric_limits<uint64_t>::max()
                        : active.castle_check
                            ? oa::present::gpu_world::terrain_budget(smallest_machine)
                            : cache::machine_terrain_budget();
    cache::SectionHooks textures{};
    textures.context = &active;
    textures.load = [](void* context, const KingdomsTerrainTile& section) {
        auto& setup = *static_cast<Setup*>(context);
        if (!setup.software || !setup.indexed_ground)
            records::not_implemented("ground section");
        return present::terrain::upload_ground_section(
            *setup.catalogue.files,
            section,
            *setup.indexed_ground,
            setup.held_sheet,
            setup.radar_images.setup().draw,
            ground_texture_hooks(setup),
            setup.terrain.tile_set.palette
        );
    };
    textures.release = [](void* context, oa_ref32 texture) {
        static_cast<Setup*>(context)->software->backend.release_surface(texture);
    };
    active.last_ground_picture = last_picture(cells);
    active.sections = present::terrain::place_sections(cells, texels);
    if (active.sections.size() * cache::section_bytes > budget) {
        const char* kingdom = scenario::mission_files::map_get_mission_name(active.selected);
        const auto file = kingdom ? active.catalogue.files->read_if_present(
                                        std::string("palettes/") + kingdom + ".pcx"
                                    )
                                  : std::nullopt;
        if (file)
            active.indexed_ground = present::terrain::ground_palette(file->bytes);
        if (!active.indexed_ground)
            records::not_implemented("kingdom palette");
        tiles.sections = section_base;
        tiles.count = static_cast<int32_t>(active.sections.size());
    } else {
        std::ranges::fill(texels, KingdomsTerrainTexel{});
        active.sections.assign(section_capacity, {});
        present::core::ImageBuffers pictures;
        present::terrain::render_load_terrain_section(
            active.game,
            load,
            active.selected,
            {cells, tiles, active.sections, section_base, texels},
            *active.catalogue.files,
            pictures,
            active.terrain_hooks.pictures,
            active.radar_images.setup().draw,
            ground_texture_hooks(active)
        );
        active.sections.resize(static_cast<std::size_t>(tiles.count));
    }
    active.ground_cache.open(active.sections, budget, textures);
}

void bind_terrain_picture(Setup& state) {
    auto& ground = state.profile.terrain;
    ground.squares = state.terrain.texels;
    ground.columns = state.game.map_tiles_x / 2;
    ground.rows = state.game.map_tiles_y / 2;
    ground.sections = static_cast<uint32_t>(state.sections.size());
    ground.context = &state;
    ground.section = [](void* context, uint32_t section) -> const uint8_t* {
        auto& active = *static_cast<Setup*>(context);
        if (!active.software)
            records::not_implemented("ground section");
        const auto handle = active.ground_cache.borrow(section);
        if (!handle)
            return nullptr;
        const auto& access = active.software->backend.hooks.pixels;
        return access.resolve(access.context, active.software->texture(handle).indices);
    };
    ground.heights = state.plots.empty() ? nullptr : &state.plots.front().height;
    ground.height_stride = sizeof(sim::map::MapPlot);
    ground.revision = oa::present::scene::new_terrain_revision();
    ground.name = present::scene::map_archive_name(state.selected.strings[1]);
    bind_terrain_light(state);
    state.profile.rules.terrain = &state.profile.terrain_source;
}

void bind_terrain_light(Setup& state) {
    auto& ground = state.profile.terrain;
    if (state.picture)
        ground.light = installed_sun(state.picture->graphics, state.selected.strings[1]);
    present::scene::bind_terrain_source(state.profile.terrain_source, ground);
}

int battle_height(const Setup& state, MapPixel pixel) {
    if (pixel.x < 0 || pixel.z < 0)
        return 0;
    const auto* cell =
        sim::map::map_plot_cell(state.game, state.env.plots, pixel.x >> 4, pixel.z >> 4);
    if (cell == nullptr)
        return 0;
    return cell->height;
}

uint16_t battle_feature(const Setup& state, present::live::Cell cell) {
    const auto* plot = sim::map::map_plot_cell(state.game, state.env.plots, cell.x, cell.z);
    if (plot == nullptr)
        return sim::map::feature_none;
    return sim::map::feature_index(state.game, *plot);
}

} // namespace match_calls

void retain_visible_ground(void* owner) {
    if (!owner)
        return;
    auto& active = match(owner);
    const auto* source = active.profile.rules.terrain;
    if (!source)
        records::not_implemented("terrain source");
    const auto& game = active.game;
    const int32_t column0 = ground_cell(game.view_x);
    const int32_t column1 = ground_cell(ground_view_pixels(game.map_x) - 1 + game.view_x);
    const int32_t row0 = ground_cell(game.view_y);
    const int32_t row1 = ground_cell(ground_view_pixels(game.map_y) - 1 + game.view_y);
    for (int32_t row = row0; row <= row1; ++row)
        for (int32_t column = column0; column <= column1; ++column)
            // The map's walk names squares by their place in the list, so one
            // past the right edge is the next row's first.
            active.ground_cache.keep(
                source
                    ->cell(
                        source->context, column % source->cells_x, row + column / source->cells_x
                    )
                    .picture
            );
}

} // namespace oa::kingdoms::app
