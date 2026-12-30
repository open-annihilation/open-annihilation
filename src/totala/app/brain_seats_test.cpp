// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An installed steady-commander package: which files are kept, which
// packages are refused, and the seat a choice resolves to, its level read
// by the mod's difficulty names.

#include "oa/app/brain_seats.hpp"

#include "oa/base/sha256.hpp"
#include "oa/core/game_state.h"
#include "oa/data/brain_library/seats.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/zip.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/classic.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace seats = oa::app;
namespace brains = oa::sim::brains;
namespace host = oa::data::script_host;
namespace sha = oa::base::sha256;
namespace rules = oa::data::match_rules;
namespace library = oa::data::brain_library;
namespace oabrain = oa::formats::oabrain;

/// 3.1c's difficulty names: what every mod that renames nothing plays by.
constexpr rules::AiDifficultyNames base_names{};

/// The names of a mod that calls difficulty 0 Hard and difficulty 2 Easy.
///
/// @return the ai.difficulty-names record Ridge's profile gives
rules::AiDifficultyNames ridge_names() {
    rules::AiDifficultyNames names;
    names.enabled = true;
    names.names = {
        rules::AiDifficultyNamesNames::hard,
        rules::AiDifficultyNamesNames::medium,
        rules::AiDifficultyNamesNames::easy,
    };
    return names;
}

struct Scratch {
    fs::path path;

    Scratch() : path(oa::test::make_scratch_directory("B01-brain-seats")) {}

    ~Scratch() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

void write_file(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    if (!out)
        throw std::runtime_error("cannot write " + path.string());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out)
        throw std::runtime_error("cannot write " + path.string());
}

std::string manifest_text(std::string_view id, std::string_view digest) {
    std::string text;
    text += "oabrain: 1\n";
    text += "id: ";
    text += id;
    text += "\n";
    text += R"(name: "Steady Commander"
version: "1"
author:
  name: "A. Maker"
description: "Holds the line."
tags: ["classic"]
works-with: ["ridge"]
levels:
  - id: steady
    name: "Steady"
    difficulty: easy
  - id: hard
    name: "Hard"
    difficulty: hard
fullAwareness: true
networks:
  - id: scout
    file: "nets/scout.oann"
    sha256: ")";
    text += digest;
    text += "\"\n";
    text += R"(options:
  hold:
    type: "toggle"
    label: "Hold"
    default: true
  waves:
    type: "number"
    label: "Waves"
    min: 1
    max: 8
    step: 1
    default: 3
  stance:
    type: "choice"
    label: "Stance"
    values: ["hold", "push"]
    default: "hold"
  pace:
    type: "choice"
    label: "Pace"
    values: [1, 2]
    default: 2
)";
    return text;
}

const std::string_view network_text = "scout";

std::string network_digest() {
    const auto bytes = std::vector<uint8_t>(network_text.begin(), network_text.end());
    const auto hex = sha::to_hex(sha::digest_of(bytes));
    return std::string(hex.begin(), hex.end());
}

void plant(const fs::path& folder, std::string_view written_id) {
    write_file(folder / "brain.lua", "return {}\n");
    write_file(folder / "lua" / "a" / "b.lua", "return {}\n");
    write_file(folder / "nets" / "scout.oann", network_text);
    write_file(folder / "data" / "plans.csv", "plan\n");
    write_file(folder / ".oa-origin.yaml", "origin: kept\n");
    write_file(folder / "oabrain.yaml", manifest_text(written_id, network_digest()));
}

const seats::ResolvedOption* option_named(const seats::ResolvedSeat& seat, std::string_view id) {
    for (const seats::ResolvedOption& option : seat.options) {
        if (option.id == id)
            return &option;
    }
    return nullptr;
}

void reads_every_file_but_the_origin() {
    Scratch scratch;
    const fs::path folder = scratch.path / "steady-commander";
    plant(folder, "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    OA_CHECK(error.empty());
    OA_CHECK(installed->folder == folder);
    OA_CHECK(installed->manifest.id == "steady-commander");
    OA_CHECK(installed->manifest.full_awareness);
    const std::vector<std::string> expected = {
        "brain.lua", "data/plans.csv", "lua/a/b.lua", "nets/scout.oann", "oabrain.yaml"
    };
    OA_CHECK(installed->files.size() == expected.size());
    for (std::size_t index = 0; index < expected.size() && index < installed->files.size(); ++index)
        OA_CHECK(installed->files[index].first == expected[index]);
    bool saw_origin = false;
    for (const auto& held : installed->files)
        saw_origin = saw_origin || held.first == ".oa-origin.yaml";
    OA_CHECK(!saw_origin);
    OA_CHECK(installed->files[3].second.size() == network_text.size());
}

void refuses_a_missing_folder() {
    Scratch scratch;
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "the package folder is missing");
}

void refuses_an_id_that_is_not_a_folder_name() {
    Scratch scratch;
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady/commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "the brain id is not a folder name");
}

void refuses_a_manifest_id_that_differs() {
    Scratch scratch;
    plant(scratch.path / "other-commander", "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "other-commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "the manifest id does not match the folder");
}

void refuses_a_link() {
    Scratch scratch;
    const fs::path folder = scratch.path / "steady-commander";
    plant(folder, "steady-commander");
    std::error_code link_error;
    fs::create_symlink(folder / "brain.lua", folder / "linked.lua", link_error);
    std::error_code status_error;
    if (link_error || !fs::is_symlink(fs::symlink_status(folder / "linked.lua", status_error))) {
        std::fprintf(stderr, "brain seats: skipped the symbolic link case\n");
        return;
    }
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "the package holds a link");
}

void refuses_a_file_outside_the_layout() {
    Scratch scratch;
    const fs::path folder = scratch.path / "steady-commander";
    plant(folder, "steady-commander");
    write_file(folder / "notes.txt", "no\n");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "notes.txt is not a file a brain may hold");
}

void refuses_a_folder_over_the_size_guard() {
    Scratch scratch;
    const fs::path folder = scratch.path / "steady-commander";
    plant(folder, "steady-commander");
    fs::resize_file(folder / "data" / "plans.csv", (uintmax_t{128} << 20) + 1);
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(!installed.has_value());
    OA_CHECK(error == "the package is larger than 128 MiB");
}

/// Writes what the installer keeps after an update: the version it replaced,
/// with that version's own origin record, in a `.backup` folder at the
/// folder's top. The older version holds a file no brain may hold, a file
/// over the size guard and, where the system makes one, a link, so that any
/// of them read would refuse the brain.
///
/// @param folder the brain's folder
/// @param backup the backup folder's name, `.backup` in any case
/// @param over_the_guard true to make the older version's table larger than
///     the size guard
void plant_backup(const fs::path& folder, std::string_view backup, bool over_the_guard) {
    const fs::path kept = folder / std::string(backup);
    std::string older = manifest_text("steady-commander", network_digest());
    const std::string version_line = "version: \"1\"";
    older.replace(older.find(version_line), version_line.size(), "version: \"0\"");
    write_file(kept / "oabrain.yaml", older);
    write_file(kept / "brain.lua", "return { older = true }\n");
    write_file(kept / "lua" / "old.lua", "return {}\n");
    write_file(kept / "nets" / "scout.oann", network_text);
    write_file(kept / "data" / "plans.csv", "plan\n");
    if (over_the_guard)
        fs::resize_file(kept / "data" / "plans.csv", (uintmax_t{128} << 20) + 1);
    write_file(kept / "notes.txt", "not a file a brain may hold\n");
    write_file(kept / ".oa-origin.yaml", "origin: older\n");
    std::error_code link_error;
    fs::create_symlink(kept / "brain.lua", kept / "linked.lua", link_error);
}

/// A brain an update replaced still seats: the installer's `.backup`, with
/// the older version and its own origin record, and the origin record at the
/// top are passed over in any case. The files, the size total and the
/// fingerprint are those of the same folder without them.
void passes_over_the_installers_backup() {
    const std::array<std::string_view, 3> spellings = {".backup", ".Backup", ".BACKUP"};
    for (const std::string_view backup : spellings) {
        Scratch scratch;
        const fs::path plain_root = scratch.path / "plain";
        const fs::path kept_root = scratch.path / "kept";
        plant(plain_root / "steady-commander", "steady-commander");
        plant(kept_root / "steady-commander", "steady-commander");
        plant_backup(kept_root / "steady-commander", backup, backup == ".backup");
        fs::remove(kept_root / "steady-commander" / ".oa-origin.yaml");
        write_file(kept_root / "steady-commander" / ".OA-Origin.yaml", "origin: kept\n");
        std::string plain_error;
        const auto plain = seats::read_installed_brain(plain_root, "steady-commander", plain_error);
        std::string error;
        const auto kept = seats::read_installed_brain(kept_root, "steady-commander", error);
        OA_CHECK(plain.has_value());
        OA_CHECK(kept.has_value());
        OA_CHECK(error.empty());
        if (!plain || !kept) {
            const std::string named(backup);
            std::fprintf(stderr, "brain seats: %s: %s\n", named.c_str(), error.c_str());
            continue;
        }
        OA_CHECK(kept->files == plain->files);

        seats::BrainSeatChoice choice;
        choice.id = "steady-commander";
        seats::ResolvedSeat resolved;
        OA_CHECK(seats::resolve_seat(*kept, choice, base_names, resolved, error));
        OA_CHECK(resolved.version == "1");
        seats::ResolvedSeat plain_resolved;
        OA_CHECK(seats::resolve_seat(*plain, choice, base_names, plain_resolved, error));
        std::vector<brains::PackageFile> files;
        std::vector<brains::OptionValue> options;
        std::vector<brains::NetworkFile> networks;
        const brains::SeatSpec spec =
            seats::seat_spec(0, *kept, resolved, files, options, networks);
        std::vector<brains::PackageFile> plain_files;
        std::vector<brains::OptionValue> plain_options;
        std::vector<brains::NetworkFile> plain_networks;
        const brains::SeatSpec plain_spec =
            seats::seat_spec(0, *plain, plain_resolved, plain_files, plain_options, plain_networks);
        OA_CHECK(spec.files.size() == 5);
        OA_CHECK(spec.files.size() == plain_spec.files.size());
        const std::array<char, 65> fingerprint = brains::classic_fingerprint(spec.files);
        OA_CHECK(fingerprint[0] != '\0');
        OA_CHECK(fingerprint == brains::classic_fingerprint(plain_spec.files));
    }
}

/// Only the top's `.backup` and origin record are the installer's: the same
/// names deeper in the folder, and any other stray file, are still refused.
void refuses_the_installers_names_below_the_top() {
    const std::vector<std::pair<std::string, std::string>> strays = {
        {"lua/.backup/old.lua", "lua/.backup/old.lua is not a file a brain may hold"},
        {"data/.oa-origin.yaml", "data/.oa-origin.yaml is not a file a brain may hold"},
        {".backups/brain.lua", ".backups/brain.lua is not a file a brain may hold"},
        {"notes.txt", "notes.txt is not a file a brain may hold"},
    };
    for (const auto& [stray, refusal] : strays) {
        Scratch scratch;
        const fs::path folder = scratch.path / "steady-commander";
        plant(folder, "steady-commander");
        plant_backup(folder, ".backup", false);
        write_file(folder / oa::platform::path_from_utf8(stray), "return {}\n");
        std::string error;
        const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
        OA_CHECK(!installed.has_value());
        OA_CHECK(error == refusal);
        if (error != refusal)
            std::fprintf(stderr, "brain seats: %s: %s\n", stray.c_str(), error.c_str());
    }
}

void resolves_the_first_level_and_the_defaults() {
    Scratch scratch;
    plant(scratch.path / "steady-commander", "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;

    seats::BrainSeatChoice choice;
    choice.id = "steady-commander";
    seats::ResolvedSeat resolved;
    OA_CHECK(seats::resolve_seat(*installed, choice, base_names, resolved, error));
    OA_CHECK(resolved.level == "steady");
    OA_CHECK(resolved.difficulty == OA_DIFFICULTY_EASY);
    OA_CHECK(resolved.version == "1");
    OA_CHECK(resolved.full_awareness);
    OA_CHECK(resolved.options.size() == 4);
    const seats::ResolvedOption* hold = option_named(resolved, "hold");
    const seats::ResolvedOption* waves = option_named(resolved, "waves");
    const seats::ResolvedOption* stance = option_named(resolved, "stance");
    const seats::ResolvedOption* pace = option_named(resolved, "pace");
    OA_CHECK(hold != nullptr && hold->kind == brains::OptionKind::toggle && hold->toggle);
    OA_CHECK(waves != nullptr && waves->kind == brains::OptionKind::number && waves->number == 3.0);
    OA_CHECK(stance != nullptr && stance->text == "hold");
    OA_CHECK(
        pace != nullptr && pace->kind == brains::OptionKind::choice && pace->text.empty() &&
        pace->number == 2.0
    );
    OA_CHECK(resolved.options[0].id == "hold");
    OA_CHECK(resolved.options[3].id == "pace");
    OA_CHECK(resolved.networks.size() == 1);
    OA_CHECK(resolved.networks[0].id == "scout");
    OA_CHECK(resolved.networks[0].path == "nets/scout.oann");
    OA_CHECK(resolved.networks[0].sha256 == network_digest());

    seats::BrainSeatChoice named;
    named.id = "steady-commander";
    named.level = "hard";
    named.options.push_back({"stance", "push"});
    named.options.push_back({"waves", "4"});
    named.options.push_back({"waves", "6"});
    seats::ResolvedSeat picked;
    OA_CHECK(seats::resolve_seat(*installed, named, base_names, picked, error));
    OA_CHECK(picked.level == "hard");
    OA_CHECK(picked.difficulty == OA_DIFFICULTY_HARD);
    const seats::ResolvedOption* picked_waves = option_named(picked, "waves");
    const seats::ResolvedOption* picked_stance = option_named(picked, "stance");
    OA_CHECK(picked_waves != nullptr && picked_waves->number == 6.0);
    OA_CHECK(picked_stance != nullptr && picked_stance->text == "push");
    OA_CHECK(picked.options[0].id == "hold");
    OA_CHECK(picked.options[2].id == "stance");
}

// A level's word names the difficulty the mod calls by it. Under 3.1c's
// names hard is difficulty 2; under names that call difficulty 0 Hard, hard
// is difficulty 0 and easy difficulty 2.
void reads_a_level_by_the_mods_names() {
    OA_CHECK(seats::level_difficulty(oabrain::Difficulty::easy, base_names) == OA_DIFFICULTY_EASY);
    OA_CHECK(
        seats::level_difficulty(oabrain::Difficulty::medium, base_names) == OA_DIFFICULTY_MEDIUM
    );
    OA_CHECK(seats::level_difficulty(oabrain::Difficulty::hard, base_names) == OA_DIFFICULTY_HARD);
    const rules::AiDifficultyNames ridge = ridge_names();
    OA_CHECK(seats::level_difficulty(oabrain::Difficulty::hard, ridge) == OA_DIFFICULTY_EASY);
    OA_CHECK(seats::level_difficulty(oabrain::Difficulty::medium, ridge) == OA_DIFFICULTY_MEDIUM);
    OA_CHECK(seats::level_difficulty(oabrain::Difficulty::easy, ridge) == OA_DIFFICULTY_HARD);
    OA_CHECK(
        seats::level_seat_difficulty(oabrain::Difficulty::hard, base_names) ==
        library::Difficulty::hard
    );
    OA_CHECK(
        seats::level_seat_difficulty(oabrain::Difficulty::hard, ridge) == library::Difficulty::easy
    );
    OA_CHECK(
        seats::level_seat_difficulty(oabrain::Difficulty::easy, ridge) == library::Difficulty::hard
    );
    OA_CHECK(
        seats::level_seat_difficulty(oabrain::Difficulty::medium, ridge) ==
        library::Difficulty::medium
    );

    Scratch scratch;
    plant(scratch.path / "steady-commander", "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    seats::BrainSeatChoice choice;
    choice.id = "steady-commander";
    choice.level = "hard";
    seats::ResolvedSeat resolved;
    OA_CHECK(seats::resolve_seat(*installed, choice, ridge, resolved, error));
    OA_CHECK(resolved.level == "hard");
    OA_CHECK(resolved.difficulty == OA_DIFFICULTY_EASY);
    std::vector<brains::PackageFile> files;
    std::vector<brains::OptionValue> options;
    std::vector<brains::NetworkFile> networks;
    const brains::SeatSpec spec =
        seats::seat_spec(1, *installed, resolved, files, options, networks);
    OA_CHECK(spec.level == "hard");
    OA_CHECK(spec.difficulty == OA_DIFFICULTY_EASY);

    choice.level = "steady";
    OA_CHECK(seats::resolve_seat(*installed, choice, ridge, resolved, error));
    OA_CHECK(resolved.difficulty == OA_DIFFICULTY_HARD);
    OA_CHECK(seats::resolve_seat(*installed, choice, base_names, resolved, error));
    OA_CHECK(resolved.difficulty == OA_DIFFICULTY_EASY);
}

void refuses_an_unknown_level_option_or_value() {
    Scratch scratch;
    plant(scratch.path / "steady-commander", "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    seats::ResolvedSeat resolved;
    resolved.level = "kept";

    seats::BrainSeatChoice level;
    level.level = "missing";
    OA_CHECK(!seats::resolve_seat(*installed, level, base_names, resolved, error));
    OA_CHECK(error == "unknown level missing");
    OA_CHECK(resolved.level == "kept");

    seats::BrainSeatChoice option;
    option.options.push_back({"nope", "1"});
    OA_CHECK(!seats::resolve_seat(*installed, option, base_names, resolved, error));
    OA_CHECK(error == "unknown option nope");

    seats::BrainSeatChoice value;
    value.options.push_back({"hold", "yes"});
    OA_CHECK(!seats::resolve_seat(*installed, value, base_names, resolved, error));
    OA_CHECK(error == "hold: yes is not true or false");
}

void seat_spec_views_match() {
    Scratch scratch;
    plant(scratch.path / "steady-commander", "steady-commander");
    std::string error;
    const auto installed = seats::read_installed_brain(scratch.path, "steady-commander", error);
    OA_CHECK(installed.has_value());
    if (!installed)
        return;
    seats::BrainSeatChoice choice;
    choice.id = "steady-commander";
    choice.level = "hard";
    seats::ResolvedSeat resolved;
    OA_CHECK(seats::resolve_seat(*installed, choice, base_names, resolved, error));

    std::vector<brains::PackageFile> files;
    std::vector<brains::OptionValue> options;
    std::vector<brains::NetworkFile> networks;
    const brains::SeatSpec spec =
        seats::seat_spec(1, *installed, resolved, files, options, networks);
    OA_CHECK(spec.player == 1);
    OA_CHECK(spec.id == "steady-commander");
    OA_CHECK(spec.name == "Steady Commander");
    OA_CHECK(spec.version == "1");
    OA_CHECK(spec.entry == "brain.lua");
    OA_CHECK(spec.level == "hard");
    OA_CHECK(spec.difficulty == OA_DIFFICULTY_HARD);
    OA_CHECK(spec.full_awareness);
    OA_CHECK(spec.bank.per_tick == host::default_tick_allowance);
    OA_CHECK(spec.bank.ticks == host::default_bank_ticks);
    OA_CHECK(spec.bank.call_time_limit == host::default_call_time_limit);
    OA_CHECK(spec.files.size() == 5);
    OA_CHECK(spec.files[0].path == "brain.lua");
    OA_CHECK(spec.options.size() == 4);
    OA_CHECK(spec.options[3].id == "pace");
    OA_CHECK(spec.options[3].text.empty());
    OA_CHECK(spec.options[3].number == 2.0);
    OA_CHECK(spec.networks.size() == 1);
    OA_CHECK(spec.networks[0].path == "nets/scout.oann");
    const auto bytes = std::vector<uint8_t>(network_text.begin(), network_text.end());
    OA_CHECK(spec.networks[0].sha256 == sha::digest_of(bytes));
    OA_CHECK(spec.version.data() == resolved.version.data());
    OA_CHECK(spec.files.data() == files.data());
}

std::string reason_in(std::string_view notice) {
    const std::size_t open = notice.rfind('(');
    const std::size_t close = notice.find("); the engine", open);
    if (open == std::string_view::npos || close == std::string_view::npos || close <= open)
        return {};
    return std::string(notice.substr(open + 1, close - open - 1));
}

void notices_cut_a_reason_on_a_character() {
    const std::string dropped_reason(159, 'a');
    const std::string over = dropped_reason + "\xC3\xA9";
    const std::string exact(158, 'a');
    const std::string kept_reason = exact + "\xC3\xA9";
    const std::string_view words[] = {
        seats::brain_could_not_start_words,
        seats::brain_does_not_fit_words,
        seats::brain_stopped_words,
    };
    for (const std::string_view word : words) {
        const std::string dropped = seats::brain_notice(word, "Steady", over);
        const std::string cut = reason_in(dropped);
        OA_CHECK(cut == dropped_reason);
        OA_CHECK(cut.find('\xC3') == std::string::npos);
        OA_CHECK(dropped.find("Steady") != std::string::npos);
        const std::string kept = seats::brain_notice(word, "Steady", kept_reason);
        OA_CHECK(reason_in(kept) == kept_reason);
        OA_CHECK(kept.find("\xC3\xA9") != std::string::npos);
    }
}

void the_debt_notice_writes_seconds_and_millions_to_a_tenth() {
    OA_CHECK(
        seats::brain_debt_notice("Warden", 3'249'999, 45'050'000, 2, 12) ==
        "Warden is behind on its turns: it owes 3.2 s and 45.1 million instructions, and 2 were "
        "cut short and 12 skipped since the last notice"
    );
    const std::string none = seats::brain_debt_notice("Steady", 0, 0, 0, 1);
    OA_CHECK(none.find("owes 0.0 s and 0.0 million instructions") != std::string::npos);
    OA_CHECK(none.find("0 were cut short and 1 skipped") != std::string::npos);
    OA_CHECK(
        seats::brain_debt_notice("Steady", 22'500'000, 199'960'000, 0, 0)
            .find("owes 22.5 s and 200.0 million") != std::string::npos
    );
}

void log_writes_the_header_and_stops_at_one_mebibyte() {
    const fs::path root = oa::test::make_scratch_directory("B04-brain-log");
    fs::path path;
    {
        seats::BrainLog log;
        log.begin(root, 2, "Steady Commander", "1", "steady-commander", "steady", 42);
        OA_CHECK(log.open());
        path = log.path();
        OA_CHECK(path.filename() == "seat-3.log");
        OA_CHECK(path.parent_path().filename() == "brains");
        OA_CHECK(path.parent_path().parent_path().filename() == "logs");
        log.line(0, "from-start");
        host::ScriptError error;
        error.kind = host::ErrorKind::runtime;
        error.package_id = "steady-commander";
        error.phase = "tick";
        error.chunk = "brain.lua";
        error.line = 4;
        error.message = "attempt to index a nil value";
        error.traceback = "stack traceback:\n\tbrain.lua:4: in main chunk";
        host::ScriptError cut;
        cut.kind = host::ErrorKind::time_limit;
        cut.package_id = "steady-commander";
        cut.phase = "tick";
        cut.chunk = "lua/plan.lua";
        cut.line = 12;
        cut.message = "tick ran for more than 2500 milliseconds on this computer and was cut short";
        cut.traceback = "stack traceback:\n\tlua/plan.lua:12: in function 'think'";
        log.cut(5, cut);
        log.stop(7, error);
        const std::string wide(400, 'w');
        while (log.open())
            log.line(9, wide);
        OA_CHECK(!log.open());
    }
    std::ifstream in(path, std::ios::binary);
    OA_CHECK(static_cast<bool>(in));
    const std::string file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    constexpr std::size_t mebibyte = std::size_t{1} << 20;
    OA_CHECK(file.size() <= mebibyte);
    OA_CHECK(file.starts_with(
        "Steady Commander 1 (steady-commander), level steady, seat 3, match seed 42\n"
    ));
    OA_CHECK(file.find("tick 0: from-start\n") != std::string::npos);
    OA_CHECK(
        file.find(
            "tick 7: stopped: steady-commander: tick: brain.lua:4: attempt to index a nil value\n"
        ) != std::string::npos
    );
    OA_CHECK(file.find("stack traceback:\n") != std::string::npos);
    OA_CHECK(file.find("\tbrain.lua:4: in main chunk\n") != std::string::npos);
    OA_CHECK(
        file.find(
            "tick 5: cut: steady-commander: tick: lua/plan.lua:12: tick ran for more than 2500 "
            "milliseconds on this computer and was cut short\n"
        ) != std::string::npos
    );
    OA_CHECK(file.find("\tlua/plan.lua:12: in function 'think'\n") != std::string::npos);
    OA_CHECK(file.find("tick 5: cut:") < file.find("tick 7: stopped:"));
    const std::string ending = "the log is full\n";
    OA_CHECK(file.size() >= ending.size());
    OA_CHECK(file.compare(file.size() - ending.size(), ending.size(), ending) == 0);
    std::error_code ignored;
    fs::remove_all(root, ignored);
}

const std::vector<uint8_t>*
file_named(const seats::InstalledBrain& installed, std::string_view path) {
    for (const auto& held : installed.files) {
        if (held.first == path)
            return &held.second;
    }
    return nullptr;
}

/// An installed classic whose bytes are not this build's is replaced by the
/// shipped archive. A folder path, a matching install and a missing archive
/// are left as they are.
void shipped_classic_replaces_a_changed_install(const fs::path& classic_dir) {
    Scratch scratch;
    const fs::path installed_root = scratch.path / "Brains";
    fs::create_directories(installed_root);
    fs::copy(classic_dir, installed_root / "classic", fs::copy_options::recursive);
    const fs::path profile = installed_root / "classic" / "lua" / "profile.lua";
    {
        std::ofstream out(profile, std::ios::binary | std::ios::app);
        if (!out)
            throw std::runtime_error("cannot change the installed classic");
        out << "\n";
    }
    std::string error;
    const std::optional<seats::InstalledBrain> stale =
        seats::read_installed_brain(installed_root, "classic", error);
    OA_CHECK(stale.has_value());
    OA_CHECK(!seats::package_is_classic(*stale));
    const std::optional<seats::InstalledBrain> real =
        seats::read_installed_brain(classic_dir.parent_path(), "classic", error);
    OA_CHECK(real.has_value());
    OA_CHECK(seats::package_is_classic(*real));

    std::vector<oa::formats::zip::NewEntry> entries;
    entries.reserve(real->files.size());
    for (const auto& held : real->files)
        entries.push_back({held.first, held.second});
    std::vector<uint8_t> archive;
    oa::formats::zip::ZipError zip_error;
    OA_CHECK(oa::formats::zip::write_archive(entries, archive, zip_error));
    const fs::path archive_path = scratch.path / "classic.oabrain";
    {
        std::ofstream out(archive_path, std::ios::binary);
        if (!out)
            throw std::runtime_error("cannot write the shipped classic");
        out.write(
            reinterpret_cast<const char*>(archive.data()),
            static_cast<std::streamsize>(archive.size())
        );
    }

    const seats::ClassicPackage replaced =
        seats::classic_package_for_seat(*stale, false, archive_path);
    OA_CHECK(replaced.swapped);
    OA_CHECK(replaced.archive_note.empty());
    OA_CHECK(seats::package_is_classic(replaced.brain));
    const std::vector<uint8_t>* shipped_profile = file_named(replaced.brain, "lua/profile.lua");
    const std::vector<uint8_t>* real_profile = file_named(*real, "lua/profile.lua");
    const std::vector<uint8_t>* stale_profile = file_named(*stale, "lua/profile.lua");
    OA_CHECK(shipped_profile != nullptr && real_profile != nullptr && stale_profile != nullptr);
    OA_CHECK(*shipped_profile == *real_profile);
    OA_CHECK(*shipped_profile != *stale_profile);

    const seats::ClassicPackage folder_seat =
        seats::classic_package_for_seat(*stale, true, archive_path);
    OA_CHECK(!folder_seat.swapped);
    OA_CHECK(folder_seat.archive_note.empty());
    OA_CHECK(!seats::package_is_classic(folder_seat.brain));
    const seats::ClassicPackage already =
        seats::classic_package_for_seat(*real, false, archive_path);
    OA_CHECK(!already.swapped);
    OA_CHECK(seats::package_is_classic(already.brain));
    const fs::path missing_path = scratch.path / "missing.oabrain";
    const seats::ClassicPackage missing =
        seats::classic_package_for_seat(*stale, false, missing_path);
    OA_CHECK(!missing.swapped);
    OA_CHECK(!seats::package_is_classic(missing.brain));
    OA_CHECK(
        missing.archive_note ==
        oa::platform::path_to_utf8(missing_path) + " is missing; the installed copy plays this seat"
    );

    const fs::path garbage_path = scratch.path / "garbage.oabrain";
    write_file(garbage_path, "not a package");
    const seats::ClassicPackage garbage =
        seats::classic_package_for_seat(*stale, false, garbage_path);
    OA_CHECK(!garbage.swapped);
    OA_CHECK(!seats::package_is_classic(garbage.brain));
    const std::string garbage_named = oa::platform::path_to_utf8(garbage_path);
    OA_CHECK(garbage.archive_note.find(garbage_named + " could not be read (") == 0);
    OA_CHECK(
        garbage.archive_note.find("); the installed copy plays this seat") != std::string::npos
    );
    OA_CHECK(
        garbage.archive_note.find(
            oa::formats::zip::zip_status_message(oa::formats::zip::ZipStatus::no_end_record)
        ) != std::string::npos
    );

    const fs::path other_path = scratch.path / "other.oabrain";
    // NewEntry keeps views, so the bytes have to outlive the archive write.
    std::vector<std::pair<std::string, std::vector<uint8_t>>> other_files = real->files;
    for (auto& held : other_files) {
        if (held.first == "lua/profile.lua" && !held.second.empty())
            held.second[0] = static_cast<uint8_t>(held.second[0] ^ 0x1u);
    }
    std::vector<oa::formats::zip::NewEntry> other_entries;
    other_entries.reserve(other_files.size());
    for (const auto& held : other_files)
        other_entries.push_back({held.first, held.second});
    std::vector<uint8_t> other_archive;
    OA_CHECK(oa::formats::zip::write_archive(other_entries, other_archive, zip_error));
    {
        std::ofstream out(other_path, std::ios::binary);
        if (!out)
            throw std::runtime_error("cannot write the other package");
        out.write(
            reinterpret_cast<const char*>(other_archive.data()),
            static_cast<std::streamsize>(other_archive.size())
        );
    }
    const seats::ClassicPackage other = seats::classic_package_for_seat(*stale, false, other_path);
    OA_CHECK(!other.swapped);
    OA_CHECK(!seats::package_is_classic(other.brain));
    OA_CHECK(
        other.archive_note == oa::platform::path_to_utf8(other_path) +
                                  " is not this build's Classic; the installed copy plays this seat"
    );

    std::string seat_error;
    const seats::BrainForSeat through =
        seats::read_brain_for_seat(installed_root, "classic", false, seat_error);
    OA_CHECK(through.brain.has_value());
    OA_CHECK(seat_error.empty());
    if (through.swapped) {
        OA_CHECK(through.archive_note.empty());
        OA_CHECK(seats::package_is_classic(*through.brain));
        const std::vector<uint8_t>* played = file_named(*through.brain, "lua/profile.lua");
        OA_CHECK(played != nullptr && real_profile != nullptr && *played == *real_profile);
    } else {
        OA_CHECK(!through.archive_note.empty());
        OA_CHECK(!seats::package_is_classic(*through.brain));
    }
    const seats::BrainForSeat named =
        seats::read_brain_for_seat(installed_root, "classic", true, seat_error);
    OA_CHECK(named.brain.has_value());
    OA_CHECK(!named.swapped);
    OA_CHECK(named.archive_note.empty());
    OA_CHECK(!seats::package_is_classic(*named.brain));
}

/// An installed Classic an update replaced is still this build's Classic:
/// its `.backup`, a changed older copy with its own origin record, is not
/// among the files the fingerprint reads, so the seat keeps the installed
/// copy and is not swapped.
void classic_with_a_backup_stays_classic(const fs::path& classic_dir) {
    Scratch scratch;
    const fs::path installed_root = scratch.path / "Brains";
    const fs::path installed = installed_root / "classic";
    fs::create_directories(installed_root);
    fs::copy(classic_dir, installed, fs::copy_options::recursive);
    fs::copy(classic_dir, installed / ".backup", fs::copy_options::recursive);
    {
        std::ofstream out(
            installed / ".backup" / "lua" / "profile.lua", std::ios::binary | std::ios::app
        );
        if (!out)
            throw std::runtime_error("cannot change the kept classic");
        out << "\n";
    }
    write_file(installed / ".backup" / ".oa-origin.yaml", "origin: older\n");
    write_file(installed / ".oa-origin.yaml", "origin: kept\n");

    std::string error;
    const std::optional<seats::InstalledBrain> kept =
        seats::read_installed_brain(installed_root, "classic", error);
    OA_CHECK(kept.has_value());
    OA_CHECK(error.empty());
    const std::optional<seats::InstalledBrain> real =
        seats::read_installed_brain(classic_dir.parent_path(), "classic", error);
    OA_CHECK(real.has_value());
    if (!kept || !real)
        return;
    OA_CHECK(kept->files == real->files);
    OA_CHECK(seats::package_is_classic(*kept));

    std::string seat_error;
    const seats::BrainForSeat seat =
        seats::read_brain_for_seat(installed_root, "classic", false, seat_error);
    OA_CHECK(seat.brain.has_value());
    OA_CHECK(seat_error.empty());
    OA_CHECK(!seat.swapped);
    OA_CHECK(seat.archive_note.empty());
    OA_CHECK(seat.brain.has_value() && seats::package_is_classic(*seat.brain));
}

} // namespace

int main(int argc, char** argv) {
    try {
        reads_every_file_but_the_origin();
        refuses_a_missing_folder();
        refuses_an_id_that_is_not_a_folder_name();
        refuses_a_manifest_id_that_differs();
        refuses_a_link();
        refuses_a_file_outside_the_layout();
        refuses_a_folder_over_the_size_guard();
        passes_over_the_installers_backup();
        refuses_the_installers_names_below_the_top();
        resolves_the_first_level_and_the_defaults();
        reads_a_level_by_the_mods_names();
        refuses_an_unknown_level_option_or_value();
        seat_spec_views_match();
        notices_cut_a_reason_on_a_character();
        the_debt_notice_writes_seconds_and_millions_to_a_tenth();
        log_writes_the_header_and_stops_at_one_mebibyte();
        if (argc < 2) {
            std::fprintf(stderr, "app-brain-seats: the brains/classic folder is required\n");
            return 1;
        }
        shipped_classic_replaces_a_changed_install(fs::path(argv[1]));
        classic_with_a_backup_stays_classic(fs::path(argv[1]));
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "app-brain-seats: %s\n", ex.what());
        return 1;
    }
    return oa::test::check_exit_status();
}
