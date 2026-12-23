// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The log line for a fault in a unit script's own code
// (sim::script_vm::ScriptFault): a faulty piece instruction the script ran
// past, with a piece or axis outside the script or values missing from the
// stack, or a word where the script ended, one that is no instruction or one
// past the code. The script goes on, or ends, as in 3.1c, and the match keeps
// the fault once per unit type and script
// (sim::match_runtime::ScriptFaultLog); the line names the unit type, its
// script file, the script and the instruction, and the piece or the code
// word, so that a mod's author can find it.
#pragma once

#include "oa/sim/match_runtime/script.hpp"

#include <string>
#include <string_view>

namespace oa::app {

/// Words a script fault as a line for the log.
///
/// @param unit_name the unit type's name
/// @param script_path the unit type's script file
/// @param note the fault, its program and its script
/// @return the line, without a newline
[[nodiscard]] std::string script_fault_line(
    std::string_view unit_name,
    std::string_view script_path,
    const sim::match_runtime::ScriptFaultNote& note
);

} // namespace oa::app
