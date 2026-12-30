// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement class groups for start positions and sacred sites.
#pragma once

#include "oa/kingdoms/sim/movement/path_grids.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {

/// Group numbers for one start or sacred site. An absent point has number -1.
struct ShoreGroups {
    int32_t centre{};
    int32_t directions[movement::path_shore_slots]{};
};

/// Resolved index lists for one movement class. Every list needs one entry
/// per sample. There are ten starts and at most one sacred site per map cell.
/// The owner supplies one row per site, each with all its shore directions.
struct ShoreClusters {
    uint32_t centre_count{};
    uint32_t shore_count{};
    ShoreGroups starts[movement::path_start_count]{};
    std::span<ShoreGroups> sites{};
    std::size_t site_count{};
};

} // namespace oa::kingdoms::sim::features
