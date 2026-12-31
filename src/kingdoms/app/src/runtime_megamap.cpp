// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.megamap in a battle: the full map's ground drawn from the map itself,
// what is laid over its units, and the mouse wheel that opens and closes it.

#include "runtime_megamap.hpp"

#include "match_setup.hpp"

#include "runtime_camera.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/hud/megamap.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/ui/megamap.hpp"

#include <algorithm>
#include <cstring>
#include <numeric>
#include <optional>
#include <span>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace megamap = oa::ui::megamap;
using oa::present::drawing::RadarProjection;

/// The ground index the radar's textures leave out, so no ground takes it.
constexpr uint8_t key_index = 9;

/// Copies part of a row of the map's ground out of its 32-pixel cells.
void copy_ground_row(void* user, int32_t map_z, int32_t map_x, int32_t count, uint8_t* out) {
    constexpr int32_t edge = oa::present::scene::terrain_cell_edge;
    const auto& ground = *static_cast<const oa::present::scene::TerrainSource*>(user);
    while (count > 0) {
        const int32_t within = map_x % edge;
        const int32_t run = std::min(count, edge - within);
        const uint8_t* pixels = nullptr;
        oa::present::scene::TerrainCell cell{};
        if (map_x / edge < ground.cells_x && map_z / edge < ground.cells_y) {
            cell = ground.cell(ground.context, map_x / edge, map_z / edge);
            if (cell.picture < ground.pictures)
                pixels = ground.indices(ground.context, cell.picture);
        }
        if (pixels != nullptr)
            std::memcpy(
                out,
                pixels + (cell.v + map_z % edge) * ground.picture_side + cell.u + within,
                static_cast<std::size_t>(run)
            );
        else
            std::memset(out, 0, static_cast<std::size_t>(run));
        out += run;
        map_x += run;
        count -= run;
    }
}

/// Lays the pictures of the features megamap_draws_feature() names over the ground.
void draw_features(Setup& setup, const megamap::MegamapLayout& layout, std::span<uint8_t> pixels) {
    const auto& definitions = setup.features.definitions;
    constexpr int32_t plots_a_cell = 2;
    const int32_t columns = setup.profile.terrain_source.cells_x * plots_a_cell;
    if (columns <= 0)
        return;
    std::vector<std::optional<megamap::ShrunkPicture>> shrunk(definitions.size());
    for (std::size_t index = 0; index < setup.plots.size(); ++index) {
        const auto& plot = setup.plots[index];
        if (plot.feature >= sim::map::feature_index_limit || plot.feature >= definitions.size())
            continue;
        const auto& feature = definitions[plot.feature];
        if (!ui::hud::megamap_draws_feature(feature) || feature.seq_name == 0)
            continue;
        const auto* frame = formats::gaf::frame_at(setup.animations.sequence(feature.seq_name), 0);
        if (frame == nullptr || frame->pixel_format != formats::gaf::PixelFormat::index8 ||
            frame->pixels.empty())
            continue;
        const auto spot = megamap::megamap_feature_spot(
            layout,
            static_cast<int32_t>(index) % columns,
            static_cast<int32_t>(index) / columns,
            std::max<int32_t>(1, feature.footprint_x),
            std::max<int32_t>(1, feature.footprint_z),
            plot.height,
            std::max<int32_t>(frame->width, frame->height)
        );
        auto& picture = shrunk[plot.feature];
        if (!picture)
            picture = megamap::shrink_picture(
                frame->pixels,
                frame->width,
                frame->height,
                frame->transparency_index,
                setup.scenery_colours.colours,
                spot.longest
            );
        megamap::blend_picture(
            pixels,
            layout.width,
            layout.height,
            *picture,
            spot.x - picture->width / 2,
            megamap::feature_picture_top(spot.y, frame->origin_y, frame->height, picture->height),
            setup.ground.colours
        );
    }
}

/// Draws the ground and its lasting features at one size.
std::vector<uint8_t> draw_ground(Setup& setup, const megamap::MegamapLayout& layout) {
    const auto& ground = setup.profile.terrain_source;
    const megamap::TerrainSource source{
        const_cast<oa::present::scene::TerrainSource*>(&ground),
        [](void* user, int32_t map_x, int32_t map_z) {
            uint8_t pixel{};
            copy_ground_row(user, map_z, map_x, 1, &pixel);
            return pixel;
        },
        copy_ground_row
    };
    // Every ground colour but the one the radar leaves out and the black of
    // the unexplored map.
    std::array<uint8_t, 256> entries{};
    std::iota(entries.begin(), entries.end(), uint8_t{0});
    entries[0] = 1;
    entries[key_index] = 1;
    const auto& colours = setup.ground.colours;
    const auto palette = megamap::perceptual_palette(colours, entries);
    const auto& rules = setup.megamap.rules;
    auto pixels = megamap::downscale_terrain(
        source,
        layout.map_width,
        layout.map_height,
        layout.width,
        layout.height,
        colours,
        megamap::terrain_dither(rules.dither, rules.dither_diffusion),
        &palette
    );
    if (rules.feature_blobs)
        draw_features(setup, layout, pixels);
    constexpr std::size_t entry_bytes = 4;
    const auto* key = colours.data() + key_index * entry_bytes;
    std::ranges::replace(
        pixels, key_index, megamap::nearest_perceptual(palette, key[0], key[1], key[2])
    );
    return pixels;
}

/// Where an order's line on the full map ends, or none when the order has no
/// place or its target is out of the viewer's sight.
std::optional<sim::map::CellPoint>
order_place(Setup& setup, const KingdomsUnit& unit, const sim::orders::KingdomsOrder& order) {
    constexpr uint32_t building = 1, path = 2, target = 4, weapon = 8, middle = 0x20;
    const auto options = ui::console::sim_named_record_at(setup.labels, order.kind).options;
    if ((options & (building | path | target | weapon | middle)) == 0)
        return std::nullopt;
    if (order.target != 0) {
        const auto* aimed = setup.pieces.hooks.unit_for_ref(&setup, order.target);
        const auto& viewer = setup.game.players[setup.game.local_seat];
        if (aimed == nullptr || (aimed != &unit && !unit_in_sight(&setup, viewer, *aimed)))
            return std::nullopt;
        return sim::map::CellPoint{aimed->pos_x, aimed->pos_y, aimed->pos_z};
    }
    if ((options & middle) != 0)
        return sim::map::CellPoint{
            std::midpoint(order.span_a, order.span_d),
            std::midpoint(order.span_b, order.span_e),
            std::midpoint(order.span_c, order.span_f)
        };
    return sim::map::CellPoint{order.pos_x, order.pos_y, order.pos_z};
}

/// Draws a selected unit's orders in turn: a moving dashed line to each, and
/// the footprint of each building it is to raise.
void draw_orders(
    Setup& setup, ui::hud::MegamapCanvas& canvas, const KingdomsUnit& unit, uint8_t ink
) {
    constexpr int32_t dash = 3, ticks_a_step = 4;
    const auto start = canvas.map.project(unit.pos_x, unit.pos_y, unit.pos_z);
    std::array<int32_t, 2> from{start.first, start.second};
    for (auto slot = unit.node_list; slot != 0;) {
        const auto* order = sim::orders::order_from_slot(setup.order_queue, slot);
        if (order == nullptr)
            return;
        slot = order->next;
        const auto place = order_place(setup, unit, *order);
        if (!place)
            continue;
        const auto [x, y] = canvas.map.project(place->x, place->y, place->z);
        const std::array<int32_t, 2> to{x, y};
        const auto age = static_cast<int32_t>(
            (setup.game.sim_tick - order->opened_tick) / ticks_a_step % (2 * dash)
        );
        ui::hud::megamap_line(canvas, from, to, ink, dash, 2 * dash - age);
        constexpr uint32_t building = 1;
        const auto type = static_cast<uint16_t>(order->count);
        if ((ui::console::sim_named_record_at(setup.labels, order->kind).options & building) != 0 &&
            type != 0 && type < setup.definitions.size()) {
            const auto& def = setup.definitions[type];
            ui::hud::megamap_site(canvas, to, def.footprint_x, def.footprint_z, ink);
        }
        from = to;
    }
}

/// Draws two pixels each way for every shot the viewer owns or sees.
void draw_shots(const Setup& setup, ui::hud::MegamapCanvas& canvas, uint8_t ink) {
    const auto viewer = setup.game.periodic_seat;
    if (viewer >= OA_KINGDOMS_PLAYER_COUNT)
        return;
    const auto& flying = setup.shots;
    for (const auto& shot : std::span{flying.shots}.first(static_cast<std::size_t>(flying.count))) {
        const sim::map::CellPoint point{shot.live_x, shot.live_y, shot.live_z};
        if (shot.weapon == 0 ||
            (shot.owner_byte != viewer && !sim::visibility::local_seat_sees_point(
                                              setup.game.players[viewer],
                                              {point.x, point.y, point.z},
                                              setup.rules,
                                              setup.sight.buffers.grid,
                                              setup.sight.buffers.los[viewer],
                                              viewer
                                          )))
            continue;
        const auto [x, y] = canvas.map.project(point.x, point.y, point.z);
        for (int32_t down = -1; down < 1; ++down)
            for (int32_t across = -1; across < 1; ++across)
                ui::hud::megamap_dot(canvas, x + across, y + down, ink);
    }
}

} // namespace

const present::core::Picture* redrawn_map(Setup& setup, const ui::hud::Radar& radar) {
    auto& state = setup.megamap;
    const auto& rules = state.rules;
    const auto& ground = setup.profile.terrain_source;
    const bool full = radar.expanded != 0;
    if (!rules.enabled || (!full && (!rules.enhanced_minimap || state.wheel_zooms)) ||
        ground.cell == nullptr || ground.indices == nullptr)
        return nullptr;
    const auto& panel = radar.blink.panel;
    const int32_t map_width = setup.game.screen_div_x;
    const int32_t map_height = setup.game.screen_div_y;
    if (map_width <= 0 || map_height <= 0)
        return nullptr;
    const auto fit =
        oa::present::drawing::fit_radar(map_width, map_height, panel.width, panel.height);
    if (fit.width <= 0 || fit.height <= 0)
        return nullptr;
    auto& made = state.pictures[full ? 1 : 0];
    if (made.picture.width != fit.width || made.picture.height != fit.height ||
        made.ground != ground.revision) {
        made.pixels = draw_ground(setup, {0, 0, fit.width, fit.height, map_width, map_height});
        const auto access = setup.radar_images.access();
        made.picture = {};
        made.picture.width = static_cast<uint16_t>(fit.width);
        made.picture.height = static_cast<uint16_t>(fit.height);
        made.picture.key = key_index;
        made.picture.data = access.refer(access.context, made.pixels.data());
        made.ground = ground.revision;
    }
    return &made.picture;
}

void draw_over_megamap(
    void* context, present::core::PictureSurface& target, const RadarProjection& map
) {
    auto& setup = match(context);
    const auto access = setup.radar_images.access();
    ui::hud::MegamapCanvas canvas{
        {access.pixels(target),
         static_cast<std::size_t>(target.pitch) * static_cast<std::size_t>(target.height)},
        target.pitch,
        map
    };
    const auto& colours = setup.effect_colours.colours;
    const uint8_t sensor = megamap::nearest_palette_entry(colours, 80, 220, 80);
    const uint8_t weapon = megamap::nearest_palette_entry(colours, 220, 40, 40);
    if (setup.megamap.rules.shots)
        draw_shots(setup, canvas, megamap::nearest_palette_entry(colours, 255, 255, 255));
    const bool orders = queue_held(setup);
    visit_selected(setup, [&](const KingdomsUnit& unit) {
        const auto [x, y] = map.project(unit.pos_x, unit.pos_y, unit.pos_z);
        ui::hud::megamap_ring(
            canvas, {x, y}, setup.definitions.at(unit.def).radar_distance, sensor
        );
        if (!orders)
            return;
        std::array<int32_t, 3> reach{};
        const auto count = ui::hud::megamap_weapon_reach(unit, setup.weapons, reach);
        for (const int32_t range : std::span{reach}.first(count))
            ui::hud::megamap_ring(canvas, {x, y}, range, weapon);
        draw_orders(setup, canvas, unit, sensor);
    });
}

void show_full_map(Setup& setup, bool full) {
    auto& map = *setup.battle_map;
    if (full == (map.expanded != 0))
        return;
    if (!setup.game.radar_tile_pixels)
        setup.game.radar_tile_pixels = setup.software->keep_radar_tile();
    ui::hud::set_radar_expanded(setup.game, map, full ? 1 : 0, radar_layout(setup));
    refresh_radar_picture(setup);
    *setup.report << "Full map " << (full ? "on" : "off") << " at tick " << setup.game.sim_tick
                  << ".\n";
}

bool megamap_wheel(Setup& setup, float notches, int32_t x, int32_t y, bool battlefield) {
    if (!setup.megamap.rules.enabled || setup.megamap.wheel_zooms || !setup.battle_map ||
        !setup.software || notches == 0.0F)
        return false;
    auto& map = *setup.battle_map;
    if (map.expanded == 0) {
        if (notches > 0.0F || !battlefield)
            return false;
        show_full_map(setup, true);
        return true;
    }
    if (notches < 0.0F)
        return true;
    const bool on_map = on_battle_radar(nullptr, map, x, y) != 0;
    const auto place = ui::hud::render_project_widget_to_world(setup.game, map.blink.panel, {x, y});
    show_full_map(setup, false);
    if (!on_map || !setup.camera)
        return true;
    // The map point under the pointer stays under it.
    const auto& area = setup.play_area;
    constexpr int32_t fraction_bits = 16;
    setup.camera->centre_on(
        (place.x - x + (area.x1 + area.x2) / 2) << fraction_bits,
        (place.y - y + (area.y1 + area.y2) / 2) << fraction_bits
    );
    return true;
}

} // namespace oa::kingdoms::app::match_calls
