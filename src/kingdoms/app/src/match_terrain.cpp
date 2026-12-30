// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_terrain.hpp"

#include "oa/base/rand15.hpp"
#include "oa/data/limits.hpp"
#include "oa/kingdoms/netgame/records/map_tiles.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"
#include "oa/kingdoms/sim/scenario/mission_units.hpp"
#include "oa/sim/occupancy_shared/terrain.hpp"
#include "oa/sim/sight/heights.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <memory>
#include <optional>

namespace oa::kingdoms::app {
namespace {
namespace tnt = oa::formats::tnt;
namespace grid = oa::sim::occupancy_shared;
namespace drawing = present::core;
using sim::features::not_implemented;
using sim::map::MapPlot;
using sim::scenario::mission_state::Mission;

constexpr oa_ref32 first_slot = 1;
constexpr int32_t cell_size = static_cast<int32_t>(tnt::layout::attribute_cell_pixels);
constexpr int32_t tile_size = static_cast<int32_t>(tnt::layout::tile_edge_pixels);
constexpr uint8_t complete = 100;
constexpr uint8_t almost_complete = 95;

/// Combines the three graphic grids and the two data grids for their respective readers.
KingdomsTerrainLoad join_grids(
    const tnt::Map& file, std::vector<KingdomsGraphicCell>& tiles, std::vector<tnt::TileAttr>& cells
) {
    const auto& map = *file.kingdoms;
    KingdomsTerrainLoad load{};
    load.version = static_cast<uint32_t>(file.version);
    load.width = static_cast<int32_t>(map.width);
    load.height = static_cast<int32_t>(map.height);
    load.sea_level = map.sea_level;
    load.feature_count = static_cast<int32_t>(file.features.size());
    load.feature_names = first_slot;
    load.feature_index_limit = tnt::value::kingdoms_feature_index_limit;
    load.minimap = map.minimap ? first_slot : 0;
    load.full_screen_radar = map.full_screen_radar ? first_slot : 0;
    tiles = present::terrain::graphic_cells(map);
    load.graphic_cells = first_slot;
    cells.resize(map.heights.size());
    for (std::size_t i = 0; i < cells.size(); ++i)
        cells[i] = {map.heights[i], map.feature_cells[i], 0};
    load.attributes = first_slot;
    load.owns_attributes = 1;
    return load;
}

/// Sets the weather and the coordinate bit counts for the map's 16-pixel cells.
void set_map_size(KingdomsGame& game, const Mission& mission, const KingdomsTerrainLoad& load) {
    constexpr int32_t gravity = 0x1fdb;
    constexpr float default_tide = 0.5F;
    game.min_wind = mission.min_wind;
    game.max_wind = mission.max_wind;
    game.gravity = gravity;
    game.tidal_strength = mission.tidal_strength < 0 ? default_tide : mission.tidal_strength;
    game.sea_level = static_cast<uint8_t>(load.sea_level);
    game.map_tiles_x = load.width;
    game.map_tiles_y = load.height;
    game.map_bits_x = netgame::records::map_coordinate_bits(load.width);
    game.map_bits_y = netgame::records::map_coordinate_bits(load.height);
    game.map_pixels_x = load.width * cell_size;
    game.map_pixels_y = load.height * cell_size;
}

/// Copies a raw map picture into a plane owned by the picture store.
oa_ref32 load_picture(
    const std::optional<tnt::Minimap>& image, const char* name, const TerrainLoadHooks& hooks
) {
    if (!image)
        return 0;
    if (!hooks.allocate_picture)
        not_implemented("render_alloc_picture_plane");
    const auto plane = hooks.allocate_picture(hooks.context, name, image->width, image->height);
    const auto& access = hooks.pictures;
    if (!plane.picture || !plane.slot || !access.refer || !access.resolve)
        not_implemented("map picture storage");
    plane.picture->key = 0;
    drawing::Picture source{};
    source.width = static_cast<uint16_t>(image->width);
    source.height = static_cast<uint16_t>(image->height);
    source.data = access.refer(access.context, image->palette_indices.data());
    drawing::PictureSurface target{};
    drawing::surface_from_sprite(target, *plane.picture, access);
    drawing::render_blit_frame_tree(target, source, 0, 0, 0, access, {}, {});
    return plane.slot;
}

/// Clears the unit slots, feature word and all but the retained mark.
void prepare_plots(std::span<MapPlot> plots) {
    constexpr uint16_t retained_mark = 0x4000;
    for (auto& plot : plots) {
        plot.marks &= retained_mark;
        plot.ground_unit = 0;
        plot.air_unit = 0;
        plot.feature = sim::map::feature_none;
    }
}

/// Sets all heights and roads before placing the ordinary features.
void populate_plots(
    std::span<const tnt::TileAttr> cells,
    sim::features::FeatureObjects& objects,
    uint32_t& random_state
) {
    constexpr uint8_t metal = 10;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        auto& plot = objects.plots[i];
        plot.height = cells[i].height;
        plot.metal = metal;
        const auto index = cells[i].feature;
        if (index == tnt::value::kingdoms_non_feature_marker)
            sim::features::net_place_map_object(objects, &plot, index, nullptr, nullptr, metal);
        else if (index == tnt::value::kingdoms_road_marker)
            plot.marks |= sim::map::plot_mark_road;
    }
    if (objects.game.mission_script)
        return;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto index = cells[i].feature;
        if (index >= tnt::value::kingdoms_feature_index_limit ||
            index >= objects.game.feature_def_count)
            continue;
        sim::core::battle::AxisAngles angles{};
        const bool random =
            (objects.definitions[index].flags & OA_KINGDOMS_FEATURE_RANDOM_ORIENTATION) != 0;
        if (random)
            angles.xz = static_cast<int16_t>(oa::base::rand15::rand15_step(&random_state) * 2);
        sim::features::net_place_map_object(
            objects, &objects.plots[i], index, nullptr, random ? &angles : nullptr, metal
        );
    }
}

/// Allocates the spatial buckets and builds both the world and projected height grids.
void build_grids(KingdomsGame& game, MatchTerrain& output) {
    constexpr uint32_t fixed_shift = 16;
    constexpr uint32_t outside_edges = 0x1f;
    const auto padded = [](uint32_t count) {
        constexpr uint32_t alignment = 8;
        return (count + alignment - 1) & ~(alignment - 1);
    };
    const auto width = static_cast<uint32_t>(game.map_tiles_x);
    const auto height = static_cast<uint32_t>(game.map_tiles_y);
    const std::span<const MapPlot> plots = output.plots;
    grid::plot_extrema(plots, std::span{output.plots}, width, height, grid::Boundary::preserve);
    output.outside = {};
    output.outside.edges = outside_edges;
    game.map_fixed_x =
        static_cast<int32_t>(static_cast<uint32_t>(game.map_pixels_x) << fixed_shift);
    game.map_fixed_y =
        static_cast<int32_t>(static_cast<uint32_t>(game.map_pixels_y) << fixed_shift);
    const auto columns = grid::bucket_span(width);
    const auto rows = grid::bucket_span(height);
    game.unit_grid_x = static_cast<int32_t>(columns);
    game.unit_grid_y = static_cast<int32_t>(rows);
    game.unit_grid_count = padded(columns * rows);
    output.buckets.assign(game.unit_grid_count, {});
    game.unit_grid = first_slot;
    game.altitude_limit = static_cast<int32_t>(output.buckets.size() * sizeof(sim::map::GridCell));
    grid::fill_buckets(
        std::span{output.buckets}, columns, rows, plots, width, height, game.sea_level
    );
    game.height_columns = game.map_tiles_x / 2;
    game.height_rows = game.map_tiles_y / 2;
    game.height_count = padded(static_cast<uint32_t>(game.height_columns * game.height_rows));
    output.heights.resize(game.height_count);
    game.height_bytes = first_slot;
    oa::sim::sight::project_heights(
        std::span{output.heights},
        game.map_tiles_x,
        game.map_tiles_y,
        game.sea_level,
        [plots](std::size_t i) { return plots[i].height; }
    );
}

/// Bars empty and continuation plots outside the playable image, and those touched by lava.
void mark_edges(KingdomsGame& game, std::span<MapPlot> plots, bool lava) {
    constexpr int32_t bottom_margin = 128;
    constexpr int32_t right_margin = 2;
    game.screen_div_x = game.map_pixels_x - right_margin * cell_size;
    game.screen_div_y = game.map_pixels_y - bottom_margin;
    const auto mark = [](MapPlot& plot) {
        constexpr uint16_t blocked = 0xfffd;
        if (plot.feature == sim::map::feature_none ||
            plot.feature == sim::map::feature_continuation)
            plot.feature = blocked;
    };
    const auto at = [&](int32_t x, int32_t z) -> MapPlot& {
        const auto* plot = sim::map::map_plot_cell(game, plots, x, z);
        return plots[static_cast<std::size_t>(plot - plots.data())];
    };
    const auto projected = [&](int32_t x, int32_t z) {
        return z * cell_size - at(x, z).height / 2;
    };
    for (int32_t z = 0; z < game.map_tiles_y; ++z) {
        mark(at(game.map_tiles_x - right_margin, z));
        mark(at(game.map_tiles_x - 1, z));
    }
    for (int32_t x = 0; x < game.map_tiles_x; ++x)
        for (int32_t z = 0; z < game.map_tiles_y && projected(x, z) < 0; ++z)
            mark(at(x, z));
    for (int32_t x = 0; x < game.map_tiles_x; ++x)
        for (int32_t z = game.map_tiles_y - 1; z > 0 && projected(x, z) > game.screen_div_y; --z)
            mark(at(x, z - 1));
    if (lava)
        for (auto& plot : plots)
            if (plot.low_height <= game.sea_level)
                mark(plot);
}

} // namespace

void set_sort_storage(KingdomsGame& game, MatchTerrain& output, int32_t width, int32_t height) {
    constexpr int32_t extra_columns = 24;
    constexpr int32_t extra_rows = 64;
    game.view_columns = width / cell_size;
    game.view_rows = height / cell_size;
    game.view_tile_columns = width / tile_size;
    game.view_tile_rows = height / tile_size;
    game.sort_columns = game.view_columns + extra_columns;
    game.sort_rows = game.view_rows + extra_rows;
    const auto rows = static_cast<std::size_t>(game.sort_rows);
    output.sort_units.assign(rows * static_cast<std::size_t>(game.sort_columns), 0);
    output.sort_indices.assign(rows, 0);
    output.sort_counts.assign(rows, 0);
    game.sort_unit_list = first_slot;
    game.sort_indices = first_slot;
    game.sort_line_count = first_slot;
}

/// Draws a phase and then a rate for each wave after the terrain is ready.
void initialize_terrain_waves(MatchTerrain& output, uint32_t& random_state) {
    constexpr int32_t phase_steps = 10000;
    constexpr int32_t rate_steps = 5000;
    constexpr double phase_scale = 0.0006283185307179581;
    constexpr double rate_scale = 0.0001;
    constexpr double minimum_rate = 0.75;
    const auto draw = [&](int32_t limit) {
        return oa::base::rand15::rand15_step(&random_state) * limit /
               (oa::base::rand15::kRand15Max + 1);
    };
    for (std::size_t i = 0; i < terrain_wave_count; ++i) {
        output.wave_phases[i] = static_cast<float>(draw(phase_steps) * phase_scale);
        output.wave_rates[i] = static_cast<float>(draw(rate_steps) * rate_scale + minimum_rate);
    }
}

bool load_match_terrain(
    const Mission& mission,
    std::span<const sim::features::MissionFeature> rows,
    MapFeatures& features,
    sim::visibility::SightQueue& pending,
    uint32_t& random_state,
    MatchTerrain& output,
    const TerrainLoadHooks& hooks,
    const oa::data::limits::MapSide* map_side
) {
    constexpr int32_t terrain_path = 1;
    constexpr uint8_t begin = 1, plots_ready = 20, definitions_ready = 40, features_ready = 90;
    // Rounding a 16.16 extent up to a bucket must stay within a signed word.
    constexpr uint32_t largest_axis = 2040;
    constexpr int32_t largest_view = std::numeric_limits<uint16_t>::max();
    auto& table = features.table;
    auto& objects = features.objects;
    auto& game = objects.game;
    const float x = game.map_x;
    const float y = game.map_y;
    const auto width = std::bit_cast<int32_t>(x), height = std::bit_cast<int32_t>(y);
    if (&table.game != &game || width < 0 || height < 0 || width > largest_view ||
        height > largest_view || (!game.mission_script && mission.feature_count > rows.size()))
        return false;
    objects.site_count = 0;
    game.map_load_percent = begin;
    const char* path = sim::scenario::mission_units::sim_mission_string(mission, terrain_path);
    if (!path)
        return false;
    if (!hooks.read || !hooks.release)
        not_implemented("read terrain file");
    const auto bytes = hooks.read(hooks.context, path);
    if (bytes.empty())
        return false;
    game.map_load_percent = almost_complete;
    auto file =
        tnt::parse(bytes, tnt::Accepted::kingdoms, oa::data::limits::played_map_side(map_side));
    if (!file.ok() && file.error->code == tnt::ErrorCode::dimension_limit) {
        if (hooks.missing_service != nullptr)
            *hooks.missing_service = oa::data::limits::oversized_map_sentence;
        hooks.release(hooks.context, bytes);
        return false;
    }
    if (!file.ok() || file.map->attribute_width < 2 || file.map->attribute_height < 2 ||
        file.map->attribute_width > largest_axis || file.map->attribute_height > largest_axis) {
        hooks.release(hooks.context, bytes);
        return false;
    }
    std::vector<KingdomsGraphicCell> tiles;
    std::vector<tnt::TileAttr> cells;
    const auto load = join_grids(*file.map, tiles, cells);
    set_map_size(game, mission, load);
    output.texels.resize(tiles.size());
    game.terrain_texels = first_slot;
    output.tile_set = {};
    game.terrain_tile_set = first_slot;
    if (!hooks.palette)
        not_implemented("terrain palette");
    output.tile_set.palette =
        hooks.palette(hooks.context, sim::scenario::mission_files::map_get_mission_name(mission));
    if (!hooks.grey)
        not_implemented("terrain grey palette");
    output.tile_set.grey =
        hooks.grey(hooks.context, sim::scenario::mission_files::map_get_mission_name(mission));
    if (hooks.missing_service && (!output.tile_set.palette || !output.tile_set.grey)) {
        *hooks.missing_service = !output.tile_set.palette ? "terrain_palette" : "terrain_grey";
        hooks.release(hooks.context, bytes);
        return false;
    }
    game.map_load_percent = complete;
    if (!hooks.sections && hooks.missing_service) {
        *hooks.missing_service = "load_terrain_sections";
        hooks.release(hooks.context, bytes);
        return false;
    }
    if (!hooks.sections)
        not_implemented("load terrain sections");
    hooks.sections(hooks.context, load, tiles, cells, output.tile_set, output.texels);
    game.terrain_load_percent = complete;
    game.minimap = load_picture(file.map->kingdoms->minimap, "TED GENERATED PIC", hooks);
    game.full_screen_radar =
        load_picture(file.map->kingdoms->full_screen_radar, "TED GENERATED BIG PIC", hooks);
    output.plots.resize(cells.size());
    objects.plots = output.plots;
    game.plot_memory = first_slot;
    prepare_plots(objects.plots);
    game.plot_load_percent = plots_ready;
    open_map_features(mission, file.map->features, features, hooks.feature_colours);
    game.plot_load_percent = definitions_ready;
    populate_plots(cells, objects, random_state);
    if (!game.mission_script) {
        uint8_t progress = game.plot_load_percent;
        sim::features::sim_place_mission_features(
            table, rows, static_cast<int32_t>(mission.feature_count), objects, progress
        );
        game.plot_load_percent = progress;
    }
    game.plot_load_percent = features_ready;
    hooks.release(hooks.context, bytes);
    // The parsed map lives in the optional. The picture keeps its own copy.
    if (hooks.keep_sea != nullptr && file.map.has_value()) {
        auto kept = std::make_unique<tnt::Map>(std::move(*file.map));
        hooks.keep_sea(hooks.context, kept.release());
    }
    file.map.reset();
    game.plot_load_percent = almost_complete;
    build_grids(game, output);
    mark_edges(game, objects.plots, mission.lava_world != 0);
    const auto mapped_bytes = cells.size() / 2;
    output.sight_words.resize((mapped_bytes + 1) / sizeof(uint16_t));
    game.sight_grid = first_slot;
    auto mapped = std::as_writable_bytes(std::span{output.sight_words}).first(mapped_bytes);
    std::fill(mapped.begin(), mapped.end(), std::byte{});
    sim::visibility::clear_pending_sights(pending);
    set_sort_storage(game, output, width, height);
    output.shroud.open(game, hooks.shroud_device);
    initialize_terrain_waves(output, random_state);
    game.plot_load_percent = complete;
    return true;
}

} // namespace oa::kingdoms::app
