// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <stdint.h>

namespace oa::sim::unit_tests_shared {

/// Results of the game's capability, occupancy and seat tests.
struct RepairRules {
    bool can_repair{};
    bool aircraft{};
    bool amphibious{};
    bool target_allowed{};
};

/// Tests damage and reach for a repair order.
/// @param e unit and definition fields in whole height units
/// @param rules capabilities of the builder and permission to repair the target
/// @return whether the builder can reach and repair the target
template <class Eligibility>
[[nodiscard]] bool can_repair_target(const Eligibility& e, RepairRules rules) noexcept {
    if (!rules.can_repair || e.target_health == e.target_max_health || !rules.target_allowed)
        return false;
    const int32_t top = static_cast<int32_t>(e.target_height) + static_cast<int32_t>(e.target_y);
    const int32_t sea = e.sea_level;
    if (rules.aircraft)
        return rules.amphibious || top >= sea;
    return top >= sea - static_cast<int32_t>(e.source_waterline);
}

/// Results of the game's carrier, cargo and seat tests.
struct LoadRules {
    bool can_load{};
    bool aircraft{};
    bool target_allowed{};
};

/// Tests space and clearance for a pickup.
/// @param e unit and definition fields with 16.16 heights and whole sea level
/// @param rules capabilities of the carrier and permission to take the cargo
/// @return whether the cargo fits and stands clear of the water
template <class Eligibility>
[[nodiscard]] bool can_load_target(const Eligibility& e, LoadRules rules) noexcept {
    if (!rules.target_allowed || !rules.can_load || e.loaded_count >= e.source_capacity)
        return false;
    if (!e.target_present || e.target_footprint > e.source_size)
        return false;
    if (!rules.aircraft && e.target_waterline >= 0)
        return false;
    constexpr int fractional_bits = 16;
    const auto top = static_cast<int32_t>(
        static_cast<uint32_t>(e.target_y_offset) + static_cast<uint32_t>(e.target_y)
    );
    return top > (static_cast<int32_t>(e.sea_level) << fractional_bits) &&
           e.target_progress == 0.0F;
}

} // namespace oa::sim::unit_tests_shared
