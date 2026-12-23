// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The packages the Kingdoms library shows. Waiting package files are
// installed into the player's folder, then every installed package is copied
// onto the Library's inputs. Play now remembers a mod's folder for this run
// of the process and, when preferences are passed, under the Kingdoms key.
// That folder is not written as the Total Annihilation mod folder, so the
// next Total Annihilation launch still plays its own mod.
#include "oa/app/content/library.hpp"

#include "oa/app/game_directory.hpp"

#include "oa/app/package_install/inbox.hpp"
#include "oa/data/map_pack/manifest.hpp"
#include "oa/ui/library/games.hpp"

#include <exception>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::content {

namespace fs = std::filesystem;
namespace install = package_install;

namespace {

/// Returns a path's UTF-8 spelling, or empty when it cannot be converted.
///
/// @param path the path
/// @return its spelling
std::string utf8_of(const fs::path& path) {
    try {
        const auto text = path.u8string();
        return {text.begin(), text.end()};
    } catch (const std::exception&) {
        return {};
    }
}

/// The profile game a mod is resolved for. Empty keeps the installer's default.
///
/// @param inputs the Library's inputs
/// @return tak-30bb while Kingdoms is showing, otherwise empty
std::string_view profile_game(const ui::library::Inputs& inputs) {
    const oa::platform::GameIdentity* game =
        oa::platform::find_game(ui::library::library_game_id(inputs));
    if (game == &oa::platform::kingdoms())
        return game->profile_id;
    return {};
}

/// Joins a problem's detail and its lines.
///
/// @param file the package
/// @param detail the log line; empty when there is none
/// @param lines the manifest's lines
/// @return the text
std::string
problem_text(const fs::path& file, std::string_view detail, const std::vector<std::string>& lines) {
    std::string text = utf8_of(file.filename());
    if (!detail.empty())
        text += ": " + std::string(detail);
    for (const std::string& line : lines) {
        text.push_back('\n');
        text += line;
    }
    if (detail.empty() && lines.empty())
        text += ": the package was not installed";
    return text;
}

/// Deletes the folders a change left to be removed.
///
/// @param folders those folders
void discard(const std::vector<fs::path>& folders) {
    if (folders.empty())
        return;
    install::Discarder discarder;
    discarder.add(folders);
    while (discarder.step()) {
    }
}

/// Installs one package file into the player's folder.
///
/// @param file the package
/// @param origin where it came from
/// @param user_folder the player's folder
/// @param game the profile game, empty for the installer's default
/// @param game_folder where to look for the game's expansions
/// @return empty when it was installed, otherwise why not
std::string install_one_package(
    const fs::path& file,
    install::Origin origin,
    const fs::path& user_folder,
    std::string_view game,
    const fs::path& game_folder
) {
    install::PackageOptions options{};
    options.game = game;
    if (const auto* kind = install::kind_for_file(file); kind && kind->name == "oashader")
        options.game_folder = game_folder;
    install::ChangeOptions timing{};
    timing.first_retry_ms = 0;
    timing.most_wait_ms = 0;
    const install::PlacedPackage placed =
        install::install_package_file(file, std::move(origin), user_folder, options, timing);
    if (placed.placed)
        return {};
    return problem_text(file, placed.detail, placed.lines);
}

/// Tells whether two folders are the same place. An empty path is never a folder.
///
/// @param left one folder
/// @param right the other
/// @return true when both name one folder
bool one_folder(const fs::path& left, const fs::path& right) {
    if (left.empty() || right.empty())
        return false;
    return same_folder(kept_path(left), kept_path(right));
}

/// Copies one installed map pack's maps onto the Library's inputs.
///
/// @param[in,out] inputs the inputs
/// @param package the pack, as list_installed read it
void append_map_pack(ui::library::Inputs& inputs, const InstalledPackage& package) {
    const fs::path file = package.folder / std::string(oa::data::map_pack::manifest_file);
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    oa::data::map_pack::Manifest manifest;
    std::vector<oa::data::map_pack::Problem> problems;
    if (!oa::data::map_pack::read_manifest(
            bytes, oa::data::map_pack::ManifestUse::package, manifest, problems
        ))
        return;
    ui::library::InstalledMaps pack;
    const std::string name = manifest.name.empty() ? package.name : manifest.name;
    if (manifest.maps.empty()) {
        append_library_map_pack(
            pack,
            name,
            package.key,
            package.supported_games,
            package.required_expansions,
            {},
            {},
            0,
            {},
            {},
            false
        );
    } else {
        for (const oa::data::map_pack::MapEntry& map : manifest.maps) {
            append_library_map_pack(
                pack,
                name,
                package.key,
                package.supported_games,
                package.required_expansions,
                map.title,
                map.stem,
                map.players,
                map.size,
                map.description
            );
        }
    }
    inputs.map_packs.push_back(std::move(pack));
}

/// Says why an uninstall removed nothing, as its notice says it.
///
/// @param refusal the installer's reason
/// @return the notice's reason
ui::library::UninstallProblem uninstall_problem_of(install::Refusal refusal) {
    switch (refusal) {
    case install::Refusal::busy:
        return ui::library::UninstallProblem::busy;
    case install::Refusal::changed:
        return ui::library::UninstallProblem::changed;
    case install::Refusal::link:
        return ui::library::UninstallProblem::link;
    case install::Refusal::unsafe_name:
        return ui::library::UninstallProblem::outside;
    default:
        return ui::library::UninstallProblem::not_moved;
    }
}

} // namespace

void copy_installed_row(
    ui::library::Installed& shown,
    ui::library::Kind kind,
    std::string key,
    const InstalledPackage& package,
    std::string author,
    bool playing
) {
    shown.kind = kind;
    shown.key = std::move(key);
    shown.folder = package.folder;
    shown.name = package.name;
    shown.version = package.version;
    shown.revision = package.revision;
    shown.author = std::move(author);
    shown.description = package.description;
    shown.supported_games = package.supported_games;
    shown.required_expansions = package.required_expansions;
    shown.bundled_packages = package.bundled_packages;
    shown.playing = playing;
}

void append_library_map_pack(
    ui::library::InstalledMaps& pack,
    std::string name,
    std::string key,
    std::vector<std::string> supported_games,
    std::vector<std::string> required_expansions,
    std::string title,
    std::string stem,
    int32_t players,
    std::string size,
    std::string description,
    bool with_map
) {
    if (pack.maps.empty() && pack.name.empty() && pack.key.empty()) {
        pack.name = std::move(name);
        pack.key = std::move(key);
        pack.supported_games = std::move(supported_games);
        pack.required_expansions = std::move(required_expansions);
    }
    if (!with_map)
        return;
    ui::library::MapLine line;
    if (title.empty())
        line.name = stem;
    else
        line.name = std::move(title);
    line.players = players;
    line.size = std::move(size);
    line.description = std::move(description);
    line.stem = std::move(stem);
    pack.maps.push_back(std::move(line));
}

LibraryRemoval remove_library_package(
    const fs::path& user_folder,
    const install::PackageKind& kind,
    const fs::path& folder,
    const install::InstalledPackage& expected,
    bool mod_in_use,
    bool language_in_use,
    const install::ChangeOptions& timing
) {
    LibraryRemoval removal;
    if (mod_in_use) {
        removal.blocked = ui::library::UninstallStep::switch_off_first;
        return removal;
    }
    if (language_in_use) {
        removal.blocked = ui::library::UninstallStep::language_first;
        return removal;
    }
    const fs::path root = user_folder / std::string(kind.root_folder);
    if (user_folder.empty() || folder.empty() ||
        !same_folder(kept_path(folder.parent_path()), kept_path(root))) {
        removal.problem = ui::library::UninstallProblem::outside;
        removal.detail = "the folder is not in the player's folder";
        return removal;
    }
    install::ChangeOptions options = timing;
    options.expected = expected;
    const install::UninstallResult result =
        install::uninstall_package(kind, root, path_to_utf8(folder.filename()), options);
    removal.discards = result.discards;
    removal.detail = result.detail;
    if (!result.removed) {
        removal.problem = uninstall_problem_of(result.refusal);
        return removal;
    }
    removal.removed = true;
    return removal;
}

std::string fill_library_packages(
    ui::library::Inputs& inputs,
    const fs::path& user_folder,
    const fs::path& played_mod,
    const fs::path& game_folder
) {
    const std::string_view game = profile_game(inputs);
    std::string problems;
    while (std::optional<install::OpenedPackage> opened = install::take_package_file()) {
        std::string problem;
        try {
            problem =
                install_one_package(opened->file, opened->origin, user_folder, game, game_folder);
        } catch (const std::exception& error) {
            problem = utf8_of(opened->file.filename()) + ": " + error.what();
        }
        install::finish_package_file();
        if (problem.empty())
            continue;
        if (!problems.empty())
            problems.push_back('\n');
        problems += problem;
    }
    inputs.installed.clear();
    inputs.map_packs.clear();
    for (const InstalledPackage& package : list_installed(user_folder)) {
        if (package.kind == nullptr)
            continue;
        const std::optional<ui::library::Kind> kind = library_kind(package.kind->name);
        if (!kind)
            continue;
        ui::library::Installed row;
        const bool playing =
            *kind == ui::library::Kind::mod && one_folder(package.folder, played_mod);
        copy_installed_row(row, *kind, package.key, package, package.author, playing);
        inputs.installed.push_back(std::move(row));
        if (*kind == ui::library::Kind::map_pack)
            append_map_pack(inputs, package);
    }
    return problems;
}

LibraryActionResult act_on_library_package(
    const fs::path& user_folder,
    fs::path& played_mod,
    ui::library::Action action,
    const ui::library::Library& library,
    const ui::library::EntryId& entry_id,
    oa::platform::preferences::Values* remembered
) {
    LibraryActionResult outcome;
    const ui::library::Entry* entry = ui::library::find_entry(library, entry_id);
    if (entry == nullptr || entry->installed == nullptr)
        return outcome;
    if (action == ui::library::Action::play_now) {
        if (entry->id.kind != ui::library::Kind::mod)
            return outcome;
        played_mod = entry->installed->folder;
        if (remembered != nullptr)
            remember_mod_directory(*remembered, played_mod, kingdoms_mod_directory_preference);
        outcome.reload = true;
        return outcome;
    }
    if (action == ui::library::Action::switch_off) {
        played_mod.clear();
        if (remembered != nullptr)
            remember_mod_directory(*remembered, {}, kingdoms_mod_directory_preference);
        outcome.reload = true;
        return outcome;
    }
    if (action != ui::library::Action::uninstall)
        return outcome;
    LibraryRemoval removal;
    const ui::library::UninstallStep step = ui::library::uninstall_step(library, *entry);
    if (step != ui::library::UninstallStep::ask) {
        if (step != ui::library::UninstallStep::off)
            removal.blocked = step;
        outcome.removal = std::move(removal);
        return outcome;
    }
    const install::PackageKind* kind = install::find_kind(package_kind_name(entry->id.kind));
    if (kind == nullptr || kind->read_installed == nullptr) {
        outcome.removal = std::move(removal);
        return outcome;
    }
    const fs::path folder = entry->installed->folder;
    const bool mod_in_use = entry->id.kind == ui::library::Kind::mod &&
                            (entry->installed->playing || one_folder(played_mod, folder));
    const bool language_in_use =
        entry->id.kind == ui::library::Kind::language && entry->installed->in_use;
    install::ChangeOptions timing{};
    timing.first_retry_ms = 0;
    timing.most_wait_ms = 0;
    removal = remove_library_package(
        user_folder,
        *kind,
        folder,
        kind->read_installed(folder),
        mod_in_use,
        language_in_use,
        timing
    );
    discard(removal.discards);
    if (removal.removed && one_folder(played_mod, folder)) {
        played_mod.clear();
        if (remembered != nullptr)
            remember_mod_directory(*remembered, {}, kingdoms_mod_directory_preference);
    }
    outcome.reload = removal.removed;
    outcome.removal = std::move(removal);
    return outcome;
}

} // namespace oa::app::content
