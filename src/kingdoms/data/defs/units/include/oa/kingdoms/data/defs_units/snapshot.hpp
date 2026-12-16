// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved image of the active definition table.
#pragma once

#include "oa/kingdoms/core/unit.h"

#include <cstdint>
#include <span>

namespace oa::kingdoms::data::defs_units {

/// The match reserves one image byte per live definition byte. The active image
/// borrows that storage until the next write to the definition table.
struct UnitSnapshot {
    std::span<uint8_t> storage{};
    std::span<const uint8_t> image{};
    uint32_t last_check{};
    uint8_t restored{};
};

/// Saves the active definitions, including the empty type at index zero.
/// A failed reservation leaves no image and still clears the restoration flag.
/// @param[in,out] snapshot match storage separate from the live definitions
/// @param units active portion of the packed table
void store_unit_snapshot(UnitSnapshot& snapshot, std::span<const KingdomsUnitDef> units) noexcept;

/// Releases the saved image and restarts the check interval before editing the table.
/// @param[in,out] snapshot match state whose backing reservation may be reused
void discard_unit_snapshot(UnitSnapshot& snapshot) noexcept;

} // namespace oa::kingdoms::data::defs_units
