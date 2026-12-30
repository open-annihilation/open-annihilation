// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/mod_checks.hpp"

#include "oa/app/brain_package.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/check.hpp"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <system_error>
#include <utility>

namespace oa::app::content {
namespace library = oa::ui::library;
namespace mutators = oa::data::mutators;

namespace {
/// Appends one line for each folder and archive the dry run reads.
///
/// The simulation hash and the profile do not name those files: a mod
/// folder without `oamod.yaml` has no profile and plays 3.1c's rules, and a
/// game folder that is not the managed copy announces no expansions. Each
/// loose folder is `loose`, a tab and its path. Each archive, in mount
/// order, is `archive`, a tab, its path, a tab, its size in bytes, a tab
/// and its last write time in nanoseconds of the file clock, with `-` for
/// a size or a time that cannot be read. So an archive added, removed or
/// replaced asks again. An edit to a loose file does not.
void append_store_sources(
    std::string& message,
    std::span<const std::filesystem::path> loose_roots,
    std::span<const std::filesystem::path> mounts
) {
    for (const std::filesystem::path& root : loose_roots) {
        message += "loose\t";
        message += oa::platform::path_to_utf8(root);
        message.push_back('\n');
    }
    for (const std::filesystem::path& archive : mounts) {
        message += "archive\t";
        message += oa::platform::path_to_utf8(archive);
        message.push_back('\t');
        std::error_code size_error;
        const uintmax_t size = std::filesystem::file_size(archive, size_error);
        message += size_error ? std::string("-") : std::to_string(size);
        message.push_back('\t');
        std::error_code time_error;
        const std::filesystem::file_time_type written =
            std::filesystem::last_write_time(archive, time_error);
        const int64_t ticks = static_cast<int64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(written.time_since_epoch()).count()
        );
        message += time_error ? std::string("-") : std::to_string(ticks);
        message.push_back('\n');
    }
}

/// The mod key's message. It is not the simulation hash alone.
///
/// `oa-mutator-mod-1` and a line feed, the 64 hex digits `simulation_hash`
/// returns, a line feed, then the mod's id, version and packaging revision
/// each on a line (the word `none` for each when no mod profile is loaded),
/// the base game id,
/// each rule-changing expansion id in announcement order, one per line,
/// and last the lines `append_store_sources` writes for the probe store's
/// folders and archives.
std::string mod_key_message(
    std::string_view sim_hex,
    const oa::data::mod_profile::ModProfile* profile,
    std::string_view base_game,
    std::span<const std::string> expansions,
    std::span<const std::filesystem::path> loose_roots,
    std::span<const std::filesystem::path> mounts
) {
    std::string message = "oa-mutator-mod-1\n";
    message.append(sim_hex);
    message.push_back('\n');
    if (profile == nullptr) {
        message += "none\nnone\nnone\n";
    } else {
        message += profile->id;
        message.push_back('\n');
        message += profile->version;
        message.push_back('\n');
        message += std::to_string(profile->packaging.revision);
        message.push_back('\n');
    }
    message += base_game;
    message.push_back('\n');
    for (const std::string& expansion : expansions) {
        message += expansion;
        message.push_back('\n');
    }
    append_store_sources(message, loose_roots, mounts);
    return message;
}

/// Hashes the bytes of a mod key message.
oa::base::sha256::Digest digest_of_text(std::string_view text) {
    std::vector<uint8_t> bytes(text.size());
    for (std::size_t index = 0; index < text.size(); ++index)
        bytes[index] = static_cast<uint8_t>(static_cast<unsigned char>(text[index]));
    return oa::base::sha256::digest_of(bytes);
}

} // namespace

oa::base::sha256::Digest mod_digest_of(
    std::string_view sim_hex,
    const oa::data::mod_profile::ModProfile* profile,
    std::string_view base_game,
    std::span<const std::string> expansions,
    std::span<const std::filesystem::path> loose_roots,
    std::span<const std::filesystem::path> mounts
) {
    return digest_of_text(
        mod_key_message(sim_hex, profile, base_game, expansions, loose_roots, mounts)
    );
}

std::string mod_label_of(const oa::data::mod_profile::ModProfile* profile) {
    if (profile == nullptr)
        return {};
    std::string label = profile->name;
    if (!profile->version.empty()) {
        if (!label.empty())
            label.push_back(' ');
        label += profile->version;
    }
    return label;
}

namespace {
/// Locates the cache shared by the games in this user folder.
std::filesystem::path verdicts_path(const std::filesystem::path& user_folder) {
    return user_folder / std::string(cache_folder_name) / std::string(mutators::verdicts_file_name);
}

/// Reads at most the cache limit plus one byte so an oversized file is rejected.
std::vector<mutators::RememberedVerdict> read_verdict_file(const std::filesystem::path& path) {
    std::FILE* file = oa::platform::open_file(path, "rb");
    if (file == nullptr)
        return {};
    std::vector<uint8_t> bytes(mutators::verdicts_file_most_bytes + 1);
    const std::size_t got = std::fread(bytes.data(), 1, bytes.size(), file);
    const bool failed = std::ferror(file) != 0;
    std::fclose(file);
    if (failed)
        return {};
    return mutators::read_verdicts(std::span<const uint8_t>(bytes.data(), got));
}

} // namespace

bool cancelled_verdict(const mutators::VerdictRecord& record) {
    return record.verdict == mutators::Verdict::failed &&
           record.reason == mutators::dry_run_cancelled_reason;
}

std::vector<mutators::RememberedVerdict>
read_mutator_verdicts(const std::filesystem::path& user_folder) {
    return read_verdict_file(verdicts_path(user_folder));
}

void remember_mutator_verdict(
    const std::filesystem::path& user_folder,
    const mutators::VerdictKey& key,
    const mutators::VerdictRecord& record
) {
    if (cancelled_verdict(record))
        return;
    const std::filesystem::path path = verdicts_path(user_folder);
    std::vector<mutators::RememberedVerdict> stored = read_verdict_file(path);
    mutators::RememberedVerdict verdict;
    verdict.key = key;
    verdict.record = record;
    mutators::remember_verdict(stored, std::move(verdict));
    const std::vector<uint8_t> bytes = mutators::write_verdicts(stored);
    std::string error;
    if (!oa::platform::replace_file(path, bytes, &error)) {
        std::cerr << "open-annihilation: mutator check: " << error << '\n';
    }
}

std::function<std::optional<mutators::VerdictRecord>(const std::atomic<bool>&)>
dry_run_work(mutators::DryRunJob job, std::string id) {
    return [job = std::move(job), id = std::move(id)](
               const std::atomic<bool>& cancel
           ) -> std::optional<mutators::VerdictRecord> {
        const mutators::VerdictRecord record = mutators::run_dry_run(job, cancel);
        if (!cancelled_verdict(record)) {
            const std::string label =
                record.mod_label.empty() ? std::string("No Mod") : record.mod_label;
            std::cerr << "open-annihilation: mutator check: " << id << " with " << label << ": "
                      << mutators::verdict_word(record.verdict) << '\n';
        }
        return record;
    };
}

void wait_turn(std::vector<MutatorCheck>& waiting, MutatorCheck job) {
    for (MutatorCheck& queued : waiting) {
        if (queued.id == job.id && queued.kind == job.kind) {
            queued = std::move(job);
            return;
        }
    }
    waiting.push_back(std::move(job));
}

std::function<std::optional<library::Verdict>(const std::atomic<bool>&)> brain_check_work(
    data::brain_facts::GameFacts facts,
    std::string summary,
    std::function<bool(InstalledBrain&, ResolvedSeat&, std::string&)> load
) {
    return [facts = std::move(facts), summary = std::move(summary), load = std::move(load)](
               const std::atomic<bool>& cancel
           ) -> std::optional<library::Verdict> {
        try {
            if (cancel.load())
                return std::nullopt;
            std::string error;
            InstalledBrain installed;
            ResolvedSeat resolved;
            if (!load(installed, resolved, error)) {
                library::Verdict verdict;
                verdict.state = library::Verdict::State::failed;
                verdict.reason =
                    error.empty() ? std::string("the brain could not be seated") : error;
                return verdict;
            }
            std::vector<oa::sim::brains::PackageFile> files;
            std::vector<oa::sim::brains::OptionValue> options;
            std::vector<oa::sim::brains::NetworkFile> networks;
            const oa::sim::brains::SeatSpec spec =
                seat_spec(0, installed, resolved, files, options, networks);
            if (cancel.load())
                return std::nullopt;
            const oa::sim::brains::SeatOutcome outcome = oa::sim::brains::check_brain(spec, facts);
            if (cancel.load())
                return std::nullopt;
            library::Verdict verdict;
            switch (outcome.result) {
            case oa::sim::brains::SeatResult::seated:
                verdict.state = library::Verdict::State::compatible;
                verdict.summary = summary;
                break;
            case oa::sim::brains::SeatResult::does_not_fit:
                verdict.state = library::Verdict::State::incompatible;
                if (outcome.reason[0] != '\0')
                    verdict.reason = std::string(outcome.reason.data());
                break;
            case oa::sim::brains::SeatResult::refused:
            case oa::sim::brains::SeatResult::failed:
                verdict.state = library::Verdict::State::failed;
                if (outcome.reason[0] != '\0')
                    verdict.reason = std::string(outcome.reason.data());
                else {
                    const std::string described = oa::data::script_host::describe(outcome.error);
                    verdict.reason = described.empty()
                                         ? std::string("the brain could not be seated")
                                         : described;
                }
                break;
            }
            return verdict;
        } catch (const std::exception& thrown) {
            if (cancel.load())
                return std::nullopt;
            library::Verdict verdict;
            verdict.state = library::Verdict::State::failed;
            verdict.reason = thrown.what();
            if (verdict.reason.empty())
                verdict.reason = "the brain could not be seated";
            return verdict;
        } catch (...) {
            if (cancel.load())
                return std::nullopt;
            library::Verdict verdict;
            verdict.state = library::Verdict::State::failed;
            verdict.reason = "the brain could not be seated";
            return verdict;
        }
    };
}

MutatorCheckOutcome run_check(const MutatorCheck& job, const std::atomic<bool>& cancel) {
    MutatorCheckOutcome outcome;
    outcome.id = job.id;
    outcome.kind = job.kind;
    const bool stopped = cancel.load();
    outcome.key = job.key;
    outcome.brain_key = job.brain_key;
    const bool brain = job.kind == CheckKind::brain;
    const bool ready = brain ? static_cast<bool>(job.brain_work) : static_cast<bool>(job.work);
    if (stopped || !ready) {
        outcome.cancelled = true;
    } else {
        try {
            if (brain) {
                outcome.brain = job.brain_work(cancel);
                outcome.cancelled = !outcome.brain.has_value() || cancel.load();
                if (outcome.cancelled)
                    outcome.brain.reset();
            } else {
                outcome.record = job.work(cancel);
                outcome.cancelled = !outcome.record.has_value() || cancel.load();
                if (outcome.cancelled)
                    outcome.record.reset();
            }
        } catch (const std::exception& error) {
            std::cerr << "open-annihilation: library: the check failed: " << error.what() << '\n';
            outcome.cancelled = true;
        } catch (...) {
            std::cerr << "open-annihilation: library: the check failed\n";
            outcome.cancelled = true;
        }
    }
    return outcome;
}

} // namespace oa::app::content
