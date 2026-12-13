// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture emitters: building one by name, copying a spray or a line of lightning, and the effect
// picture's colours. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::effects {

/// Names this unit's routines that have no body yet.
///
/// @return those names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_render_effects_03() noexcept;

} // namespace oa::kingdoms::present::effects
