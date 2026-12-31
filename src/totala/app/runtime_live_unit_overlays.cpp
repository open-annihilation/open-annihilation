// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/runtime.hpp"
#include "match_models.hpp"
#include "oa/ui/hud/health_bar.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <string>
#include <vector>

namespace oa::app {

void Runtime::draw_live_unit_overlays() {
    if (!live_renderer_active() || !match_ || match_world_cpu_.rgb.empty())
        return;
    drawn_health_bars_.clear();
    paint_on(PaintLayer::battlefield);
    const auto& world = match_->state();
    const auto& slots = match_->world().slots;
    const auto size = oa::ui::hud::health_bar_size(match_zoom());
    constexpr float fixed_scale = 65536.0F;
    constexpr int label_left = 4;
    constexpr int squad_gap = 2;
    std::vector<bool> painted(slots.size());
    for (const auto& draw : match_models().draws.models) {
        if (draw.on_map || draw.stand_in >= 0 || draw.model.unit == nullptr)
            continue;
        const auto id = draw.model.unit->id;
        // Model bounds validate the current slot and visibility before any label is drawn.
        if (id == 0 || id >= slots.size() || painted[id] || !live_unit_bounds(id))
            continue;
        const auto& unit = slots[id].record;
        const auto position = draw.shown_position.value_or(unit.position);
        const auto frame = live_project_world(
            position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
        );
        const int x = frame.x - match_layout_.left;
        const int y = frame.y - match_layout_.top + size.below_unit;
        painted[id] = true;
        if (oa::ui::hud::draws_health_bar(world, unit)) {
            const auto* definition = oa::world_unit_def_of(&world, &unit);
            oa::ui::hud::HealthBar bar{};
            if (definition != nullptr && oa::ui::hud::unit_health_bar(
                                             world.game,
                                             unit,
                                             *definition,
                                             x,
                                             y,
                                             bar,
                                             size,
                                             ui_rules().health_bar_colours.enabled
                                         )) {
                const auto fill = [this](const oa::Rect32& rect, uint8_t color) {
                    fill_hud_rect(
                        rect.x1, rect.y1, rect.x2 - rect.x1 + 1, rect.y2 - rect.y1 + 1, color
                    );
                };
                fill(bar.trough, bar.trough_color);
                fill(bar.fill, bar.fill_color);
                drawn_health_bars_.push_back(bar);
                notch_health_bar(bar);
            }
        }
        if (unit.owner_index < OA_PLAYER_COUNT) {
            const bool marked = (unit.flags & OA_UNIT_FLAG_SELECTED) != 0 ||
                                unit.id == hovered_match_unit_ ||
                                unit.id == world.game.cursor_unit_id;
            if (marked) {
                // The marker's bottom-right sits one pixel outside the
                // selection box's top-left, clear of the unit.
                const auto bounds = live_unit_bounds(id);
                const int mark_x = bounds ? bounds->x1 - match_layout_.left - 13
                                          : frame.x - match_layout_.left - 29;
                const int mark_y =
                    bounds ? bounds->y1 - match_layout_.top - 7 : frame.y - match_layout_.top - 19;
                stamp_shape_marker(
                    mark_x,
                    mark_y,
                    static_cast<int>(unit.owner_index),
                    oa::ui::hud::player_dot_color(world, unit.owner_index)
                );
            }
        }
        const PanelText labels(*this);
        const int raised = draw_unit_counters(unit, x, y);
        const int lowered = draw_reload_bar(unit, x, y, size);
        if (oa::ui::hud::draws_squad_digit(world, unit))
            draw_match_label(
                x - label_left,
                y + size.half_height + squad_gap + lowered,
                std::string(1, oa::ui::hud::squad_digit(unit)),
                squad_digit_colour()
            );
        draw_self_destruct_count(self_destruct_count(id), x, y, raised);
    }
    // Strategic dots carry the count too, as the classic view's do, while
    // health bars and squad digits leave the dots unobscured.
    for (const auto& marker : match_models().draws.unit_markers) {
        const auto id = static_cast<uint16_t>(marker.id);
        if (id == 0 || id >= slots.size() || painted[id])
            continue;
        const auto count = self_destruct_count(id);
        if (count == 0)
            continue;
        const auto bounds = live_unit_bounds(id);
        if (!bounds)
            continue;
        // The glyph can be raised above water or terrain, so its emitted
        // bounds place the label in the same picture, at every camera angle.
        painted[id] = true;
        const PanelText labels(*this);
        draw_self_destruct_count(
            count,
            bounds->x1 + (bounds->x2 - bounds->x1) / 2 - match_layout_.left,
            bounds->y1 - match_layout_.top + size.half_height
        );
    }
}

} // namespace oa::app
