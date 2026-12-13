// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign books and the iron plague check. One unit names no routine.
// The other names two, and neither has a body yet.
#pragma once

#include "oa/kingdoms/data/campaign_runtime/instance.hpp"
#include "oa/kingdoms/data/campaign_runtime/progress.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::campaign_runtime {

/// How many routines of this module are named and still have no body.
inline constexpr std::size_t not_implemented_count =
    instance::not_implemented_count + progress::not_implemented_count;

static_assert(not_implemented_count == 2);

/// Names the routines that have no body yet, the live campaign first.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::data::campaign_runtime
