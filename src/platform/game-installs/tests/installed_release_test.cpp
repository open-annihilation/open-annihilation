// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A copy of the folders an installed release leaves: the preferences file,
// saved games loose in Saves, and imported game files. They are found where
// they were written, and nothing is renamed.
#include "oa/platform/preferences/identity.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

namespace fs = std::filesystem;

/// Writes a file, making its folders.
///
/// @param file the file
/// @param text what it holds
void write_text(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
}

/// Lists every file and folder under `root`, relative to it, in order.
///
/// @param root the folder
/// @return the relative paths
[[nodiscard]] std::vector<std::string> tree_of(const fs::path& root) {
    std::vector<std::string> paths;
    std::error_code error;
    for (const auto& entry : fs::recursive_directory_iterator(root, error)) {
        if (error)
            break;
        paths.push_back(entry.path().lexically_relative(root).generic_string());
    }
    std::sort(paths.begin(), paths.end());
    return paths;
}

/// Reads a file's bytes.
///
/// @param file the file
/// @return its bytes
[[nodiscard]] std::string read_text(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/// Checks that a 0.7-shaped home folder is found unchanged.
void check_installed_release_is_found_unchanged() {
    const auto& game = oa::platform::total_annihilation();
    const fs::path home =
        fs::temp_directory_path() /
        ("oa-installed-release-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    const fs::path preferences = home / "Library" / "Application Support" /
                                 std::string(game.apple_support_folder) /
                                 std::string(game.preferences_file_name);
    const fs::path user = home / std::string(game.documents_user_folder);
    const fs::path save = user / std::string(game.saves_folder) / "Campaign.SAV";
    const fs::path imported = home / "Imported" / std::string(game.name);
    const fs::path marker = imported / std::string(game.marker_file);
    const fs::path demo = user / std::string(game.managed_games_folder) /
                          std::string(game.demo_bundle_id) /
                          std::string(game.demo_archive.file_name);
    const std::string preferences_text = "open-annihilation-preferences 1\n\"" +
                                         std::string(game.install_folder_preference) + "\" \"" +
                                         imported.generic_string() + "\"\n";
    write_text(preferences, preferences_text);
    write_text(save, "SAVE");
    write_text(marker, "HPI");
    write_text(demo, "DEMO");
    const auto before = tree_of(home);
    const auto preferences_before = read_text(preferences);

    const oa::platform::InstalledRelease found = oa::platform::find_installed_release(home, game);

    OA_CHECK(found.preferences_file == preferences);
    OA_CHECK(read_text(found.preferences_file) == preferences_before);
    OA_CHECK(found.user_folder == user);
    OA_CHECK(game.user_subfolder.empty());
    OA_CHECK(game.installers.size() == 3);
    OA_CHECK(game.installers[0].role == oa::platform::InstallerRole::windows_pack);
    OA_CHECK(game.installers[1].role == oa::platform::InstallerRole::macos_pack);
    OA_CHECK(game.installers[2].role == oa::platform::InstallerRole::older_mac_pack);
    OA_CHECK(found.saves == std::vector<fs::path>{save});
    OA_CHECK(read_text(save) == "SAVE");
    OA_CHECK(found.imported_files.size() == 2);
    if (found.imported_files.size() == 2) {
        OA_CHECK(found.imported_files[0] == demo || found.imported_files[1] == demo);
        OA_CHECK(found.imported_files[0] == marker || found.imported_files[1] == marker);
    }
    OA_CHECK(read_text(marker) == "HPI");
    OA_CHECK(read_text(demo) == "DEMO");
    OA_CHECK(tree_of(home) == before);
    std::error_code error;
    fs::remove_all(home, error);
}

} // namespace

/// Runs the check.
int main() {
    try {
        check_installed_release_is_found_unchanged();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "check failed: %s\n", error.what());
        ++oa::test::failed_checks();
    }
    return oa::test::check_exit_status();
}
