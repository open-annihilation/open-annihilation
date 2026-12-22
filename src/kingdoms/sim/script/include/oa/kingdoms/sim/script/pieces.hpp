// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece flags and the owning unit's carry chain.
#pragma once

#include "oa/kingdoms/sim/script/calls.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::pieces {

/// Bit of a piece's flag word that records a shadow.
inline constexpr uint32_t shadow_bit = 3;

/// Tests whether the unit bound to a piece table carries a given unit.
///
/// The machine holds a one-based slot. Carry links are relative to the
/// start of the packed unit array. Zero ends a chain. The pool size limits
/// the number of steps even if the links form a cycle.
///
/// @param machine piece table bound to the script
/// @param units match unit pool
/// @param begin reference to slot zero in the unit array
/// @param unit_id full script value to compare with each carried unit's slot index
/// @return 1 for a match, 0 for a miss or a missing unit
[[nodiscard]] uint32_t cob_chain_has_id(
    const calls::PieceMachine& machine,
    std::span<const KingdomsUnit> units,
    oa_ref32 begin,
    uint32_t unit_id
) noexcept;

/// Lists the piece operations still missing from the shared script host.
///
/// @return names of the operations without a body
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::script::pieces
