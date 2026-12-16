// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

namespace oa::data::save_bank {
struct Bank;
}

namespace oa::formats::cob {
struct CobProgram;
}

namespace oa::sim::script_vm {
class Vm;
}

namespace oa::sim::script_state {
struct MachineLayout;
}

namespace oa::app::shell {

/// Saves a script in the open blob of the match bank.
///
/// @param[in,out] bank bank with the script blob open
/// @param machine live machine owning the threads and piece state
/// @param image loaded program supplying the file identity
/// @param layout title's thread and piece layout
/// @return whether the complete script state was written
[[nodiscard]] bool write_script_state(
    data::save_bank::Bank& bank,
    const sim::script_vm::Vm& machine,
    const formats::cob::CobProgram& image,
    const sim::script_state::MachineLayout& layout
);

/// Restores a script only if the blob agrees with the attached program.
///
/// @param[in,out] bank bank with the script blob open
/// @param[in,out] machine destination machine, already bound to the program
/// @param image loaded program supplying the file identity and counts
/// @param layout title's thread and piece layout
/// @return whether the machine accepted the saved state
[[nodiscard]] bool read_script_state(
    data::save_bank::Bank& bank,
    sim::script_vm::Vm& machine,
    const formats::cob::CobProgram& image,
    const sim::script_state::MachineLayout& layout
);

} // namespace oa::app::shell
