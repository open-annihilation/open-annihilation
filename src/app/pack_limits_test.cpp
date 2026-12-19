// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One program starts the game with graphics packs past the old limits: a
// manifest over 256 KiB beside a pack that cannot be read, a glTF model for
// the commander, and one too large for the card. The game checks what it
// drew; this program checks that its log names what it passed over.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#endif

#if !defined(_WIN32)
extern char** environ;

namespace {

/// Runs the game, its error stream into `log`, and returns its exit status,
/// or -1 when it did not exit.
int run_game(
    const std::filesystem::path& game,
    const std::filesystem::path& data,
    const std::filesystem::path& user,
    const std::filesystem::path& preferences,
    const std::filesystem::path& log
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
    bool named_limits = false;
    bool named_audio = false;
    bool named_video = false;
    for (char** cursor = environ; cursor != nullptr && *cursor != nullptr; ++cursor) {
        std::string line(*cursor);
        if (line.starts_with("OA_PACK_LIMITS=")) {
            line = "OA_PACK_LIMITS=1";
            named_limits = true;
        } else if (line.starts_with("SDL_AUDIO_DRIVER=")) {
            line = "SDL_AUDIO_DRIVER=dummy";
            named_audio = true;
        } else if (line.starts_with("SDL_VIDEO_DRIVER=")) {
            line = "SDL_VIDEO_DRIVER=dummy";
            named_video = true;
        }
        stored.push_back(std::move(line));
    }
    if (!named_limits)
        stored.emplace_back("OA_PACK_LIMITS=1");
    if (!named_audio)
        stored.emplace_back("SDL_AUDIO_DRIVER=dummy");
    if (!named_video)
        stored.emplace_back("SDL_VIDEO_DRIVER=dummy");
    std::vector<char*> envp;
    envp.reserve(stored.size() + 1);
    for (std::string& line : stored)
        envp.push_back(line.data());
    envp.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 2, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    pid_t child = 0;
    const int spawned = posix_spawn(&child, argv[0], &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0) {
        std::fprintf(stderr, "pack limits: could not start the game: %s\n", std::strerror(spawned));
        return -1;
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0)
        return -1;
    if (WIFSIGNALED(status)) {
        std::fprintf(stderr, "pack limits: the game was killed by signal %d\n", WTERMSIG(status));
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
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-pack-limits-");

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
    const std::filesystem::path log = scratch / "game.log";
    const int status = run_game(game, data, scratch, preferences, log);
    std::string said;
    {
        std::ifstream in(log, std::ios::binary);
        said.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    OA_CHECK(status == 0);
    if (status != 0)
        std::fprintf(stderr, "pack limits: the game exited %d\n%s", status, said.c_str());
    // The unreadable pack is named by its folder, with the manifest's fault.
    OA_CHECK(said.find("graphics pack zz-broken: oagfx.yaml: ") != std::string::npos);
    // The glTF model is named with the pack it came from.
    OA_CHECK(
        said.find("graphics pack hd-commander: objects3d/") != std::string::npos &&
        said.find("drawn from the pack's model") != std::string::npos
    );
#endif
    return oa::test::check_exit_status();
}
