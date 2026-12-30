// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match start both games share. Hacks, the sentinel and a map reread
// stay in the game that has them, and arrive here as hooks.
#include "oa/data/mutators/match_apply.hpp"

#include "oa/data/mutators/loadout.hpp"

#include <string>
#include <utility>

namespace oa::data::mutators {
namespace {

/// The mutators of one run whose outcome is applied, in that order.
///
/// @param chosen the mutators, in the order they were run
/// @param result the pipeline's result
/// @return those mutators
std::vector<ResolvedMutator>
mutators_that_applied(std::span<const ResolvedMutator> chosen, const PipelineResult& result) {
    std::vector<ResolvedMutator> kept;
    // The pipeline lists one outcome per chosen mutator. A result of another
    // length cannot be paired with the list, so nothing from it is kept.
    if (result.mutators.size() != chosen.size())
        return {};
    const std::size_t count = chosen.size();
    kept.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        if (result.mutators[index].outcome != Outcome::applied)
            continue;
        kept.push_back(chosen[index]);
    }
    return kept;
}

/// The ids a run left out, in list order.
///
/// @param chosen the mutators, in the order they were run
/// @param result the pipeline's result
/// @return those ids, separated by commas, or "a mutator" when none is named
std::string
mutators_left_out(std::span<const ResolvedMutator> chosen, const PipelineResult& result) {
    std::string omitted;
    const std::size_t count =
        chosen.size() < result.mutators.size() ? chosen.size() : result.mutators.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (result.mutators[index].outcome == Outcome::applied)
            continue;
        if (!omitted.empty())
            omitted += ", ";
        omitted += result.mutators[index].id;
    }
    for (std::size_t index = count; index < chosen.size(); ++index) {
        if (!omitted.empty())
            omitted += ", ";
        omitted += chosen[index].manifest.id;
    }
    if (omitted.empty())
        omitted = "a mutator";
    return omitted;
}

/// Copies a list into the run's judged set.
///
/// @param run the run being filled
/// @param chosen the mutators that list belongs to
void remember_judged(MatchMutatorRun& run, std::span<const ResolvedMutator> chosen) {
    run.judged.assign(chosen.begin(), chosen.end());
}

/// Fills the canonical text from the first run's applied loadout.
///
/// @param run the run being filled
void remember_canonical(MatchMutatorRun& run) {
    if (run.applied.entries.empty())
        run.canonical.clear();
    else
        run.canonical = canonical_loadout(run.applied);
}

/// Runs one list and stores the result where the match start reads it.
///
/// @param store the match's files
/// @param prepare the pipeline input for this list
/// @param chosen the mutators this run plays
/// @param hooks game work after the pipeline; play_hacks is not called here
/// @param result the pipeline's result
/// @param input the input that produced it
void run_once(
    oa::AssetStore& store,
    const std::function<PipelineInput(std::span<const ResolvedMutator>)>& prepare,
    std::span<const ResolvedMutator> chosen,
    const MatchMutatorHooks& hooks,
    PipelineResult& result,
    PipelineInput& input
) {
    input = prepare(chosen);
    result = run_pipeline(store, input);
    if (hooks.keep)
        hooks.keep(result, input);
}

/// A refused list, or a mutator first_blocking names.
///
/// @param result the pipeline's result, after hacks
/// @param input the input that produced it
/// @return true when the start cannot play this run
bool run_is_blocking(const PipelineResult& result, const PipelineInput& input) {
    if (!result.refusal.empty())
        return true;
    return first_blocking(result, input.mutators).has_value();
}

/// One mutator as a refusal names it: its manifest name, or its id when
/// the manifest names none, then its id, its phase and its message.
///
/// @param run the run that cannot be played
/// @param index the mutator's slot in the judged list
/// @return that mutator's line
std::string refusal_named(const MatchMutatorRun& run, std::size_t index) {
    const MutatorResult& one = run.result.mutators[index];
    const std::string& shown =
        run.judged[index].manifest.name.empty() ? one.id : run.judged[index].manifest.name;
    return shown + " (" + run.judged[index].manifest.id +
           "): " + std::string{phase_word(one.phase)} + ": " + one_line(one.message);
}

} // namespace

MatchMutatorRun run_match_mutators(
    oa::AssetStore& store,
    std::span<const ResolvedMutator> chosen,
    const std::function<PipelineInput(std::span<const ResolvedMutator>)>& prepare,
    const MatchMutatorHooks& hooks,
    bool drop_mounted
) {
    MatchMutatorRun run;
    if (chosen.empty())
        return run;
    if (drop_mounted && store.mutator_layer_mounted() && !store.unmount_mutator_layer()) {
        run.ok = false;
        run.stop = MatchMutatorStop::release_failed;
        run.result.refusal = "the mutator layer could not be released";
        return run;
    }

    PipelineInput input;
    PipelineResult result;
    run_once(store, prepare, chosen, hooks, result, input);
    if (hooks.play_hacks)
        hooks.play_hacks(result);
    if (hooks.note_first)
        hooks.note_first(result);

    // Taken after the hacks were played, so a mutator their check failed is
    // not in the loadout. Kept when the list is run again: the second result
    // lists only these mutators, so pairing it with the list the start was
    // given would name a mutator that did not apply.
    run.applied = applied_loadout(loadout_of(chosen, input.clash_default), result);
    remember_canonical(run);

    if (run_is_blocking(result, input)) {
        if (hooks.before_again)
            hooks.before_again(true);
        if (store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
        run.ok = false;
        run.stop = MatchMutatorStop::blocked;
        run.result = std::move(result);
        remember_judged(run, chosen);
        return run;
    }

    const std::vector<ResolvedMutator> played = mutators_that_applied(chosen, result);
    // The scripts' seed is the list they run. A start that left a mutator out
    // runs again with the applied list and keeps the second layer.
    if (played.size() < chosen.size()) {
        const std::string skipped = mutators_left_out(chosen, result);
        if (hooks.before_again)
            hooks.before_again(false);
        if (store.mutator_layer_mounted() && !store.unmount_mutator_layer()) {
            run.ok = false;
            run.stop = MatchMutatorStop::release_failed;
            run.result = std::move(result);
            remember_judged(run, played);
            return run;
        }
        PipelineInput again_input;
        PipelineResult again;
        run_once(store, prepare, played, hooks, again, again_input);
        // This run is the list a replay will play, so every mutator has to
        // apply. A hack check runs only after that is true.
        if (!again.playable()) {
            run.ok = false;
            run.stop = MatchMutatorStop::again_failed;
            run.result = std::move(again);
            remember_judged(run, played);
            return run;
        }
        if (hooks.play_hacks)
            hooks.play_hacks(again);
        run.reseeded = true;
        run.left_out = skipped;
        run.result = std::move(again);
        remember_judged(run, played);
        return run;
    }

    run.result = std::move(result);
    remember_judged(run, chosen);
    return run;
}

std::string mutator_run_refusal(const MatchMutatorRun& run) {
    if (run.stop == MatchMutatorStop::release_failed)
        return "the mutator layer could not be released";
    if (!run.result.refusal.empty())
        return one_line(run.result.refusal);
    // The result lists one outcome per judged mutator. Another length has
    // no slot this text can name.
    if (run.result.mutators.size() != run.judged.size())
        return "the mutators did not apply";
    std::vector<PipelineMutator> listed;
    listed.reserve(run.judged.size());
    for (const ResolvedMutator& one : run.judged) {
        PipelineMutator item;
        item.manifest = one.manifest;
        listed.push_back(std::move(item));
    }
    const std::optional<std::size_t> stopper = first_blocking(run.result, listed);
    if (stopper.has_value() && *stopper < run.result.mutators.size())
        return refusal_named(run, *stopper);
    for (std::size_t index = 0; index < run.result.mutators.size(); ++index) {
        if (run.result.mutators[index].outcome != Outcome::applied)
            return refusal_named(run, index);
    }
    return "the mutators did not apply";
}

} // namespace oa::data::mutators
