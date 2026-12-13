// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hail and circle particles, the spray and visible-particle draws, the effect grid, and effect
// copies. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_06() noexcept;

} // namespace oa::kingdoms::present::effects
