// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit values a script reads and writes. Selectors 1 through 20 are the
// shared values. This group adds no routine.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::values {

/// Highest selector a Kingdoms unit script reads. The shared values stop earlier.
inline constexpr int32_t last_unit_value = 46;

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::values
