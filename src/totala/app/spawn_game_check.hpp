// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Starts the game from a check and keeps what it printed, and gives the game
// a folder of the check's own to run in. The checks that start the game
// share this. Windows has no spawn here.

#include "oa/platform/files.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace oa::app {

struct GameLaunch {
    std::filesystem::path game{};
    std::vector<std::string> args{};
    /// Name and value added to the environment, or replacing a name already there.
    std::vector<std::pair<std::string, std::string>> env{};
    std::string output{};
    int status{-1};
};

/// Runs `launch.game` and stores its exit status and the text it printed.
/// Returns the status, or -1 when the game did not exit. On Windows it
/// returns -1 without starting anything.
inline int run_game(GameLaunch& launch) {
#if defined(_WIN32)
    (void)launch;
    return -1;
#else
    std::vector<std::string> args;
    args.push_back(oa::platform::path_to_utf8(launch.game));
    args.insert(args.end(), launch.args.begin(), launch.args.end());
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (std::string& arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    std::vector<std::string> stored;
    std::vector<bool> replaced(launch.env.size(), false);
    for (char** cursor = environ; cursor != nullptr && *cursor != nullptr; ++cursor) {
        std::string line(*cursor);
        for (std::size_t index = 0; index < launch.env.size(); ++index) {
            const std::string prefix = launch.env[index].first + "=";
            if (line.starts_with(prefix)) {
                line = prefix + launch.env[index].second;
                replaced[index] = true;
            }
        }
        stored.push_back(std::move(line));
    }
    for (std::size_t index = 0; index < launch.env.size(); ++index) {
        if (!replaced[index])
            stored.push_back(launch.env[index].first + "=" + launch.env[index].second);
    }
    std::vector<char*> envp;
    envp.reserve(stored.size() + 1);
    for (std::string& line : stored)
        envp.push_back(line.data());
    envp.push_back(nullptr);

    char name[] = "/tmp/oa-game-check-XXXXXX";
    const int file = mkstemp(name);
    if (file < 0)
        return -1;
    std::filesystem::path captured(name);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, file, STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, file, STDERR_FILENO);
    pid_t child = 0;
    const int spawned = posix_spawn(&child, argv[0], &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0) {
        ::close(file);
        std::filesystem::remove(captured);
        launch.status = -1;
        return -1;
    }
    int status = 0;
    if (waitpid(child, &status, 0) < 0) {
        ::close(file);
        std::filesystem::remove(captured);
        launch.status = -1;
        return -1;
    }
    ::lseek(file, 0, SEEK_SET);
    launch.output.clear();
    char buffer[4096];
    ssize_t read = 0;
    while ((read = ::read(file, buffer, sizeof buffer)) > 0)
        launch.output.append(buffer, static_cast<std::size_t>(read));
    ::close(file);
    std::filesystem::remove(captured);
    if (WIFSIGNALED(status)) {
        launch.status = -1;
        return -1;
    }
    if (!WIFEXITED(status)) {
        launch.status = -1;
        return -1;
    }
    launch.status = WEXITSTATUS(status);
    return launch.status;
#endif
}

/// A folder of a check's own for the game to run in, removed with the
/// object: the game's user folder, with preferences in it that leave the
/// online checks off.
struct GameFolder {
    std::filesystem::path path{};
    std::filesystem::path preferences{};
    /// False when the preferences could not be written.
    bool written{};

    /// Takes a folder and writes the preferences into it.
    ///
    /// @param folder an empty folder that exists
    explicit GameFolder(std::filesystem::path folder)
        : path(std::move(folder)), preferences(path / "preferences.conf") {
        std::ofstream file(preferences, std::ios::binary);
        file << "open-annihilation-preferences 1\n"
             << "\"open-annihilation.update-check\" \"never\"\n"
             << "\"open-annihilation.content-updates\" \"never\"\n";
        file.close();
        written = static_cast<bool>(file);
    }

    GameFolder(const GameFolder&) = delete;
    GameFolder& operator=(const GameFolder&) = delete;

    /// Removes the folder and everything the game left in it.
    ~GameFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }

    /// Returns the words that start the game's windowless live-renderer
    /// check in this folder, with a data folder of its own under it.
    ///
    /// @param data the installed game's data folder
    /// @return the words after the program's name
    [[nodiscard]] std::vector<std::string>
    live_renderer_check(const std::filesystem::path& data) const {
        return {
            "--game-dir",
            oa::platform::path_to_utf8(data),
            "--check-live-renderer",
            "--skip-intro",
            "--mute",
            "--user-folder",
            oa::platform::path_to_utf8(path),
            "--data-dir",
            oa::platform::path_to_utf8(path / "data"),
            "--preferences-file",
            oa::platform::path_to_utf8(preferences),
        };
    }
};

} // namespace oa::app
