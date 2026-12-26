// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a stopped start and a leftover set ask, and which mutators a retry keeps.
#pragma once

#include "oa/app/mutators_memory.hpp"
#include "oa/data/mutators/match_apply.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/mutator_picker/model.hpp"

#include <set>
#include <span>
#include <vector>

namespace oa::app::mutators_memory {

/// Names an outcome when a mutator left no message.
/// @param outcome the outcome
/// @return its name
[[nodiscard]] const char* outcome_word(oa::data::mutators::Outcome outcome);

/// Pairs each failed mutator with the manifest of the run that failed.
/// @param run the stopped start
/// @return the failures in play order, or an unnamed refusal of the list
[[nodiscard]] std::vector<MutatorStartStop>
stops_of(const oa::data::mutators::MatchMutatorRun& run);

/// Asks whether to play without the named failures.
/// @param stops what blocked the start
/// @return the question in the interface language
[[nodiscard]] oa::ui::kit::Question start_question(std::span<const MutatorStartStop> stops);

/// Lists the mutators a retry must omit, including dependants.
/// @param folder the player's mutators folder
/// @param among the selected ids
/// @param stops the failures
/// @return the ids to leave out
[[nodiscard]] std::set<std::string> stopped_ids(
    const std::filesystem::path& folder,
    std::span<const std::string> among,
    std::span<const MutatorStartStop> stops
);

/// Asks whether to forget the set left when a game stopped.
/// @param folder the player's mutators folder
/// @param loadout what the crash record names
/// @return the question in the interface language
[[nodiscard]] oa::ui::kit::Question
forget_question(const std::filesystem::path& folder, const oa::data::mutators::Loadout& loadout);

/// Reads a remembered loadout as the set the picker opens on.
/// Clash is left unset so the picker fills it from the manifest.
/// @param loadout the remembered set
/// @return the picker's chosen records
[[nodiscard]] std::vector<oa::ui::mutator_picker::Chosen>
chosen_from_loadout(const oa::data::mutators::Loadout& loadout);

} // namespace oa::app::mutators_memory
