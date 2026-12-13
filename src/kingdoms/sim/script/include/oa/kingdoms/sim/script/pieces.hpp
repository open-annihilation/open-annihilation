// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece position, angle and flags. The shared script host stores them.
// This group adds no routine.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::pieces {

/// Bit of a piece's flag word that records a shadow. The shared host ignores that call.
inline constexpr uint32_t shadow_bit = 3;

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::pieces
