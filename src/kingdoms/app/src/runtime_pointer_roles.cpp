// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the battle pointer is over: the unit, feature and point under it, the
// radar, and the selection box.

#include "match_setup.hpp"

#include "runtime_camera.hpp"
#include "unit_markers.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/present/live_camera.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace oa::kingdoms::app {

namespace match_calls {

void reach_turned_view(Setup& active) {
    active.turned_reach.reset();
    const auto* camera = active.camera ? active.camera->turned_camera() : nullptr;
    const auto& box = active.play_area;
    const int width = box.x2 - box.x1 + 1;
    const int height = box.y2 - box.y1 + 1;
    if (camera == nullptr || width <= 0 || height <= 0)
        return;
    active.turned_reach = box;
    constexpr float tall_margin = 256.F;
    oa::app::renderer_live_camera::TerrainBounds bounds{};
    if (!oa::app::renderer_live_camera::visible_terrain_bounds(
            camera->projection,
            static_cast<float>(width),
            static_cast<float>(height),
            tall_margin,
            bounds
        ))
        return;
    // Intersect the projected bounds with the map before rounding outwards.
    // Keep room for models overhanging the edge and the classic window.
    constexpr int32_t force_top = 96;
    const auto side = [&](float near_edge,
                          float far_edge,
                          int32_t origin,
                          int32_t span,
                          int32_t cells,
                          int32_t forced) {
        constexpr int32_t cell = 16;
        const float end = static_cast<float>(cells * cell) + tall_margin;
        const auto first =
            static_cast<int32_t>(std::floor(std::clamp(near_edge, -tall_margin, end)));
        const auto last = static_cast<int32_t>(std::ceil(std::clamp(far_edge, -tall_margin, end)));
        return std::pair{std::max(forced, origin - first), std::max(0, last - origin - span)};
    };
    const auto& game = active.game;
    const auto [extra_left, extra_right] =
        side(bounds.min_x, bounds.max_x, game.view_x, width, game.map_tiles_x, 0);
    const auto [extra_top, extra_bottom] =
        side(bounds.min_y, bounds.max_y, game.view_y, height, game.map_tiles_y, force_top);
    active.turned_reach = present::core::PictureRect{
        box.x1 - extra_left, box.y1 - extra_top, box.x2 + extra_right, box.y2 + extra_bottom
    };
}

const present::core::PictureRect& drawn_area(const Setup& state) noexcept {
    return state.turned_reach ? *state.turned_reach : state.play_area;
}

bool widen_turned_list(Setup& active, ui::hud::BattleView& view) {
    view.feature_reach.reset();
    if (!active.turned_reach)
        return false;
    const auto& reach = *active.turned_reach;
    const auto& box = active.play_area;
    present::view::render_list_playfield_units(
        active.game,
        active.rules,
        {reach.x1, reach.y1, reach.x2, reach.y2},
        active.slots,
        active.definitions,
        active.plots,
        active.sight.buffers,
        active.hot
    );
    // Keep the classic window and its margins. Give every extra row a
    // separate bucket, including those below the window. The match's view
    // and its sort dimensions stay unchanged.
    constexpr int32_t cell = 16;
    const auto cells = [](int32_t pixels) { return (pixels + cell - 1) / cell; };
    view.turned_rows = cells(box.y1 - reach.y1);
    const int32_t rows = view.rows.rows + view.turned_rows + cells(reach.y2 - box.y2);
    const int32_t columns = view.rows.columns + cells(box.x1 - reach.x1) + cells(reach.x2 - box.x2);
    auto& terrain = active.terrain;
    const auto count = static_cast<std::size_t>(rows);
    terrain.sort_indices.resize(count);
    terrain.sort_counts.resize(count);
    terrain.sort_units.resize(count * static_cast<std::size_t>(columns));
    view.rows = {
        columns, rows, view.rows.base, terrain.sort_units, terrain.sort_indices, terrain.sort_counts
    };
    view.feature_reach = present::core::PictureRect{
        active.game.view_x + reach.x1 - box.x1,
        active.game.view_y + reach.y1 - box.y1,
        active.game.view_x + reach.x2 - box.x1,
        active.game.view_y + reach.y2 - box.y1
    };
    return true;
}

int32_t cursor_hits(void* owner, KingdomsUnit* unit, const int32_t*) {
    auto& state = match(owner);
    present::view::ModelHooks models{};
    models.context = owner;
    models.definition = [](void* target, oa_ref32 ref) -> defs::LoadedUnit& {
        auto& active = match(target);
        auto& type = active.types.units.at(ref);
        type.def.model = active.definitions.at(ref).model;
        if (!type.def.model)
            records::not_implemented("visible model");
        return type;
    };
    models.bounds = [](void* target,
                       oa_ref32 root,
                       sim::core::battle::AxisVector& low,
                       sim::core::battle::AxisVector& high,
                       int32_t recurse) { model_bounds(match(target), root, low, high, recurse); };
    const present::core::PicturePoint cursor{state.game.mouse_x, state.game.mouse_y};
    if (state.camera && unit->carrier == 0 &&
        state.camera->unit_marker_pixels(state.camera->zoom()) > 0.0F) {
        if (state.camera->turned()) {
            if (const auto matrix = state.camera->projection()) {
                constexpr float fixed_one = 65536.0F;
                const auto at = oa::app::renderer_live_camera::screen_point(
                    *matrix,
                    static_cast<float>(unit->pos_x) / fixed_one,
                    static_cast<float>(unit->pos_y) / fixed_one,
                    static_cast<float>(unit->pos_z) / fixed_one
                );
                const auto& area = state.play_area;
                if (marker_square_covers(
                        at[0], at[1], state.game.mouse_x - area.x1, state.game.mouse_y - area.y1
                    ))
                    return 1;
            }
        } else {
            const auto at = present::view::project_world_point(
                state.game, {unit->pos_x, unit->pos_y, unit->pos_z}
            );
            if (marker_square_covers(at.x, at.y, state.game.mouse_x, state.game.mouse_y))
                return 1;
        }
    }
    if (state.camera && state.camera->turned()) {
        const auto matrix = state.camera->projection();
        if (!matrix)
            return present::view::render_project_unit_quad(
                state.game, state.env.plots, *unit, cursor, models
            );
        auto& loaded = models.definition(owner, unit->def);
        sim::core::battle::AxisVector low{};
        sim::core::battle::AxisVector high{};
        models.bounds(owner, loaded.def.model, low, high, 0);
        const auto* plot = sim::map::map_plot_cell_at_world(
            state.game,
            state.env.plots,
            {state.game.point_x, state.game.point_z, state.game.point_y}
        );
        const bool plotted = plot != nullptr;
        const uint16_t marks = plotted ? plot->marks : uint16_t{0};
        const auto& area = state.play_area;
        if (present::live::footprint_hit(
                *matrix,
                unit->pos_x,
                unit->pos_y,
                unit->pos_z,
                static_cast<int16_t>(unit->bank),
                static_cast<int16_t>(unit->heading),
                static_cast<int16_t>(unit->pitch),
                present::live::Corner{low.x, low.y, low.z},
                present::live::Corner{high.x, high.y, high.z},
                state.game.mouse_x - area.x1,
                state.game.mouse_y - area.y1,
                plotted,
                marks,
                static_cast<uint32_t>(unit->script_bits)
            ))
            return 1;
        return 0;
    }
    return present::view::render_project_unit_quad(
        state.game, state.env.plots, *unit, cursor, models
    );
}

sim::map::ViewShiftHooks battle_view(Setup& state) {
    sim::map::ViewShiftHooks hooks{};
    hooks.context = &state;
    hooks.effect = [](void* owner) -> void* {
        auto* widget = ui::hud::render_effect_singleton(match(owner).battle_map);
        if (!widget)
            records::not_implemented("battle map");
        return widget;
    };
    hooks.project = [](void*, void* effect, const KingdomsGame& game, int32_t& x, int32_t& y) {
        const auto& panel = static_cast<ui::hud::Radar*>(effect)->blink.panel;
        const auto point =
            ui::hud::render_project_widget_to_world(game, panel, {game.mouse_x, game.mouse_y});
        x = point.x;
        y = point.y;
    };
    hooks.place_view = [](void* owner, KingdomsGame& game, int32_t x, int32_t y, int32_t glide) {
        auto& state = match(owner);
        if (glide) {
            present::view::render_set_view_or_target(game, x, y, glide, state.view_radar);
            return;
        }
        if (state.camera) {
            state.camera->set_position(x, y);
            return;
        }
        present::view::render_set_view_or_target(game, x, y, glide, state.view_radar);
    };
    hooks.clear_focus = [](void*, KingdomsGame& game) {
        present::view::render_clear_view_focus(game);
    };
    return hooks;
}

void pick_battle_point(Setup& state) {
    auto& game = state.game;
    const auto& area = battle_pointer_area(state);
    const auto& map = *state.battle_map;

    struct MapArea {
        const KingdomsGame& game;
        const ui::hud::Radar& map;
        sim::orders::CommandArea bounds;
    } radar{
        game,
        map,
        battle_pointer_mapped(state) ? sim::orders::CommandArea{}
                                     : battle_radar_area(map.blink.panel)
    };

    present::view::RadarHooks picking{};
    picking.context = &radar;
    picking.radar = [](void* context, uint8_t& expanded) -> const sim::orders::CommandArea& {
        const auto& geometry = *static_cast<MapArea*>(context);
        expanded = geometry.map.expanded;
        return geometry.bounds;
    };
    picking.project =
        [](void* context, const sim::orders::CommandArea&, present::core::PicturePoint point) {
            const auto& geometry = *static_cast<MapArea*>(context);
            return ui::hud::render_project_widget_to_world(
                geometry.game, geometry.map.blink.panel, point
            );
        };
    sim::map::CellIndex cell{};
    uint16_t hover_feature = game.hover_feature;
    const bool inside = game.mouse_x >= area.x1 && game.mouse_x <= area.x2 &&
                        game.mouse_y >= area.y1 && game.mouse_y <= area.y2;
    const bool on_radar =
        map.expanded || on_battle_radar(nullptr, map, game.mouse_x, game.mouse_y) != 0;
    if (state.camera && inside && !on_radar) {
        if (const auto point = state.camera->pick(
                static_cast<float>(game.mouse_x), static_cast<float>(game.mouse_y)
            )) {
            // The drawn ground gives the place, and the match its height there.
            game.point_x = point->x;
            game.point_y = point->z;
            const auto height = int32_t{
                sim::map::map_ground_height(game, state.env.plots, {point->x, point->y, point->z})
            };
            constexpr int fixed_shift = 16;
            game.point_z = static_cast<int32_t>(static_cast<uint32_t>(height) << fixed_shift);
            cell.x =
                static_cast<int16_t>(static_cast<int32_t>(static_cast<uint32_t>(point->x) >> 20));
            cell.z =
                static_cast<int16_t>(static_cast<int32_t>(static_cast<uint32_t>(point->z) >> 20));
            hover_feature = battle_feature(state, present::live::Cell{cell.x, cell.z});
            game.hover_feature = hover_feature;
            game.command_flags = (game.command_flags & ~1u) | 2u | 4u;
            return;
        }
    }
    present::view::render_pick_hovered_feature(
        game,
        {area.x1, area.y1, area.x2, area.y2},
        state.env.plots,
        {game.mouse_x, game.mouse_y},
        cell,
        picking
    );
}

void pick_battle_pointer(Setup& state) {
    const MapPointer mapped(state);
    pick_battle_point(state);
    auto& game = state.game;
    const auto& area = battle_pointer_area(state);
    namespace orders = sim::orders;
    auto tables = state.battle.tables;
    const orders::CommandRect rect{area.x1, area.y1, area.x2, area.y2};
    tables.command_rect = &rect;
    orders::IssueOrderHooks hooks{};
    hooks.context = &state;
    hooks.cursor_object = [](void* owner) -> const orders::CursorObject* {
        return match(owner).battle_map.get();
    };
    hooks.inside_command_rect =
        [](void* owner, const orders::CursorObject& panel, int32_t x, int32_t y) {
            return battle_pointer_mapped(match(owner)) ? 0 : on_battle_radar(owner, panel, x, y);
        };
    hooks.cursor_hits_unit = cursor_hits;
    game.hover_unit = orders::unit_under_cursor(game, tables, hooks);
}

void pick_selection_drag(Setup& active, uint32_t sample) {
    auto& game = active.game;
    ui::hud::Desktop desktop{game, active.slots, active.hot, active.definitions};
    desktop.full_map = active.battle_map && active.battle_map->expanded;
    const auto pick = [&](const auto& mouse, uint32_t message) {
        game.mouse_x = mouse.first;
        game.mouse_y = mouse.second;
        game.mouse_msg = message;
        game.mouse_keys = 1;
        pick_battle_pointer(active);
        ui::hud::update_playfield_drag(desktop, sample, false);
    };
    constexpr uint32_t left_down = 0x201, motion = 0x200;
    pick(*active.picture->drag_start, left_down);
    pick(*active.picture->pointer, motion);
}

} // namespace match_calls

} // namespace oa::kingdoms::app
