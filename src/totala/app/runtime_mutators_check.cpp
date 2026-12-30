// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A mutator check without a match. The main thread prepares a job from the
// running game. Both games keep the verdicts in the player's Cache folder.
#include "oa/app/runtime.hpp"

#include "oa/app/content/mod_checks.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles/content_choice.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mutators/dry_run.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/mutators/verdicts.hpp"

#include <atomic>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#ifndef OA_ENGINE_VERSION
#error "OA_ENGINE_VERSION names the engine a mutator verdict is stored under"
#endif

namespace oa::app {
namespace {

namespace mutators = oa::data::mutators;

/// Throws while a match is loading or running. The four check methods are
/// main-thread only; this is the part a caller can trip from that thread.
void refuse_during_match(bool match_held, bool loading, bool playing) {
    if (match_held || loading || playing) {
        throw std::logic_error("a mutator check cannot run while a match loads or runs");
    }
}

} // namespace

std::optional<mutators::VerdictRecord>
Runtime::remembered_verdict(std::span<const mutators::ResolvedMutator> list) const {
    refuse_during_match(match_ != nullptr, screen_ == Screen::loading, screen_ == Screen::match);
    const auto key = verdict_key_for_list(list, mutator_mod_digest());
    const auto stored = read_mutator_verdicts();
    const mutators::VerdictRecord* found = mutators::find_verdict(stored, key);
    if (found == nullptr)
        return std::nullopt;
    return *found;
}

oa::base::sha256::Digest Runtime::mutator_mod_digest() const {
    const auto announcement = presence_announcement();
    return content::mod_digest_of(
        simulation_hash(*this),
        mod_profile(),
        announcement.base_game.empty() ? oa::data::content_bundles::default_base_game_id
                                       : std::string_view(announcement.base_game),
        announcement.expansions,
        assets_.loose_roots(),
        assets_.mount_paths()
    );
}

mutators::VerdictKey Runtime::verdict_key_for_list(
    std::span<const mutators::ResolvedMutator> list, const oa::base::sha256::Digest& mod_digest
) const {
    mutators::VerdictKey key;
    key.loadout = mutators::loadout_digest(mutators::loadout_of(list, mutator_clash_default()));
    key.mod = mod_digest;
    key.engine_version = OA_ENGINE_VERSION;
    return key;
}

std::vector<mutators::RememberedVerdict> Runtime::read_mutator_verdicts() const {
    return content::read_mutator_verdicts(user_folder_);
}

mutators::DryRunJob
Runtime::prepare_mutator_check(std::span<const mutators::ResolvedMutator> list) const {
    ++mutator_prepares_;
    refuse_during_match(match_ != nullptr, screen_ == Screen::loading, screen_ == Screen::match);
    const std::vector<mutators::ResolvedMutator> chosen(list.begin(), list.end());
    mutators::DryRunJob job;
    job.loose_roots.assign(assets_.loose_roots().begin(), assets_.loose_roots().end());
    job.mounts.assign(assets_.mount_paths().begin(), assets_.mount_paths().end());
    job.input = mutator_pipeline_input(chosen);
    job.input.map.reset();
    bind_planned_hack_check(job.input);
    job.mod_label = content::mod_label_of(mod_profile());
    job.key = verdict_key_for_list(chosen, mutator_mod_digest());
    return job;
}

void Runtime::remember_mutator_verdict(
    const mutators::VerdictKey& key, const mutators::VerdictRecord& record
) {
    refuse_during_match(match_ != nullptr, screen_ == Screen::loading, screen_ == Screen::match);
    content::remember_mutator_verdict(user_folder_, key, record);
}

mutators::VerdictRecord Runtime::check_mutators(std::span<const mutators::ResolvedMutator> list) {
    refuse_during_match(match_ != nullptr, screen_ == Screen::loading, screen_ == Screen::match);
    if (const std::optional<mutators::VerdictRecord> stored = remembered_verdict(list))
        return *stored;
    const mutators::DryRunJob job = prepare_mutator_check(list);
    const std::atomic<bool> cancel{false};
    const mutators::VerdictRecord record = mutators::run_dry_run(job, cancel);
    ++mutator_dry_runs_;
    remember_mutator_verdict(job.key, record);
    if (!content::cancelled_verdict(record)) {
        const std::string id = list.empty() ? std::string("none") : list.back().manifest.id;
        const std::string label =
            record.mod_label.empty() ? std::string("No Mod") : record.mod_label;
        std::cerr << "open-annihilation: mutator check: " << id << " with " << label << ": "
                  << mutators::verdict_word(record.verdict) << '\n';
    }
    return record;
}

} // namespace oa::app
