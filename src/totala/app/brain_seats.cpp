// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads one installed brain by this game's rules, puts the shipped Classic
// in place of a changed one, and reads a level by the mod's difficulty names.

#include "oa/app/brain_seats.hpp"

#include "oa/core/game_state.h"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/match_rules/difficulty_names.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/zip.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/sim/brains/classic.hpp"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <ostream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace oabrain = oa::formats::oabrain;

/// The words this game refuses a package with, and its rules.
/// `read_installed_brain` adds the id: the folder's name.
constexpr PackagePolicy installed_policy{
    .missing = "the package folder is missing",
    .unreadable = "the package folder could not be read",
    .link = "the package holds a link",
    .outside_path = "the package holds a path outside its folder",
    .too_large = "the package is larger than 128 MiB",
    .not_regular = "the package holds a file that is not a regular file",
    .refuse_colon = true,
    .installer_entries = true,
};

bool folder_name(std::string_view id) {
    if (id.empty() || id == "." || id == "..")
        return false;
    return id.find('/') == std::string_view::npos && id.find('\\') == std::string_view::npos;
}

/// Returns where a manifest's difficulty word sits in 3.1c's name tables.
///
/// @param difficulty the level's difficulty
/// @return 0 for easy, 1 for medium, 2 for hard
int32_t name_position(oabrain::Difficulty difficulty) noexcept {
    switch (difficulty) {
    case oabrain::Difficulty::easy:
        return 0;
    case oabrain::Difficulty::medium:
        return 1;
    case oabrain::Difficulty::hard:
        return 2;
    }
    return 1;
}

std::optional<InstalledBrain> read_oabrain_package(const fs::path& path, std::string& error) {
    std::vector<uint8_t> archive;
    if (!read_exact(path, installed_policy.unreadable, archive, error))
        return std::nullopt;
    if (archive.size() > oa::formats::zip::max_archive_bytes) {
        error = oa::formats::zip::zip_status_message(oa::formats::zip::ZipStatus::too_large);
        return std::nullopt;
    }
    oa::formats::zip::CentralDirectory directory;
    oa::formats::zip::ZipError zip_error;
    if (!oa::formats::zip::read_directory(archive, directory, zip_error)) {
        error = oa::formats::zip::zip_status_message(zip_error.status);
        return std::nullopt;
    }
    InstalledBrain installed;
    installed.folder = path;
    installed.files.reserve(directory.entries.size());
    for (const oa::formats::zip::Entry& entry : directory.entries) {
        if (entry.directory)
            continue;
        std::vector<uint8_t> bytes;
        if (!oa::formats::zip::read_entry(archive, entry, bytes, zip_error)) {
            error = oa::formats::zip::zip_status_message(zip_error.status);
            return std::nullopt;
        }
        installed.files.emplace_back(entry.name, std::move(bytes));
    }
    const auto manifest_at =
        std::find_if(installed.files.begin(), installed.files.end(), [](const auto& held) {
            return held.first == oabrain::manifest_file;
        });
    if (manifest_at == installed.files.end()) {
        error = "oabrain.yaml is missing";
        return std::nullopt;
    }
    if (!read_package_manifest(manifest_at->second, installed.manifest, error))
        return std::nullopt;
    return installed;
}

/// The path a player sees in an archive sentence. A path that cannot be
/// named is the words "the shipped classic brain".
std::string archive_named(const fs::path& path) {
    std::string named = oa::platform::path_to_utf8(path);
    if (named.empty())
        named = "the shipped classic brain";
    return named;
}

/// One sentence: the archive is missing, or it could not be read for
/// `cause`. The installed copy plays the seat.
std::string archive_unread(const fs::path& path, bool missing, std::string_view cause) {
    const std::string named = archive_named(path);
    if (missing)
        return named + " is missing; the installed copy plays this seat";
    std::string sentence = named;
    sentence += " could not be read (";
    sentence += cause.empty() ? std::string_view("the archive could not be read") : cause;
    sentence += "); the installed copy plays this seat";
    return sentence;
}

} // namespace

bool package_is_classic(const InstalledBrain& installed) {
    std::vector<oa::sim::brains::PackageFile> files;
    files.reserve(installed.files.size());
    for (const auto& held : installed.files)
        files.push_back({held.first, held.second});
    return oa::sim::brains::package_is_classic(files);
}

std::filesystem::path shipped_classic_archive() {
    const std::string directory = oa::platform::program_directory();
    if (directory.empty())
        return {};
    return oa::platform::path_from_utf8(directory) / "brains" / "classic.oabrain";
}

ClassicPackage classic_package_for_seat(
    InstalledBrain installed, bool named_by_folder, const fs::path& shipped_archive
) {
    ClassicPackage out;
    if (named_by_folder || installed.manifest.id != "classic" || package_is_classic(installed)) {
        out.brain = std::move(installed);
        return out;
    }
    std::error_code present;
    if (!fs::is_regular_file(shipped_archive, present)) {
        out.brain = std::move(installed);
        out.archive_note = archive_unread(shipped_archive, true, {});
        return out;
    }
    std::string error;
    std::optional<InstalledBrain> shipped = read_oabrain_package(shipped_archive, error);
    if (!shipped || shipped->manifest.id != "classic" || !package_is_classic(*shipped)) {
        out.brain = std::move(installed);
        if (!shipped)
            out.archive_note = archive_unread(shipped_archive, false, error);
        else
            out.archive_note = archive_named(shipped_archive) +
                               " is not this build's Classic; the installed copy plays this seat";
        return out;
    }
    out.brain = std::move(*shipped);
    out.swapped = true;
    return out;
}

BrainForSeat read_brain_for_seat(
    const fs::path& brains_folder, std::string_view id, bool named_by_folder, std::string& error
) {
    BrainForSeat out;
    std::optional<InstalledBrain> installed = read_installed_brain(brains_folder, id, error);
    if (!installed)
        return out;
    ClassicPackage package =
        classic_package_for_seat(std::move(*installed), named_by_folder, shipped_classic_archive());
    out.swapped = package.swapped;
    out.archive_note = std::move(package.archive_note);
    out.brain = std::move(package.brain);
    return out;
}

void log_classic_substitution(uint8_t player, bool swapped, std::string_view archive_note) {
    if (swapped) {
        std::cerr << "open-annihilation: brains: player " << static_cast<int>(player)
                  << ": classic: the installed copy is not this build's Classic; "
                     "the Classic that comes with the game plays this seat\n";
        return;
    }
    if (archive_note.empty())
        return;
    std::cerr << "open-annihilation: brains: player " << static_cast<int>(player)
              << ": classic: " << archive_note << '\n';
}

std::optional<InstalledBrain>
read_installed_brain(const fs::path& brains_folder, std::string_view id, std::string& error) {
    if (!folder_name(id)) {
        error = "the brain id is not a folder name";
        return std::nullopt;
    }
    PackagePolicy policy = installed_policy;
    policy.expected_id = id;
    return read_brain_package(brains_folder / oa::platform::path_from_utf8(id), policy, error);
}

int32_t level_difficulty(
    oabrain::Difficulty difficulty, const oa::data::match_rules::AiDifficultyNames& names
) noexcept {
    const int32_t played =
        oa::data::match_rules::difficulty_with_name(names, name_position(difficulty));
    if (played == OA_DIFFICULTY_EASY || played == OA_DIFFICULTY_HARD)
        return played;
    return OA_DIFFICULTY_MEDIUM;
}

oa::data::brain_library::Difficulty level_seat_difficulty(
    oabrain::Difficulty difficulty, const oa::data::match_rules::AiDifficultyNames& names
) noexcept {
    const int32_t played = level_difficulty(difficulty, names);
    if (played == OA_DIFFICULTY_EASY)
        return oa::data::brain_library::Difficulty::easy;
    if (played == OA_DIFFICULTY_HARD)
        return oa::data::brain_library::Difficulty::hard;
    return oa::data::brain_library::Difficulty::medium;
}

bool resolve_seat(
    const InstalledBrain& installed,
    const BrainSeatChoice& choice,
    const oa::data::match_rules::AiDifficultyNames& names,
    ResolvedSeat& out,
    std::string& error
) {
    ResolvedSeat resolved;
    if (!resolve_package_seat(installed, choice.level, choice.options, false, resolved, error))
        return false;
    resolved.difficulty = level_difficulty(resolved.manifest_difficulty, names);
    out = std::move(resolved);
    return true;
}

namespace {

constexpr std::size_t log_bytes = std::size_t{1} << 20;
constexpr std::string_view log_full = "the log is full";

std::string replace_token(std::string_view text, std::string_view token, std::string_view value) {
    std::string out;
    out.reserve(text.size() + value.size());
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t at = text.find(token, start);
        if (at == std::string_view::npos) {
            out.append(text.substr(start));
            break;
        }
        out.append(text.substr(start, at - start));
        out.append(value);
        start = at + token.size();
    }
    return out;
}

std::string_view cut_to_character(std::string_view text, std::size_t limit) {
    if (text.size() <= limit)
        return text;
    std::size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U)
        --end;
    return text.substr(0, end);
}

} // namespace

std::string brain_notice(std::string_view words, std::string_view brain, std::string_view reason) {
    const std::string_view pattern = oa::data::languages::interface_text(words);
    const std::string_view cut = cut_to_character(reason, 160);
    return replace_token(replace_token(pattern, "{brain}", brain), "{reason}", cut);
}

std::string brain_debt_notice(
    std::string_view brain,
    uint64_t time_micros,
    uint64_t instructions,
    uint32_t cut,
    uint32_t skipped
) {
    // Tenths, rounded to the nearest, written as whole.tenth.
    const auto tenths = [](uint64_t value, uint64_t per_unit) {
        const uint64_t rounded = (value + per_unit / 20) / (per_unit / 10);
        return std::to_string(rounded / 10) + "." + std::to_string(rounded % 10);
    };
    const std::string_view pattern = oa::data::languages::interface_text(brain_debt_words);
    std::string text = replace_token(pattern, "{brain}", brain);
    text = replace_token(text, "{seconds}", tenths(time_micros, 1'000'000));
    text = replace_token(text, "{millions}", tenths(instructions, 1'000'000));
    text = replace_token(text, "{cut}", std::to_string(cut));
    return replace_token(text, "{skipped}", std::to_string(skipped));
}

void BrainLog::begin(
    const std::filesystem::path& data_directory,
    uint8_t player,
    std::string_view name,
    std::string_view version,
    std::string_view id,
    std::string_view level,
    uint32_t seed
) {
    out_.reset();
    path_.clear();
    bytes_ = 0;
    full_ = false;
    failed_ = false;
    reported_ = false;
    player_ = player;
    name_ = std::string(name);
    try {
        path_ = data_directory / "logs" / "brains" /
                ("seat-" + std::to_string(static_cast<int>(player) + 1) + ".log");
        std::filesystem::create_directories(path_.parent_path());
        out_ = std::make_unique<std::ofstream>(path_, std::ios::binary | std::ios::trunc);
        if (!*out_) {
            failed_ = true;
            report_unwritable();
            return;
        }
        std::string header;
        header += name;
        header += ' ';
        header += version;
        header += " (";
        header += id;
        header += "), level ";
        header += level;
        header += ", seat ";
        header += std::to_string(static_cast<int>(player) + 1);
        header += ", match seed ";
        header += std::to_string(seed);
        write_line(header);
    } catch (const std::exception&) {
        failed_ = true;
        report_unwritable();
    }
}

void BrainLog::line(uint32_t tick, std::string_view text) {
    std::string row = "tick ";
    row += std::to_string(tick);
    row += ": ";
    row += text;
    write_line(row);
}

void BrainLog::stop(uint32_t tick, const oa::data::script_host::ScriptError& error) {
    write_error(tick, "stopped", error);
}

void BrainLog::cut(uint32_t tick, const oa::data::script_host::ScriptError& error) {
    write_error(tick, "cut", error);
}

void BrainLog::write_error(
    uint32_t tick, std::string_view label, const oa::data::script_host::ScriptError& error
) {
    std::string row = "tick ";
    row += std::to_string(tick);
    row += ": ";
    row += label;
    row += ": ";
    row += oa::data::script_host::describe(error);
    write_line(row);
    std::string_view rest = error.traceback;
    while (!rest.empty()) {
        const std::size_t at = rest.find('\n');
        const std::string_view piece = at == std::string_view::npos ? rest : rest.substr(0, at);
        if (!piece.empty())
            write_line(piece);
        if (at == std::string_view::npos)
            break;
        rest.remove_prefix(at + 1);
    }
}

void BrainLog::stop_text(uint32_t tick, std::string_view reason) {
    std::string row = "tick ";
    row += std::to_string(tick);
    row += ": stopped: ";
    row += reason;
    write_line(row);
}

void BrainLog::fail(uint8_t player) {
    player_ = player;
    failed_ = true;
    out_.reset();
    report_unwritable();
}

const std::filesystem::path& BrainLog::path() const noexcept {
    return path_;
}

std::string_view BrainLog::name() const noexcept {
    return name_;
}

bool BrainLog::open() const noexcept {
    return out_ != nullptr && out_->is_open() && !failed_ && !full_;
}

void BrainLog::write_line(std::string_view text) {
    if (failed_ || full_ || out_ == nullptr || !out_->is_open())
        return;
    std::ofstream& out = *out_;
    const std::size_t closing = log_full.size() + 1;
    if (bytes_ >= log_bytes || closing > log_bytes - bytes_) {
        full_ = true;
        return;
    }
    const std::size_t room = log_bytes - closing - bytes_;
    const std::size_t need = text.size() + 1;
    if (need > room) {
        out.write(log_full.data(), static_cast<std::streamsize>(log_full.size()));
        out.put('\n');
        bytes_ += closing;
        full_ = true;
        out.flush();
        if (!out)
            report_unwritable();
        return;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.put('\n');
    bytes_ += need;
    if (!out) {
        report_unwritable();
        return;
    }
    out.flush();
}

void BrainLog::report_unwritable() {
    if (reported_)
        return;
    reported_ = true;
    failed_ = true;
    std::cerr << "open-annihilation: brains: seat " << static_cast<int>(player_)
              << ": the log could not be written\n";
}

} // namespace oa::app
