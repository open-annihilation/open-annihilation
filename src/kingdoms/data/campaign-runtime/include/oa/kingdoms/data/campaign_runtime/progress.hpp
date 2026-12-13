// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign books and the iron plague check. Two routines are named, and
// neither has a body yet.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::campaign_runtime::progress {

/// How many routines of this unit are named and still have no body.
inline constexpr std::size_t not_implemented_count = 2;

/// Names the routines of this unit that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::campaign_runtime::progress
