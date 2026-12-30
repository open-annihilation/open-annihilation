// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/mod_checks.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/saves/content_record.hpp"

#include <filesystem>

namespace oa::kingdoms::app {

struct BrainMatch;
struct BrainMatchSources;

/// Tries the installed brains of a save in a match without ordering its units.
/// @param seats the recorded players, brains and levels
/// @param sources a match with the save's rules
/// @return the players whose brain is installed but does not start
[[nodiscard]] std::vector<int32_t>
failed_brains(std::span<const oa::data::saves::ContentBrain> seats, BrainMatchSources sources);

/// Lists the brains a Kingdoms seat may be given: the installed ones, and the
/// Classic Kingdoms that travels with the game when no copy of it is installed.
/// Total Annihilation's Classic is left out. It works with any mod by its
/// manifest, and plays only that game's units.
///
/// @param packages_folder the player's packages folder
/// @return the brains, sorted by id; the shipped one's folder is its archive
[[nodiscard]] oa::data::brain_library::Listing
seat_brains(const std::filesystem::path& packages_folder);

/// Lists the packages actually playing the computer seats.
///
/// @param match the brains in the battle, null when all are built in
/// @return the seats for the saved game's content note
[[nodiscard]] std::vector<oa::data::saves::ContentBrain> played_brains(const BrainMatch* match);

/// Builds the same list for a dry run and a match.
/// @param list the mutators to apply
/// @param id the active profile id, empty for the base game
/// @param version the profile version
/// @param seed the match seed
/// @return the input with Kingdoms' rules
[[nodiscard]] oa::data::mutators::PipelineInput mutator_input(
    std::span<const oa::data::mutators::ResolvedMutator> list,
    std::string_view id,
    std::string_view version,
    uint32_t seed
);

/// Prepares an installed brain's default seat for a check with the mounted sides.
/// @param folder the package folder
/// @param id the installed id
/// @param sides the game's side definitions
/// @param profile the active mod, null for the base game
/// @param expansions the installed expansions
/// @param summary the localised text for a brain that fits
/// @return the work for the Library
[[nodiscard]] std::function<std::optional<oa::ui::library::Verdict>(const std::atomic<bool>&)>
brain_check(
    const std::filesystem::path& folder,
    const std::string& id,
    std::span<const KingdomsSide> sides,
    const oa::data::mod_profile::ModProfile* profile,
    const std::vector<std::string>& expansions,
    std::string summary
);

} // namespace oa::kingdoms::app
