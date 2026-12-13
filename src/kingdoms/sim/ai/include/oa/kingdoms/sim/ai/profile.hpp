// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The computer profile, and the two margins a build-grid step adds.
// The grid seed still takes the other game's records, so it is not called here.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::profile {

/// Cells added to a land build-grid step.
inline constexpr int32_t land_grid_margin = 6;

/// Cells added to a water build-grid step.
inline constexpr int32_t water_grid_margin = 9;

/// Names of this group that have no body yet.
///
/// sim_load_default_ai loads the computer profile for each computer seat,
/// and the fallback profile when the mission file is missing.
///
/// @return those names; sim_load_default_ai is the only one
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::profile
