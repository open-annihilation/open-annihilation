// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines, rectangles, and a point-in-polygon test. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lines, rectangles, and a point-in-polygon test.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_05() noexcept;

} // namespace oa::kingdoms::present::core
