// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script machine. This group adds no routine. The instructions below are
// not implemented here.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::machine {

/// Threads one Kingdoms machine runs.
inline constexpr std::size_t thread_count = 16;

/// Piece-flag instruction. Pops nothing and passes the flag 1.
/// The instruction 0x1000a000 passes 0. Neither is implemented here.
inline constexpr uint32_t piece_flag = 0x10009000U;
/// Shift left. Not implemented here.
inline constexpr uint32_t shift_left = 0x10039000U;
/// Arithmetic shift right. Not implemented here.
inline constexpr uint32_t arithmetic_shift_right = 0x1003a000U;
/// Signed remainder. Not implemented here.
inline constexpr uint32_t signed_remainder = 0x1003b000U;
/// Play a named sound and push what it returns. Not implemented here.
inline constexpr uint32_t play_sound = 0x10072000U;
/// Run a mission command and push what it returns. Not implemented here.
inline constexpr uint32_t mission_command = 0x10073000U;
/// A piece and a string. Not implemented here.
inline constexpr uint32_t piece_string = 0x10074000U;
/// A piece query. Not implemented here.
inline constexpr uint32_t piece_query = 0x10075000U;

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::machine
