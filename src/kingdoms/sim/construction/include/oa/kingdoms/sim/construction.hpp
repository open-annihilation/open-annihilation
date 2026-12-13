// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A click that accepts or refuses a building site, and the sounds that click
// plays. This library declares no routine.
#pragma once

#include "oa/kingdoms/sim/construction/site_click.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::construction {

/// Names of the site-click routines declared here that have no body yet.
///
/// @return those names; this module declares none
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return site_click_not_implemented;
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::construction
