// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The campaign while a mission is played. No routine of this unit is named.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::campaign_runtime::instance {

/// How many routines of this unit are named and still have no body.
inline constexpr std::size_t not_implemented_count = 0;

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit names none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::campaign_runtime::instance
