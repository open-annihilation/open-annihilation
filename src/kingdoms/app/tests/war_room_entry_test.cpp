// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room entry of the connection screen, pressed in the running game.
// This program supplies the list of extensions, so the network answer and the
// War Room's are the test's. Without a connection the player is asked whether
// to go on: No stays, Yes goes on. A War Room that cannot open leaves the
// player on the connection screen with the reason, and the game runs on.
// Every run calls the shell's session hooks in their order, each stage of a
// frame among them.

#include "oa/kingdoms/app/extension_list.hpp"
#include "oa/kingdoms/app/start.hpp"

#include "oa/app/shell/game_starts.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

/// The shell of every run and room here, which does nothing for them.
oa::test::QuietGameServices quiet{};

using oa::kingdoms::app::Extension;
using oa::kingdoms::app::OnlineEntry;
using oa::kingdoms::app::WarRoomHooks;

/// What the test's extension answers, and the calls it had.
struct Script {
    bool network{false};
    std::vector<OnlineEntry> answers{};
    const char* start_error{};
    int asked{0};
    std::size_t entries{0};
    int pumps{0};
    int leaves{0};
    /// The session hooks' calls, each name followed by a space.
    std::string session{};
};

Script script;

void startup(void*, oa::app::ShellSession*) {
    script.session += "startup ";
    if (script.start_error != nullptr)
        throw std::runtime_error(script.start_error);
}

bool honours_option(void*, const char* option) {
    return std::strcmp(option, "--example") == 0;
}

bool network_available(void*) {
    ++script.asked;
    return script.network;
}

OnlineEntry enter(void*, const char** reason) {
    const OnlineEntry answer = script.answers.at(script.entries);
    ++script.entries;
    if (answer == OnlineEntry::refused)
        *reason = "The client did not start.";
    return answer;
}

void pump(void*, uint32_t) {
    ++script.pumps;
}

void leave(void*) {
    ++script.leaves;
}

void ready(void*, oa::app::ShellSession*) {
    script.session += "ready ";
}

void frame(void*, oa::app::ShellSession*, oa::app::FrameStage stage) {
    switch (stage) {
    case oa::app::FrameStage::pump:
        script.session += "pump ";
        break;
    case oa::app::FrameStage::after_pump:
        script.session += "after_pump ";
        break;
    case oa::app::FrameStage::presented:
        script.session += "presented ";
        break;
    }
}

void shutdown(void*, oa::app::ShellSession*) {
    script.session += "shutdown ";
}

void release_runtime(void*, oa::app::ShellSession*) {
    script.session += "release_runtime ";
}

void init(Extension* table) {
    static const WarRoomHooks war_room{
        .network_available = network_available,
        .enter = enter,
        .pump = pump,
        .leave = leave,
    };
    table->honours_option = honours_option;
    table->war_room = &war_room;
}

void init_shell(oa::app::ShellExtension* table) {
    table->startup = startup;
    table->ready = ready;
    table->frame = frame;
    table->shutdown = shutdown;
    table->release_runtime = release_runtime;
}

constexpr oa::kingdoms::app::RegisteredExtension kExtensions[] = {{"scripted", init}};
constexpr oa::app::RegisteredExtension<oa::app::ShellExtension> kShellExtensions[] = {
    {"scripted", init_shell, nullptr, &oa::platform::kingdoms()}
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
};

const std::string kMultiplayer = "{\"kind\":\"pointer_move\",\"x\":518,\"y\":300},"
                                 "{\"kind\":\"button_down\"},{\"kind\":\"button_up\"}";
const std::string kWarRoom = "{\"kind\":\"pointer_move\",\"x\":450,\"y\":43},"
                             "{\"kind\":\"button_down\"},{\"kind\":\"button_up\"}";

std::string key(int code, int scan) {
    const std::string fields =
        "\"keycode\":" + std::to_string(code) + ",\"scancode\":" + std::to_string(scan) + "}";
    return "{\"kind\":\"key_down\"," + fields + ",{\"kind\":\"key_up\"," + fields;
}

/// Runs `start` and keeps its status and what it printed.
template <typename Start>
Run capture(Start start) {
    std::ostringstream output;
    std::ostringstream errors;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    auto* previous_errors = std::cerr.rdbuf(errors.rdbuf());
    const int status = start();
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_errors);
    return {status, output.str(), errors.str()};
}

/// Plays one step a frame from the main menu and returns what the run printed.
Run play(const std::filesystem::path& folder, const std::vector<std::string>& steps) {
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room-entry");
    const auto events = home / "events.json";
    {
        std::ofstream file(events);
        file << "{\"steps\":[";
        const char* between = "";
        for (std::size_t index = 0; index < steps.size(); ++index) {
            if (steps[index].empty())
                continue;
            file << between << "{\"frame\":" << index + 1 << ",\"events\":[" << steps[index]
                 << "]}";
            between = ",";
        }
        file << "]}";
    }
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

    const Run run = capture([&] { return oa::kingdoms::app::run(launch, quiet); });
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
    return run;
}

/// Finds each line after the one before it.
void check_order(const Run& run, const std::vector<std::string>& lines) {
    std::size_t place = 0;
    for (const auto& line : lines) {
        const auto found = run.output.find(line + "\n", place);
        OA_CHECK(found != std::string::npos);
        if (found == std::string::npos) {
            std::fprintf(
                stderr, "missing %s\n%s\n%s\n", line.c_str(), run.output.c_str(), run.errors.c_str()
            );
            return;
        }
        place = found + line.size();
    }
}

/// A run that reached its first screen: startup, ready, the three stages of each
/// frame, shutdown and release_runtime. The last frame may end before its picture.
///
/// @param least_frames the fewest whole frames the run played
void check_session(std::size_t least_frames) {
    constexpr std::string_view whole_frame = "pump after_pump presented ";
    std::string rest = script.session;
    std::size_t frames = 0;
    for (auto found = rest.find(whole_frame); found != std::string::npos;
         found = rest.find(whole_frame)) {
        rest.erase(found, whole_frame.size());
        ++frames;
    }
    const bool in_order = rest == "startup ready shutdown release_runtime " ||
                          rest == "startup ready pump shutdown release_runtime " ||
                          rest == "startup ready pump after_pump shutdown release_runtime ";
    OA_CHECK(in_order);
    OA_CHECK(frames >= least_frames);
    if (!in_order || frames < least_frames)
        std::fprintf(stderr, "%zu whole frames in: %s\n", frames, script.session.c_str());
}

/// No connection: the question, then No stays and Yes goes on to a War Room that cannot open.
void check_question_and_refusal(const std::filesystem::path& folder) {
    script = {};
    script.answers = {OnlineEntry::refused, OnlineEntry::taken};
    // Enter answers Yes and Escape No, as the box's buttons do.
    const std::string yes = key(13, 40);
    const std::string no = key(27, 41);
    const Run run = play(
        folder, {"", kMultiplayer, kWarRoom, no, kWarRoom, yes, "", kWarRoom, yes, "", no, ""}
    );
    OA_CHECK(run.status == 0);
    check_order(
        run,
        {"Multiplayer screen selectgame",
         "Multiplayer screen yesno",
         "Multiplayer screen selectgame",
         "Multiplayer screen yesno",
         "Multiplayer screen selectgame",
         "The client did not start.",
         "Multiplayer screen yesno",
         "Multiplayer screen byupdateconsole",
         "Multiplayer screen selectgame"}
    );
    OA_CHECK(script.asked == 3);
    OA_CHECK(script.entries == 2);
    // The refused entry never opened, so only the one that did is left.
    OA_CHECK(script.leaves == 1);
    OA_CHECK(script.pumps >= 10);
    check_session(10);
}

/// With a connection there is no question. Nobody opening the War Room gives the build's notice.
void check_connected(const std::filesystem::path& folder) {
    script = {};
    script.network = true;
    script.answers = {OnlineEntry::refused, OnlineEntry::unavailable};
    const Run run = play(folder, {"", kMultiplayer, kWarRoom, "", kWarRoom, ""});
    OA_CHECK(run.status == 0);
    OA_CHECK(run.output.find("Multiplayer screen yesno") == std::string::npos);
    OA_CHECK(run.output.find("Multiplayer screen byupdateconsole") == std::string::npos);
    check_order(
        run,
        {"Multiplayer screen selectgame",
         "The client did not start.",
         "The War Room is not in this build."}
    );
    OA_CHECK(script.asked == 2 && script.entries == 2 && script.leaves == 0);
    check_session(4);
}

/// A game that ends inside the War Room leaves it first.
void check_end_inside(const std::filesystem::path& folder) {
    script = {};
    script.network = true;
    script.answers = {OnlineEntry::taken};
    const Run run = play(folder, {"", kMultiplayer, kWarRoom, "", ""});
    OA_CHECK(run.status == 0);
    check_order(run, {"Multiplayer screen selectgame", "Multiplayer screen byupdateconsole"});
    OA_CHECK(script.leaves == 1);
    check_session(3);
}

/// An option of the extension's own is taken on the command line, and one nobody knows is refused.
void check_command_options(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room-options");
    const auto start = [&](const std::string& option) {
        const std::vector<std::string> words{
            "--skip-intro", "--mute", "--headless-check", "--preferences-file", option
        };
        oa::app::GameStartFacts facts;
        facts.folder = folder;
        facts.headless = true;
        facts.command_words = words;
        facts.preferences_file = home / "options";
        facts.frame_limit = 2;
        return capture([&] { return oa::kingdoms::app::start_from_command_line(facts, quiet); });
    };
    script = {};
    const Run taken = start("--example");
    OA_CHECK(taken.status == 0);
    // The list that answered for the option is the one the menu runs with.
    OA_CHECK(script.pumps >= 1);
    check_session(1);
    script = {};
    const Run refused = start("--unknown");
    OA_CHECK(refused.status == 2);
    OA_CHECK(refused.errors.find("Kingdoms cannot do what --unknown asks yet.") == 0);
    OA_CHECK(script.pumps == 0 && script.session.empty());
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
}

/// An extension's option that cannot be used ends the start with the reason.
void check_bad_option(const std::filesystem::path& folder) {
    script = {};
    script.start_error = "--example: not a file";
    const Run run = play(folder, {""});
    OA_CHECK(run.status == 1);
    OA_CHECK(run.errors.find("--example: not a file") != std::string::npos);
    OA_CHECK(script.pumps == 0);
    // What startup kept is released all the same.
    OA_CHECK(script.session == "startup release_runtime ");
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room entry");
    oa::app::start_shell_extensions(kShellExtensions);
    check_question_and_refusal(folder);
    check_connected(folder);
    check_end_inside(folder);
    check_command_options(folder);
    check_bad_option(folder);
    return oa::test::check_exit_status();
}
