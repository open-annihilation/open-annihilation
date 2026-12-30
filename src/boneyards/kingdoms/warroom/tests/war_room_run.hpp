// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs Kingdoms without a window into the War Room over a recorded Rover
// session, one step of mouse and keys a frame, and keeps what it printed, what
// the server received and the last picture. Include it in a test program's one
// source: it stands in for the build's list of extensions.
#pragma once

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/kingdoms/app/extension_list.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <span>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

using oa::boneyards::kingdoms_warroom::WarRoomSession;
using oa::kingdoms::app::Extension;
using oa::kingdoms::app::WarRoomHooks;

constexpr int32_t kColumns = 640;
constexpr int32_t kRows = 480;

/// One frame's input, and what a console does after the session's pump.
struct Step {
    std::string events{};
    std::function<void(WarRoomSession&)> act{};
};

/// The run in progress.
struct Script {
    const std::vector<Step>* steps{};
    std::size_t frame{};
    /// Text in the requests to keep.
    const char* kept{};
    std::vector<std::string> requests{};
};

Script script;
WarRoomHooks real;
WarRoomHooks watched;

/// Gives the War Room the recorded session to play, as the command line does.
/// Each test program has its own.
/// @param file the recording
void take_replay_option(const char* file);

/// Runs the frame's console action, then keeps the requests the server has had.
void pump(void* context, uint32_t clock_ms) {
    real.pump(context, clock_ms);
    if (script.frame < script.steps->size())
        if (const auto& act = (*script.steps)[script.frame].act)
            act(*static_cast<WarRoomSession*>(context));
    ++script.frame;
    script.requests.clear();
    oa::boneyards::ReplaySent sent{};
    for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &sent); ++i)
        if (std::strstr(sent.text, script.kept) != nullptr)
            script.requests.emplace_back(sent.text);
}

/// The game's own War Room extension, with a connection and the script's actions.
void init(Extension* table) {
    oa_extension_init_kingdoms_warroom(table);
    real = *table->war_room;
    watched = real;
    watched.network_available = [](void*) { return true; };
    watched.pump = pump;
    table->war_room = &watched;
}

constexpr oa::kingdoms::app::RegisteredExtension kExtensions[] = {{"war room", init}};
constexpr oa::app::RegisteredExtension<oa::app::ShellExtension> kShellExtensions[] = {
    {"war room", oa_extension_init_kingdoms_warroom_shell, nullptr, &oa::platform::kingdoms()}
};

} // namespace

// Stands in for the list the build generates, which is then left out of this program.
std::span<const oa::kingdoms::app::RegisteredExtension>
oa::kingdoms::app::registered_extensions() noexcept {
    return kExtensions;
}

namespace {

struct Run {
    int status{};
    std::string output{};
    std::string errors{};
    std::vector<std::string> requests{};
    std::string picture{}; ///< the last frame, three bytes a pixel
};

/// Returns the events of a click at a place on the screen.
std::string click(int x, int y) {
    return "{\"kind\":\"pointer_move\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
           "},{\"kind\":\"button_down\"},{\"kind\":\"button_up\"}";
}

/// Returns the events of a key pressed and released.
/// @param code the character or key
/// @param scan its place on the keyboard
std::string key(int code, int scan) {
    const std::string fields =
        "\"keycode\":" + std::to_string(code) + ",\"scancode\":" + std::to_string(scan) + "}";
    return "{\"kind\":\"key_down\"," + fields + ",{\"kind\":\"key_up\"," + fields;
}

/// Types lower-case letters, one key after the other.
[[maybe_unused]] std::string letters(const char* text) {
    std::string events;
    for (; *text != '\0'; ++text)
        events += (events.empty() ? "" : ",") + key(*text, *text - 'a' + 4);
    return events;
}

const std::string kEnter = key(13, 40);
const std::string kTab = key(9, 43);

/// Returns the steps into the War Room and through the recorded login: the
/// update console's pass, then a name and a password typed in the login
/// console and its Okay pressed.
std::vector<Step> entered() {
    std::vector<Step> steps{{}, {click(518, 300)}, {click(450, 43)}};
    // The pass takes two seconds of frames.
    steps.resize(70);
    steps.push_back({click(199, 140)});
    steps.push_back({letters("oacheck")});
    steps.push_back({click(199, 203)});
    steps.push_back({letters("secret")});
    steps.push_back({click(503, 376)});
    steps.resize(steps.size() + 9);
    return steps;
}

/// Adds frames without input.
void wait(std::vector<Step>& steps, std::size_t frames) {
    steps.resize(steps.size() + frames);
}

/// Plays one step a frame from the main menu, without a window.
/// @param replay the recorded session
/// @param kept text in the requests to keep
/// @param clock milliseconds the game reads as its clock; the machine's when null
Run play(
    const std::filesystem::path& folder,
    const std::vector<Step>& steps,
    const std::string& replay,
    const char* kept,
    uint32_t (*clock)() = nullptr
) {
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room");
    const auto events = home / "events.json";
    // A player who has been told of the Crusades, so no box is in front.
    oa::platform::preferences::save(
        home / "warroom.conf", {{"open-annihilation.kingdoms.boneyards.BYGoPlayTheMetaGame", "1"}}
    );
    {
        std::ofstream file(events);
        file << "{\"steps\":[";
        const char* between = "";
        for (std::size_t index = 0; index < steps.size(); ++index) {
            if (steps[index].events.empty())
                continue;
            file << between << "{\"frame\":" << index + 1 << ",\"events\":[" << steps[index].events
                 << "]}";
            between = ",";
        }
        file << "]}";
    }
    script = {&steps, 0, kept, {}};
    take_replay_option(replay.c_str());
    oa::kingdoms::app::Launch launch;
    launch.folder = folder;
    launch.profiles = home;
    launch.user_folder = home;
    launch.preferences_file = home / "options";
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.frame_limit = steps.size();
    launch.input_events = events;
    launch.snapshot = home / "frame.ppm";
    launch.clock_ms = clock;

    oa::app::start_shell_extensions(kShellExtensions);
    std::ostringstream output;
    std::ostringstream errors;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    auto* previous_errors = std::cerr.rdbuf(errors.rdbuf());
    Run run;
    oa::test::QuietGameServices services;
    run.status = oa::kingdoms::app::run(launch, services);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_errors);
    run.output = output.str();
    run.errors = errors.str();
    run.requests = script.requests;
    {
        std::ifstream file(launch.snapshot, std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file), {}};
        constexpr std::size_t samples = std::size_t{kColumns} * kRows * 3;
        if (bytes.size() > samples)
            run.picture = bytes.substr(bytes.size() - samples);
    }
    OA_CHECK(run.status == 0);
    OA_CHECK(run.picture.size() == std::size_t{kColumns} * kRows * 3);
    OA_CHECK(run.errors.empty());
    if (!run.errors.empty())
        std::fprintf(stderr, "%s\n", run.errors.c_str());
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
    return run;
}

/// Checks the screens and the sentences the game told of from the War Room on,
/// each once and in order.
void check_told(const Run& run, const std::string& expected) {
    const auto first = run.output.find("Multiplayer screen byupdateconsole");
    std::istringstream lines(first == std::string::npos ? "" : run.output.substr(first));
    std::string told;
    for (std::string line; std::getline(lines, line);)
        if (!line.starts_with("War Room: "))
            told += line + "\n";
    OA_CHECK(told == expected);
    if (told != expected)
        std::fprintf(stderr, "told:\n%s\n", told.c_str());
}

} // namespace
