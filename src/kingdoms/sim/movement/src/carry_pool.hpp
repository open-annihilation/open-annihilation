// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {

/// Resolve a live slot in the match's inclusive pool, or null.
[[nodiscard]] KingdomsUnit* carried_unit(
    const KingdomsGame& game, std::span<KingdomsUnit> units, uint16_t slot, std::string_view routine
);

} // namespace oa::kingdoms::sim::movement
