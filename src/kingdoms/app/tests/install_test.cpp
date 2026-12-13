// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game mounts its archives, reaches the main menu and says what
// this start cannot do, from the folder it is given and from the variable that
// names the installation.

#include "oa/kingdoms/app/start.hpp"

#include "stand_in_menu.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <system_error>

namespace {

// The reference installation mounts 16 archives; the stand-in folder holds one.
constexpr const char* kName = "Total Annihilation: Kingdoms\n";
constexpr const char* kInstalledArchives = "Archives mounted: 16\n";
constexpr const char* kStandInArchives = "Archives mounted: 1\n";
constexpr const char* kMenu =
    "main menu\n"
    "MainMenu\n"
    "Version\n"
    "PlayComputer\n"
    "PlayStory\n"
    "Options\n"
    "PlayPlayer\n"
    "HelpText\n"
    "Exit\n"
    "Credits\n"
    "The intro is not played.\n"
    "The main menu is not drawn, and its buttons do not open a game.\n"
    "No skirmish, campaign, saved game, sound or network game can be started.\n";

std::string run_installed(const std::filesystem::path& folder) {
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    std::ostringstream output;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    const int status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    return output.str();
}

std::string run_from_environment() {
    std::ostringstream output;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    const int status = oa::kingdoms::app::start_from_command_line(oa::app::GameStartFacts{});
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    return output.str();
}

} // namespace

int main() {
    const auto installed = oa::test::kingdoms_game_directory();
    if (installed.empty()) {
        if (oa::test::kingdoms_game_data_required())
            (void)oa::test::require_kingdoms_game_directory("the Kingdoms main menu");
        std::mt19937 generator{std::random_device{}()};
        std::uniform_int_distribution<unsigned> values;
        const auto root = std::filesystem::temp_directory_path();
        std::filesystem::path folder;
        bool created = false;
        for (int attempt = 0; attempt < 100; ++attempt) {
            folder = root / ("oa-kingdoms-data-stand-in-" + std::to_string(values(generator)));
            if (std::filesystem::create_directory(folder)) {
                created = true;
                break;
            }
        }
        OA_CHECK(created);
        if (!created)
            return oa::test::check_exit_status();
        const auto bytes = oa::kingdoms::app::stand_in::archive();
        {
            std::ofstream out(folder / "data.hpi", std::ios::binary);
            out.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        }
        const std::string report = run_installed(folder);
        std::error_code error;
        std::filesystem::remove_all(folder, error);
        const std::string expected = std::string(kName) + kStandInArchives + kMenu;
        if (report != expected)
            std::fprintf(stderr, "stand-in report:\n%s", report.c_str());
        OA_CHECK(report == expected);
        return oa::test::check_exit_status();
    }
    const auto folder = installed;
    const std::string expected = std::string(kName) + kInstalledArchives + kMenu;
    const std::string report = run_installed(folder);
    if (report != expected)
        std::fprintf(stderr, "report:\n%s", report.c_str());
    OA_CHECK(report == expected);
    const std::string from_environment = run_from_environment();
    if (from_environment != expected)
        std::fprintf(stderr, "environment report:\n%s", from_environment.c_str());
    OA_CHECK(from_environment == expected);
    return oa::test::check_exit_status();
}
