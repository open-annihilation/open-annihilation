// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's view of the shared mod profile loader, plus the
// archive discovery a profile sets. The loader itself is oa/app/mod_profile.hpp.
#pragma once

#include "oa/app/discovery_plan.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/data/defs/layout.hpp"

namespace oa::app {

/// Returns the archive discovery a profile sets: its revision archive,
/// installation archives and group patterns, the folders serving as the disc.
///
/// @param profile the profile; null for the base game's
/// @return the plan
[[nodiscard]] inline DiscoveryPlan discovery_plan_of(const data::mod_profile::ModProfile* profile) {
    DiscoveryPlan plan = discovery_plan_from(oa::platform::game_in_play());
    // An install without discs keeps the disc archives in its folders.
    plan.folders_as_disc = true;
    if (profile == nullptr)
        return plan;
    plan.revision_archive = profile->layout.revision_archive;
    plan.installation_archives = profile->layout.installation_archives;
    plan.ccx_pattern = profile->layout.archive_patterns.ccx;
    plan.ufo_pattern = profile->layout.archive_patterns.ufo;
    plan.hpi_pattern = profile->layout.archive_patterns.hpi;
    return plan;
}

/// Returns the data layout a profile sets: its directory names, unit file
/// extension, map units section and build version.
///
/// @param profile the profile; null for the base game's layout
/// @return the layout
[[nodiscard]] data::defs::DataLayout data_layout_of(const data::mod_profile::ModProfile* profile);

} // namespace oa::app
