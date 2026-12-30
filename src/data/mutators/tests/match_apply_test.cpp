// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The refusal text of a mutator run and the mutators in play, as both
// games print them. The expected texts are the wording the two match
// starts printed before the text was shared.

#include "oa/data/mutators/loadout.hpp"
#include "oa/data/mutators/match_apply.hpp"
#include "oa/test/check.hpp"

#include <string>
#include <utility>

namespace {

namespace mutators = oa::data::mutators;

/// One judged mutator with the given manifest id and name.
///
/// @param id the manifest id
/// @param name the manifest name, or empty
/// @return the mutator
mutators::ResolvedMutator judged_one(std::string id, std::string name) {
    mutators::ResolvedMutator one;
    one.manifest.id = std::move(id);
    one.manifest.name = std::move(name);
    return one;
}

/// One outcome with the given id, phase and message.
///
/// @param id the mutator's id
/// @param outcome what the run decided
/// @param phase the phase the outcome belongs to
/// @param message what happened
/// @param cause why, when it did not apply
/// @return the outcome
mutators::MutatorResult result_one(
    std::string id,
    mutators::Outcome outcome,
    mutators::Phase phase,
    std::string message,
    mutators::Cause cause = mutators::Cause::none
) {
    mutators::MutatorResult one;
    one.id = std::move(id);
    one.outcome = outcome;
    one.phase = phase;
    one.message = std::move(message);
    one.cause = cause;
    return one;
}

} // namespace

int main() {
    using mutators::Cause;
    using mutators::MatchMutatorRun;
    using mutators::MatchMutatorStop;
    using mutators::Outcome;
    using mutators::Phase;

    MatchMutatorRun released;
    released.ok = false;
    released.stop = MatchMutatorStop::release_failed;
    OA_CHECK(mutators::mutator_run_refusal(released) == "the mutator layer could not be released");

    MatchMutatorRun refused;
    refused.ok = false;
    refused.stop = MatchMutatorStop::blocked;
    refused.result.refusal = "the list was refused\nas a whole";
    OA_CHECK(mutators::mutator_run_refusal(refused) == "the list was refused as a whole");

    MatchMutatorRun unpaired;
    unpaired.ok = false;
    unpaired.stop = MatchMutatorStop::blocked;
    unpaired.judged.push_back(judged_one("ridge-pace", "Ridge Pace"));
    unpaired.judged.push_back(judged_one("ridge-kit", "Ridge Kit"));
    unpaired.result.mutators.push_back(
        result_one("ridge-pace", Outcome::failed, Phase::hooks, "the hook stopped")
    );
    OA_CHECK(mutators::mutator_run_refusal(unpaired) == "the mutators did not apply");

    MatchMutatorRun stopped;
    stopped.ok = false;
    stopped.stop = MatchMutatorStop::blocked;
    stopped.judged.push_back(judged_one("ridge-boom", "Ridge Boom"));
    stopped.result.mutators.push_back(
        result_one("ridge-boom", Outcome::failed, Phase::hooks, "the hook\nstopped")
    );
    OA_CHECK(
        mutators::mutator_run_refusal(stopped) == "Ridge Boom (ridge-boom): hooks: the hook stopped"
    );

    MatchMutatorRun unnamed;
    unnamed.ok = false;
    unnamed.stop = MatchMutatorStop::blocked;
    unnamed.judged.push_back(judged_one("ridge-boom", ""));
    unnamed.result.mutators.push_back(result_one("ridge-boom", Outcome::failed, Phase::rules, ""));
    OA_CHECK(mutators::mutator_run_refusal(unnamed) == "ridge-boom (ridge-boom): rules: ");

    // A mutator that failed only because its hacks were refused is named
    // only when no other failure stops the start.
    MatchMutatorRun alone_first;
    alone_first.ok = false;
    alone_first.stop = MatchMutatorStop::blocked;
    alone_first.judged.push_back(judged_one("ridge-warp", "Ridge Warp"));
    alone_first.judged.push_back(judged_one("ridge-boom", "Ridge Boom"));
    alone_first.result.mutators.push_back(result_one(
        "ridge-warp", Outcome::failed, Phase::plan, "the hack was refused", Cause::hack_refused
    ));
    alone_first.result.mutators.push_back(result_one(
        "ridge-boom", Outcome::failed, Phase::hooks, "the hook stopped", Cause::script_error
    ));
    OA_CHECK(
        mutators::mutator_run_refusal(alone_first) ==
        "Ridge Boom (ridge-boom): hooks: the hook stopped"
    );

    MatchMutatorRun alone_only;
    alone_only.ok = false;
    alone_only.stop = MatchMutatorStop::blocked;
    alone_only.judged.push_back(judged_one("ridge-warp", "Ridge Warp"));
    alone_only.result.mutators.push_back(result_one(
        "ridge-warp", Outcome::failed, Phase::plan, "the hack was refused", Cause::hack_refused
    ));
    OA_CHECK(
        mutators::mutator_run_refusal(alone_only) ==
        "Ridge Warp (ridge-warp): plan: the hack was refused"
    );

    MatchMutatorRun applied;
    applied.judged.push_back(judged_one("ridge-pace", "Ridge Pace"));
    applied.result.mutators.push_back(
        result_one("ridge-pace", Outcome::applied, Phase::loadout, "")
    );
    OA_CHECK(mutators::mutator_run_refusal(applied) == "the mutators did not apply");

    mutators::Loadout loadout;
    OA_CHECK(mutators::mutators_in_play(loadout).empty());
    mutators::LoadoutEntry pace;
    pace.id = "ridge-pace";
    pace.version = "1.2";
    loadout.entries.push_back(pace);
    OA_CHECK(mutators::mutators_in_play(loadout) == "ridge-pace 1.2");
    mutators::LoadoutEntry kit;
    kit.id = "ridge-kit";
    kit.version = "3";
    loadout.entries.push_back(kit);
    OA_CHECK(mutators::mutators_in_play(loadout) == "ridge-pace 1.2, ridge-kit 3");

    return oa::test::check_exit_status();
}
