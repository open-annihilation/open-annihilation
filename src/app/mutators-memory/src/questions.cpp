// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/mutators_memory/questions.hpp"

#include "oa/data/mutators/journal.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/ui/library/content_question.hpp"
#include "oa/ui/library/prerequisites.hpp"
#include "oa/ui/mutator_picker/prompts.hpp"

#include <utility>

namespace oa::app::mutators_memory {

namespace mutators = oa::data::mutators;
namespace picker = oa::ui::mutator_picker;
namespace library = oa::ui::library;
namespace fs = std::filesystem;

namespace {

/// The name a player sees for an installed mutator, or its id.
///
/// @param folder the Mutators folder
/// @param id the mutator's id
/// @return the name
std::string display_name(const fs::path& folder, std::string_view id) {
    oa::data::mutators::MutatorChoice choice;
    choice.target = std::string(id);
    const std::optional<oa::data::mutators::ResolvedMutator> resolved =
        oa::data::mutators::resolve_choice(choice, folder, nullptr);
    if (!resolved || resolved->manifest.name.empty())
        return std::string(id);
    return resolved->manifest.name;
}

/// The ids an installed mutator needs, by its manifest.
///
/// @param folder the Mutators folder
/// @param id the mutator's id
/// @return those ids
std::vector<std::string> needs_of(const fs::path& folder, std::string_view id) {
    std::vector<std::string> needs;
    oa::data::mutators::MutatorChoice choice;
    choice.target = std::string(id);
    const std::optional<oa::data::mutators::ResolvedMutator> resolved =
        oa::data::mutators::resolve_choice(choice, folder, nullptr);
    if (!resolved)
        return needs;
    for (const oa::formats::oamut::Condition& condition : resolved->manifest.requires_mutators) {
        if (!condition.id.empty() && condition.id != "*")
            needs.push_back(condition.id);
    }
    return needs;
}

} // namespace

const char* outcome_word(mutators::Outcome outcome) {
    switch (outcome) {
    case mutators::Outcome::applied:
        return "applied";
    case mutators::Outcome::failed:
        return "failed";
    case mutators::Outcome::incompatible:
        return "incompatible";
    case mutators::Outcome::excluded:
        return "excluded";
    }
    return "excluded";
}

std::vector<MutatorStartStop> stops_of(const mutators::MatchMutatorRun& run) {
    const auto& chosen = run.judged;
    const auto& result = run.result;
    std::vector<MutatorStartStop> stops;
    if (!result.refusal.empty()) {
        MutatorStartStop stop;
        stop.reason = mutators::one_line(result.refusal);
        stops.push_back(std::move(stop));
        return stops;
    }
    const std::size_t count =
        chosen.size() < result.mutators.size() ? chosen.size() : result.mutators.size();
    for (std::size_t index = 0; index < count; ++index) {
        const mutators::MutatorResult& one = result.mutators[index];
        if (one.outcome == mutators::Outcome::applied)
            continue;
        MutatorStartStop stop;
        stop.id = one.id;
        if (!chosen[index].manifest.id.empty())
            stop.id = chosen[index].manifest.id;
        stop.name = chosen[index].manifest.name.empty() ? stop.id : chosen[index].manifest.name;
        stop.reason = mutators::one_line(one.message);
        if (stop.reason.empty())
            stop.reason = outcome_word(one.outcome);
        stops.push_back(std::move(stop));
    }
    return stops;
}

oa::ui::kit::Question start_question(std::span<const MutatorStartStop> stops) {
    std::vector<picker::Failed> failures;
    failures.reserve(stops.size());
    for (const MutatorStartStop& stop : stops)
        failures.push_back({stop.name, stop.reason});
    return picker::start_without_question(failures, library::question_words());
}

std::set<std::string> stopped_ids(
    const fs::path& folder,
    std::span<const std::string> among,
    std::span<const MutatorStartStop> stops
) {
    std::vector<library::Need> graph;
    graph.reserve(among.size());
    for (const std::string& id : among)
        graph.push_back({id, needs_of(folder, id)});
    std::set<std::string> drop;
    for (const MutatorStartStop& stop : stops) {
        if (stop.id.empty())
            continue;
        drop.insert(stop.id);
        for (const std::string& dependant : library::dependants_of(graph, among, stop.id))
            drop.insert(dependant);
    }
    return drop;
}

oa::ui::kit::Question forget_question(const fs::path& folder, const mutators::Loadout& loadout) {
    std::vector<std::string> names;
    names.reserve(loadout.entries.size());
    for (const oa::data::mutators::LoadoutEntry& entry : loadout.entries)
        names.push_back(display_name(folder, entry.id));
    return picker::forget_set_question(names, library::question_words());
}

std::vector<picker::Chosen> chosen_from_loadout(const oa::data::mutators::Loadout& loadout) {
    std::vector<picker::Chosen> chosen;
    chosen.reserve(loadout.entries.size());
    for (const oa::data::mutators::LoadoutEntry& entry : loadout.entries) {
        picker::Chosen one;
        one.id = entry.id;
        one.options.reserve(entry.options.size());
        for (const oa::data::mutators::LoadoutOption& option : entry.options)
            one.options.emplace_back(option.id, oa::data::mutators::option_text(option));
        chosen.push_back(std::move(one));
    }
    return chosen;
}

} // namespace oa::app::mutators_memory
