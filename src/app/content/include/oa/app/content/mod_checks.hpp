// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks of installed packages against the game being played. The worker
// receives owned inputs and hands its result back with the same key.
#pragma once

#include "oa/data/mutators/dry_run.hpp"
#include "oa/ui/library/library.hpp"

#include <atomic>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::data::brain_facts {
struct GameFacts;
}

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::app {
struct InstalledBrain;
struct ResolvedSeat;

/// Which kind of check a job on the Library's one queue is.
enum class CheckKind : uint8_t {
    mutator, ///< a mutator's dry run
    brain,   ///< a brain's load and fits
};

/// What a remembered brain verdict is for: the brain and the game it was
/// checked against. Another version, package or mod does not show this one.
struct BrainVerdictKey {
    /// The brain's id.
    std::string id{};
    /// The manifest's version, as text.
    std::string version{};
    /// The package file's SHA-256, hex, or empty when the folder has none.
    std::string package_sha256{};
    /// The played mod's id.
    std::string mod_id{};
    /// The played mod's version.
    std::string mod_version{};

    /// @return true when every field is the same
    bool operator==(const BrainVerdictKey&) const = default;
};

/// One check handed to the Library's worker.
struct MutatorCheck {
    /// The mutator's id.
    std::string id{};
    /// The work the worker runs, not the main thread. Empty when the main
    /// thread still has to call `start_check` for a check that is waiting.
    std::function<std::optional<oa::data::mutators::VerdictRecord>(const std::atomic<bool>&)>
        work{};
    /// The key the job carries, kept with it until the verdict is kept or the
    /// check is dropped. Empty for a fixture's check, which keeps nothing of
    /// its own.
    std::optional<oa::data::mutators::VerdictKey> key{};
    /// Which check this is. A waiting brain does not replace a waiting mutator
    /// of the same id, and the other way round.
    CheckKind kind{CheckKind::mutator};
    /// The work a brain check runs. Empty when `kind` is a mutator, or when
    /// the main thread still has to call `start_brain_check`.
    std::function<std::optional<oa::ui::library::Verdict>(const std::atomic<bool>&)> brain_work{};
    /// The key a brain job carries. Empty for a mutator, and for a fixture.
    std::optional<BrainVerdictKey> brain_key{};
};

/// What a check left for the main thread.
struct MutatorCheckOutcome {
    /// The mutator's id.
    std::string id{};
    /// The check was cancelled, or gave no verdict. Nothing is kept.
    bool cancelled{};
    /// The verdict, when the check finished and was not cancelled.
    std::optional<oa::data::mutators::VerdictRecord> record{};
    /// The key the job carried. Empty when the check had none.
    std::optional<oa::data::mutators::VerdictKey> key{};
    /// Which check this was.
    CheckKind kind{CheckKind::mutator};
    /// The brain's verdict, when a brain check finished and was not cancelled.
    std::optional<oa::ui::library::Verdict> brain{};
    /// The key a brain job carried. Empty when the check had none.
    std::optional<BrainVerdictKey> brain_key{};
};

namespace content {

/// Runs a prepared check without reaching back into either game.
///
/// @param job the prepared package
/// @param cancel set when the result is no longer wanted
/// @return the verdict or a cancelled outcome
[[nodiscard]] MutatorCheckOutcome
run_check(const MutatorCheck& job, const std::atomic<bool>& cancel);

/// Queues a check behind the running one, in place of a waiting check of the
/// same id and kind, so only the newest choice of a package is checked.
///
/// @param[in,out] waiting the checks that have not started, oldest first
/// @param job the check
void wait_turn(std::vector<MutatorCheck>& waiting, MutatorCheck job);

/// Makes a worker job that reads the package, resolves the default seat and runs fits.
///
/// @param facts the game and mod the brain sees
/// @param summary the localised sentence for a brain that fits
/// @param load reads the brain and applies the game's rules for its seat
/// @return work for a brain check
[[nodiscard]] std::function<std::optional<ui::library::Verdict>(const std::atomic<bool>&)>
brain_check_work(
    data::brain_facts::GameFacts facts,
    std::string summary,
    std::function<bool(InstalledBrain&, ResolvedSeat&, std::string&)> load
);

/// Tests whether a dry run stopped at the player's request.
/// @param record the result of a dry run
/// @return true when the result must be discarded
[[nodiscard]] bool cancelled_verdict(const data::mutators::VerdictRecord& record);

/// Prepares a dry run to execute on a worker.
///
/// @param job the run with its own game files
/// @param id the mutator's id for the log
/// @return work for a mutator check
[[nodiscard]] std::function<std::optional<data::mutators::VerdictRecord>(const std::atomic<bool>&)>
dry_run_work(data::mutators::DryRunJob job, std::string id);

/// Identifies the game files and rules a check reads.
///
/// @param sim_hex the rules digest as hex digits
/// @param profile the profile in play, null for the base game
/// @param base_game the content id
/// @param expansions the enabled expansions
/// @param loose_roots loose folders in precedence order
/// @param mounts archives in mount order
/// @return the mod part of a verdict key
[[nodiscard]] base::sha256::Digest mod_digest_of(
    std::string_view sim_hex,
    const data::mod_profile::ModProfile* profile,
    std::string_view base_game,
    std::span<const std::string> expansions,
    std::span<const std::filesystem::path> loose_roots,
    std::span<const std::filesystem::path> mounts
);

/// Names the mod for a dry run.
/// @param profile the profile in play
/// @return name and version, empty for the base game
[[nodiscard]] std::string mod_label_of(const data::mod_profile::ModProfile* profile);

/// Reads the player's saved dry runs.
/// @param user_folder the player's folder
/// @return all readable records
[[nodiscard]] std::vector<data::mutators::RememberedVerdict>
read_mutator_verdicts(const std::filesystem::path& user_folder);

/// Saves the verdict for one loadout, mod and engine.
/// @param user_folder the player's folder
/// @param key the job's key
/// @param record the result to keep
void remember_mutator_verdict(
    const std::filesystem::path& user_folder,
    const data::mutators::VerdictKey& key,
    const data::mutators::VerdictRecord& record
);

} // namespace content
} // namespace oa::app
