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
#include "oa/sim/unit_spawn/spawn_runtime.hpp"

#include <span>
#include <string>
#include <string_view>
#include <vector>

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

/// Words the unit types a match disabled for a malformed script file
/// (scripts.hardened-interpreter) as chat lines.
///
/// A type with no script file is not among them.
///
/// @param types the match's loaded types, by type index
/// @param names each type's display name, by type index; a type past them has none
/// @return two lines a type for the first 16, then one that counts the others
[[nodiscard]] std::vector<std::string> disabled_type_lines(
    std::span<const sim::unit_spawn::LoadedType> types, std::span<const std::string_view> names
);

} // namespace oa::app
