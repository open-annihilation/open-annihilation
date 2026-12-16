// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit scripts. Loading a script file is the script reader.
// The call group clamps a turn, places and queries pieces,
// updates the occupy code and flies detached pieces.
// The piece group checks the owning unit's carry chain.
#pragma once

#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/pieces.hpp"
#include "oa/kingdoms/sim/script/program.hpp"
#include "oa/kingdoms/sim/script/unit_host.hpp"
#include "oa/kingdoms/sim/script/values.hpp"
#include "oa/kingdoms/sim/script/wind.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script {

/// Lists the routines without a body.
///
/// @return names of the pending piece operations
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    static_assert(calls::not_implemented_routines().empty());
    static_assert(machine::not_implemented_routines().empty());
    static_assert(values::not_implemented_routines().empty());
    static_assert(program::not_implemented_routines().empty());
    static_assert(wind::not_implemented_routines().empty());
    return pieces::not_implemented_routines();
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::script
