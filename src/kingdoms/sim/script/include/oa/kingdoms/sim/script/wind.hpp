// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A wind change starts one script. The shared call table has no such name.
// This group adds no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::wind {

/// Script started when the wind changes and the unit's definition allows it.
inline constexpr const char* wind_change_name = "WindChange";

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::wind
