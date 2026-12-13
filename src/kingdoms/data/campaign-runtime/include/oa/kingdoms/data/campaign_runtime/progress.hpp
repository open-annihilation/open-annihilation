// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign files, the iron plague check, and the result at the end of a mission.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::campaign_runtime::progress {

/// How many routines of this unit are named and still have no body.
inline constexpr std::size_t not_implemented_count = 4;

/// Names the routines of this unit that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Answers whether the iron plague campaign can be opened.
[[nodiscard]] bool campaign_has_iron_plague();

/// Releases the campaign file list once, when the program exits.
void campaign_free_file_list();

} // namespace oa::kingdoms::data::campaign_runtime::progress
