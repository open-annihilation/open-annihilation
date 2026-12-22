// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's ground: its textured sections, uploaded all at once or as the
// camera draws them, and the height and feature at a map pixel.

#include "match_setup.hpp"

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
            }
    };
}

/// One graphic section of a ground picture, in section coordinates.
struct SectionKey {
    uint32_t name{};
    uint16_t row{};
    uint16_t column{};

    friend bool operator==(SectionKey left, SectionKey right) {
        return left.name == right.name && left.row == right.row && left.column == right.column;
    }

    friend bool operator<(SectionKey left, SectionKey right) {
        if (left.name != right.name)
            return left.name < right.name;
        if (left.row != right.row)
            return left.row < right.row;
        return left.column < right.column;
    }
};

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
    auto& active = match(owner);
    // The tile field of a terrain texel is a zero-based 16-bit index.
    constexpr std::size_t section_capacity = std::size_t{1} << 16;
    constexpr oa_ref32 section_base = 1;
    constexpr int squares_per_section = static_cast<int>(
        present::terrain::section_pixels / present::terrain_cache::graphic_unit_pixels
    );
    static_assert(squares_per_section == 8);
    static_assert(present::terrain_cache::graphic_units_per_section == 64);
    const auto cap = present::terrain_cache::slots_for(std::numeric_limits<uint32_t>::max());
    const bool whole_map = present::terrain_cache::whole_map_upload_for_test();
    std::vector<SectionKey> keys;
    keys.reserve(cells.size());
    for (const auto& cell : cells) {
        keys.push_back(
            {cell.texture_name,
             static_cast<uint16_t>(cell.row / squares_per_section),
             static_cast<uint16_t>(cell.column / squares_per_section)}
        );
    }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    const auto asked =
        static_cast<uint64_t>(keys.size()) * present::terrain_cache::graphic_units_per_section;
    active.ground_unit_budget = cap;
    if (whole_map || asked <= cap) {
        active.sections.resize(section_capacity);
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
        active.ground_on_demand = false;
        active.ground_units_live = static_cast<uint32_t>(active.sections.size()) *
                                   present::terrain_cache::graphic_units_per_section;
        if (whole_map)
            active.ground_unit_budget = active.ground_units_live;
        return;
    }
    if (keys.size() > section_capacity)
        records::not_implemented("terrain sections");
    const char* kingdom = scenario::mission_files::map_get_mission_name(active.selected);
    if (!kingdom)
        records::not_implemented("kingdom palette");
    const auto colours_file =
        active.catalogue.files->read_if_present(std::string("palettes/") + kingdom + ".pcx");
    if (!colours_file)
        records::not_implemented("kingdom palette");
    const auto colours = present::terrain::ground_palette(colours_file->bytes);
    if (!colours)
        records::not_implemented("kingdom palette");
    active.indexed_ground = *colours;
    active.sections.resize(keys.size());
    active.section_used.assign(keys.size(), 0);
    for (std::size_t i = 0; i < keys.size(); ++i) {
        active.sections[i] = {
            keys[i].name,
            keys[i].row,
            keys[i].column,
            static_cast<uint16_t>(present::terrain::section_pixels),
            static_cast<uint16_t>(present::terrain::section_pixels),
            0
        };
    }
    tiles.sections = section_base;
    tiles.count = static_cast<int32_t>(keys.size());
    const auto placed = std::span<const KingdomsTerrainTile>(active.sections.data(), keys.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto texel = present::terrain::terrain_texel(placed, cells[i]);
        if (texel.tile >= placed.size() || placed[texel.tile].texture_name != cells[i].texture_name)
            records::not_implemented("terrain section");
        texels[i] = texel;
    }
    active.ground_on_demand = true;
    active.ground_units_live = 0;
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

void retain_ground_section(void* owner, KingdomsTerrainTile& tile) {
    auto& active = match(owner);
    if (!active.ground_on_demand || tile.texture != 0)
        return;
    if (!active.software || !active.indexed_ground)
        records::not_implemented("ground section");
    constexpr auto unit = present::terrain_cache::graphic_units_per_section;
    if (active.ground_unit_budget < unit)
        records::not_implemented("ground cache");
    while (active.ground_units_live + unit > active.ground_unit_budget) {
        uint32_t oldest = UINT32_MAX;
        std::size_t which = active.sections.size();
        for (std::size_t i = 0; i < active.sections.size(); ++i) {
            if (active.sections[i].texture == 0)
                continue;
            // A handle pinned for this desktop pass is already in the draw, or
            // about to be copied into it. Releasing it would leave that pass blank.
            if (active.ground_pin != 0 && active.section_used[i] >= active.ground_pin)
                continue;
            if (active.section_used[i] < oldest) {
                oldest = active.section_used[i];
                which = i;
            }
        }
        if (which == active.sections.size())
            return;
        active.software->backend.release_surface(active.sections[which].texture);
        active.sections[which].texture = 0;
        active.section_used[which] = 0;
        active.ground_units_live -= unit;
        ++active.ground_evictions;
    }
    const auto handle = present::terrain::upload_ground_section(
        *active.catalogue.files,
        tile.texture_name,
        *active.indexed_ground,
        tile.section_row,
        tile.section_column,
        active.ground_sheets,
        active.held_sheet,
        active.terrain_hooks.pictures,
        active.radar_images.setup().draw,
        ground_texture_hooks(active),
        active.terrain.tile_set.palette
    );
    if (!handle)
        records::not_implemented("ground section");
    tile.texture = handle;
    ++active.ground_uploads;
    const auto index = static_cast<std::size_t>(&tile - active.sections.data());
    if (index >= active.section_used.size())
        records::not_implemented("ground section");
    active.section_used[index] = active.section_clock++;
    active.ground_units_live += unit;
}

void retain_visible_ground(void* owner) {
    if (!owner)
        return;
    auto& active = match(owner);
    if (!active.ground_on_demand)
        return;
    if (active.ground_pin == 0)
        active.ground_pin = active.section_clock;
    const auto& game = active.game;
    const int32_t column0 = ground_cell(game.view_x);
    const int32_t column1 = ground_cell(ground_view_pixels(game.map_x) - 1 + game.view_x);
    const int32_t row0 = ground_cell(game.view_y);
    const int32_t row1 = ground_cell(ground_view_pixels(game.map_y) - 1 + game.view_y);
    constexpr int32_t row_half = 2;
    constexpr int32_t past_last = 1;
    for (int32_t row = row0; row < row1 + past_last; ++row) {
        const int32_t base = game.map_tiles_x * row / row_half + column0;
        for (int32_t column = column0; column < column1 + past_last; ++column) {
            const int32_t index = base + (column - column0);
            if (index < 0 || static_cast<std::size_t>(index) >= active.terrain.texels.size())
                records::not_implemented("texel");
            const auto tile = active.terrain.texels[static_cast<std::size_t>(index)].tile;
            if (static_cast<std::size_t>(tile) >= active.sections.size())
                records::not_implemented("tile");
            retain_ground_section(owner, active.sections[tile]);
        }
    }
}

} // namespace oa::kingdoms::app
