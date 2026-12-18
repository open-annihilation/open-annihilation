// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared profile loader resolves a Kingdoms profile when the start names
// that game, and still resolves a Total Annihilation profile when it does not.

#include "oa/app/mod_profile.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

namespace fs = std::filesystem;
using namespace oa::app;
using namespace oa::data::mod_profile;

/// A profile head for one base game, then the limits block.
std::string profile_text(std::string_view base, std::string_view limits) {
    std::string text = "oamod: 1\n"
                       "id: wide-map\n"
                       "name: t\n"
                       "version: \"1\"\n"
                       "requires: {base: ";
    text.append(base);
    text.append(
        ", catalogue: 1}\n"
        "author: {name: unknown}\n"
        "packaging: {revision: 1, date: 2026-10-04, packager: t}\n"
    );
    text.append(limits);
    return text;
}

void write_profile(const fs::path& folder, std::string_view text) {
    fs::create_directories(folder);
    std::ofstream(folder / "oamod.yaml") << text;
}

FolderProfile resolve_in(const fs::path& folder, std::string game) {
    ModChoice choice;
    choice.game = std::move(game);
    return resolve_folder_profile({folder}, choice);
}

/// Kingdoms keeps a raised map side on its own limits record.
void kingdoms_side(const fs::path& root) {
    const auto folder = root / "kingdoms";
    write_profile(folder, profile_text(kingdoms_base_game_id, "limits: {map-side: 2040}\n"));
    const auto resolved = resolve_in(folder, std::string(kingdoms_base_game_id));
    OA_CHECK(resolved.errors.empty());
    OA_CHECK(resolved.profile && resolved.profile->kingdoms);
    if (resolved.profile && resolved.profile->kingdoms)
        OA_CHECK(resolved.profile->kingdoms->limits.map_side.cells == 2040);
    ModChoice played;
    played.game = std::string(kingdoms_base_game_id);
    const auto source = folder_profile_source({folder}, played);
    OA_CHECK(source && source->game == kingdoms_base_game_id);
}

/// An empty game still resolves Total Annihilation, including its map side.
void annihilation_side(const fs::path& root) {
    const auto folder = root / "annihilation";
    write_profile(folder, profile_text(base_game_id, "limits: {map-side: 2040}\n"));
    const auto resolved = resolve_in(folder, {});
    OA_CHECK(resolved.errors.empty());
    OA_CHECK(resolved.profile && !resolved.profile->kingdoms);
    if (resolved.profile)
        OA_CHECK(resolved.profile->limits.map_side.cells == 2040);
    const auto source = folder_profile_source({folder}, {});
    OA_CHECK(source && source->game.empty());
}

/// A Total Annihilation profile is not a Kingdoms profile.
void refused_for_kingdoms(const fs::path& root) {
    const auto folder = root / "refused";
    write_profile(folder, profile_text(base_game_id, "limits: {map-side: 2040}\n"));
    const auto resolved = resolve_in(folder, std::string(kingdoms_base_game_id));
    OA_CHECK(!resolved.errors.empty());
}

} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("kingdoms-profile");
    kingdoms_side(root);
    annihilation_side(root);
    refused_for_kingdoms(root);
    fs::remove_all(root);
    return oa::test::check_exit_status();
}
