// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ambient feature sounds in the current view.
#pragma once

#include "oa/kingdoms/sim/features/objects.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {

/// Supplies the current seat's visibility and the match's audio services.
/// Missing settings, random state or services stop the program on first use.
struct FeatureScan {
    const KingdomsMatchSettings* settings{};
    std::span<const uint8_t> los_bytes{};
    std::span<const uint16_t> sight_grid{};
    /// Shares the effects generator independently of the simulation draws.
    uint32_t* random_state{};
    void* context{};
    /// Returns the available voices on this mixer, floored at zero.
    int32_t (*voices)(void*, oa_ref32 mixer){};
    /// Plays a weighted sound in the category, selecting the first entry for
    /// a null name. The last two arguments select the mode and volume.
    void (*play)(void*, int32_t category, const char* name, int32_t mode, int32_t volume){};
    /// One countdown for each plot, for a listener whose view is not the
    /// battle's own. Empty keeps the countdowns in the plots' marks.
    std::span<uint16_t> timers{};
};

/// Advances ambient sound timers once every ten ticks, visiting the bottom
/// row first and going left to right until all free voices are used.
///
/// @param[in,out] objects match view, feature definitions and plot timers
/// @param[in,out] scan current visibility, random stream and audio services
/// @quirk With line of sight disabled, the column selects both coordinates
/// of the visibility check.
void net_scan_feature_cells(FeatureObjects& objects, FeatureScan& scan);

} // namespace oa::kingdoms::sim::features
