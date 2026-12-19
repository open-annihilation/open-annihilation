// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game and asks it to draw an installed face.
// Full 3D packs the lit picture. Legacy keeps the palette frame.
// Software and Hardware 2D stay on the classic picture.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <cerrno>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#endif

#if !defined(_WIN32)
extern char** environ;

namespace {

/// Runs the game and returns its exit status, or -1 when it did not exit.
int run_game(
    const std::filesystem::path& game,
    const std::filesystem::path& data,
    const std::filesystem::path& user,
    const std::filesystem::path& preferences
) {
    std::vector<std::string> args{
        game.string(),
        "--game-dir",
        data.string(),
        "--check-live-renderer",
        "--skip-intro",
        "--mute",
        "--user-folder",
        user.string(),
        "--data-dir",
        (user / "data").string(),
        "--preferences-file",
        preferences.string(),
    };
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (std::string& arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    std::vector<std::string> stored;
    bool named_face = false;
    bool named_audio = false;
    bool named_video = false;
    for (char** cursor = environ; cursor != nullptr && *cursor != nullptr; ++cursor) {
        std::string line(*cursor);
        if (line.starts_with("OA_INSTALLED_FACE=")) {
            line = "OA_INSTALLED_FACE=1";
            named_face = true;
        } else if (line.starts_with("SDL_AUDIO_DRIVER=")) {
            line = "SDL_AUDIO_DRIVER=dummy";
            named_audio = true;
        } else if (line.starts_with("SDL_VIDEO_DRIVER=")) {
            line = "SDL_VIDEO_DRIVER=dummy";
            named_video = true;
        }
        stored.push_back(std::move(line));
    }
    if (!named_face)
        stored.emplace_back("OA_INSTALLED_FACE=1");
    if (!named_audio)
        stored.emplace_back("SDL_AUDIO_DRIVER=dummy");
    if (!named_video)
        stored.emplace_back("SDL_VIDEO_DRIVER=dummy");
    std::vector<char*> envp;
    envp.reserve(stored.size() + 1);
    for (std::string& line : stored)
        envp.push_back(line.data());
    envp.push_back(nullptr);

    pid_t child = 0;
    const int spawned = posix_spawn(&child, argv[0], nullptr, nullptr, argv.data(), envp.data());
    if (spawned != 0) {
        std::fprintf(
            stderr, "installed face: could not start the game: %s\n", std::strerror(spawned)
        );
        return -1;
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0)
        return -1;
    if (WIFSIGNALED(status)) {
        std::fprintf(
            stderr, "installed face: the game was killed by signal %d\n", WTERMSIG(status)
        );
        return -1;
    }
    if (!WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

} // namespace
#endif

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
    const int status = run_game(game, data, scratch, preferences);
    OA_CHECK(status == 0);
    if (status != 0)
        std::fprintf(stderr, "installed face: the game exited %d\n", status);
#endif
    return oa::test::check_exit_status();
}
