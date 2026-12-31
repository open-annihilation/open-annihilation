// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Experience stored from a veteran level.

#include "oa/kingdoms/sim/health.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace oa::kingdoms::sim::health {
namespace {

/// Sign bit of a binary32 value.
constexpr uint32_t float_sign_bit = 0x80000000u;

/// Magnitude of an infinity. A larger magnitude is not a number.
constexpr uint32_t float_infinity_magnitude = 0x7f800000u;

/// True when the override does not replace the level.
///
/// Zero of either sign, and a value that is not a number, leave the level in
/// force. An infinity is a number and does replace it.
[[nodiscard]] bool override_absent(float value) noexcept {
    const uint32_t magnitude = std::bit_cast<uint32_t>(value) & ~float_sign_bit;
    return magnitude == 0u || magnitude > float_infinity_magnitude;
}

} // namespace

int32_t
veteran_level(const KingdomsUnit& unit, const KingdomsUnitDef& definition, int32_t limit) noexcept {
    if ((definition.special_flags & OA_KINGDOMS_SPECIAL_NO_VETERAN) != 0)
        return 0;
    if (!override_absent(unit.level_override))
        return limit;
    const auto step = static_cast<int32_t>(definition.experience);
    if (!step || (step == -1 && unit.experience == std::numeric_limits<int32_t>::min())) {
        std::fputs("invalid veteran experience step\n", stderr);
        std::abort();
    }
    return std::min(unit.experience / step, limit);
}

int32_t veteran_level(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    int32_t limit,
    const oa::data::match_rules::VeterancyModel& model
) noexcept {
    if (model.enabled && override_absent(unit.level_override)) {
        const int32_t rewarded = std::max(
            model.damage_dealt_cap.value_or(highest_veteran_level), model.damage_taken_cap
        );
        limit = std::min(rewarded, highest_veteran_level);
    }
    return veteran_level(unit, definition, limit);
}

void set_veteran_level(
    KingdomsUnit& unit, const KingdomsUnitDef& definition, int32_t level
) noexcept {
    if ((definition.special_flags & OA_KINGDOMS_SPECIAL_NO_VETERAN) != 0)
        return;
    if (!override_absent(unit.level_override))
        return;
    const double shifted = static_cast<double>(level) + level_half;
    const int32_t step = static_cast<int32_t>(definition.experience);
    const double scaled = shifted * static_cast<double>(step);
    unit.experience = oa::base::game_math::truncate_low32(scaled);
}

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::health
