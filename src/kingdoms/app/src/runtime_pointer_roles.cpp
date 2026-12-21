// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the battle pointer is over: the unit, feature and point under it, the
// radar, and the selection box.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace match_calls {

bool widen_turned_list(Setup& active, ui::hud::BattleView& view) {
    if (active.picture == nullptr || !present::live::camera_turned(active.picture->live_camera))
        return false;
    const auto& box = active.play_area;
    const int width = present::live::edge_span(box.x1, box.x2);
    const int height = present::live::edge_span(box.y1, box.y2);
    if (width <= 0 || height <= 0)
        return false;
    constexpr float height_cell = 16.F;
    const auto height_at = [&](int32_t pixel_x, int32_t pixel_z) {
        return oa::app::structure_ground::painted_row_height(
            static_cast<float>(pixel_x),
            static_cast<float>(pixel_z),
            height_cell,
            [&](float x, float z) {
                return static_cast<float>(battle_height(
                    active, MapPixel{static_cast<int32_t>(x), static_cast<int32_t>(z)}
                ));
            }
        );
    };
    oa::app::renderer_live_camera::Matrix matrix{};
    if (!present::live::battle_view_matrix(
            active.picture->live_camera,
            active.game.view_x,
            active.game.view_y,
            width,
            height,
            height_at,
            matrix
        ))
        return false;
    constexpr float tall_margin = 256.F;
    oa::app::renderer_live_camera::TerrainBounds bounds{};
    if (!oa::app::renderer_live_camera::visible_terrain_bounds(
            matrix, static_cast<float>(width), static_cast<float>(height), tall_margin, bounds
        ))
        return false;
    constexpr int32_t force_top = 96;
    constexpr int32_t cell = 16;
    constexpr int32_t row_margin = 32 * cell;
    const auto side = [](float near_edge, float far_edge, float span, int32_t forced) {
        constexpr int32_t cap = 1024;
        const int32_t before = std::max(forced, static_cast<int32_t>(std::floor(0.F - near_edge)));
        const int32_t after =
            std::max(int32_t{0}, static_cast<int32_t>(std::ceil(far_edge - span)));
        return std::pair<int32_t, int32_t>{
            std::clamp(before, int32_t{0}, cap), std::clamp(after, int32_t{0}, cap)
        };
    };
    const auto [extra_left, extra_right] =
        side(bounds.min_x, bounds.max_x, static_cast<float>(width), 0);
    const auto [extra_top, extra_bottom] =
        side(bounds.min_y, bounds.max_y, static_cast<float>(height), force_top);
    present::view::render_list_playfield_units(
        active.game,
        active.rules,
        {box.x1 - extra_left, box.y1 - extra_top, box.x2 + extra_right, box.y2 + extra_bottom},
        active.slots,
        active.definitions,
        active.plots,
        active.sight.buffers,
        active.hot
    );
    const int32_t past = std::max(int32_t{0}, extra_top - row_margin);
    view.turned_rows = std::min(int32_t{64}, (past + cell - 1) / cell);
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
    const auto& camera =
        present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
    if (present::live::camera_turned(camera)) {
        auto& loaded = models.definition(owner, unit->def);
        sim::core::battle::AxisVector low{};
        sim::core::battle::AxisVector high{};
        // clang-format off
        models.bounds(
            owner, loaded.def.model, low, high, present::live::no_recurse);
        // clang-format on
        const auto* plot = sim::map::map_plot_cell_at_world(
            state.game,
            state.env.plots,
            {state.game.point_x, state.game.point_z, state.game.point_y}
        );
        const bool plotted = !present::live::absent(plot);
        const auto marks =
            present::live::marks_or_zero(plotted, plot ? plot->marks : present::live::empty_marks);
        const auto& area = state.play_area;
        if (present::live::footprint_hit_battle(
                camera,
                state.game.view_x,
                state.game.view_y,
                present::live::edge_span(area.x1, area.x2),
                present::live::edge_span(area.y1, area.y2),
                unit->pos_x,
                unit->pos_y,
                unit->pos_z,
                static_cast<int16_t>(unit->bank),
                static_cast<int16_t>(unit->heading),
                static_cast<int16_t>(unit->pitch),
                present::live::Corner{low.x, low.y, low.z},
                present::live::Corner{high.x, high.y, high.z},
                present::live::view_offset(state.game.mouse_x, area.x1),
                present::live::view_offset(state.game.mouse_y, area.y1),
                plotted,
                marks,
                static_cast<uint32_t>(unit->script_bits),
                [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); }
            ))
            return present::live::hit_yes;
        return present::live::hit_no;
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
        present::view::render_set_view_or_target(game, x, y, glide, match(owner).view_radar);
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
    uint32_t command_flags = game.command_flags;
    const auto& camera =
        present::live::camera_or_classic(state.picture ? &state.picture->live_camera : nullptr);
    if (present::live::pick_turned(
            camera,
            present::live::PickWrite{
                .point_x = &game.point_x,
                .point_y = &game.point_y,
                .point_z = &game.point_z,
                .cell_x = &cell.x,
                .cell_z = &cell.z,
                .hover_feature = &hover_feature,
                .command_flags = &command_flags,
                .mouse_x = game.mouse_x,
                .mouse_y = game.mouse_y,
                .view_x = game.view_x,
                .view_y = game.view_y,
                .play_x1 = area.x1,
                .play_y1 = area.y1,
                .play_x2 = area.x2,
                .play_y2 = area.y2,
                .inside = present::live::inside_span(
                    game.mouse_x, game.mouse_y, area.x1, area.y1, area.x2, area.y2
                ),
                .radar = present::live::either(
                    map.expanded,
                    present::live::flag_set(
                        // clang-format off
                        on_battle_radar(
                            nullptr, map, game.mouse_x, game.mouse_y)
                        // clang-format on
                    )
                ),
            },
            [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); },
            [&](present::live::Cell picked) { return battle_feature(state, picked); }
        )) {
        game.hover_feature = hover_feature;
        game.command_flags = command_flags;
        return;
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
