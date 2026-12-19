// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game and asks it to draw an installed face.
// Full 3D packs the lit picture. Legacy keeps the palette frame.
// Software and Hardware 2D stay on the classic picture.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "spawn_game_check.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    OA_CHECK(argc == 3);
    if (argc != 3)
        return oa::test::check_exit_status();
#if defined(_WIN32)
    OA_CHECK(false);
#else
    // The installed game comes first and the program second, so the online
    // check does not read this driver as a runner that starts the game
    // itself. The driver gives the game a data folder and preferences of its own.
    const std::filesystem::path data(argv[1]);
    const std::filesystem::path game(argv[2]);
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-installed-face-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    const std::filesystem::path preferences = scratch / "preferences.conf";
    {
        std::ofstream out(preferences, std::ios::binary);
        out << "open-annihilation-preferences 1\n"
            << "\"open-annihilation.update-check\" \"never\"\n"
            << "\"open-annihilation.content-updates\" \"never\"\n";
        OA_CHECK(static_cast<bool>(out));
    }
    oa::app::GameLaunch launch;
    launch.game = game;
    launch.args = {
        "--game-dir",
        data.string(),
        "--check-live-renderer",
        "--skip-intro",
        "--mute",
        "--user-folder",
        scratch.string(),
        "--data-dir",
        (scratch / "data").string(),
        "--preferences-file",
        preferences.string(),
    };
    launch.env = {
        {"OA_INSTALLED_FACE", "1"},
        {"SDL_AUDIO_DRIVER", "dummy"},
        {"SDL_VIDEO_DRIVER", "dummy"},
    };
    const int status = oa::app::run_game(launch);
    if (status != 0)
        std::cerr << launch.output;
    OA_CHECK(status == 0);
#endif
    return oa::test::check_exit_status();
}
