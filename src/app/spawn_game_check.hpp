// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Starts the game from a check and keeps what it printed. The installed-face
// check and the sun-shadow check share this. Windows has no spawn here.

#include "oa/platform/files.hpp"

#include <filesystem>
#include <string>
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

} // namespace oa::app
