// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms settings for the shared script machine.
#pragma once

#include "oa/kingdoms/core/unit.hpp"
#include "oa/sim/script_vm.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {
struct OrderQueueHooks;
}

namespace oa::kingdoms::sim::script::machine {

/// Threads one Kingdoms machine runs.
inline constexpr std::size_t thread_count = 16;

/// Piece-flag instruction. Pops nothing and passes the flag 1.
/// The instruction 0x1000a000 passes 0.
inline constexpr uint32_t piece_flag = 0x10009000U;
/// Shift left.
inline constexpr uint32_t shift_left = 0x10039000U;
/// Arithmetic shift right.
inline constexpr uint32_t arithmetic_shift_right = 0x1003a000U;
/// Signed remainder.
inline constexpr uint32_t signed_remainder = 0x1003b000U;
/// Play a named sound and push what it returns.
inline constexpr uint32_t play_sound = 0x10072000U;
/// Run a mission command and push what it returns.
inline constexpr uint32_t mission_command = 0x10073000U;
/// A piece and a string.
inline constexpr uint32_t piece_string = 0x10074000U;
/// A piece query.
inline constexpr uint32_t piece_query = 0x10075000U;

/// Configures the shared machine for Kingdoms scripts.
///
/// The host clears the piece flag through dont_shadow. The set_piece_flag
/// hook handles the instruction that sets it. String operands are indices
/// into the loaded script's string table.
///
/// @param time_scale scheduler ticks per second
/// @param hooks operations on the owning unit and mission
/// @return the thread count, timing, selectors and instruction bindings
[[nodiscard]] oa::sim::script_vm::MachineProfile
profile(int32_t time_scale, oa::sim::script_vm::MachineHooks hooks) noexcept;

/// Instructions the scripts of one unit may run in one step. The original has no such limit, and
/// one script that never sleeps holds the battle for good. The longest step of an installed
/// script runs fewer than 3000.
inline constexpr std::size_t step_instructions = std::size_t{1} << 18;
/// Instructions all units' scripts may run in one tick of the match before each step is held to
/// `least_instructions`.
inline constexpr std::size_t tick_instructions = std::size_t{1} << 20;
/// Instructions a step may always run, however much the tick has used. No installed script
/// reaches it.
inline constexpr std::size_t least_instructions = std::size_t{1} << 13;

/// What the scripts of a match have run in the present tick. It counts instructions and no time,
/// so every machine and every replay stops the same script at the same instruction.
struct Allowance {
    uint32_t tick{};    ///< the match's tick
    std::size_t used{}; ///< instructions run in that tick
};

/// Steps every script of one unit.
///
/// A script that an instruction stops, or that runs past the allowance, ends there: a mod can
/// hold any instruction, and another machine's record can start any function with any numbers.
/// The unit's other scripts go on, at the next step at the latest.
/// @param[in,out] machine the unit's machine
/// @param elapsed scheduler ticks since the previous step
/// @param[in,out] allowance the match's count
void step_scripts(oa::sim::script_vm::Vm& machine, uint32_t elapsed, Allowance& allowance);

/// Runs one function at once and reads its first four stack slots back. A function that an
/// instruction stops, or that runs past the allowance, ends there with the values it has.
/// @param[in,out] machine the unit's machine
/// @param index function in program order, negative for one the script lacks
/// @param[in,out] values the values given and replaced; a null one gives 0
/// @param[in,out] allowance the match's count
/// @return whether the function was entered
bool query_script(
    oa::sim::script_vm::Vm& machine,
    int32_t index,
    const std::array<int32_t*, 4>& values,
    Allowance& allowance
);

/// Announces a named unit script with no arguments, including a missing index.
/// @param actor unit reference in the match
/// @param names function table of the actor's loaded script
/// @param name function to announce
/// @param hooks match sender, required even when lookup returns -1
void post_script_event(
    oa_ref32 actor,
    std::span<const char* const> names,
    const char* name,
    const orders::OrderQueueHooks& hooks
);

} // namespace oa::kingdoms::sim::script::machine
