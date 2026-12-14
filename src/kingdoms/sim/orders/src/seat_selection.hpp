// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat and screen walks used to choose and issue commands.
#pragma once

#include "oa/kingdoms/sim/orders/issue_orders.hpp"

namespace oa::kingdoms::sim::orders::seat_selection {

inline constexpr uint32_t k_unit_stride = sizeof(KingdomsUnit);

/// Whole signed coordinate of a point on the map.
[[nodiscard]] inline int32_t high_word(int32_t packed) noexcept {
    constexpr int32_t k_word_shift = 16;
    return static_cast<int32_t>(
        static_cast<int16_t>(static_cast<uint32_t>(packed) >> k_word_shift)
    );
}

/// Live units that can take orders.
[[nodiscard]] inline bool live_free(uint32_t flags) noexcept {
    return (flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (flags & k_order_held) == 0;
}

/// The subset that is selected.
[[nodiscard]] inline bool live_selected(uint32_t flags) noexcept {
    return live_free(flags) && (flags & k_order_selected) != 0;
}

/// Inclusive unit addresses of the local seat.
struct Window {
    uint32_t begin{};
    uint32_t end{};
    bool empty{true};
};

/// Returns an empty window when the beginning follows the end.
[[nodiscard]] Window local_window(const KingdomsGame& game) noexcept;

/// Resolves a checked unit address in the match's pool.
[[nodiscard]] KingdomsUnit&
unit_at(const KingdomsGame& game, const IssueTables& tables, uint32_t address);

/// Sets first and count to the local seat's inclusive run, or returns false for an empty run.
[[nodiscard]] bool seat_run(
    const KingdomsGame& game, const IssueTables& tables, KingdomsUnit*& first, uint32_t& count
);

/// Counts selected live units that are free to take orders.
[[nodiscard]] int32_t selected_count(const KingdomsGame& game, const IssueTables& tables);

/// Tests the projected unit position against the inclusive screen rectangle.
[[nodiscard]] bool unit_in_drag_box(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
) noexcept;

} // namespace oa::kingdoms::sim::orders::seat_selection
