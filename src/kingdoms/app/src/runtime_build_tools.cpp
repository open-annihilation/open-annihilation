// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The tools that help to place buildings and to spread a move: a click that
// snaps to a sacred stone (ui.click-snap), rows and rings of buildings
// (ui.build-tools), grids of them (ui.grid-build), and a move drawn as a line
// (ui.move-formations).

#include "match_setup.hpp"

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/construction/site_click.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/ui/placement_tools/move_formation.hpp"
#include "oa/ui/placement_tools/placement_tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace placement = oa::ui::placement_tools;
namespace formation = oa::ui::move_formation;

constexpr uint8_t place_order = 14;
constexpr uint8_t move_order = 2;
constexpr uint8_t plain_order = 1;
constexpr uint32_t shift_key = 4;
constexpr int pixel_shift = 16;
constexpr int32_t cell_pixels = 16;
/// Pixels the pointer travels before a press draws a move.
constexpr double draw_distance = 6.0;
/// Map pixels between the points of a drawn move.
constexpr double point_distance = 4.0;

[[nodiscard]] int32_t fixed_pixels(int32_t pixels) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pixels) << pixel_shift);
}

/// The match's picked point and site, put back when it goes.
class PickedPlace {
  public:

    explicit PickedPlace(KingdomsGame& game)
        : game_(game), point_{game.point_x, game.point_y, game.point_z},
          box_{game.drag_x0, game.drag_y0, game.drag_z0, game.drag_x1, game.drag_y1, game.drag_z1},
          flags_(game.command_flags) {}

    PickedPlace(const PickedPlace&) = delete;
    PickedPlace& operator=(const PickedPlace&) = delete;

    ~PickedPlace() {
        game_.point_x = point_[0];
        game_.point_y = point_[1];
        game_.point_z = point_[2];
        game_.drag_x0 = box_[0];
        game_.drag_y0 = box_[1];
        game_.drag_z0 = box_[2];
        game_.drag_x1 = box_[3];
        game_.drag_y1 = box_[4];
        game_.drag_z1 = box_[5];
        constexpr uint32_t accepted = sim::construction::placement_accepted;
        game_.command_flags = (game_.command_flags & ~accepted) | (flags_ & accepted);
    }

  private:

    KingdomsGame& game_;
    std::array<int32_t, 3> point_;
    std::array<int32_t, 6> box_;
    uint32_t flags_;
};

[[nodiscard]] const KingdomsUnitDef* placed_type(const Setup& state) {
    const auto& game = state.game;
    if (game.order_mode != place_order || game.order_def == 0 ||
        game.order_def >= state.definitions.size())
        return nullptr;
    return &state.definitions[game.order_def];
}

/// Puts the picked point on the ground at a map pixel.
void pick_point(Setup& state, int32_t x, int32_t z) {
    auto& game = state.game;
    game.point_x = fixed_pixels(x);
    game.point_y = fixed_pixels(z);
    game.point_z = fixed_pixels(
        sim::map::map_ground_height(game, state.env.plots, {game.point_x, game.point_y, 0})
    );
}

/// Puts the picked point at a map pixel and tests the building's site there.
/// @return true when it may be built there
bool pick_site(Setup& state, int32_t x, int32_t z) {
    pick_point(state, x, z);
    return sim::orders::sim_probe_build_footprint(
               state.game,
               state.definitions.data(),
               static_cast<int32_t>(state.definitions.size()),
               state.named_build
           ) != 0;
}

void drop_tool(placement::BuildTool& tool) {
    tool.drawing_line = false;
    tool.grid = false;
    tool.ring = false;
    tool.layout.slots.clear();
}

/// Tells whether the snap override key is held.
[[nodiscard]] bool override_held(const Setup& state) {
    return state.walk_state.keyboard != nullptr &&
           state.battle_keys.role_held("build.snap-override", *state.walk_state.keyboard);
}

void lay_tool(Setup& state) {
    auto& tool = state.build_tool;
    if (!tool.ring) {
        placement::lay_row(tool, state.view_rules.grid_build.enabled && override_held(state));
        return;
    }
    const auto& unit = state.slots.at(tool.ring_unit);
    const auto& type = state.definitions.at(unit.type_index);
    const int32_t width = type.footprint_x;
    const int32_t depth = type.footprint_z;
    placement::lay_ring(
        tool,
        (unit.pos_x >> pixel_shift) / cell_pixels - width / 2,
        (unit.pos_z >> pixel_shift) / cell_pixels - depth / 2,
        width,
        depth,
        false
    );
}

/// Gives a queued order for a building at each place laid. A place that cannot be built on is
/// left out. The first gives the sound of an accepted site.
void give_tool(BattleGesture& input) {
    auto& state = input.state;
    const auto slots = state.build_tool.layout.slots;
    auto orders = state.named_build;
    const PickedPlace kept(state.game);
    std::size_t given = 0;
    for (const auto& slot : slots) {
        if (!pick_site(state, slot.x, slot.z))
            continue;
        const sim::orders::MobileBuildSource source{.select_bits = shift_key};
        (void)sim::orders::sim_issue_mobile_build(
            source,
            0,
            state.game,
            state.definitions.data(),
            static_cast<int32_t>(state.definitions.size()),
            state.order_queue,
            orders
        );
        if (given++ == 0)
            orders.play_build_sound(
                orders.context,
                sim::construction::accepted_site_sound.data(),
                sim::construction::site_sound_priority,
                sim::construction::site_sound_flag,
                sim::construction::site_sound_volume
            );
    }
    *state.report << "Laid " << given << " of " << slots.size() << " buildings.\n";
}

/// How many cells of a footprint at a cell stand on a sacred stone, or 0 when it may not be
/// built there.
[[nodiscard]] int32_t stone_cells(Setup& state, const KingdomsUnitDef& type, int32_t x, int32_t z) {
    int32_t covered = 0;
    for (int32_t row = 0; row < type.footprint_z; ++row)
        for (int32_t column = 0; column < type.footprint_x; ++column) {
            const int32_t at_x = x + column;
            const int32_t at_z = z + row;
            if (at_x < 0 || at_z < 0 || at_x >= state.game.map_tiles_x ||
                at_z >= state.game.map_tiles_y)
                return 0;
            covered += sim::map::map_cell_is_sacred(state.env.map, at_x, at_z) ? 1 : 0;
        }
    return covered;
}

/// Leaves only one of the local player's units selected, or puts every mark back.
class SingleSelection {
  public:

    explicit SingleSelection(Setup& state) {
        visit_selected(state, [&](KingdomsUnit& unit) { units_.push_back(&unit); });
        for (auto* unit : units_)
            unit->flags &= ~sim::core::walk::selected_mark;
    }

    SingleSelection(const SingleSelection&) = delete;
    SingleSelection& operator=(const SingleSelection&) = delete;

    ~SingleSelection() {
        for (auto* unit : units_)
            unit->flags |= sim::core::walk::selected_mark;
    }

    [[nodiscard]] std::span<KingdomsUnit* const> units() const { return units_; }

    /// Selects one unit for as long as a call takes.
    template <class Give>
    void with(KingdomsUnit& unit, Give&& give) {
        unit.flags |= sim::core::walk::selected_mark;
        give();
        unit.flags &= ~sim::core::walk::selected_mark;
    }

  private:

    std::vector<KingdomsUnit*> units_{};
};

/// The selected units a move moves.
[[nodiscard]] std::vector<KingdomsUnit*> movers(Setup& state) {
    std::vector<KingdomsUnit*> units;
    visit_selected(state, [&](KingdomsUnit& unit) {
        if (unit.motion != 0 && unit.seat_byte == state.game.local_seat)
            units.push_back(&unit);
    });
    return units;
}

[[nodiscard]] formation::Place pointer_place(const KingdomsGame& game) {
    return {
        static_cast<double>(game.point_x >> pixel_shift),
        static_cast<double>(game.point_y >> pixel_shift)
    };
}

/// Gives each unit a move to its place on the line.
void give_drawn_move(BattleGesture& input, const DrawnMove& drawn) {
    auto& state = input.state;
    auto& game = state.game;
    const auto units = movers(state);
    std::vector<formation::Place> standing;
    for (const auto* unit : units)
        standing.push_back(
            {static_cast<double>(unit->pos_x >> pixel_shift),
             static_cast<double>(unit->pos_z >> pixel_shift)}
        );
    const auto places = formation::spread_along(drawn.line, units.size());
    const auto shares = formation::share_places(standing, places);
    const PickedPlace kept(game);
    {
        SingleSelection alone(state);
        for (std::size_t index = 0; index < shares.size(); ++index) {
            const auto& place = places[shares[index]];
            pick_point(
                state,
                static_cast<int32_t>(std::lround(place.x)),
                static_cast<int32_t>(std::lround(place.z))
            );
            alone.with(*units[index], [&] {
                int32_t point[] = {game.point_x, game.point_z, game.point_y};
                sim::orders::sim_issue_build_or_move(
                    game,
                    input.world.tables,
                    {.flags = game.mouse_keys & shift_key},
                    move_order,
                    0,
                    point,
                    0,
                    false,
                    false,
                    input.collected,
                    input.selected,
                    input.dispatch.random_state,
                    input.dispatch.crt_seed,
                    input.issue
                );
            });
        }
    }
    *state.report << "Drew a move for " << shares.size() << " units.\n";
    input.report_orders();
}

} // namespace

bool note_placement_keys(Setup& state) {
    auto& tool = state.build_tool;
    if (!state.view_rules.build_tools.enabled)
        return false;
    using oa::ui::key_bindings::Phase;
    bool taken = false;
    for (const auto& event : state.battle_keys.published()) {
        const bool down = event.phase == Phase::pressed || event.phase == Phase::active;
        if (event.action == "build.line") {
            state.build_line_held =
                event.phase != Phase::released && event.phase != Phase::inactive;
            // Letting the key go drops what was laid without giving it.
            if (!state.build_line_held)
                drop_tool(tool);
            taken = true;
        } else if (
            state.build_line_held && (down || event.phase == Phase::repeated) &&
            (event.action == "build.spacing-up" || event.action == "build.spacing-down")
        ) {
            placement::change_spacing(tool, event.action == "build.spacing-up" ? 1 : -1);
            lay_tool(state);
            taken = true;
        }
    }
    return taken;
}

void snap_building_site(Setup& state) {
    const auto& snap = state.view_rules.click_snap;
    const auto* type = placed_type(state);
    if (!snap.enabled || type == nullptr || state.build_tool.drawing_line || override_held(state))
        return;
    const auto radius = placement::click_snap_radius(snap.mex_default, snap.mex_max);
    const auto& yard = state.types.units.at(type->id).assets.yard;
    if (radius == 0 || yard.empty() || (yard.front() & sim::map::yard_sacred_site) == 0)
        return;
    auto& game = state.game;
    const std::array<int32_t, 2> cell{
        (game.point_x >> pixel_shift) / cell_pixels, (game.point_y >> pixel_shift) / cell_pixels
    };
    const auto found = placement::snap_cell(
        cell,
        radius,
        static_cast<double>(game.point_x >> pixel_shift),
        static_cast<double>(game.point_y >> pixel_shift),
        [&](int32_t x, int32_t z) {
            return stone_cells(state, *type, x - type->footprint_x / 2, z - type->footprint_z / 2);
        }
    );
    if (!found)
        return;
    // An even footprint is centred on the line between two cells, an odd one on a cell's middle.
    const auto middle = [](int32_t at, int32_t size) {
        return at * cell_pixels + (size % 2 == 0 ? 0 : cell_pixels / 2);
    };
    pick_point(
        state, middle((*found)[0], type->footprint_x), middle((*found)[1], type->footprint_z)
    );
}

void follow_build_tool(Setup& state) {
    auto& tool = state.build_tool;
    const auto* type = placed_type(state);
    if (!state.view_rules.build_tools.enabled || type == nullptr) {
        drop_tool(tool);
        return;
    }
    auto& game = state.game;
    tool.footprint_x = std::max<int32_t>(type->footprint_x, 1);
    tool.footprint_z = std::max<int32_t>(type->footprint_z, 1);
    if (tool.drawing_line) {
        tool.end_x = game.point_x >> pixel_shift;
        tool.end_z = game.point_y >> pixel_shift;
        lay_tool(state);
        return;
    }
    tool.ring = false;
    tool.layout.slots.clear();
    if (!state.build_line_held)
        return;
    pick_battle_pointer(state);
    if (game.hover_unit == 0)
        return;
    tool.ring = true;
    tool.ring_unit = game.hover_unit;
    lay_tool(state);
}

bool click_build_tool(BattleGesture& input) {
    auto& state = input.state;
    auto& tool = state.build_tool;
    if (!state.view_rules.build_tools.enabled || !state.build_line_held ||
        placed_type(state) == nullptr)
        return false;
    if (tool.ring) {
        give_tool(input);
        return true;
    }
    auto& game = state.game;
    if (tool.drawing_line) {
        // The row drawn so far is given, and the next one starts here. A grid ends.
        if (tool.grid && tool.layout.slots.empty())
            *state.report << "Grid too large.\n";
        give_tool(input);
        if (tool.grid) {
            drop_tool(tool);
            return true;
        }
    }
    tool.drawing_line = true;
    tool.start_x = tool.end_x = game.point_x >> pixel_shift;
    tool.start_z = tool.end_z = game.point_y >> pixel_shift;
    lay_tool(state);
    return true;
}

bool draw_build_tool(Setup& state, const std::function<void()>& draw) {
    const auto& tool = state.build_tool;
    if ((!tool.drawing_line && !tool.ring) || tool.layout.slots.empty())
        return false;
    const PickedPlace kept(state.game);
    for (const auto& slot : tool.layout.slots) {
        (void)pick_site(state, slot.x, slot.z);
        draw();
    }
    return true;
}

bool draw_move(BattleGesture& input, const MenuEvent& event) {
    auto& state = input.state;
    auto& game = state.game;
    auto& drawn = state.drawn_move;
    using Kind = MenuEvent::Kind;
    if (!state.view_rules.move_formations.enabled || state.recorded) {
        drawn = {};
        return false;
    }
    if (event.kind == Kind::press) {
        if (drawn.pressed) {
            // Another button gives the line up, and does nothing else.
            drawn = {};
            return true;
        }
        // The button that gives a move now: the left one for an armed Move, and for a plain click
        // the one the player's settings give orders with.
        const bool right_orders = state.options.use_left_click == 0;
        const bool moves = game.order_mode == move_order
                               ? !event.right
                               : game.order_mode == plain_order && event.right == right_orders;
        if (!moves || !override_held(state) || game.hover_unit != 0 || movers(state).size() < 2)
            return false;
        drawn = {
            .pressed = true,
            .right = event.right,
            .press_x = event.x,
            .press_y = event.y,
            .line = {pointer_place(game)}
        };
        return true;
    }
    if (!drawn.pressed)
        return false;
    if (std::hypot(event.x - drawn.press_x, event.y - drawn.press_y) >= draw_distance)
        drawn.moved = true;
    const auto here = pointer_place(game);
    const auto& last = drawn.line.back();
    if (std::hypot(here.x - last.x, here.z - last.z) >= point_distance)
        drawn.line.push_back(here);
    if (event.kind != Kind::release || event.right != drawn.right)
        return true;
    const auto line = std::exchange(drawn, {});
    // A press that did not draw gives the plain move to where it was.
    give_drawn_move(input, line);
    if ((game.mouse_keys & shift_key) == 0 && game.order_mode == move_order)
        ui::hud::reset_order(input.desktop);
    return true;
}

void mark_drawn_move(Setup& state, const std::function<void(const sim::map::CellPoint&)>& mark) {
    const auto& drawn = state.drawn_move;
    if (!drawn.pressed || !drawn.moved)
        return;
    const PickedPlace kept(state.game);
    for (const auto& place : formation::spread_along(drawn.line, movers(state).size())) {
        pick_point(
            state,
            static_cast<int32_t>(std::lround(place.x)),
            static_cast<int32_t>(std::lround(place.z))
        );
        mark({state.game.point_x, state.game.point_z, state.game.point_y});
    }
}

} // namespace oa::kingdoms::app::match_calls
