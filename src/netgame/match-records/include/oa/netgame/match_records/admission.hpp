// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Whether a record type is admitted in a match phase. Lengths and phases come
// from the caller's layout. A null layout is the layout the transport publishes
// for a null pointer, which is 3.1c's.

#include "oa/netgame/transport/wire.hpp"

#include <cstdint>

namespace oa::netgame::match_records {

/// Tells whether a record type is admitted while a phase bit is set.
///
/// The type must lie in the layout's accepted range, and the layout's phase
/// byte for that type must share a bit with `phase_bit`. A null layout uses
/// the transport's null layout.
///
/// @param layout Lengths and phases, or null for the transport's null layout.
/// @param type Record type byte.
/// @param phase_bit The match's current phase, as one bit.
/// @return True when the layout accepts `type` in that phase.
[[nodiscard]] inline bool
narrow_record_admitted(const RecordLayout* layout, uint8_t type, uint8_t phase_bit) noexcept {
    return layout_has_type(layout, type) && (layout_phase(layout, type) & phase_bit) != 0;
}

} // namespace oa::netgame::match_records
