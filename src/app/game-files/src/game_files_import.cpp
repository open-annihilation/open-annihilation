// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The import's plan (game_files_import.hpp): which files are copied and which
// are left out, the name check of a chosen folder, the parts Ready to copy
// shows, the space a copy needs, what is installed, and the files of a part.
//
// The whole tree is copied minus a short list of files no game data uses,
// because the engine reads loose files from anywhere in the game folder. The
// device's volume may tell capital letters apart while the engine matches
// names without case, so the plan folds every folder onto one spelling and
// copies only the first of two files that differ in case.
#include "oa/app/game_files/game_files_import.hpp"
#include "copy_steps.hpp"

#include "oa/app/mod_profile.hpp"
#include "oa/app/package_install.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/formats/zip.hpp"
#include "oa/platform/file_time.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <system_error>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace oa::app::game_files {
namespace {

/// The extensions of Windows programs, libraries and shortcuts, which no game data uses.
constexpr std::array<std::string_view, 6> windows_program_extensions{
    ".exe", ".dll", ".msi", ".cab", ".lnk", ".scr"
};
/// The extensions of icons, manuals and help files (.txt is kept: a mod may ship some).
constexpr std::array<std::string_view, 7> help_file_extensions{
    ".ico", ".pdf", ".doc", ".rtf", ".hlp", ".chm", ".cnt"
};
/// The extensions of an uninstaller's files, after "unins" and digits.
constexpr std::array<std::string_view, 4> uninstaller_extensions{".exe", ".dat", ".ini", ".msg"};
/// The start of an uninstaller's file names.
constexpr std::string_view uninstaller_prefix = "unins";
/// Files the system writes beside the player's own, matched without case.
constexpr std::array<std::string_view, 2> clutter_names{"thumbs.db", "desktop.ini"};
/// The folder a zip made on one system carries its resource forks in.
constexpr std::string_view resource_fork_folder = "__macosx";

/// The archive extensions an extra unit or map pack comes in.
const std::span<const std::string_view> extra_extensions =
    oa::platform::game_in_play().extra_extensions;
/// The archive extensions the name check takes at a folder's top, besides the update archive.
const std::span<const std::string_view> archive_extensions =
    oa::platform::game_in_play().archive_extensions;
/// The folder the game's music lies in.
constexpr std::string_view music_folder_name = oa::platform::game_in_play().music_folder;
/// The audio files a music track is read from.
const std::span<const std::string_view> music_extensions =
    oa::platform::game_in_play().music_extensions;
/// The folder the movies lie in.
constexpr std::string_view movies_folder_name = oa::platform::game_in_play().movies_folder;
/// The movies' extension: 1.zrb the logo, 2.zrb the intro, 3.zrb and 4.zrb the campaign
/// endings, 5.zrb the credits.
constexpr std::string_view movie_extension = oa::platform::game_in_play().movie_extension;
/// A mod folder's name when its profile names no usable id.
constexpr std::string_view unnamed_mod_folder = "mod";

/// Lower-cases one ASCII letter, as the engine matches names without case.
///
/// @param c a byte of UTF-8 text
/// @return the byte, with A-Z made a-z
[[nodiscard]] constexpr char lower_ascii(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

/// Lower-cases the ASCII letters of a name.
///
/// @param text UTF-8 text
/// @return the text with A-Z made a-z
[[nodiscard]] std::string folded(std::string_view text) {
    std::string out(text);
    for (char& c : out)
        c = lower_ascii(c);
    return out;
}

/// Tells whether two names are the same without case.
///
/// @param left a name
/// @param right another name
/// @return true when they differ at most in ASCII capital letters
[[nodiscard]] bool same_folded(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (lower_ascii(left[index]) != lower_ascii(right[index]))
            return false;
    return true;
}

/// Tells whether a name starts with a lower-case prefix, without case.
///
/// @param text the name
/// @param prefix the prefix, lower case
/// @return true when it does
[[nodiscard]] bool starts_folded(std::string_view text, std::string_view prefix) noexcept {
    return text.size() >= prefix.size() && same_folded(text.substr(0, prefix.size()), prefix);
}

/// Returns a name's extension, from its last dot.
///
/// @param name a file name
/// @return the extension with its dot; empty when there is none
[[nodiscard]] std::string_view extension_of(std::string_view name) noexcept {
    const auto dot = name.rfind('.');
    return dot == std::string_view::npos ? std::string_view{} : name.substr(dot);
}

/// Tells whether a name's extension is one of a list, without case.
///
/// @param name a file name
/// @param extensions lower-case extensions with their dots
/// @return true when it is
[[nodiscard]] bool
has_extension(std::string_view name, std::span<const std::string_view> extensions) noexcept {
    const auto extension = extension_of(name);
    return std::any_of(extensions.begin(), extensions.end(), [&](std::string_view candidate) {
        return same_folded(extension, candidate);
    });
}

/// Tells whether a name is one of a list, without case.
///
/// @param name a file name
/// @param names lower-case names
/// @return true when it is
[[nodiscard]] bool
is_one_of(std::string_view name, std::span<const std::string_view> names) noexcept {
    return std::any_of(names.begin(), names.end(), [&](std::string_view candidate) {
        return same_folded(name, candidate);
    });
}

/// Returns the last component of a '/'-separated path.
///
/// @param path the path
/// @return its last component
[[nodiscard]] std::string_view name_of(std::string_view path) noexcept {
    const auto slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

/// Splits a '/'-separated path into its components.
///
/// @param path the path
/// @return its components, empty ones left out
[[nodiscard]] std::vector<std::string_view> components_of(std::string_view path) {
    std::vector<std::string_view> parts;
    while (!path.empty()) {
        const auto slash = path.find('/');
        const auto part = path.substr(0, slash);
        if (!part.empty())
            parts.push_back(part);
        if (slash == std::string_view::npos)
            break;
        path.remove_prefix(slash + 1);
    }
    return parts;
}

/// Tells whether a path component is the system's clutter: a name starting with '.', or the
/// resource fork folder.
///
/// @param part one component of a path
/// @return true when it is
[[nodiscard]] bool is_clutter_component(std::string_view part) noexcept {
    return part.empty() || part.front() == '.' || same_folded(part, resource_fork_folder);
}

/// Tells whether a file name is an uninstaller's: "unins", digits, then .exe, .dat, .ini or
/// .msg.
///
/// @param name the file name
/// @return true when it is
[[nodiscard]] bool is_uninstaller(std::string_view name) noexcept {
    if (!starts_folded(name, uninstaller_prefix))
        return false;
    std::size_t at = uninstaller_prefix.size();
    const std::size_t digits = at;
    while (at < name.size() && name[at] >= '0' && name[at] <= '9')
        ++at;
    if (at == digits)
        return false;
    return is_one_of(name.substr(at), uninstaller_extensions);
}

/// Tells whether a top-level name is one of the game's own archives.
///
/// Patterns are the scan's, not a file a folder holds. The marker, the campaign
/// disc and the base archives are the game's own.
///
/// @param name the file name
/// @return true when it is
[[nodiscard]] bool is_own_archive(std::string_view name) noexcept {
    for (const oa::platform::ArchiveEntry& entry : oa::platform::game_in_play().archives) {
        if (entry.pattern)
            continue;
        if (entry.role != oa::platform::ArchiveRole::marker &&
            entry.role != oa::platform::ArchiveRole::campaign &&
            entry.role != oa::platform::ArchiveRole::base)
            continue;
        if (same_folded(name, entry.name))
            return true;
    }
    return false;
}

/// Tells whether a top-level name is the update archive.
///
/// @param name the file name
/// @return true when it is
[[nodiscard]] bool is_update_archive(std::string_view name) noexcept {
    for (const oa::platform::ArchiveEntry& entry : oa::platform::game_in_play().archives) {
        if (!entry.pattern && entry.role == oa::platform::ArchiveRole::update &&
            same_folded(name, entry.name))
            return true;
    }
    return false;
}

/// Tells whether a top-level name belongs to an expansion.
///
/// An expansion with a mission series is the tactics part: its named archives
/// and tactics1.hpi through the last numbered archive. Every other expansion's
/// named archives are the contingency part.
///
/// @param name the file name
/// @param mission_series true for the series, false for the other expansions
/// @return true when it belongs to that part
[[nodiscard]] bool is_expansion_archive(std::string_view name, bool mission_series) noexcept {
    for (const oa::platform::Expansion& expansion : oa::platform::game_in_play().expansions) {
        const bool series = !expansion.mission_prefix.empty();
        if (series != mission_series)
            continue;
        for (const std::string_view archive : expansion.archives) {
            if (same_folded(name, archive))
                return true;
        }
        if (!series)
            continue;
        const std::string_view prefix = expansion.mission_prefix;
        const std::string_view extension = expansion.mission_extension;
        if (name.size() != prefix.size() + 1 + extension.size() || !starts_folded(name, prefix))
            continue;
        const char digit = name[prefix.size()];
        if (digit >= '1' && digit <= expansion.mission_last_digit &&
            same_folded(name.substr(prefix.size() + 1), extension))
            return true;
    }
    return false;
}

/// Tells whether a listed entry at the top of a folder says the folder is a game folder: an
/// archive name, oamod.yaml or a file of the demo installer's size.
///
/// @param entry the entry
/// @return true when it does
[[nodiscard]] bool entry_marks_game(const SourceEntry& entry) noexcept {
    if (entry.folder || entry.link)
        return false;
    const auto name = name_of(entry.path);
    return is_archive_name(name) || same_folded(name, mod_profile_name) ||
           (entry.size_known && entry.size == demo_1997.installer_size);
}

/// Tells whether a listing holds a game folder's marks among its entries directly below
/// `prefix`.
///
/// @param entries the listing
/// @param prefix "" for the listed folder's own entries, else a folder followed by '/'
/// @return true when they do
[[nodiscard]] bool
marks_game_below(const std::vector<SourceEntry>& entries, std::string_view prefix) {
    return std::any_of(entries.begin(), entries.end(), [&](const SourceEntry& entry) {
        std::string_view path = entry.path;
        if (path.size() <= prefix.size() || path.substr(0, prefix.size()) != prefix)
            return false;
        path.remove_prefix(prefix.size());
        return path.find('/') == std::string_view::npos && entry_marks_game(entry);
    });
}

/// Tells whether a folder's top holds archives.
///
/// @param entries the folder's listing
/// @return true when a file at its top has an archive name
[[nodiscard]] bool top_holds_archives(const std::vector<SourceEntry>& entries) {
    return std::any_of(entries.begin(), entries.end(), [](const SourceEntry& entry) {
        return !entry.folder && !entry.link && entry.path.find('/') == std::string::npos &&
               is_archive_name(entry.path);
    });
}

/// Drops a trailing separator from a folder's path, so that its name is its last component.
///
/// @param folder the folder, as a picker may give it
/// @return the same folder without a trailing separator
[[nodiscard]] fs::path without_trailing_separator(fs::path folder) {
    while (!folder.has_filename() && folder.has_relative_path())
        folder = folder.parent_path();
    return folder;
}

/// Tells whether two paths name the same existing file or folder.
///
/// @param left a path
/// @param right another path
/// @return true when both exist and are one
[[nodiscard]] bool same_place(const fs::path& left, const fs::path& right) noexcept {
    std::error_code error;
    return !left.empty() && !right.empty() && fs::equivalent(left, right, error) && !error;
}

/// Makes a folder name of a mod's id, or of its folder's name when its profile gave none.
///
/// @param text the id or the folder's name
/// @return one safe path component
[[nodiscard]] std::string mod_folder_component(std::string_view text) {
    std::string out;
    for (const char c : text)
        out += c == '/' || c == '\\' || c == ':' || static_cast<unsigned char>(c) < 0x20 ? '-' : c;
    if (out.empty() || out == "." || out == ".." || out.front() == '.')
        out = std::string(unnamed_mod_folder);
    return out;
}

/// Reads a mod's profile for its id, its name and the reasons it cannot be used.
///
/// @param folder the mod's folder, absolute
/// @param relative its folder in the source, '/'-separated; empty for the source itself
/// @param display the folder's own name, for a profile that names no id
/// @param remote the profile is held in the cloud: it is not read before the copy
/// @return the mod as found
[[nodiscard]] ModFound
read_mod(const fs::path& folder, std::string relative, std::string_view display, bool remote) {
    ModFound mod;
    mod.folder = std::move(relative);
    if (!remote) {
        const auto profile = resolve_folder_profile({folder}, ModChoice{});
        if (profile.profile) {
            mod.id = mod_folder_component(profile.profile->id);
            mod.name = profile.profile->name;
        }
        mod.errors = profile.errors;
    }
    if (mod.id.empty())
        mod.id = mod_folder_component(display);
    if (mod.name.empty())
        mod.name = std::string(display);
    return mod;
}

/// Finds the mod folders of a listing: mods/<folder>/oamod.yaml, in listing order, the first
/// spelling of each.
///
/// @param entries the listing
/// @return each mod folder's path as listed, and whether its profile is held in the cloud
[[nodiscard]] std::vector<std::pair<std::string, bool>>
mod_folders_of(const std::vector<SourceEntry>& entries) {
    std::vector<std::pair<std::string, bool>> found;
    std::unordered_set<std::string> seen;
    for (const auto& entry : entries) {
        if (entry.folder || entry.link)
            continue;
        const auto parts = components_of(entry.path);
        if (parts.size() != 3 || !same_folded(parts[0], mods_folder_name) ||
            !same_folded(parts[2], mod_profile_name))
            continue;
        if (left_out(entry.path, entry.size, true))
            continue;
        std::string folder = std::string(parts[0]) + "/" + std::string(parts[1]);
        if (seen.insert(folded(folder)).second)
            found.emplace_back(std::move(folder), entry.remote);
    }
    return found;
}

/// The spellings a plan folds names onto: the first seen of each folder, or the installed
/// folder's for an addition.
struct Folding {
    std::unordered_map<std::string, std::string> folders{}; ///< lower-case path to its spelling
    std::unordered_map<std::string, std::string> files{};   ///< lower-case path to its spelling
};

/// Folds a path's folders onto the spellings seen before, remembering the new ones.
///
/// @param[in,out] folding the spellings seen so far
/// @param path the path, '/'-separated
/// @param files the files a folder must not take the name of, lower case
/// @return the folded path; nothing when one of its folders has the name of a file
[[nodiscard]] std::optional<std::string> fold_folders(
    Folding& folding,
    std::string_view path,
    const std::unordered_map<std::string, std::string>& files
) {
    const auto parts = components_of(path);
    if (parts.empty())
        return std::nullopt;
    std::string spelled;
    std::string lower;
    for (std::size_t index = 0; index + 1 < parts.size(); ++index) {
        std::string next =
            lower.empty() ? folded(parts[index]) : lower + "/" + folded(parts[index]);
        if (files.contains(next) || folding.files.contains(next))
            return std::nullopt;
        const auto known = folding.folders.find(next);
        if (known != folding.folders.end()) {
            spelled = known->second;
        } else {
            spelled = spelled.empty() ? std::string(parts[index])
                                      : spelled + "/" + std::string(parts[index]);
            folding.folders.emplace(next, spelled);
        }
        lower = std::move(next);
    }
    return spelled.empty() ? std::string(parts.back()) : spelled + "/" + std::string(parts.back());
}

/// Tells whether a planned file is copied under the switches.
///
/// @param file the planned file
/// @param switches the player's switches
/// @return true when its part, and its mod, are on (parts without a switch always are)
[[nodiscard]] bool switched_on(const PlannedFile& file, const Switches& switches) noexcept {
    if (!part_switchable(file.part))
        return true;
    if (!switches.parts[static_cast<std::size_t>(file.part)])
        return false;
    if (file.part == Part::mods && file.mod != PlannedFile::no_mod &&
        file.mod < switches.mods.size())
        return switches.mods[file.mod] != 0;
    return true;
}

/// Adds one file to a part's summary.
///
/// @param[in,out] summary the part's summary
/// @param name the file's display name
/// @param size its size in bytes, when size_known
/// @param size_known false when its size was not reported
void add_to_part(PartSummary& summary, std::string_view name, uint64_t size, bool size_known) {
    summary.found = true;
    ++summary.files;
    if (size_known)
        summary.bytes += size;
    else
        summary.bytes_known = false;
    if (summary.names.size() < most_listed_names)
        summary.names.emplace_back(name);
    if (summary.part == Part::music && has_extension(name, music_extensions))
        ++summary.music_tracks;
}

/// Makes the empty summary of every part.
///
/// @return one summary per part, each naming its part
[[nodiscard]] std::array<PartSummary, part_count> empty_parts() {
    std::array<PartSummary, part_count> parts{};
    for (std::size_t index = 0; index < part_count; ++index)
        parts[index].part = static_cast<Part>(index);
    return parts;
}

/// Sums the sizes of the regular files below a folder, symbolic links not followed.
///
/// @param folder the folder
/// @return their bytes; 0 when there is none
[[nodiscard]] uint64_t folder_bytes(const fs::path& folder) noexcept {
    uint64_t bytes = 0;
    std::error_code error;
    if (!fs::is_directory(folder, error))
        return 0;
    for (fs::recursive_directory_iterator entry{folder, error}, end; !error && entry != end;
         entry.increment(error)) {
        std::error_code status;
        if (entry->is_regular_file(status) && !entry->is_symlink(status)) {
            const auto size = entry->file_size(status);
            if (!status)
                bytes += size;
        }
    }
    return bytes;
}

/// Returns the nearest existing folder of a path, itself or an ancestor.
///
/// @param path the path
/// @return the folder; empty when none exists
[[nodiscard]] fs::path existing_folder(const fs::path& path) {
    std::error_code error;
    for (fs::path at = path; !at.empty(); at = at.parent_path()) {
        if (fs::is_directory(at, error))
            return at;
        if (at == at.parent_path())
            break;
    }
    return {};
}

/// Tells whether the demo's archive is already unpacked in the data folder.
///
/// @param paths the import's folders
/// @return true when the archive is there with the release's size
[[nodiscard]] bool demo_archive_present(const ImportPaths& paths) noexcept {
    if (paths.data_folder.empty())
        return false;
    std::error_code error;
    const auto archive =
        demo_bundle_directory(paths.data_folder) / fs::path(demo_1997.archive_name);
    const auto size = fs::file_size(archive, error);
    return !error && size == demo_1997.archive_size;
}

} // namespace

std::optional<LeftOutReason>
left_out(std::string_view relative_path, uint64_t size, bool folder_has_archives) noexcept {
    if (relative_path.empty() || relative_path.back() == '/' ||
        !oa::formats::zip::name_is_safe(relative_path))
        return LeftOutReason::unsafe_name;
    std::string_view rest = relative_path;
    while (!rest.empty()) {
        const auto slash = rest.find('/');
        const auto part = rest.substr(0, slash);
        if (is_clutter_component(part))
            return LeftOutReason::system_clutter;
        if (slash == std::string_view::npos)
            break;
        rest.remove_prefix(slash + 1);
    }
    const auto name = name_of(relative_path);
    if (is_one_of(name, clutter_names))
        return LeftOutReason::system_clutter;
    // The demo's installer is recognised by its size, whatever its name.
    if (!folder_has_archives && size == demo_1997.installer_size)
        return std::nullopt;
    if (is_uninstaller(name))
        return LeftOutReason::uninstaller;
    if (has_extension(name, windows_program_extensions))
        return LeftOutReason::windows_program;
    if (has_extension(name, help_file_extensions))
        return LeftOutReason::help_file;
    return std::nullopt;
}

bool is_archive_name(std::string_view name) noexcept {
    return has_extension(name, archive_extensions) || is_update_archive(name);
}

Part part_of(
    std::string_view relative_path,
    uint64_t size,
    bool folder_has_archives,
    std::span<const std::string> mod_folders
) {
    const auto parts = components_of(relative_path);
    if (parts.empty())
        return Part::other;
    if (parts.size() == 1) {
        const auto name = parts.front();
        if (is_own_archive(name))
            return Part::game_archives;
        if (is_update_archive(name))
            return Part::update_31c;
        if (is_expansion_archive(name, false))
            return Part::core_contingency;
        if (is_expansion_archive(name, true))
            return Part::battle_tactics;
        if (has_extension(name, extra_extensions))
            return Part::extra;
        if (!folder_has_archives && size == demo_1997.installer_size)
            return Part::demo;
        return Part::other;
    }
    if (same_folded(parts[0], music_folder_name))
        return Part::music;
    if (parts.size() == 2 && same_folded(parts[0], movies_folder_name) &&
        same_folded(extension_of(parts[1]), movie_extension))
        return Part::movies;
    if (parts.size() >= 3 && same_folded(parts[0], mods_folder_name)) {
        const auto key = folded(std::string(parts[0]) + "/" + std::string(parts[1]));
        if (std::find(mod_folders.begin(), mod_folders.end(), key) != mod_folders.end())
            return Part::mods;
    }
    return Part::other;
}

ImportMode import_mode_of(const ImportPlan& plan) noexcept {
    switch (plan.kind) {
    case SourceKind::game_folder:
    case SourceKind::demo_installer:
        return ImportMode::replace;
    case SourceKind::archives:
        return ImportMode::add;
    case SourceKind::additions_folder:
        break;
    }
    return plan.mods.size() == 1 && plan.mods.front().folder.empty() ? ImportMode::mod
                                                                     : ImportMode::add;
}

std::string old_folder_name(uint32_t number) {
    std::string name = std::string(game_folder_name) + std::string(old_folder_suffix);
    if (number > 1)
        name += " " + std::to_string(number);
    return name;
}

int64_t seconds_since_1970(fs::file_time_type time) noexcept {
    return oa::platform::file_seconds_since_1970(time);
}

fs::file_time_type file_time_from_seconds(int64_t seconds) noexcept {
    return oa::platform::file_time_from_seconds(seconds);
}

ImportPaths import_paths(const fs::path& game_folder, const fs::path& data_folder) {
    ImportPaths paths;
    paths.game_folder = game_folder;
    paths.documents = game_folder.parent_path();
    paths.data_folder = data_folder;
    paths.import_root = data_folder / fs::path(import_folder_name);
    paths.staging = paths.import_root / fs::path(game_folder_name);
    paths.state_file = paths.import_root / fs::path(state_file_name);
    return paths;
}

NameCheck
check_names(const GameFilesHooks& hooks, const ImportPaths& paths, const fs::path& chosen) {
    NameCheck check;
    const auto folder = without_trailing_separator(chosen);
    if (same_place(folder, paths.game_folder)) {
        check.look = TopLook::already_there;
        return check;
    }
    std::vector<SourceEntry> top;
    if (!list_source(hooks, folder, 0, &top, &check.error)) {
        if (check.error.empty())
            check.error = "the folder could not be listed";
        check.look = TopLook::nothing;
        return check;
    }
    const TopLook top_game =
        same_place(folder.parent_path(), paths.documents) ? TopLook::in_documents : TopLook::game;
    // A top whose only mark is a file of the demo's installer size (an installer kept beside
    // a game folder) is looked below first: a game folder there is offered instead.
    const bool installer_only = marks_game_below(top, {}) && !top_holds_archives(top) &&
                                std::none_of(top.begin(), top.end(), [](const SourceEntry& e) {
                                    return !e.folder && e.path.find('/') == std::string::npos &&
                                           same_folded(name_of(e.path), mod_profile_name);
                                });
    if (marks_game_below(top, {}) && !installer_only) {
        check.look = top_game;
        return check;
    }
    // Two levels down, stopping at the first level that has a game folder.
    std::vector<std::string> folders;
    for (const auto& entry : top)
        if (entry.folder && !entry.link && !is_clutter_component(entry.path))
            folders.push_back(entry.path);
    std::sort(folders.begin(), folders.end());
    std::vector<std::string> first_level;
    std::vector<std::string> second_level;
    for (const auto& name : folders) {
        std::vector<SourceEntry> below;
        std::string ignored;
        if (!list_source(hooks, folder / path_from_utf8(name), 1, &below, &ignored))
            continue;
        if (marks_game_below(below, {})) {
            first_level.push_back(name);
            continue;
        }
        if (!first_level.empty())
            continue;
        std::vector<std::string> inner;
        for (const auto& entry : below)
            if (entry.folder && !entry.link && entry.path.find('/') == std::string::npos &&
                !is_clutter_component(entry.path))
                inner.push_back(entry.path);
        std::sort(inner.begin(), inner.end());
        for (const auto& sub : inner)
            if (marks_game_below(below, sub + "/"))
                second_level.push_back(name + "/" + sub);
    }
    check.nested = first_level.empty() ? std::move(second_level) : std::move(first_level);
    if (installer_only && check.nested.empty())
        check.look = top_game;
    else
        check.look = check.nested.empty() ? TopLook::nothing : TopLook::nested;
    return check;
}

InstalledSummary summarize_installed(const GameFilesHooks& hooks, const ImportPaths& paths) {
    InstalledSummary summary;
    summary.parts = empty_parts();
    std::error_code error;
    summary.present = fs::is_directory(paths.game_folder, error);
    bool has_archives = false;
    if (summary.present) {
        std::string ignored;
        static_cast<void>(list_source(
            hooks,
            paths.game_folder,
            std::numeric_limits<uint32_t>::max(),
            &summary.listing,
            &ignored
        ));
        has_archives = top_holds_archives(summary.listing);
        std::vector<std::string> mod_keys;
        for (const auto& [folder, remote] : mod_folders_of(summary.listing)) {
            mod_keys.push_back(folded(folder));
            summary.mods.push_back(read_mod(
                paths.game_folder / path_from_utf8(folder), folder, name_of(folder), remote
            ));
        }
        for (const auto& entry : summary.listing) {
            if (entry.folder || entry.link)
                continue;
            if (entry.size_known)
                summary.bytes += entry.size;
            const auto part = part_of(entry.path, entry.size, has_archives, mod_keys);
            add_to_part(
                summary.parts[static_cast<std::size_t>(part)],
                name_of(entry.path),
                entry.size,
                entry.size_known
            );
        }
        summary.demo = !has_archives && summary.parts[static_cast<std::size_t>(Part::demo)].found;
    }
    if (!paths.data_folder.empty()) {
        // The archive in Games/totala-demo. The record beside it is not part
        // of the archive's size.
        const fs::path demo_archive = demo_bundle_directory(paths.data_folder) /
                                      fs::path(std::string(demo_1997.archive_name));
        error.clear();
        if (fs::is_regular_file(demo_archive, error) && !error) {
            const auto bytes = fs::file_size(demo_archive, error);
            if (!error)
                summary.demo_data_bytes = static_cast<uint64_t>(bytes);
        }
        error.clear();
        summary.demo_data_unused = summary.demo_data_bytes > 0 && has_archives;
    }
    if (!paths.documents.empty()) {
        const std::string first = old_folder_name(1);
        for (fs::directory_iterator entry{paths.documents, error}, end; !error && entry != end;
             entry.increment(error)) {
            std::error_code status;
            if (entry->is_symlink(status) || !entry->is_directory(status))
                continue;
            const auto name = path_to_utf8(entry->path().filename());
            bool old = name == first;
            if (!old && name.size() > first.size() + 1 &&
                name.compare(0, first.size(), first) == 0 && name[first.size()] == ' ') {
                const auto number = std::string_view(name).substr(first.size() + 1);
                old =
                    number.front() != '0' && std::all_of(number.begin(), number.end(), [](char c) {
                        return c >= '0' && c <= '9';
                    });
            }
            if (old)
                summary.old_folders.push_back(entry->path());
        }
        std::sort(summary.old_folders.begin(), summary.old_folders.end());
        for (const auto& folder : summary.old_folders)
            summary.old_folder_bytes += folder_bytes(folder);
    }
    return summary;
}

ImportPlan plan_import(
    SourceKind kind,
    const fs::path& source,
    std::string location,
    std::span<const SourceEntry> entries,
    const InstalledSummary* installed
) {
    ImportPlan plan;
    plan.kind = kind;
    plan.source = source;
    plan.location = location.empty() ? path_to_utf8(source.filename()) : std::move(location);
    plan.parts = empty_parts();

    std::vector<SourceEntry> sorted(entries.begin(), entries.end());
    std::sort(sorted.begin(), sorted.end(), [](const SourceEntry& left, const SourceEntry& right) {
        return left.path < right.path;
    });

    plan.has_archives = kind == SourceKind::archives
                            ? std::any_of(
                                  sorted.begin(),
                                  sorted.end(),
                                  [](const SourceEntry& entry) {
                                      return !entry.folder && is_archive_name(name_of(entry.path));
                                  }
                              )
                            : top_holds_archives(sorted);

    // An additions folder whose top holds a mod profile is one mod, copied into mods/<id>/.
    bool one_mod = false;
    if (kind == SourceKind::additions_folder) {
        for (const auto& entry : sorted)
            if (!entry.folder && !entry.link && entry.path.find('/') == std::string::npos &&
                same_folded(entry.path, mod_profile_name)) {
                plan.mods.push_back(
                    read_mod(source, std::string{}, path_to_utf8(source.filename()), entry.remote)
                );
                one_mod = true;
                break;
            }
    }
    std::vector<std::string> mod_keys;
    if (!one_mod && (kind == SourceKind::game_folder || kind == SourceKind::additions_folder)) {
        for (const auto& [folder, remote] : mod_folders_of(sorted)) {
            mod_keys.push_back(folded(folder));
            plan.mods.push_back(
                read_mod(source / path_from_utf8(folder), folder, name_of(folder), remote)
            );
        }
    }

    // The spellings to fold onto, and the names an addition keeps.
    Folding folding;
    std::unordered_map<std::string, std::string> installed_files;
    if (installed != nullptr) {
        for (const auto& entry : installed->listing) {
            const auto parts = components_of(entry.path);
            std::string spelled;
            for (std::size_t index = 0; index < parts.size(); ++index) {
                spelled = spelled.empty() ? std::string(parts[index])
                                          : spelled + "/" + std::string(parts[index]);
                if (index + 1 < parts.size() || entry.folder)
                    folding.folders.emplace(folded(spelled), spelled);
                else
                    installed_files.emplace(folded(spelled), spelled);
            }
        }
    }
    const std::string mod_root =
        one_mod ? std::string(mods_folder_name) + "/" + plan.mods.front().id + "/" : std::string{};

    for (const auto& entry : sorted) {
        if (entry.folder)
            continue;
        if (entry.link) {
            plan.left_out.push_back({entry.path, entry.size, LeftOutReason::link, {}});
            continue;
        }
        if (kind != SourceKind::demo_installer) {
            if (const auto reason = left_out(entry.path, entry.size, plan.has_archives)) {
                plan.left_out.push_back({entry.path, entry.size, *reason, {}});
                continue;
            }
        }
        std::string wanted;
        switch (kind) {
        case SourceKind::game_folder:
        case SourceKind::additions_folder:
            wanted = mod_root + entry.path;
            break;
        case SourceKind::demo_installer:
        case SourceKind::archives:
            wanted = std::string(name_of(entry.path));
            break;
        }
        const auto target = fold_folders(folding, wanted, installed_files);
        const std::string lower = target ? folded(*target) : folded(wanted);
        if (target) {
            const auto there = installed_files.find(lower);
            if (there != installed_files.end()) {
                plan.kept.push_back(there->second);
                continue;
            }
        }
        const auto clash = folding.files.find(lower);
        if (!target || clash != folding.files.end() || folding.folders.contains(lower)) {
            LeftOutFile file{entry.path, entry.size, LeftOutReason::case_clash, {}};
            file.kept_path = clash != folding.files.end() ? clash->second : std::string{};
            if (file.kept_path.empty()) {
                const auto folder = folding.folders.find(lower);
                file.kept_path = folder != folding.folders.end() ? folder->second : wanted;
            }
            plan.warnings.push_back(
                file.kept_path + " and " + entry.path +
                " differ only in capital letters; the game reads one of them. The first is "
                "copied."
            );
            plan.left_out.push_back(std::move(file));
            continue;
        }
        PlannedFile file;
        file.path = entry.path;
        file.target = *target;
        file.size = entry.size;
        file.size_known = entry.size_known;
        file.modified = entry.modified;
        file.remote = entry.remote;
        if (kind == SourceKind::demo_installer) {
            file.part = Part::demo;
        } else if (one_mod) {
            file.part = Part::mods;
            file.mod = 0;
        } else {
            file.part = part_of(*target, entry.size, plan.has_archives, mod_keys);
            if (file.part == Part::mods) {
                const auto parts = components_of(*target);
                const auto key = folded(std::string(parts[0]) + "/" + std::string(parts[1]));
                const auto found = std::find(mod_keys.begin(), mod_keys.end(), key);
                file.mod = static_cast<uint32_t>(found - mod_keys.begin());
            }
        }
        folding.files.emplace(lower, entry.path);
        add_to_part(
            plan.parts[static_cast<std::size_t>(file.part)],
            name_of(file.target),
            file.size,
            file.size_known
        );
        if (file.size_known)
            plan.total_bytes += file.size;
        else
            plan.sizes_unknown = true;
        if (file.remote && file.size_known)
            plan.remote_bytes += file.size;
        plan.files.push_back(std::move(file));
    }
    plan.demo = kind == SourceKind::demo_installer ||
                plan.parts[static_cast<std::size_t>(Part::demo)].found;
    return plan;
}

SpaceNeed space_need(
    const GameFilesHooks& hooks,
    const ImportPaths& paths,
    const ImportPlan& plan,
    const Switches& switches
) {
    SpaceNeed need;
    std::array<uint64_t, part_count> part_bytes{};
    if (!plan.move_in_place) {
        for (const auto& file : plan.files) {
            if (!switched_on(file, switches) || plan.movable || !file.size_known)
                continue;
            if (staged_matches(paths.staging / path_from_utf8(file.target), file))
                continue;
            need.copy_bytes += file.size;
            part_bytes[static_cast<std::size_t>(file.part)] += file.size;
        }
    }
    const uint64_t unpack = plan.demo && !demo_archive_present(paths) ? demo_1997.archive_size : 0;
    need.need_bytes = need.copy_bytes + unpack + space_margin_bytes;
    const auto folder = existing_folder(paths.game_folder);
    if (!folder.empty()) {
        uint64_t bytes = 0;
        if (hooks.free_space != nullptr) {
            need.free_known = hooks.free_space(hooks.context, path_to_utf8(folder).c_str(), &bytes);
        } else {
            std::error_code error;
            const auto space = fs::space(folder, error);
            need.free_known = !error;
            bytes = error ? 0 : space.available;
        }
        need.free_bytes = need.free_known ? bytes : 0;
    }
    need.fits = !need.free_known || need.need_bytes <= need.free_bytes;
    if (!need.fits) {
        for (std::size_t index = 0; index < part_count; ++index) {
            const auto part = static_cast<Part>(index);
            if (!part_switchable(part) || part_bytes[index] == 0)
                continue;
            if (need.need_bytes - part_bytes[index] <= need.free_bytes)
                need.fitting_off.push_back(part);
        }
        std::stable_sort(
            need.fitting_off.begin(), need.fitting_off.end(), [&](Part left, Part right) {
                return part_bytes[static_cast<std::size_t>(left)] >
                       part_bytes[static_cast<std::size_t>(right)];
            }
        );
    }
    return need;
}

bool passes_through_link(const fs::path& root, const fs::path& path) {
    const fs::path relative = path.lexically_relative(root);
    if (relative.empty() || *relative.begin() == "..")
        return true;
    fs::path at = root;
    for (const auto& part : relative) {
        if (part == ".")
            continue;
        at /= part;
        std::error_code error;
        const auto status = fs::symlink_status(at, error);
        if (!fs::exists(status))
            return false;
        // A link, or a junction or other entry no folder or file is.
        if (!fs::is_directory(status) && !fs::is_regular_file(status))
            return true;
    }
    return false;
}

bool staged_matches(const fs::path& staged, const PlannedFile& file) noexcept {
    if (!file.size_known)
        return false;
    std::error_code error;
    const auto status = fs::symlink_status(staged, error);
    if (error || !fs::is_regular_file(status))
        return false;
    const auto size = fs::file_size(staged, error);
    if (error || size != file.size)
        return false;
    const auto time = fs::last_write_time(staged, error);
    return !error && seconds_since_1970(time) == file.modified;
}

std::vector<std::string> part_files(
    const GameFilesHooks& hooks, const ImportPaths& paths, Part part, std::string_view mod_id
) {
    std::vector<std::string> files;
    std::vector<SourceEntry> entries;
    std::string ignored;
    std::error_code error;
    if (!fs::is_directory(paths.game_folder, error))
        return files;
    static_cast<void>(list_source(
        hooks, paths.game_folder, std::numeric_limits<uint32_t>::max(), &entries, &ignored
    ));
    std::sort(
        entries.begin(), entries.end(), [](const SourceEntry& left, const SourceEntry& right) {
            return left.path < right.path;
        }
    );
    const bool has_archives = top_holds_archives(entries);
    std::vector<std::string> mod_keys;
    std::string wanted_mod;
    for (const auto& [folder, remote] : mod_folders_of(entries)) {
        mod_keys.push_back(folded(folder));
        if (part == Part::mods && !mod_id.empty() && wanted_mod.empty()) {
            const auto mod = read_mod(
                paths.game_folder / path_from_utf8(folder), folder, name_of(folder), remote
            );
            if (mod.id == mod_id || name_of(folder) == mod_id)
                wanted_mod = folded(folder) + "/";
        }
    }
    if (part == Part::mods && !mod_id.empty() && wanted_mod.empty())
        return files;
    for (const auto& entry : entries) {
        if (entry.folder || entry.link)
            continue;
        if (part_of(entry.path, entry.size, has_archives, mod_keys) != part)
            continue;
        if (!wanted_mod.empty() &&
            folded(entry.path).compare(0, wanted_mod.size(), wanted_mod) != 0)
            continue;
        files.push_back(entry.path);
    }
    return files;
}

namespace {

/// Returns the first component of a '/'-separated path.
///
/// @param path the path
/// @return its first component
[[nodiscard]] std::string_view kingdoms_first(std::string_view path) noexcept {
    const auto slash = path.find('/');
    return slash == std::string_view::npos ? path : path.substr(0, slash);
}

/// Tells whether a file is the module (a name ending in .icd).
///
/// @param relative the file's path below the game folder
/// @return true when the file's own name ends in .icd
[[nodiscard]] bool kingdoms_module_file(std::string_view relative) noexcept {
    return same_folded(extension_of(name_of(relative)), ".icd");
}

/// Returns the part a Kingdoms file belongs to, by its path.
///
/// @param relative the file's path below the game folder, '/'-separated
/// @return the part
[[nodiscard]] KingdomsPart kingdoms_part_of(std::string_view relative) noexcept {
    const auto first = kingdoms_first(relative);
    if (same_folded(first, "movies"))
        return KingdomsPart::movies;
    if (same_folded(first, "music"))
        return KingdomsPart::music;
    if (same_folded(first, "maps"))
        return KingdomsPart::maps;
    if (same_folded(first, "atlas"))
        return KingdomsPart::atlas;
    if (same_folded(first, "boneyards"))
        return KingdomsPart::online;
    const auto name = name_of(relative);
    if (same_folded(name, "boneyards.hpi") || same_folded(name, "boneyards2.hpi"))
        return KingdomsPart::online;
    // A name whose extension is .hpi is at least four characters, so the two letters are in range.
    if (same_folded(extension_of(name), ".hpi") && lower_ascii(name[0]) == 'i' &&
        lower_ascii(name[1]) == 'p')
        return KingdomsPart::iron_plague;
    return KingdomsPart::base;
}

/// Returns the part a copy takes a file for.
///
/// @param relative the file's path below the game folder
/// @param bytes its size
/// @return the part; nothing for a file a copy leaves out
[[nodiscard]] std::optional<KingdomsPart>
kingdoms_copied_part(std::string_view relative, uint64_t bytes) noexcept {
    if ((kingdoms_module_file(relative) && !kingdoms_keeps_module()) ||
        left_out(relative, bytes, true))
        return std::nullopt;
    return kingdoms_part_of(relative);
}

/// Follows a file's name when its folder leads out of the player's own.
constexpr std::string_view kingdoms_holds_link = "the folder holds a link";

/// The installed game and the player's own copy keep progress under different names.
[[nodiscard]] bool kingdoms_save_root(std::string_view name) {
    return same_folded(name, "SavedGames") ||
           same_folded(name, oa::platform::application().saves_folder);
}

/// Tells whether a copy would take the place of a player's saved game or campaign progress.
///
/// @param relative the file's path below the game folder
/// @param target where the copy goes
/// @return true for a save that is there already, which stays as it is
[[nodiscard]] bool kingdoms_player_has(std::string_view relative, const fs::path& target) {
    std::error_code failure;
    return kingdoms_save_root(kingdoms_first(relative)) &&
           fs::exists(fs::symlink_status(target, failure));
}

/// Finds where a copy puts a file. A saved game goes under the names already there, whatever
/// their case: a second spelling of a player or a file would hide one of the two.
///
/// @param destination the folder the copy goes into
/// @param relative the file's path below the game folder
/// @param repair keep the spelling of the game files already in place too
/// @return its path, not yet checked for links
[[nodiscard]] fs::path
kingdoms_copy_target(const fs::path& destination, std::string_view relative, bool repair = false) {
    if (!repair && !kingdoms_save_root(kingdoms_first(relative)))
        return destination / path_from_utf8(relative);
    fs::path target = destination;
    for (const auto part : components_of(relative)) {
        fs::path next = target / path_from_utf8(part);
        std::error_code failure;
        if (!fs::exists(fs::symlink_status(next, failure)))
            next = oa::app::entry_without_case(target, part).value_or(next);
        target = std::move(next);
    }
    return target;
}

/// Keeps players who have yet to save. A second spelling of a player can hide
/// the folder that holds their progress, so reserve those names first.
///
/// @param source the game folder, empty for a packaged installation
/// @param destination the folder the copy goes into
/// @param pending files still to move from staging, empty after a direct copy
/// @param[out] error why the copy stopped; may be null
/// @return true when all missing players have folders
[[nodiscard]] bool copy_kingdoms_players(
    const fs::path& source,
    const fs::path& destination,
    std::span<const KingdomsCopiedFile> pending,
    std::string* error
) {
    if (source.empty())
        return true;
    std::vector<SourceEntry> roots;
    if (!list_source({}, source, 0, &roots, error))
        return false;
    for (const auto& root : roots) {
        if (!root.folder || root.link || !kingdoms_save_root(root.path))
            continue;
        const auto saves = path_from_utf8(root.path);
        std::vector<SourceEntry> players;
        if (!list_source({}, source / saves, 0, &players, error))
            return false;

        std::unordered_set<std::string> names;
        for (const auto& file : pending) {
            if (!same_folded(kingdoms_first(file.path), root.path))
                continue;
            const auto parts = components_of(file.path);
            if (parts.size() >= 3)
                names.insert(folded(parts[1]));
        }
        for (const auto& player : players) {
            if (!player.folder || player.link || is_clutter_component(player.path) ||
                !oa::formats::zip::name_is_safe(player.path))
                continue;
            const auto target = kingdoms_copy_target(destination, root.path + "/" + player.path);
            if (passes_through_link(destination.parent_path(), target)) {
                if (error)
                    *error = player.path + ": " + std::string(kingdoms_holds_link);
                return false;
            }
            std::error_code failure;
            if (names.contains(folded(player.path)) || fs::is_directory(target, failure))
                continue;
            fs::create_directories(target, failure);
            if (failure) {
                if (error)
                    *error = player.path + ": " + failure.message();
                return false;
            }
        }
    }
    return true;
}

/// Tells whether a map file is a map package.
///
/// @param relative the file's path below the game folder
/// @return true for a .kmp file directly under Maps
[[nodiscard]] bool kingdoms_map_package(std::string_view relative) noexcept {
    const auto slash = relative.find('/');
    if (slash == std::string_view::npos || relative.find('/', slash + 1) != std::string_view::npos)
        return false;
    return same_folded(relative.substr(0, slash), "maps") &&
           same_folded(extension_of(name_of(relative)), ".kmp");
}

/// Visits every regular file below a folder. Symbolic links are not followed.
///
/// @param source the folder
/// @param visit called with the '/'-separated path, the size and the absolute path; returning
/// false stops the walk
/// @param[out] error why the walk stopped
/// @return true when every file was visited
template <typename Visitor>
bool visit_kingdoms_files(const fs::path& source, Visitor&& visit, std::string& error) {
    std::error_code failure;
    if (!fs::is_directory(source, failure)) {
        error = failure ? failure.message() : "it is not a folder";
        return false;
    }
    fs::recursive_directory_iterator entry{
        source, fs::directory_options::skip_permission_denied, failure
    };
    const fs::recursive_directory_iterator end;
    while (!failure && entry != end) {
        const auto status = entry->symlink_status(failure);
        if (failure)
            break;
        if (fs::is_symlink(status)) {
            entry.disable_recursion_pending();
            entry.increment(failure);
            continue;
        }
        if (!fs::is_regular_file(status)) {
            entry.increment(failure);
            continue;
        }
        const auto relative = path_to_generic_utf8(entry->path().lexically_relative(source));
        const auto bytes = entry->file_size(failure);
        if (failure)
            break;
        if (!visit(std::string_view(relative), static_cast<uint64_t>(bytes), entry->path()))
            return false;
        entry.increment(failure);
    }
    if (failure) {
        error = failure.message();
        return false;
    }
    return true;
}

/// Adds one file to the report's part, and records a module file.
///
/// @param[in,out] report the report
/// @param relative the file's path
/// @param bytes its size
void note_kingdoms_file(KingdomsReport& report, std::string_view relative, uint64_t bytes) {
    if (kingdoms_module_file(relative))
        report.module_in_folder = true;
    const auto part = kingdoms_copied_part(relative, bytes);
    if (!part || (*part == KingdomsPart::maps && !kingdoms_map_package(relative)))
        return;
    auto& row = report.parts[static_cast<std::size_t>(*part)];
    row.present = true;
    ++row.files;
    row.bytes += bytes;
}

/// Keeps the newest source save of each name before staging or copying any of them.
/// A tie keeps the same spelling whatever the order of the directory listing.
///
/// @param[in,out] files the files the source listed
/// @param root the source folder, empty for a packaged installation
void choose_kingdoms_saves(std::vector<ContentSourceFile>& files, const fs::path& root) {
    const auto newer = [&](const ContentSourceFile& file, const ContentSourceFile& kept) {
        if (file.modified != kept.modified)
            return file.modified > kept.modified;
        // The listing gives whole seconds. Two saves can be closer than that.
        if (!root.empty()) {
            std::error_code left, right;
            const auto a = fs::last_write_time(root / path_from_utf8(file.name), left);
            const auto b = fs::last_write_time(root / path_from_utf8(kept.name), right);
            if (!left && !right && a != b)
                return a > b;
        }
        return file.name < kept.name;
    };
    std::unordered_map<std::string, const ContentSourceFile*> newest;
    for (const auto& file : files) {
        if (!kingdoms_save_root(kingdoms_first(file.name)))
            continue;
        auto& kept = newest[folded(file.name)];
        if (kept == nullptr || newer(file, *kept))
            kept = &file;
    }
    for (auto& file : files) {
        if (!kingdoms_save_root(kingdoms_first(file.name)))
            continue;
        const auto* kept = newest.at(folded(file.name));
        if (kept != &file) {
            std::cerr << "open-annihilation: Left out " << file.name << ", keeping " << kept->name
                      << " under the same player name.\n";
            file.name.clear();
        }
    }
    std::erase_if(files, [](const auto& file) { return file.name.empty(); });
}

template <typename Visitor>
bool visit_kingdoms_files(ContentSource& source, Visitor&& visit, std::string& error) {
    std::vector<ContentSourceFile> files;
    if (!source.list(files, &error))
        return false;
    choose_kingdoms_saves(files, source.disk_root());
    for (const auto& file : files) {
        if (!visit(file.name, file.size, source))
            return false;
    }
    return true;
}

} // namespace

bool same_game_file_name(std::string_view left, std::string_view right) noexcept {
    return same_folded(left, right);
}

fs::path kingdoms_copy_folder(const fs::path& open_annihilation_folder) {
    namespace prefs = oa::platform::preferences;
    return prefs::game_files_folder(open_annihilation_folder, oa::platform::GameId::kingdoms);
}

KingdomsReport kingdoms_presence(const fs::path& folder) {
    KingdomsReport report;
    const auto install = oa::inspect_kingdoms_install(folder);
    report.runtime_accepts = install.present;
    report.gog = install.gog;
    std::string ignored;
    static_cast<void>(visit_kingdoms_files(
        folder,
        [&](std::string_view relative, uint64_t bytes, const fs::path&) {
            note_kingdoms_file(report, relative, bytes);
            return true;
        },
        ignored
    ));
    report.parts[static_cast<std::size_t>(KingdomsPart::base)].present = install.present;
    report.parts[static_cast<std::size_t>(KingdomsPart::iron_plague)].present = install.iron_plague;
    return report;
}

KingdomsReport kingdoms_mac_parts(std::span<const ContentSourceFile> files, bool iron_plague) {
    KingdomsReport report;
    report.runtime_accepts = true;
    report.gog = true;
    for (const auto& file : files)
        note_kingdoms_file(report, file.name, file.size);
    report.parts[static_cast<std::size_t>(KingdomsPart::iron_plague)].present = iron_plague;
    return report;
}

bool kingdoms_copy_fits(uint64_t copied, uint64_t next) noexcept {
    return copied <= far_too_large_bytes && next <= far_too_large_bytes - copied;
}

namespace {

bool copy_kingdoms_files(
    ContentSource& source,
    const fs::path& destination,
    const KingdomsSwitches& switches,
    std::string* error
) {
    std::error_code failure;
    fs::create_directories(destination, failure);
    if (failure) {
        if (error != nullptr)
            *error = failure.message();
        return false;
    }
    uint64_t copied = 0;
    std::string detail;
    const auto disk = source.disk_root();
    const bool kept = visit_kingdoms_files(
        source,
        [&](std::string_view relative, uint64_t bytes, auto& from) {
            const auto taken = kingdoms_copied_part(relative, bytes);
            if (!taken)
                return true;
            const auto part = *taken;
            const bool crusades_map = part == KingdomsPart::maps &&
                                      switches.copy[static_cast<std::size_t>(KingdomsPart::online)];
            if (kingdoms_part_optional(part) && !crusades_map &&
                !switches.copy[static_cast<std::size_t>(part)])
                return true;
            if (!kingdoms_copy_fits(copied, bytes)) {
                detail = "the folder is far larger than an installation";
                return false;
            }
            const fs::path target = kingdoms_copy_target(destination, relative);
            if (passes_through_link(destination.parent_path(), target)) {
                detail = std::string(relative) + ": " + std::string(kingdoms_holds_link);
                return false;
            }
            if (kingdoms_player_has(relative, target))
                return true;
            fs::create_directories(target.parent_path(), failure);
            if (!failure) {
                if (disk.empty()) {
                    StreamResult result;
                    if (!from.stream_file({relative, target}, result, &detail))
                        return false;
                } else {
                    fs::copy_file(
                        disk / path_from_utf8(relative),
                        target,
                        fs::copy_options::overwrite_existing,
                        failure
                    );
                }
            }
            if (failure) {
                detail = std::string(relative) + ": " + failure.message();
                return false;
            }
            copied += bytes;
            return true;
        },
        detail
    );
    if (!kept) {
        if (error != nullptr)
            *error = std::move(detail);
        return false;
    }
    if (!oa::inspect_kingdoms_install(destination).present) {
        if (error != nullptr)
            *error = "This folder does not hold a Kingdoms installation.";
        return false;
    }
    return true;
}

} // namespace

bool copy_kingdoms_folder(
    const fs::path& source,
    const fs::path& destination,
    const KingdomsSwitches& switches,
    std::string* error
) {
    if (!kingdoms_presence(source).runtime_accepts) {
        if (error != nullptr)
            *error = "This folder does not hold a Kingdoms installation.";
        return false;
    }
    FolderContentSource folder(source, {}, false);
    return copy_kingdoms_files(folder, destination, switches, error) &&
           copy_kingdoms_players(source, destination, {}, error);
}

bool copy_kingdoms_source(
    ContentSource& source,
    const fs::path& destination,
    const KingdomsSwitches& switches,
    std::string* error
) {
    if (!source.disk_root().empty())
        return copy_kingdoms_folder(source.disk_root(), destination, switches, error);
    return copy_kingdoms_files(source, destination, switches, error);
}

namespace {

/// A part's id in the setup's rows and its catalogue name.
struct KingdomsPartWords {
    std::string_view id{};
    std::string_view name{};
};

/// By KingdomsPart. The base and the Iron Plague carry the ids of their bundles.
constexpr std::array<KingdomsPartWords, kingdoms_part_count> kingdoms_part_words{{
    {oa::platform::kingdoms().id, oa::platform::kingdoms().name},
    {"iron-plague", "Iron Plague"},
    {"kingdoms-online", "The Boneyards and the Darien Crusades"},
    {"kingdoms-movies", "Movies"},
    {"kingdoms-music", "Music"},
    {"kingdoms-maps", "Extra maps"},
    {"kingdoms-atlas", "Atlas of Darien"},
}};

/// Where a copy gathers its files, beside the folder they end in.
constexpr std::string_view kingdoms_incoming_name = "Kingdoms.incoming";
/// Held while a copy gathers its files, beside that folder.
constexpr std::string_view kingdoms_incoming_lock = "Kingdoms.incoming.lock";
/// What a copy says while another copy of the game gathers its files.
constexpr std::string_view kingdoms_folder_busy =
    "Open Annihilation, or another copy of it, is still changing its folder. Try again in a "
    "moment.";

/// Marks the gathered files as in use, so that another copy of the game does not take them
/// for what an earlier run left.
class IncomingHold {
  public:

    /// Takes the hold.
    ///
    /// @param user_folder the player's folder
    explicit IncomingHold(const fs::path& user_folder)
        : file_(user_folder / std::string(kingdoms_incoming_lock)),
          lock_(package_install::FileLock::take(file_)) {}

    IncomingHold(const IncomingHold&) = delete;
    IncomingHold& operator=(const IncomingHold&) = delete;

    ~IncomingHold() {
        if (!lock_)
            return;
        lock_.reset(); // Windows removes no file that is open.
        std::error_code failure;
        fs::remove(file_, failure);
    }

    /// Tells whether the hold was free.
    [[nodiscard]] bool taken() const noexcept { return lock_ != nullptr; }

  private:

    fs::path file_{};
    std::unique_ptr<package_install::FileLock> lock_{};
};

/// Removes the files a copy gathered. A link the player put in their place stays.
///
/// @param user_folder the player's folder
void remove_incoming(const fs::path& user_folder) {
    const fs::path staging = user_folder / std::string(kingdoms_incoming_name);
    std::error_code failure;
    if (!passes_through_link(user_folder, staging))
        fs::remove_all(staging, failure);
}

/// Removes files an earlier copy from another place left among the ones gathered.
///
/// @param staging where the files are gathered
/// @param copied the files this copy wrote
/// @return false when one could not be removed
[[nodiscard]] bool
drop_other_files(const fs::path& staging, std::span<const KingdomsCopiedFile> copied) {
    std::unordered_set<std::string> wanted;
    for (const auto& file : copied)
        wanted.insert(file.path);
    std::vector<fs::path> others;
    std::error_code failure;
    for (fs::recursive_directory_iterator entry{staging, failure}, end; !failure && entry != end;
         entry.increment(failure)) {
        if (entry->is_directory(failure) && !entry->is_symlink(failure))
            continue;
        if (!wanted.contains(path_to_generic_utf8(entry->path().lexically_relative(staging))))
            others.push_back(entry->path());
    }
    for (const auto& path : others) {
        if (!failure)
            fs::remove(path, failure);
    }
    return !failure;
}

/// Moves the gathered files into the game folder. Its other files stay, and so does a
/// saved game or campaign progress the player already has under a file's name.
///
/// The base's archives go last, and after them data.hpi, by which a folder is known as the
/// game. A move cut short leaves a folder that is not taken for it.
///
/// @param staging where the files are gathered
/// @param destination the game folder
/// @param[in,out] copied the files, left with those that were moved, as they are named there
/// @param[out] error why a file could not be moved
/// @return true when every file is in place
[[nodiscard]] bool move_into_place(
    const fs::path& staging,
    const fs::path& destination,
    std::vector<KingdomsCopiedFile>& copied,
    std::string& error
) {
    const auto turn_of = [](const KingdomsCopiedFile& file) {
        return same_folded(file.path, "data.hpi") ? 2 : file.part == KingdomsPart::base ? 1 : 0;
    };
    std::error_code failure;
    for (const int turn : {0, 1, 2}) {
        for (auto& file : copied) {
            if (turn_of(file) != turn)
                continue;
            const fs::path target = kingdoms_copy_target(destination, file.path);
            if (kingdoms_player_has(file.path, target)) {
                file.path.clear(); // the player's own stays
                continue;
            }
            if (passes_through_link(destination.parent_path(), target)) {
                error = file.path + ": " + std::string(kingdoms_holds_link);
                return false;
            }
            const fs::path relative = path_from_utf8(file.path);
            fs::create_directories(target.parent_path(), failure);
            if (!failure)
                fs::rename(staging / relative, target, failure);
            if (failure) {
                error = file.path + ": " + failure.message();
                return false;
            }
            file.path = path_to_generic_utf8(target.lexically_relative(destination));
        }
    }
    std::erase_if(copied, [](const auto& file) { return file.path.empty(); });
    fs::remove_all(staging, failure);
    return true;
}

/// Finds what the content table says of a file of Kingdoms or The Iron Plague.
///
/// @param path the file's path below the game folder
/// @return the table's file; null for a file it does not name
[[nodiscard]] const oa::data::content_bundles::ContentFile*
kingdoms_table_file(std::string_view path) {
    for (const auto& bundle : kingdoms_bundles()) {
        for (const auto& known : bundle.files) {
            if (same_folded(known.copy_name, path))
                return &known;
        }
    }
    return nullptr;
}

/// Tells whether a copied file has the bytes Kingdoms has under its name.
///
/// @param file the file
/// @return false when the content table names it with other bytes; true when it does not name it
[[nodiscard]] bool kingdoms_bytes_known(const KingdomsCopiedFile& file) {
    const auto* known = kingdoms_table_file(file.path);
    return known == nullptr ||
           (known->size == file.size && oa::data::content_bundles::known_hash(*known, file.digest));
}

/// Finds a file of the table in the player's Kingdoms folder, whatever its case there.
[[nodiscard]] fs::path kingdoms_repair_target(const fs::path& folder, std::string_view name) {
    return kingdoms_copy_target(folder, name, true);
}

/// Adds to a repair's check the files of the player's copy the source did not hold. The next
/// start tells of one that differs, so the repair does too.
///
/// @param folder the player's Kingdoms folder
/// @param supplied the files the source held
/// @param stop ends the check early; may be null
/// @param[in,out] checked the check of the new files
void check_files_left(
    const fs::path& folder,
    std::span<const oa::data::content_bundles::ContentFile> supplied,
    const std::atomic<bool>* stop,
    ContentCheck& checked
) {
    namespace bundles = oa::data::content_bundles;
    const auto record = read_content_record(folder / std::string(content_record_name), nullptr);
    for (const auto& bundle : kingdoms_bundles()) {
        for (const auto& known : bundle.files) {
            if (stop != nullptr && stop->load())
                return;
            if (std::ranges::find(supplied, known.copy_name, &bundles::ContentFile::copy_name) !=
                supplied.end())
                continue;
            const auto path = kingdoms_repair_target(folder, known.copy_name);
            const auto* last = find_recorded(record, known.copy_name);
            std::error_code failure;
            if (last == nullptr && !fs::exists(path, failure))
                continue;
            oa::base::sha256::Digest digest{};
            uint64_t size = 0;
            int64_t modified = 0;
            bool read = true;
            if (last != nullptr && file_matches_record(path, *last, last->size))
                digest = last->digest;
            else
                read = hash_whole_file(path, digest, size, modified, stop);
            auto row = std::ranges::find(checked.bundles, bundle.id, &ContentBundleCheck::id);
            if (row == checked.bundles.end()) {
                ContentBundleCheck added;
                added.id = bundle.id;
                added.english_name = bundle.english_name;
                added.kind = bundle.kind;
                row = checked.bundles.insert(row, std::move(added));
            }
            ++row->file_count;
            if (read && bundles::known_hash(known, digest))
                continue;
            ++row->files_differ;
            row->differing.push_back({std::string(known.copy_name)});
        }
    }
}

/// Leaves a checked repair waiting for the game to close, in place of an earlier one. The
/// game in play has its archives open, and Windows moves no open file.
///
/// @param request the repair
/// @param staged the checked files and their record
/// @param game the bundle they were copied as
/// @param[out] error why they cannot wait
/// @return true when they do
[[nodiscard]] bool keep_kingdoms_repair(
    const CopyRequest& request,
    const fs::path& staged,
    const oa::data::content_bundles::Bundle& game,
    std::string& error
) {
    const auto destination = kingdoms_copy_folder(request.user_folder);
    for (const auto& file : game.files) {
        const auto target = kingdoms_repair_target(destination, file.copy_name);
        std::error_code failure;
        if (passes_through_link(request.user_folder, target)) {
            error = std::string(file.copy_name) + ": " + std::string(kingdoms_holds_link);
            return false;
        }
        if (fs::exists(target, failure) && !fs::is_regular_file(target, failure)) {
            error = std::string(file.copy_name) + ": a copied file could not be stored";
            return false;
        }
    }
    const auto waiting =
        bundle_folder(request.user_folder / std::string(waiting_content_folder), game);
    std::error_code failure;
    if (!passes_through_link(request.user_folder, waiting)) {
        fs::remove_all(waiting, failure);
        if (!failure)
            fs::create_directories(waiting.parent_path(), failure);
        if (!failure)
            fs::rename(staged, waiting, failure);
        if (!failure)
            return true;
    }
    error = "the copy could not be stored";
    return false;
}

/// Writes the record of the player's copy. One that cannot be written costs the next start
/// another read.
///
/// @param folder the player's Kingdoms folder
/// @param[in,out] record the files as they were read
void write_kingdoms_record(const fs::path& folder, ContentRecord& record) {
    record.bundle_id = oa::platform::kingdoms().id;
    std::ignore = write_content_record(folder / std::string(content_record_name), record, nullptr);
}

enum class DigestSource { cached, read, needed, failed };

/// Hashes a file for online play, or returns the hash this run already took
/// while the file's size and time stand. A battle checks the game again at
/// every report, on the thread that draws it.
///
/// @param path the file
/// @param[out] digest its hash
/// @param stop ends the read early; may be null
/// @param cache_only defer an uncached read to the worker
/// @return how the hash was obtained, or why it is missing
[[nodiscard]] DigestSource online_digest(
    const fs::path& path,
    oa::base::sha256::Digest& digest,
    const std::atomic<bool>* stop,
    bool cache_only
) {
    /// A file as it stood when it was read.
    struct Taken {
        uint64_t size{};
        fs::file_time_type time{};
        oa::base::sha256::Digest digest{};
    };

    static std::mutex guard;
    static std::unordered_map<std::string, Taken> taken;

    std::error_code failure;
    const uint64_t size = fs::file_size(path, failure);
    if (failure)
        return DigestSource::failed;
    const auto time = fs::last_write_time(path, failure);
    if (failure)
        return DigestSource::failed;
    const std::string key = path_to_utf8(path);
    {
        const std::lock_guard<std::mutex> lock(guard);
        const auto known = taken.find(key);
        if (known != taken.end() && known->second.size == size && known->second.time == time) {
            digest = known->second.digest;
            return DigestSource::cached;
        }
    }
    if (cache_only)
        return DigestSource::needed;
    uint64_t read = 0;
    int64_t modified = 0;
    if (!hash_whole_file(path, digest, read, modified, stop))
        return DigestSource::failed;
    // A file written moments ago can change again within the same time stamp.
    constexpr auto settled = std::chrono::seconds(2);
    const std::lock_guard<std::mutex> lock(guard);
    if (read == size && fs::file_time_type::clock::now() - time > settled)
        taken.insert_or_assign(key, Taken{size, time, digest});
    else
        taken.erase(key);
    return DigestSource::read;
}

} // namespace

std::string_view kingdoms_part_id(KingdomsPart part) noexcept {
    return kingdoms_part_words.at(static_cast<std::size_t>(part)).id;
}

std::string_view kingdoms_part_name(std::string_view id) noexcept {
    for (const auto& part : kingdoms_part_words) {
        if (part.id == id)
            return part.name;
    }
    return {};
}

std::span<const oa::data::content_bundles::Bundle> kingdoms_bundles() {
    namespace bundles = oa::data::content_bundles;
    static const auto table = [] {
        std::vector<bundles::Bundle> own;
        for (const auto& bundle : bundles::bundles()) {
            // An installation's own file of that name is not the package's.
            if (bundles::bundle_of_game(bundle, oa::platform::kingdoms().id, false) &&
                std::ranges::none_of(bundle.files, &bundles::ContentFile::package_chooses))
                own.push_back(bundle);
        }
        return own;
    }();
    return table;
}

void drop_unfinished_kingdoms_copy(const fs::path& user_folder) {
    std::error_code failure;
    if (user_folder.empty() ||
        (!fs::exists(user_folder / std::string(kingdoms_incoming_name), failure) &&
         !fs::exists(user_folder / std::string(kingdoms_incoming_lock), failure)))
        return;
    const IncomingHold hold(user_folder);
    if (hold.taken())
        remove_incoming(user_folder);
}

bool place_waiting_files(
    const fs::path& user_folder, std::span<const oa::data::content_bundles::Bundle> table
) {
    if (table.empty())
        table = oa::data::content_bundles::bundles();
    const fs::path root = user_folder / std::string(waiting_content_folder);
    std::error_code failure;
    if (user_folder.empty() || !fs::is_directory(root, failure) ||
        passes_through_link(user_folder, root))
        return true;
    const IncomingHold hold(user_folder);
    if (!hold.taken())
        return false;
    bool placed = true;
    for (const auto& bundle : table) {
        const fs::path waiting = bundle_folder(root, bundle);
        if (!fs::is_directory(waiting, failure))
            continue;
        const bool kingdoms = bundle.id == oa::platform::kingdoms().id;
        const fs::path folder =
            kingdoms ? kingdoms_copy_folder(user_folder) : bundle_folder(user_folder, bundle);
        std::string error;
        if (!place_waiting_bundle(
                waiting, folder, kingdoms ? kingdoms_repair_target : nullptr, error
            )) {
            std::cerr << "open-annihilation: game content: new files of " << bundle.id
                      << " wait for the next start: " << error << '\n';
            placed = false;
            continue;
        }
        std::cerr << "open-annihilation: game content: the new files of " << bundle.id
                  << " are in place\n";
        fs::remove_all(waiting, failure);
        // An earlier repair kept the files it replaced here, and one cut short left them.
        if (kingdoms && !passes_through_link(user_folder, user_folder / "Kingdoms.previous"))
            fs::remove_all(user_folder / "Kingdoms.previous", failure);
    }
    if (placed)
        fs::remove_all(root, failure);
    return placed;
}

CopyResult repair_kingdoms_copy(
    ContentSource& source,
    const CopyRequest& request,
    ContentCheckProgress on_check,
    ContentCheck& checked
) {
    namespace bundles = oa::data::content_bundles;
    const auto staging = request.user_folder / std::string(kingdoms_incoming_name);
    CopyResult result;
    SourceDescription described;
    if (!describe_source(source, request.bundles, described, &result.error)) {
        result.status = CopyStatus::failed;
        return result;
    }
    if (stop_for_changed_archives(described, request, "Kingdoms", result))
        return result;

    // The game and its expansion share one folder and one record. Only
    // their known files may replace anything in the player's folder.
    std::vector<bundles::ContentFile> files;
    for (const auto& match : described.matched)
        if (const auto* file = kingdoms_table_file(match.copy_name))
            files.push_back(*file);
    auto game = kingdoms_bundles().front();
    game.files = files;
    CopyRequest copy = request;
    copy.user_folder = staging;
    copy.bundles = {&game, 1};
    const auto staged = bundle_folder(staging, game);
    const IncomingHold hold(request.user_folder);
    if (!hold.taken() || passes_through_link(request.user_folder, staging)) {
        result.status = CopyStatus::failed;
        result.error = hold.taken() ? "The incoming game folder is a link." : kingdoms_folder_busy;
        return result;
    }
    remove_incoming(request.user_folder);
    std::error_code failure;
    if (!fs::create_directory(staging, failure)) {
        result.status = CopyStatus::failed;
        result.error = "the folder could not be created";
        return result;
    }

    result = copy_content(source, copy);
    if (result.status == CopyStatus::finished) {
        checked = check_kingdoms_folder(staged, on_check, request.progress_context, request.stop);
        const bool whole = !checked.bundles.empty() && !content_notice_due(checked) &&
                           checked.files_hashed == files.size();
        if (whole)
            check_files_left(
                kingdoms_copy_folder(request.user_folder), files, request.stop, checked
            );
        if (request.stop && request.stop->load()) {
            result.status = CopyStatus::stopped;
        } else if (!whole) {
            result.status = CopyStatus::failed;
            result.error = "Nothing was changed.";
        } else if (!keep_kingdoms_repair(request, staged, game, result.error)) {
            result.status = CopyStatus::failed;
        }
    }
    remove_incoming(request.user_folder);
    return result;
}

CopyResult copy_kingdoms_to_player(
    ContentSource& source, const CopyRequest& request, std::vector<KingdomsCopiedFile>& copied
) {
    copied.clear();
    CopyResult result;
    const auto fail = [&result](std::string why) {
        result.status = CopyStatus::failed;
        result.error = std::move(why);
        return result;
    };
    const fs::path destination = kingdoms_copy_folder(request.user_folder);
    const fs::path staging = request.user_folder / std::string(kingdoms_incoming_name);
    if (oa::inspect_kingdoms_install(destination).present)
        return fail("The Kingdoms folder already holds a game.");

    std::string error;
    std::vector<ContentSourceFile> files;
    if (!source.list(files, &error))
        return fail(std::move(error));
    SourceDescription described;
    if (!request.bundles.empty()) {
        if (!describe_source(source, request.bundles, described, &error))
            return fail(std::move(error));
        if (stop_for_changed_archives(described, request, "Kingdoms", result))
            return result;
    }
    CopyProgress progress;
    choose_kingdoms_saves(files, source.disk_root());
    // Part by part, so each row of the setup fills once, from the top.
    std::vector<KingdomsCopiedFile> planned;
    for (std::size_t part = 0; part < kingdoms_part_count; ++part) {
        for (const auto& file : files) {
            const auto taken = kingdoms_copied_part(file.name, file.size);
            if (!taken || static_cast<std::size_t>(*taken) != part)
                continue;
            if (!kingdoms_copy_fits(progress.bytes_total, file.size))
                return fail("the folder is far larger than an installation");
            progress.bytes_total += file.size;
            planned.push_back({.path = file.name, .part = *taken, .size = file.size});
        }
    }
    progress.files_total = static_cast<uint32_t>(planned.size());

    std::error_code failure;
    fs::create_directories(request.user_folder, failure);
    if (failure)
        return fail(failure.message());
    if (passes_through_link(request.user_folder, staging))
        return fail("The incoming game folder is a link.");
    const IncomingHold hold(request.user_folder);
    // Another copy of the game gathers its files there. Stopping this one must not remove them.
    if (!hold.taken())
        return fail(std::string(kingdoms_folder_busy));
    const uint64_t staged = staged_bytes(staging);
    const uint64_t left = progress.bytes_total - std::min(progress.bytes_total, staged);
    if (!copy_steps::has_room(request, request.user_folder, left))
        return copy_steps::end_without_room(result);

    copy_steps::ChunkReports reports{&request, &progress};
    for (auto& file : planned) {
        progress.bundle_id = kingdoms_part_id(file.part);
        progress.copy_name = file.path;
        progress.file_finished = false;
        reports.before = progress.bytes_done;
        const fs::path target = staging / path_from_utf8(file.path);
        if (passes_through_link(request.user_folder, target))
            return fail(file.path + ": " + std::string(kingdoms_holds_link));
        fs::create_directories(target.parent_path(), failure);
        if (failure)
            return fail(file.path + ": " + failure.message());
        StreamRequest stream;
        stream.name = file.path;
        stream.destination = target;
        stream.chunk_bytes = request.chunk_bytes;
        stream.stop = request.stop;
        reports.follow(stream);
        StreamResult streamed;
        if (!source.stream_file(stream, streamed, &error)) {
            if (!streamed.no_space)
                return fail(file.path + ": " + error);
            return copy_steps::end_without_room(result);
        }
        if (streamed.stopped || copy_steps::stopped_now(request.stop)) {
            // The player may never copy it again, and it is most of a gigabyte.
            remove_incoming(request.user_folder);
            result.status = CopyStatus::stopped;
            return result;
        }
        file.digest = streamed.digest;
        progress.bytes_done = reports.before + file.size;
        ++progress.files_done;
        progress.file_finished = true;
        ++result.files_copied;
        result.bytes_copied += file.size;
        copy_steps::notify(request, progress);
    }
    if (!drop_other_files(staging, planned))
        return fail("The incoming game folder could not be cleared.");
    if (!oa::inspect_kingdoms_install(staging).present)
        return fail("This folder does not hold a Kingdoms installation.");
    if (!copy_kingdoms_players(source.disk_root(), destination, planned, &error) ||
        !move_into_place(staging, destination, planned, error))
        return fail(std::move(error));
    copied = std::move(planned);
    return result;
}

ContentCheck check_kingdoms_copy(
    const fs::path& folder,
    std::span<const KingdomsCopiedFile> copied,
    ContentCheckProgress on_progress,
    void* context,
    const std::atomic<bool>* stop
) {
    ContentCheck check;
    ContentRecord record;
    const auto total = static_cast<uint32_t>(copied.size());
    const auto told = [&] {
        return on_progress == nullptr || on_progress(check.files_hashed, total, context);
    };
    if (!told())
        return check;
    for (std::size_t part = 0; part < kingdoms_part_count; ++part) {
        ContentBundleCheck row;
        row.id = kingdoms_part_words.at(part).id;
        row.english_name = kingdoms_part_words.at(part).name;
        for (const auto& file : copied) {
            if (static_cast<std::size_t>(file.part) != part)
                continue;
            if (stop != nullptr && stop->load())
                return check;
            ++row.file_count;
            oa::base::sha256::Digest digest{};
            uint64_t size = 0;
            int64_t modified = 0;
            const bool read =
                hash_whole_file(folder / path_from_utf8(file.path), digest, size, modified, stop);
            if (!read && stop != nullptr && stop->load())
                return check;
            if (!read || digest != file.digest || !kingdoms_bytes_known(file)) {
                ++row.files_differ;
                row.differing.push_back({file.path});
            }
            if (const auto* known = kingdoms_table_file(file.path); read && known != nullptr)
                record_file(
                    record,
                    {.copy_name = std::string(known->copy_name),
                     .size = size,
                     .modified = modified,
                     .digest = digest}
                );
            ++check.files_hashed;
            if (!told())
                return check;
        }
        if (row.file_count > 0)
            check.bundles.push_back(std::move(row));
    }
    write_kingdoms_record(folder, record);
    return check;
}

namespace {

enum class FolderCheck { local, starting, online, cached };

/// Compares the installed files, deferring the whole answer on a cache miss.
std::optional<ContentCheck> inspect_folder(
    const fs::path& folder,
    ContentCheckProgress on_progress,
    void* context,
    const std::atomic<bool>* stop,
    FolderCheck mode
) {
    const bool online = mode == FolderCheck::online || mode == FolderCheck::cached;
    namespace bundles = oa::data::content_bundles;

    /// A file of the folder, and what the table knows of its name.
    struct Held {
        fs::path path{};
        const bundles::Bundle* bundle{};
        const bundles::ContentFile* known{};
    };

    ContentCheck check;
    const auto table = kingdoms_bundles();
    std::vector<Held> held;
    std::error_code failure;
    const bool playable = oa::inspect_kingdoms_install(folder).present;
    if (playable) {
        for (fs::recursive_directory_iterator entry{folder, failure}, end; !failure && entry != end;
             entry.increment(failure)) {
            if (!entry->is_regular_file(failure))
                continue;
            const auto name = path_to_generic_utf8(entry->path().lexically_relative(folder));
            if (online && kingdoms_part_of(name) == KingdomsPart::music)
                continue;
            for (const auto& bundle : table) {
                const auto known = std::ranges::find_if(bundle.files, [&](const auto& file) {
                    return same_folded(file.copy_name, name);
                });
                if (known != bundle.files.end())
                    held.push_back({entry->path(), &bundle, &*known});
            }
        }
    }
    // What the last check read, which also says what the copy was given.
    ContentRecord record;
    if (playable && !online)
        record = read_content_record(folder / std::string(content_record_name), nullptr);
    bool recorded = false;
    // A check that is stopped keeps what it has read.
    const auto keep = [&] {
        if (recorded)
            write_kingdoms_record(folder, record);
    };
    const auto told = [&] {
        return on_progress == nullptr ||
               on_progress(check.files_hashed, static_cast<uint32_t>(held.size()), context);
    };
    if (!told())
        return check;
    for (const auto& bundle : table) {
        ContentBundleCheck row;
        row.id = bundle.id;
        row.english_name = bundle.english_name;
        row.kind = bundle.kind;
        const auto was_there = [&record](const bundles::ContentFile& file) {
            return find_recorded(record, file.copy_name) != nullptr;
        };
        if (std::ranges::find(held, &bundle, &Held::bundle) == held.end() &&
            !std::ranges::any_of(bundle.files, was_there) &&
            !(online && bundle.kind == bundles::Kind::base_game))
            continue;
        if (!online) {
            // The game needs its archives. Anything else is missed only when
            // the copy had it: not every place has the films or the music.
            for (const auto& expected : bundle.files) {
                if (std::ranges::find(held, &expected, &Held::known) != held.end())
                    continue;
                if (!was_there(expected) &&
                    (!archive_file_name(expected.copy_name) ||
                     expected.copy_name.find('/') != std::string_view::npos))
                    continue;
                ++row.file_count;
                ++row.files_differ;
                row.differing.push_back({std::string(expected.copy_name)});
            }
        }
        if (bundle.kind == bundles::Kind::base_game) {
            row.strays = stray_archives(folder, table);
            // This release installs a file that the archive scan cannot
            // mount. Only that exact copy belongs beside the game's files.
            std::erase_if(row.strays, [stop](const ContentStrayArchive& stray) {
                constexpr uint64_t bytes = 1099;
                constexpr auto known =
                    oa::base::sha256::parse_hex(
                        "c3d104f34139fb98631b3d1056a36e51e03830b49f7747b38732ef16666dce18"
                    )
                        .value();
                if (stray.size != bytes || !same_folded(stray.name, "gog-mod.hpi"))
                    return false;
                oa::base::sha256::Digest digest{};
                uint64_t size = 0;
                int64_t modified = 0;
                return hash_whole_file(
                           stray.folder / path_from_utf8(stray.name), digest, size, modified, stop
                       ) &&
                       digest == known;
            });
            row.files_differ += static_cast<uint32_t>(row.strays.size());
        }
        if (online && row.strays.empty()) {
            // Reject missing or wrongly sized archives before reading the
            // full game. A folder that lost its marker fails here too.
            for (const auto& expected : bundle.files) {
                if (!archive_file_name(expected.copy_name) ||
                    expected.copy_name.find('/') != std::string_view::npos)
                    continue;
                if (!playable && expected.copy_name != "data.hpi")
                    continue;
                const auto file = std::ranges::find(held, &expected, &Held::known);
                if (file != held.end() && fs::file_size(file->path, failure) == expected.size &&
                    !failure)
                    continue;
                row.differing.push_back({std::string(expected.copy_name)});
                ++row.files_differ;
                break;
            }
        }
        check.bundles.push_back(std::move(row));
        if (online && check.bundles.back().files_differ)
            return check;
    }
    for (auto& row : check.bundles) {
        for (const auto& file : held) {
            if (file.bundle->id != row.id)
                continue;
            if (stop != nullptr && stop->load()) {
                keep();
                return check;
            }
            ++row.file_count;
            oa::base::sha256::Digest digest{};
            bool read;
            bool hashed = !online;
            if (online) {
                const auto source =
                    online_digest(file.path, digest, stop, mode == FolderCheck::cached);
                if (source == DigestSource::needed)
                    return std::nullopt;
                read = source != DigestSource::failed;
                hashed = source == DigestSource::read;
            } else if (
                const auto* last = mode == FolderCheck::starting
                                       ? find_recorded(record, file.known->copy_name)
                                       : nullptr;
                last != nullptr && file_matches_record(file.path, *last, last->size)
            ) {
                digest = last->digest;
                read = true;
                hashed = false;
            } else {
                uint64_t size = 0;
                int64_t modified = 0;
                read = hash_whole_file(file.path, digest, size, modified, stop);
                if (read && mode == FolderCheck::starting) {
                    record_file(
                        record,
                        {.copy_name = std::string(file.known->copy_name),
                         .size = size,
                         .modified = modified,
                         .digest = digest}
                    );
                    recorded = true;
                }
            }
            if (!read && stop != nullptr && stop->load()) {
                keep();
                return check;
            }
            if (!read || !bundles::known_hash(*file.known, digest)) {
                ++row.files_differ;
                row.differing.push_back({std::string(file.known->copy_name)});
            }
            if (hashed)
                ++check.files_hashed;
            if ((online && row.files_differ) || !told())
                return check;
        }
    }
    keep();
    return check;
}

} // namespace

ContentCheck check_kingdoms_folder(
    const fs::path& folder,
    ContentCheckProgress on_progress,
    void* context,
    const std::atomic<bool>* stop,
    bool online
) {
    const auto mode = online ? FolderCheck::online : FolderCheck::local;
    return inspect_folder(folder, on_progress, context, stop, mode).value();
}

ContentCheck check_kingdoms_at_start(const fs::path& folder, const std::atomic<bool>* stop) {
    return inspect_folder(folder, nullptr, nullptr, stop, FolderCheck::starting).value();
}

std::optional<ContentCheck> cached_kingdoms_check(const fs::path& folder) {
    return inspect_folder(folder, nullptr, nullptr, nullptr, FolderCheck::cached);
}

bool kingdoms_known_file(std::string_view source_name, uint64_t size) noexcept {
    const auto match = oa::data::content_bundles::match_file(source_name, size);
    if (!match)
        return false;
    const auto& kingdoms = oa::platform::kingdoms();
    if (match.bundle->id == kingdoms.id)
        return true;
    return !kingdoms.expansions.empty() && match.bundle->id == kingdoms.expansions[0].id;
}

} // namespace oa::app::game_files
