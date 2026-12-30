// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finding, making and deleting the players' folders.
#include "oa/kingdoms/ui/frontend/player_folders.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::frontend::players {
namespace {
namespace fs = std::filesystem;
using oa::platform::path_from_utf8;
using oa::platform::path_to_utf8;

constexpr std::string_view retired_prefix = ".removed-";

/// Lists the names in a folder that satisfy a test.
template <typename Test>
std::vector<std::string> entries(const fs::path& folder, Test&& test) {
    std::vector<std::string> found;
    std::error_code error;
    for (fs::directory_iterator entry(folder, error), end; !error && entry != end;
         entry.increment(error)) {
        auto name = path_to_utf8(entry->path().filename());
        if (test(entry->path(), name))
            found.push_back(std::move(name));
    }
    return found;
}

/// Makes the next free hidden folder for a deleted player. Returns an empty path on failure.
fs::path make_retired(const fs::path& players) {
    std::error_code error;
    for (unsigned index = 1;; ++index) {
        const auto target =
            players / path_from_utf8(std::string(retired_prefix) + std::to_string(index));
        if (fs::create_directory(target, error))
            return target;
        if (error)
            return {};
    }
}

/// Names of the players deleted here, with those only the installation had.
std::vector<std::string> retired_names(const fs::path& players) {
    std::vector<std::string> names;
    for (const auto& folder : entries(players, [](const fs::path& path, const std::string& name) {
             return name.starts_with(retired_prefix) && plain_folder(path);
         }))
        for (auto& name : entries(
                 players / path_from_utf8(folder),
                 [](const fs::path& path, const std::string&) { return plain_folder(path); }
             ))
            names.push_back(std::move(name));
    return names;
}

/// Finds a name in a list whatever its case.
bool listed(const std::vector<std::string>& list, std::string_view name) {
    return std::any_of(list.begin(), list.end(), [&](const auto& other) {
        return oa::base::text::iequals(std::string_view(other), name);
    });
}

} // namespace

bool valid_name(std::string_view name) {
    return !name.empty() && name.front() != '.' && name.back() != ' ' && name.back() != '.' &&
           name.find_first_of("/\\:*?\"<>|") == std::string_view::npos &&
           std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < ' '; });
}

bool plain_folder(const fs::path& folder) {
    std::error_code error;
    return fs::is_directory(fs::symlink_status(folder, error));
}

fs::path folder_of(const fs::path& players, std::string_view name) {
    auto exact = players / path_from_utf8(name);
    std::error_code error;
    if (fs::exists(fs::symlink_status(exact, error)))
        return exact;
    const auto alike = entries(players, [&](const fs::path&, const std::string& other) {
        return oa::base::text::iequals(std::string_view(other), name);
    });
    return alike.empty() ? exact : players / path_from_utf8(alike.front());
}

bool make_folder(const fs::path& players, std::string_view name) {
    if (!valid_name(name))
        return false;
    if (players.empty())
        return true;
    std::error_code error;
    fs::create_directories(players, error);
    if (error || !plain_folder(players))
        return false;
    const auto profile = folder_of(players, name);
    return fs::create_directory(profile, error) || plain_folder(profile);
}

bool retire_folder(const fs::path& players, std::string_view name) {
    if (players.empty())
        return true;
    if (!valid_name(name) || !plain_folder(players))
        return false;
    const auto source = folder_of(players, name);
    if (!plain_folder(source))
        return false;
    const auto target = make_retired(players);
    if (target.empty())
        return false;
    std::error_code error;
    fs::rename(source, target / source.filename(), error);
    return !error;
}

bool remove_player(const Folders& folders, std::string_view name) {
    if (plain_folder(folder_of(folders.own, name)))
        return retire_folder(folders.own, name);
    std::error_code error;
    if (folders.installed.empty() || !valid_name(name) ||
        !fs::is_directory(folder_of(folders.installed, name), error))
        return true;
    fs::create_directories(folders.own, error);
    if (error || !plain_folder(folders.own))
        return false;
    const auto target = make_retired(folders.own);
    return !target.empty() && fs::create_directory(target / path_from_utf8(name), error);
}

std::vector<std::string> names(const Folders& folders, NameStyle style) {
    std::vector<std::string> list;
    if (plain_folder(folders.own)) {
        for (const auto& name :
             entries(folders.own, [](const fs::path& path, const std::string& name) {
                 return valid_name(name) && plain_folder(path);
             }))
            add_name(list, name, style);
    }
    if (folders.installed.empty())
        return list;
    const auto retired = retired_names(folders.own);
    for (const auto& name :
         entries(folders.installed, [&](const fs::path& path, const std::string& name) {
             std::error_code error;
             return valid_name(name) && fs::is_directory(path, error) && !listed(retired, name);
         }))
        add_name(list, name, style);
    return list;
}

void add_name(std::vector<std::string>& list, std::string_view name, NameStyle style) {
    if (listed(list, name))
        return;
    std::string shown(name);
    if (style == NameStyle::capitalised)
        capitalise(shown.data());
    const auto place =
        std::upper_bound(list.begin(), list.end(), shown, [](const auto& left, const auto& right) {
            return oa::formats::tdf::compare_nocase(left.c_str(), right.c_str()) < 0;
        });
    list.insert(place, std::move(shown));
}

fs::path installed_folder_of(const Folders& folders, std::string_view name) {
    if (folders.installed.empty() || listed(retired_names(folders.own), name))
        return {};
    return folder_of(folders.installed, name);
}

std::vector<fs::path>
files_of(const Folders& folders, std::string_view name, std::string_view file) {
    std::vector<fs::path> found;
    const auto look = [&](const fs::path& player) {
        auto path = folder_of(player, file);
        std::error_code error;
        if (fs::is_regular_file(path, error))
            found.push_back(std::move(path));
    };
    look(folder_of(folders.own, name));
    if (const auto installed = installed_folder_of(folders, name); !installed.empty())
        look(installed);
    return found;
}

void capitalise(char* name) {
    bool initial = true;
    for (; *name; ++name) {
        if (initial && *name >= 'a' && *name <= 'z')
            *name = static_cast<char>(*name - 'a' + 'A');
        initial = *name == ' ';
    }
}

} // namespace oa::kingdoms::ui::frontend::players
