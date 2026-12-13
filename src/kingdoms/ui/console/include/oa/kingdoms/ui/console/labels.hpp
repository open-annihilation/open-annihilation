// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How many status labels Kingdoms registers. No routine of this unit is named.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::console {

/// Status labels registered before the ground, air and order blocks.
inline constexpr std::size_t ready_label_count = 1;

/// Ground-unit status labels.
inline constexpr std::size_t ground_label_count = 25;

/// Aircraft status labels.
inline constexpr std::size_t air_label_count = 27;

/// Order and unit-state labels used by every unit.
inline constexpr std::size_t order_label_count = 24;

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::ui::console
