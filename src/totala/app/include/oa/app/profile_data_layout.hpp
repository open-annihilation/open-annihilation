// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where Total Annihilation reads its data when a mod's profile renames its
// directories. The profile's reader is oa/app/mod_profile.hpp.
#pragma once

#include "oa/data/defs/layout.hpp"
#include "oa/data/mod_profile.hpp"

namespace oa::app {

/// Returns the data layout a profile sets: its directory names, unit file
/// extension, map units section and build version.
///
/// @param profile the profile; null for the base game's layout
/// @return the layout
[[nodiscard]] data::defs::DataLayout data_layout_of(const data::mod_profile::ModProfile* profile);

} // namespace oa::app
