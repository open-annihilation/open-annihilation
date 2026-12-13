// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room before a network game. Twelve named routines have no body
// yet, one routine has no name and is not declared, and colour_free_mark is
// the mark stored for a colour no seat holds.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::lobby {

/// Mark stored for a colour no seat holds.
inline constexpr uint8_t colour_free_mark = 10;

/// Names the battle-room routines that have no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::netgame::lobby
