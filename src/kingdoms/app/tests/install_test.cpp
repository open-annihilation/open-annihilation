// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game mounts its archives, reaches the main menu, draws its
// background picture and says what this start cannot do, from the folder it
// is given and from the variable that names the installation. These runs
// open no window. A stand-in folder's menu names no picture, and the start
// says so.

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

// The reference installation mounts 16 archives.
constexpr const char* kName = "Total Annihilation: Kingdoms\n";
constexpr const char* kInstalledArchives = "Archives mounted: 16\n";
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
    "Background: anims/TitleScreen.jpg, 640x480\n"
    "Control Version: static at 174,408, 295x14, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, text \"v4.0BB\": its text is drawn.\n"
    "Control PlayComputer: button at 40,192, 149x188, state 2 of 3, picture singlemachine.gaf "
    "SingleMachine0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control PlayStory: button at 242,202, 148x192, state 2 of 3, picture bodgirl.gaf BODGirl0 "
    "frame 2: the main menu makes it a movie button, which draws nothing at rest.\n"
    "Control Options: button at 524,406, 58x56, state 2 of 3, picture MainScreen.gaf "
    "OptionsButton frame 2: its picture is drawn.\n"
    "Control PlayPlayer: button at 419,136, 161x243, state 2 of 3, picture multiknight.gaf "
    "MultiKnight0 frame 2: the main menu makes it a movie button, which draws nothing at "
    "rest.\n"
    "Control HelpText: static at 172,441, 296x31, state 1 of 2, no picture, font times new "
    "roman (100b).gaf, no text: nothing is drawn.\n"
    "Control Exit: button at 68,407, 39x51, state 2 of 3, picture MainScreen.gaf ExitButton "
    "frame 2: its picture is drawn.\n"
    "Control Credits: button at 67,20, 143x156, state 2 of 3, no picture: the main menu makes "
    "it a movie button, which draws nothing at rest.\n"
    "OA button oa.library Library / Games 542,60 44x44\n"
    "OA button oa.settings Open Annihilation settings 590,60 44x44\n"
    "The intro is not played.\n"
    "The main menu shows its background picture, its controls and the pointer. Options and "
    "Exit show themselves pressed while held, the help line names the control under the "
    "pointer, and Exit ends the game. It plays no movie, and its other original buttons open "
    "nothing.\n"
    "The frame is not presented: this run has no window.\n"
    "No skirmish, campaign, saved game, sound or network game can be started.\n";

std::string
run_installed(const std::filesystem::path& folder, int expected_status, std::string& err) {
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.headless = true;
    std::ostringstream output;
    std::ostringstream errors;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    std::streambuf* const previous_err = std::cerr.rdbuf(errors.rdbuf());
    const int status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_err);
    OA_CHECK(status == expected_status);
    err = errors.str();
    return output.str();
}

std::string run_from_environment() {
    std::ostringstream output;
    std::streambuf* const previous = std::cout.rdbuf(output.rdbuf());
    oa::app::GameStartFacts facts;
    facts.headless = true;
    const int status = oa::kingdoms::app::start_from_command_line(facts);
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
        std::string err;
        const std::string report = run_installed(folder, 1, err);
        std::error_code error;
        std::filesystem::remove_all(folder, error);
        if (!report.empty() || err != "The main menu names no background picture.\n")
            std::fprintf(stderr, "stand-in report:\n%s%s", report.c_str(), err.c_str());
        OA_CHECK(report.empty());
        OA_CHECK(err == "The main menu names no background picture.\n");
        return oa::test::check_exit_status();
    }
    const auto folder = installed;
    const std::string expected = std::string(kName) + kInstalledArchives + kMenu;
    std::string err;
    const std::string report = run_installed(folder, 0, err);
    if (report != expected || !err.empty())
        std::fprintf(stderr, "report:\n%s%s", report.c_str(), err.c_str());
    OA_CHECK(err.empty());
    OA_CHECK(report == expected);
    const std::string from_environment = run_from_environment();
    if (from_environment != expected)
        std::fprintf(stderr, "environment report:\n%s", from_environment.c_str());
    OA_CHECK(from_environment == expected);
    return oa::test::check_exit_status();
}
