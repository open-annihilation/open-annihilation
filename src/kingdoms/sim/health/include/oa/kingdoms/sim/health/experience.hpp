// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Experience stored from a veteran level. This unit declares no routine.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::health {

/// No named routine of this unit is implemented yet.
inline constexpr std::array<std::string_view, 0> experience_not_implemented = {};

/// Half a veteran level, added before the level is multiplied by the definition's experience.
inline constexpr double level_half = 0.5;

} // namespace oa::kingdoms::sim::health
