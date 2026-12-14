// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting view and cursor visibility.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::view {

/// Mission entry kind and player index for the initial camera position.
inline constexpr int32_t start_entry_kind = 1;
inline constexpr int32_t start_entry_index = 0;
/// Set the origin immediately at match start.
inline constexpr int32_t start_view_glide = 0;

/// Lists the starting view and cursor visibility routines without bodies.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> start_and_cursor_not_implemented() noexcept;

} // namespace oa::kingdoms::present::view
