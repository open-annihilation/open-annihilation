// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A span row and an image block; the unit's other picture draws are engine code this library does not link yet. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// A span row and an image block; the unit's other picture draws are engine code this library does not link yet.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_01() noexcept;

} // namespace oa::kingdoms::present::core
