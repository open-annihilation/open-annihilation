// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script machine. Stepping, saving and loading a thread are the shared
// machine. This group adds no routine.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::machine {

/// Threads one Kingdoms machine runs. The shared machine runs fewer.
inline constexpr std::size_t thread_count = 16;

/// Shift left. The shared stepper does not run this.
inline constexpr uint32_t shift_left = 0x10039000U;
/// Arithmetic shift right. The shared stepper does not run this.
inline constexpr uint32_t arithmetic_shift_right = 0x1003a000U;
/// Signed remainder. The shared stepper does not run this.
inline constexpr uint32_t signed_remainder = 0x1003b000U;
/// Play a named sound and push what it returns. The shared stepper does not run this.
inline constexpr uint32_t play_sound = 0x10072000U;
/// Run a mission command and push what it returns. The shared stepper does not run this.
inline constexpr uint32_t mission_command = 0x10073000U;
/// A piece and a string. The shared stepper does not run this.
inline constexpr uint32_t piece_string = 0x10074000U;
/// A piece query. The shared stepper does not run this.
inline constexpr uint32_t piece_query = 0x10075000U;

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::machine
