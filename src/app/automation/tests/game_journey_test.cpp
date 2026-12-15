// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercise the user-facing menu path and the match path in separate fresh processes.
// A failing application is a failed check, including a crash before any output.
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Run {
    int status{-1};
    std::string text;
};

Run launch(std::initializer_list<const char*> arguments, Uint64 timeout_seconds = 120) {
    std::vector<const char*> words(arguments);
    words.push_back(nullptr);
    const auto properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, words.data());
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process* process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    Run run;
    if (process == nullptr) {
        std::fprintf(stderr, "Unable to start %s: %s\n", words.front(), SDL_GetError());
        return run;
    }
    // Drain the non-blocking pipe while the game runs. A headless start
    // that waits for a player never reaches its digest.
    SDL_IOStream* output = SDL_GetProcessOutput(process);
    const auto deadline = SDL_GetTicks() + timeout_seconds * 1000;
    char buffer[4096];
    for (;;) {
        const auto size = output ? SDL_ReadIO(output, buffer, sizeof buffer) : 0;
        run.text.append(buffer, size);
        if (!size && SDL_WaitProcess(process, false, &run.status))
            break;
        if (SDL_GetTicks() > deadline) {
            std::fprintf(stderr, "%s did not finish in time\n", words.front());
            static_cast<void>(SDL_KillProcess(process, true));
            static_cast<void>(SDL_WaitProcess(process, true, nullptr));
            break;
        }
        if (!size)
            SDL_Delay(10);
    }
    SDL_DestroyProcess(process);
    std::fputs(run.text.c_str(), stdout);
    return run;
}

std::string digest(const Run& run, std::string_view prefix) {
    auto start = run.text.find(prefix);
    OA_CHECK(start != std::string::npos);
    if (start == std::string::npos)
        return {};
    start += prefix.size();
    const auto end = run.text.find(" matches a fresh process", start);
    OA_CHECK(end == start + 16);
    return run.text.substr(start, end - start);
}

void games(const char* game, const char* folder) {
    auto match = [&](const char* option, const char* ticks = "30") {
        return launch(
            {game,
             "--game-dir",
             folder,
             "--skip-intro",
             "--mute",
             option,
             "--seed",
             "1",
             "--match-ticks",
             ticks}
        );
    };
    const Run fresh = match("--check-game-restart");
    OA_CHECK(fresh.status == 0);
    if (fresh.status != 0)
        return;
    // A default or stale digest would also compare equal across processes.
    // Advancing the simulation must change it.
    const Run longer = match("--check-game-restart", "31");
    OA_CHECK(longer.status == 0);
    OA_CHECK(digest(longer, "game-restart: digest ") != digest(fresh, "game-restart: digest "));
    // A launcher's inherited marker cannot turn a switch into a single child match.
    SDL_setenv_unsafe("OA_GAME_RESTART_CHILD", "1", 1);
    const Run switched = match("--check-game-switch");
    SDL_unsetenv_unsafe("OA_GAME_RESTART_CHILD");
    OA_CHECK(switched.status == 0);
    OA_CHECK(digest(fresh, "game-restart: digest ") == digest(switched, "game-switch: digest "));
    OA_CHECK(switched.text.find("game-switch: same process") != std::string::npos);
    size_t cursor = 0;
    for (const char* report :
         {"game-switch-leaks 0 after first Total Annihilation match",
          "Archives mounted: 16",
          "game-switch-leaks 0 after Kingdoms",
          "game-switch-leaks 0 after second Total Annihilation match"}) {
        cursor = switched.text.find(report, cursor);
        OA_CHECK(cursor != std::string::npos);
        if (cursor == std::string::npos)
            break;
    }

    SDL_setenv_unsafe("OA_CHECK_OVERLAY_EXTENSION", "absent-extension", 1);
    const Run overlay = match("--check-game-switch");
    SDL_unsetenv_unsafe("OA_CHECK_OVERLAY_EXTENSION");
    OA_CHECK(overlay.status == 1);
    OA_CHECK(
        overlay.text.find("the expansion extension or its overlay is missing") != std::string::npos
    );
    SDL_setenv_unsafe("OA_KINGDOMS_GAME_DIR", "", 1);
    const Run missing = match("--check-game-switch");
    OA_CHECK(missing.status == 1);
    OA_CHECK(missing.text.find("OA_KINGDOMS_GAME_DIR is not set") != std::string::npos);
}

} // namespace

int main(int argc, char** argv) {
    OA_CHECK(argc == 6);
    if (argc == 6) {
#ifdef __APPLE__
        // Foundation resolves Documents and Application Support independently of HOME.
        // Keep even the launches without a preferences file inside this test's home.
        const auto home = oa::test::make_scratch_directory("game-journey");
        const int result = SDL_setenv_unsafe("CFFIXED_USER_HOME", home.c_str(), 1);
        OA_CHECK(result == 0);
        if (result != 0) {
            std::filesystem::remove_all(home);
            return oa::test::check_exit_status();
        }
#endif
        const Run menu = launch(
            {argv[1],
             argv[2],
             "--native",
             argv[3],
             "--game-dir",
             argv[4],
             "--scratch-root",
             argv[5]},
            600
        );
        OA_CHECK(menu.status == 0);
        for (const char* device : {"key", "pad", "touch"})
            OA_CHECK(
                menu.text.find(std::string(device) + ": TA to Kingdoms to TA") != std::string::npos
            );
        if (menu.status == 0)
            games(argv[3], argv[4]);
#ifdef __APPLE__
        std::filesystem::remove_all(home);
#endif
    }
    return oa::test::check_exit_status();
}
