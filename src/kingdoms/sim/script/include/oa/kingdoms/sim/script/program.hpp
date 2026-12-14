// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Script loading and machine setup.
#pragma once

#include "oa/formats/cob.hpp"
#include "oa/sim/script_vm.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::program {

/// A unit or mission script's copied title and execution state.
struct ScriptOwner {
    std::string_view title{};
    oa::sim::script_vm::Vm machine;
};

/// Copies the title through its terminator and starts a stopped Kingdoms machine.
///
/// @param title zero-terminated name of the script owner
/// @param[out] storage dedicated room for the copy, including its terminator,
///        valid for the owner's lifetime
/// @param host piece and unit operations, valid for the owner's lifetime
/// @param time_scale scheduler ticks per second
/// @param hooks unit and mission instruction bindings
/// @return the named owner, with no program attached
[[nodiscard]] ScriptOwner cob_init_script_owner(
    const char* title,
    std::span<char> storage,
    oa::sim::script_vm::Host& host,
    int32_t time_scale,
    oa::sim::script_vm::MachineHooks hooks
);

/// Attaches a loaded script, keeping its identity and clearing its piece motion.
///
/// @param[in,out] owner stopped machine whose script is changing
/// @param image decoded script, valid until detached or replaced, or null to
///        release the script while retaining identity, statics and motion
void cob_alloc_script_state(ScriptOwner& owner, const oa::formats::cob::CobProgram* image);

/// Reads a Kingdoms script and records the identity of its original file bytes.
///
/// @param bytes complete file from the script store
/// @return decoded image with resolved names, or the reader's error
[[nodiscard]] oa::base::bytes::Decoded<oa::formats::cob::CobProgram>
cob_load_script_blob(std::span<const uint8_t> bytes);

/// Lists pending script loading and setup operations.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::program
