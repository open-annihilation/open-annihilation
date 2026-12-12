// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The archive groups a base-game folder is scanned in. The application fills
// the same groups from the game's record. This format does not read that
// record, so a test that wants the base game's scan builds the plan here.
#pragma once

#include "oa/formats/hpi.hpp"

#include <string>

namespace oa::hpi_tests {

/// Returns the scan plan of a base-game folder: the revision archive, the
/// ccx, ufo and hpi groups, ten plain archives, and the disc pattern.
///
/// @return the plan
[[nodiscard]] inline DiscoveryPlan base_discovery_plan() {
    DiscoveryPlan plan;
    plan.revision_archive = "rev31.GP3";
    plan.ccx_pattern = "*.CCX";
    plan.ufo_pattern = "*.UFO";
    plan.hpi_pattern = "*.HPI";
    plan.hpi_limit = formats::hpi::PlainArchiveMountLimit;
    plan.disc_pattern = "*.hpi";
    return plan;
}

} // namespace oa::hpi_tests
