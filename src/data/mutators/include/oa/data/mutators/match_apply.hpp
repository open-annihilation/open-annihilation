// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One match start's mutator run: mount the layer, and when a mutator does
// not apply, run the applied subset again so the seed is the list that plays.
// Total Annihilation's match start and a Kingdoms match start both call it.
// Hacks, the sentinel and the map reread stay with the game that has them.
#pragma once

#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/pipeline.hpp"

#include <functional>
#include <span>
#include <string>
#include <vector>

namespace oa::data::mutators {

/// Why a match start cannot play the run.
enum class MatchMutatorStop : uint8_t {
    none,           ///< the run can be played
    blocked,        ///< the first run was refused, or a mutator stops the start
    again_failed,   ///< the applied subset's run was not playable
    release_failed, ///< the layer could not be unmounted before that subset ran
};

/// Calls a game makes around each pipeline run.
///
/// Empty functions are skipped. `keep` and `play_hacks` may throw. A throw
/// leaves this run at once. `play_hacks` runs after the first pipeline and
/// before that run is judged, because a hack check can change an outcome,
/// and again only after a second run that is already playable.
struct MatchMutatorHooks {
    /// Stores the result where the match start reads it, including whether
    /// the layer serves the chosen map. Called after every pipeline, before
    /// that run is judged.
    std::function<void(PipelineResult& result, const PipelineInput& input)> keep{};
    /// Plays hacks for the result `keep` stored. Writes any outcome it
    /// changed back into `result`.
    std::function<void(PipelineResult& result)> play_hacks{};
    /// Undoes hacks. `blocking` is true when the first run cannot be played,
    /// and false just before the applied subset is run again.
    std::function<void(bool blocking)> before_again{};
    /// Logs the first run, after hacks and before the blocking test.
    std::function<void(const PipelineResult& result)> note_first{};
};

/// What one match start's mutator run decided.
struct MatchMutatorRun {
    /// False when the start cannot play this run.
    bool ok{true};
    /// Why, when `ok` is false.
    MatchMutatorStop stop{MatchMutatorStop::none};
    /// True when the applied subset was run after the first list left a mutator out.
    bool reseeded{false};
    /// The ids the first run left out. Empty when every mutator applied.
    std::string left_out{};
    /// The last pipeline result: the failing run, or the run that stays mounted.
    PipelineResult result{};
    /// The mutators the first run applied, paired with the list the start was given.
    Loadout applied{};
    /// `canonical_loadout` of `applied`. Empty when nothing applied.
    std::string canonical{};
    /// The mutators `result` belongs to.
    std::vector<ResolvedMutator> judged{};
};

/// Runs `chosen` on `store` and leaves the layer of the mutators that applied.
///
/// An empty list does not run and does not change a layer already mounted.
/// When `drop_mounted` is set, a layer already mounted is unmounted first. A
/// failure to unmount it, or to unmount before the applied subset is run
/// again, returns `release_failed` and the text `the mutator layer could not
/// be released`. A refused list, and a mutator `first_blocking` names, is
/// `blocked`: hacks are undone, the layer is unmounted when it can be, and
/// nothing stays mounted. A list that left a mutator out is unmounted and
/// run again from `prepare` of the applied subset. The second run has to be
/// playable. `applied` is always the first run's applied loadout, so a
/// mutator the first run left out is not named as one that played.
///
/// `prepare` builds the pipeline input for the list it is given, including
/// that list's seed. It is called once for `chosen` and, when the run is
/// repeated, once for the applied subset.
///
/// @param store the match's files
/// @param chosen the mutators, top first
/// @param prepare the pipeline input for one list
/// @param hooks game work around each run; empty for a game with no hacks
/// @param drop_mounted unmount a layer already on `store` before the first run
/// @return the applied loadout, its canonical text, and the layer left mounted
[[nodiscard]] MatchMutatorRun run_match_mutators(
    oa::AssetStore& store,
    std::span<const ResolvedMutator> chosen,
    const std::function<PipelineInput(std::span<const ResolvedMutator>)>& prepare,
    const MatchMutatorHooks& hooks = {},
    bool drop_mounted = true
);

/// Why a run cannot be played, as one line of text.
///
/// A run that could not release its layer is `the mutator layer could not
/// be released`. A refused list is its refusal, with line breaks turned
/// into spaces. A result whose outcomes cannot be paired with the judged
/// list, and a run where every mutator applied, is `the mutators did not
/// apply`. Otherwise the mutator `first_blocking` names, or the first
/// mutator that did not apply when none stops the start, is written as
/// `Name (id): phase: message`, the name the manifest gives or the id
/// when it gives none, and the message on one line.
///
/// @param run the run that cannot be played
/// @return the reason, on one line
[[nodiscard]] std::string mutator_run_refusal(const MatchMutatorRun& run);

} // namespace oa::data::mutators
