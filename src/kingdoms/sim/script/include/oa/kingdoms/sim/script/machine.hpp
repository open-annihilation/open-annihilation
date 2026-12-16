// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms settings for the shared script machine.
#pragma once

#include "oa/kingdoms/core/unit.hpp"
#include "oa/sim/script_vm.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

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

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::machine
