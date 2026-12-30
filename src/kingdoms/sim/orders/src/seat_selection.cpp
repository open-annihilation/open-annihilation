// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat and screen walks used to choose and issue commands.
#include "seat_selection.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/sim/selection_shared.hpp"

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::signed_high_word;

namespace seat_selection {

[[nodiscard]] Window local_window(const KingdomsGame& game, bool seat_slots) noexcept {
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    const KingdomsPlayer& player = game.players[game.local_seat];
    Window window;
    window.begin = player.units_begin;
    window.end = player.units_end;
    window.empty = window.begin > window.end;
    if (seat_slots && !window.empty) {
        const auto base = game.unit_array_begin;
        if (base > game.unit_array_end || window.end > (game.unit_array_end - base) / k_unit_stride)
            not_implemented("local unit range");
        window.begin = base + window.begin * k_unit_stride;
        window.end = base + window.end * k_unit_stride;
    }
    return window;
}

[[nodiscard]] KingdomsUnit&
unit_at(const KingdomsGame& game, const IssueTables& tables, uint32_t address) {
    const uint32_t begin = game.unit_array_begin;
    const uint32_t end = game.unit_array_end;
    if (address == 0 || address < begin || address > end || tables.units == nullptr)
        not_implemented("unit pool");
    const uint32_t delta = address - begin;
    if (delta % k_unit_stride != 0)
        not_implemented("unit pool");
    const uint32_t slot = delta / k_unit_stride;
    if (slot >= tables.unit_count)
        not_implemented("unit pool");
    return tables.units[slot];
}

/// The local seat's inclusive window as a run of units. False when the window is empty.
[[nodiscard]] bool seat_run(
    const KingdomsGame& game, const IssueTables& tables, KingdomsUnit*& first, uint32_t& count
) {
    const Window window = local_window(game, tables.seat_slots);
    if (window.empty)
        return false;
    KingdomsUnit& begin = unit_at(game, tables, window.begin);
    const KingdomsUnit& end = unit_at(game, tables, window.end);
    first = &begin;
    count = static_cast<uint32_t>(&end - &begin) + 1u;
    return true;
}

[[nodiscard]] int32_t selected_count(const KingdomsGame& game, const IssueTables& tables) {
    KingdomsUnit* first = nullptr;
    uint32_t count{};
    if (!seat_run(game, tables, first, count))
        return 0;
    return oa::sim::selection_shared::count_where(first, count, [](const KingdomsUnit& unit) {
        return live_selected(unit.flags);
    });
}

/// A unit's whole map numbers, for the shared screen-box test.
struct UnitMapAccess {
    [[nodiscard]] static int32_t map_x(const KingdomsUnit& unit) noexcept {
        return signed_high_word(unit.pos_x);
    }

    [[nodiscard]] static int32_t map_y(const KingdomsUnit& unit) noexcept {
        return signed_high_word(unit.pos_y);
    }

    [[nodiscard]] static int32_t map_z(const KingdomsUnit& unit) noexcept {
        return signed_high_word(unit.pos_z);
    }
};

[[nodiscard]] bool unit_in_drag_box(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
) noexcept {
    const oa::sim::selection_shared::ScreenBox box{left, right, top, bottom};
    return oa::sim::selection_shared::unit_in_screen_box<KingdomsUnit, UnitMapAccess>(
        unit, box, game.view_x, game.view_y, 0, 0
    );
}

} // namespace seat_selection

void order_drag_rectangle(
    const KingdomsGame& game, int32_t& left, int32_t& right, int32_t& top, int32_t& bottom
) {
    const oa::sim::selection_shared::ScreenBox box = oa::sim::selection_shared::screen_box(
        signed_high_word(game.drag_x0),
        signed_high_word(game.drag_z0),
        signed_high_word(game.drag_y0),
        signed_high_word(game.drag_x1),
        signed_high_word(game.drag_z1),
        signed_high_word(game.drag_y1),
        game.view_x,
        game.view_y,
        0,
        0
    );
    left = box.min_x;
    right = box.max_x;
    top = box.min_y;
    bottom = box.max_y;
}

} // namespace oa::kingdoms::sim::orders
