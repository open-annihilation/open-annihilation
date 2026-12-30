// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Total Annihilation says when a launch or a report is refused
// (boneyards_data.hpp). 3.1c has no sentences of its own for these.
#pragma once

#include "boneyards_data.hpp"

namespace oa::app {

/// The sentence a launch or report refused for a mod shows.
inline constexpr const char* kBoneyardsDataRefusal =
    "The Boneyards launches and reports games only on 3.1c, Core Contingency and Battle Tactics. "
    "Switch your mod off to play in the Boneyards.";

/// The sentence a launch or report refused for mutators shows.
inline constexpr const char* kBoneyardsMutatorRefusal =
    "The Boneyards launches and reports games only without mutators. Turn the mutators off to "
    "play in the Boneyards.";

/// The sentence a launch or report refused for a Developer Mode change to
/// the simulation shows.
inline constexpr const char* kBoneyardsDeveloperRefusal =
    "Developer Mode changes the game's rules. The Boneyards launches and reports games only on "
    "3.1c's rules. Turn Developer Mode off in Settings › Developer to play in the Boneyards.";

/// The sentence a report refused for Enhanced Mode shows.
inline constexpr const char* kBoneyardsEnhancedRefusal =
    "This game plays Enhanced Mode. The Boneyards reports games only on 3.1c's rules.";

/// Total Annihilation's refusals. What cannot be confirmed is refused as a
/// mod is.
inline constexpr DataWords kBoneyardsDataWords{
    .mod = kBoneyardsDataRefusal,
    .mutators = kBoneyardsMutatorRefusal,
    .developer = kBoneyardsDeveloperRefusal,
    .overrides = kBoneyardsDataRefusal,
    .enhanced = kBoneyardsEnhancedRefusal,
    .unreadable = kBoneyardsDataRefusal,
    .file = "{file} in {folder} is not Total Annihilation's own. The Boneyards launches and "
            "reports games only on Total Annihilation's own files. Leave the Boneyards and repair "
            "it in Settings › Game Content.",
};

} // namespace oa::app
