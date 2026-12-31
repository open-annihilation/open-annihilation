// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A move drawn as a line (ui.move-formations): with the snap override key
// held, the button that would give the move draws, and each selected unit
// goes to a place of its own along the line when the button comes up.
#include "oa/ui/placement_tools/move_formation.hpp"
#include "oa/app/runtime.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"

#include <cmath>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace input = oa::sim::gameplay_input;

/// Canvas pixels the pointer has to travel before a press draws a line.
constexpr float draw_distance = 6.0F;
/// Map pixels between the points of a drawn line.
constexpr double point_distance = 4.0;
constexpr double fixed_one = 65536.0;

oa::ui::move_formation::Place place_of(const oa::sim::ground_orders::Point& point) noexcept {
    return {static_cast<double>(point[0]) / fixed_one, static_cast<double>(point[2]) / fixed_one};
}

/// The button that gives a move now, by the armed command and the interface;
/// 0 when the command is neither the default order nor Move.
uint8_t move_button(const oa::Game& game, input::OrderCommand command) noexcept {
    if (command == input::OrderCommand::move)
        return SDL_BUTTON_LEFT;
    if (command != input::OrderCommand::default_order)
        return 0;
    return game.interface_type == input::interface_right_click ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
}

} // namespace

bool Runtime::formation_pointer(const SDL_Event& event, float x, float y) {
    auto& drawn = move_formation_;
    const bool press = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    const bool release = event.type == SDL_EVENT_MOUSE_BUTTON_UP;
    if (!ui_rules().move_formations.enabled || screen_ != Screen::match || !match_ ||
        match_paused_ || match_finished_) {
        drawn = {};
        return false;
    }
    if (press && drawn.button != 0) {
        // Another button gives the line up; its own press goes no further.
        drawn = {};
        return true;
    }
    if (press)
        return start_formation(event.button.button, x, y);
    if (drawn.button == 0)
        return false;
    const auto ground = match_world_point(x, y);
    if (std::hypot(x - drawn.press_x, y - drawn.press_y) >= draw_distance)
        drawn.moved = true;
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        if (ground) {
            const auto place = place_of(*ground);
            const auto& last = drawn.line.back();
            if (std::hypot(place.x - last.x, place.z - last.z) >= point_distance)
                drawn.line.push_back(place);
        }
        return true;
    }
    if (!release || event.button.button != drawn.button)
        return false;
    const auto line = std::exchange(drawn, {});
    if (line.moved)
        give_formation(line);
    else if (ground)
        std::ignore = issue_selection_orders(input::OrderCommand::move, 0, ground, line.queue);
    if (!line.queue)
        reset_match_command();
    return true;
}

bool Runtime::start_formation(uint8_t button, float x, float y) {
    auto& world = match_->state();
    if (!snap_override_held() || hovered_ || !battlefield_contains(x, y))
        return false;
    update_pointer(x, y);
    const auto cursor = static_cast<input::OrderCursor>(pick_match_cursor());
    const auto command = static_cast<input::OrderCommand>(input::pointer_command(world.game));
    if (button != move_button(world.game, command) || hovered_match_unit_ != 0)
        return false;
    // The pointer has to promise a move, or in the right-click interface
    // nothing else.
    const bool moves =
        cursor == input::OrderCursor::move ||
        (command == input::OrderCommand::default_order && cursor == input::OrderCursor::normal &&
         world.game.interface_type == input::interface_right_click);
    if (!moves)
        return false;
    const auto ground = match_world_point(x, y);
    if (!ground)
        return false;
    std::vector<uint16_t> units;
    for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
        const auto& unit = world.units[slot];
        if ((unit.flags & OA_UNIT_FLAG_SELECTED) != 0 && (unit.flags & OA_UNIT_FLAG_LIVE) != 0 &&
            unit.movement != 0 && unit.owner_index == match_local_player_ &&
            match_->takes_move_order(unit.id))
            units.push_back(unit.id);
    }
    if (units.size() < 2)
        return false;
    move_formation_ = {button, false, queueing(), x, y, {place_of(*ground)}, std::move(units)};
    return true;
}

std::vector<oa::ui::move_formation::Place>
Runtime::formation_places(const FormationDraw& drawn) const {
    return oa::ui::move_formation::spread_along(drawn.line, drawn.units.size());
}

void Runtime::give_formation(const FormationDraw& drawn) {
    auto& world = match_->state();
    // Units lost while the line was drawn leave the others the whole line.
    FormationDraw living = drawn;
    std::vector<oa::ui::move_formation::Place> standing;
    std::erase_if(living.units, [&](uint16_t id) { return !match_->takes_move_order(id); });
    for (const auto id : living.units) {
        const auto& position = world.units[id].position;
        standing.push_back(
            {static_cast<double>(position.x) / fixed_one,
             static_cast<double>(position.z) / fixed_one}
        );
    }
    const auto places = formation_places(living);
    const auto shares = oa::ui::move_formation::share_places(standing, places);
    for (std::size_t index = 0; index < shares.size(); ++index) {
        const auto& place = places[shares[index]];
        const auto x = static_cast<int32_t>(std::lround(place.x * fixed_one));
        const auto z = static_cast<int32_t>(std::lround(place.z * fixed_one));
        const auto height = oa::sim::feature_runtime::sample_height(world, x, z);
        std::ignore = match_->issue_ground_move(
            living.units[index], {x, static_cast<int32_t>(height * 0x10000), z}, living.queue
        );
    }
}

void Runtime::draw_move_formation(
    oa::present::world_renderer::Surface& destination,
    const oa::present::world_renderer::BattlefieldViewport& viewport
) {
    if (move_formation_.button == 0 || !move_formation_.moved || !match_)
        return;
    ensure_ui_colors();
    const auto color = ui_color_rgb(kBuildSiteClearColor);
    const auto& world = match_->state();
    constexpr int mark = 3; // columns and rows from a place's mark to its middle
    for (const auto& place : formation_places(move_formation_)) {
        const auto x = static_cast<int32_t>(std::lround(place.x * fixed_one));
        const auto z = static_cast<int32_t>(std::lround(place.z * fixed_one));
        const auto height =
            static_cast<uint32_t>(oa::sim::feature_runtime::sample_height(world, x, z)) << 16;
        const auto at = project_match_point(
            viewport, {static_cast<uint32_t>(x), height, static_cast<uint32_t>(z)}
        );
        draw_match_line(destination, at.x - mark, at.y - mark, at.x + mark, at.y - mark, color);
        draw_match_line(destination, at.x + mark, at.y - mark, at.x + mark, at.y + mark, color);
        draw_match_line(destination, at.x + mark, at.y + mark, at.x - mark, at.y + mark, color);
        draw_match_line(destination, at.x - mark, at.y + mark, at.x - mark, at.y - mark, color);
    }
}

} // namespace oa::app
