// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit scripts. The shared machine steps a script, reads the shared
// unit values, and loads a script file. Two routines are named here and have
// no body yet. The other groups name none.
#pragma once

#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/pieces.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/sim/script/values.hpp"
#include "oa/kingdoms/sim/script/wind.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script {

/// Names of the routines declared here that have no body yet.
///
/// The machine, the unit values, the script file, the piece flags and the
/// wind call declare none, so this is the call group's list.
///
/// @return those names
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return calls::not_implemented_routines();
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::script
