// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The archive groups a game's record names, as the discovery plan the
// application and the tools mount, and the groups a mod's profile puts in
// their place.
#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <string>

namespace oa::app {

/// Returns the archive groups `game` names, in the order discovery mounts them.
///
/// The revision archive, the four patterns and the hpi limit are the record's.
/// A group the record does not name stays empty. folders_as_disc stays false:
/// a caller that treats the store's own folders as the disc sets it. The
/// versioned discovery plan is a different scan and is not built here.
///
/// @param game the game whose folder is scanned
/// @return the plan
[[nodiscard]] inline DiscoveryPlan discovery_plan_from(const platform::GameIdentity& game) {
    const platform::ContentPlan archives = platform::plan_content(game);
    DiscoveryPlan plan;
    plan.revision_archive = std::string(archives.revision_archive);
    plan.ccx_pattern = std::string(archives.ccx_pattern);
    plan.ufo_pattern = std::string(archives.ufo_pattern);
    plan.hpi_pattern = std::string(archives.hpi_pattern);
    plan.hpi_limit = archives.hpi_limit;
    plan.disc_pattern = std::string(archives.disc_pattern);
    return plan;
}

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

} // namespace oa::app
