// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

namespace oa::sim::ai_shared {

/// Seeds land and water build grids in order, centring each phase around zero.
/// @tparam Grid the caller's step, phase and margin record
/// @tparam Draw bounded random draw from the match
/// @param land_margin spacing added to the land grid
/// @param water_margin spacing added to the water grid
/// @param draw returns a draw below the supplied bound
/// @return land and water grids, using four draws for each
template <class Grid, class Draw>
[[nodiscard]] std::array<Grid, 2>
seed_grids(uint32_t land_margin, uint32_t water_margin, Draw draw) noexcept {
    constexpr uint32_t land_limit = 10;
    constexpr uint32_t water_limit = 20;
    const auto seed = [&draw](uint32_t margin, uint32_t x_limit) {
        constexpr uint32_t z_limit = 3;
        const auto step = [&](uint32_t limit) {
            constexpr uint32_t spacing = 8;
            const auto roll = draw(limit);
            return static_cast<int16_t>(
                static_cast<uint16_t>(roll + static_cast<uint16_t>(margin) + spacing)
            );
        };
        const auto phase = [&](int16_t span) {
            const auto roll = draw(static_cast<uint32_t>(span));
            return static_cast<int16_t>(
                static_cast<uint16_t>(roll - static_cast<uint32_t>(span / 2))
            );
        };
        Grid grid{};
        grid.margin = static_cast<int32_t>(margin);
        grid.step_x = step(x_limit);
        grid.step_z = step(z_limit);
        grid.phase_x = phase(grid.step_x);
        grid.phase_z = phase(grid.step_z);
        return grid;
    };
    return {seed(land_margin, land_limit), seed(water_margin, water_limit)};
}

/// Restores each type's base weight, ownership counts and unlocked profile defaults.
/// @tparam Tables storage for the seat, optionally including finished counts
/// @tparam Classify determines structure and builder status in the caller's type records
/// @param[out] tables per-type arrays, each long enough for count entries
/// @param count definition count, including slot zero
/// @param classify returns the two independent flags for one definition index
template <class Tables, class Classify>
void reset_tables(Tables& tables, uint32_t count, Classify classify) noexcept {
    constexpr int32_t structure_weight = 40;
    constexpr int32_t builder_weight = 20;
    constexpr uint8_t full_weight = 100;
    constexpr int32_t unlimited = -1;
    for (uint32_t i = 0; i < count; ++i) {
        const auto [structure, builder] = classify(i);
        using Weight = std::remove_reference_t<decltype(tables.base_weights[i])>;
        using Limit = std::remove_reference_t<decltype(tables.limits[i])>;
        tables.base_weights[i] = static_cast<Weight>(
            (structure ? structure_weight : 0) + (builder ? builder_weight : 0)
        );
        tables.owned_counts[i] = 0;
        if constexpr (requires { tables.finished_counts[i]; })
            tables.finished_counts[i] = 0;
        tables.weight_percent[i] = full_weight;
        tables.weight_locked[i] = 0;
        tables.limits[i] = static_cast<Limit>(unlimited);
        tables.limit_locked[i] = 0;
    }
}
} // namespace oa::sim::ai_shared
