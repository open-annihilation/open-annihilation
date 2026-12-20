// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The profile dialogues in the running game. The program starts Kingdoms
// without a window, enters the War Room over a recorded Rover session and
// opens a profile as the consoles do; mouse and keys do the rest. It checks
// the screens the game goes through, the changes the server receives, what the
// player reads, and the picture on the screen.

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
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
    std::vector<std::string> changes{};
};

Script script;
Extension real;

void take_replay_option() {
    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    const char* file = OA_PROFILES_REPLAY;
    const oa::app::OptionValues values{&file, nullptr, [](void* arguments) {
                                           return *static_cast<const char**>(arguments);
                                       }};
    uint32_t effects = 0;
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", values, effects));
}

/// Runs the frame's console action, then keeps the changes the server has had.
void pump(void* context, uint32_t clock_ms) {
    real.online_pump(context, clock_ms);
    if (script.frame < script.steps->size())
        if (const auto& act = (*script.steps)[script.frame].act)
            act(*static_cast<WarRoomSession*>(context));
    ++script.frame;
    script.changes.clear();
    oa::boneyards::ReplaySent sent{};
    for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &sent); ++i)
        if (std::strstr(sent.text, "command=set_profile>") != nullptr)
            script.changes.emplace_back(sent.text);
}

/// The game's own War Room extension, with a connection and the script's actions.
void init(Extension* table) {
    oa_extension_init_kingdoms_warroom(table);
    real = *table;
    table->network_available = [](void*) { return true; };
    table->online_pump = pump;
}

constexpr oa::kingdoms::app::RegisteredExtension kExtensions[] = {{"war room", init, nullptr}};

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
    std::vector<std::string> changes{};
    std::string picture{}; ///< the last frame, three bytes a pixel
};

std::string click(int x, int y) {
    return "{\"kind\":\"pointer_move\",\"x\":" + std::to_string(x) + ",\"y\":" + std::to_string(y) +
           "},{\"kind\":\"button_down\"},{\"kind\":\"button_up\"}";
}

std::string key(int code, int scan) {
    const std::string fields =
        "\"keycode\":" + std::to_string(code) + ",\"scancode\":" + std::to_string(scan) + "}";
    return "{\"kind\":\"key_down\"," + fields + ",{\"kind\":\"key_up\"," + fields;
}

/// Types lower-case letters, one key after the other.
std::string letters(const char* text) {
    std::string events;
    for (; *text != '\0'; ++text)
        events += (events.empty() ? "" : ",") + key(*text, *text - 'a' + 4);
    return events;
}

const std::string kEnter = key(13, 40);
const std::string kTab = key(9, 43);

/// Returns the steps into the War Room and through the recorded login.
std::vector<Step> entered() {
    std::vector<Step> steps{{}, {click(518, 300)}, {click(450, 43)}};
    steps.resize(12);
    return steps;
}

void wait(std::vector<Step>& steps, std::size_t frames) {
    steps.resize(steps.size() + frames);
}

/// Plays one step a frame from the main menu, without a window.
Run play(const std::filesystem::path& folder, const std::vector<Step>& steps) {
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room-profiles");
    const auto events = home / "events.json";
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
    script = {&steps, 0, {}};
    take_replay_option();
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

    std::ostringstream output;
    std::ostringstream errors;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    auto* previous_errors = std::cerr.rdbuf(errors.rdbuf());
    Run run;
    run.status = oa::kingdoms::app::run(launch);
    std::cout.rdbuf(previous);
    std::cerr.rdbuf(previous_errors);
    run.output = output.str();
    run.errors = errors.str();
    run.changes = script.changes;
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

/// A profile opens, fills from the server, scrolls, and its page is on the screen.
void check_view(const std::filesystem::path& folder) {
    std::vector<uint16_t> left;
    std::vector<uint16_t> right;
    int32_t moved = 0;
    auto steps = entered();
    steps.push_back({"", [](WarRoomSession& session) { OA_CHECK(session.profiles().view(7)); }});
    wait(steps, 4);
    // The slider's lower button, then the pointer out of the way.
    for (int i = 0; i < 3; ++i)
        steps.push_back({click(465, 300)});
    steps.push_back({"{\"kind\":\"pointer_move\",\"x\":5,\"y\":5}"});
    wait(steps, 2);
    steps.push_back({"", [&](WarRoomSession& session) {
                         const auto pictures = session.profiles().pictures();
                         OA_CHECK(pictures.size() == 2);
                         left.assign(pictures[0].samples.begin(), pictures[0].samples.end());
                         right.assign(pictures[1].samples.begin(), pictures[1].samples.end());
                         moved = session.profiles().scroll().position;
                     }});
    const Run run = play(folder, steps);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen byviewprofiledialogue\n"
    );
    OA_CHECK(moved > 0);
    // Each opaque sample of the page is the pixel the player sees.
    std::size_t shown = 0;
    std::size_t wrong = 0;
    const auto compare = [&](const std::vector<uint16_t>& samples, int32_t x, int32_t width) {
        for (std::size_t i = 0; i < samples.size(); ++i) {
            if (samples[i] == 0x7c1f)
                continue;
            const auto row = 145 + static_cast<int32_t>(i) / width;
            const auto column = x + static_cast<int32_t>(i) % width;
            const auto at = static_cast<std::size_t>(row * kColumns + column) * 3;
            const auto level = [&](std::size_t channel) {
                return static_cast<unsigned char>(run.picture[at + channel]) >> 3;
            };
            ++shown;
            wrong += level(0) != (samples[i] >> 10 & 31) || level(1) != (samples[i] >> 5 & 31) ||
                             level(2) != (samples[i] & 31)
                         ? 1
                         : 0;
        }
    };
    compare(left, 173, 256);
    compare(right, 429, 64);
    OA_CHECK(shown > 2000 && wrong == 0);
}

/// An edit and a registration are sent, and the player reads each answer.
void check_edits(const std::filesystem::path& folder) {
    auto steps = entered();
    steps.push_back({"", [](WarRoomSession& session) { OA_CHECK(session.profiles().edit()); }});
    wait(steps, 4);
    // The registration over the profile: a password, an Enter, and the notice.
    steps.push_back({click(450, 300)});
    wait(steps, 4);
    steps.push_back({letters("oak")});
    steps.push_back({kEnter});
    wait(steps, 4);
    steps.push_back({kEnter});
    wait(steps, 1);
    // Back on the profile: the biography, then Okay. The server refuses this one.
    steps.push_back({kTab});
    steps.push_back({letters("s")});
    steps.push_back({click(505, 380)});
    wait(steps, 4);
    steps.push_back({kEnter});
    wait(steps, 2);
    const Run run = play(folder, steps);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen byprofileeditdialogue\n"
        "Multiplayer screen byeditregistrationdialogue\n"
        "Multiplayer screen ok\n"
        "Registration updated successfully.\n"
        "Multiplayer screen byprofileeditdialogue\n"
        "Multiplayer screen ok\n"
        "Profile could not be updated.\nTry again later.\n"
        "Multiplayer screen bywarconsole\n"
    );
    OA_CHECK(
        run.changes ==
        (std::vector<std::string>{
            "{[UserManager<S:EMAIL=check@alpha.example><S:PASSWORD=oak>"
            "<S:command=set_profile><U:user_id=1>]}",
            "{[UserManager<S:BIOBOX=Keeper of the gates><S:CONTACTINFO=find me in Athri Cay>"
            "<S:PAGEIGNORE=Yes><S:command=set_profile><U:user_id=1>]}"
        })
    );
}

/// Opens the registration, types a password and returns the last frame.
Run typed_password(const std::filesystem::path& folder, const char* text) {
    auto steps = entered();
    steps.push_back({"", [](WarRoomSession& session) { OA_CHECK(session.profiles().edit()); }});
    wait(steps, 4);
    steps.push_back({click(450, 300)});
    wait(steps, 4);
    steps.push_back({*text != '\0' ? letters(text) : std::string{}});
    wait(steps, 2);
    return play(folder, steps);
}

/// The password on the screen is as many marks as letters, and never the letters.
void check_password_hidden(const std::filesystem::path& folder) {
    const Run narrow = typed_password(folder, "iii");
    const Run wide = typed_password(folder, "mwm");
    const Run two = typed_password(folder, "mw");
    const Run none = typed_password(folder, "");
    OA_CHECK(narrow.picture == wide.picture);
    OA_CHECK(wide.picture != two.picture && two.picture != none.picture);
    // The address the server gave starts at its box's left before anything is typed.
    std::size_t bright = 0;
    for (std::size_t y = 252; y < 274; ++y)
        for (std::size_t x = 133; x < 293; ++x) {
            const std::size_t at = (y * kColumns + x) * 3;
            bright += std::ranges::all_of(none.picture.substr(at, 3), [](char level) {
                return static_cast<unsigned char>(level) > 200;
            });
        }
    OA_CHECK(bright > 50);
}

/// A house member asks for another affiliation, reads the question and stays.
void check_affiliation(const std::filesystem::path& folder) {
    auto steps = entered();
    steps.push_back({"", [](WarRoomSession& session) { OA_CHECK(session.profiles().edit()); }});
    wait(steps, 4);
    steps.push_back({click(375, 300)});
    wait(steps, 2);
    const Run asked = play(folder, steps);
    check_told(
        asked,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen byprofileeditdialogue\n"
        "Multiplayer screen okcancel\n"
        "You are currently a member of a house. You may not change your affiliation while you "
        "are a house member. To resign from your house press ok.\n"
    );
    OA_CHECK(asked.changes.empty());
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room's profiles");
    check_view(folder);
    check_edits(folder);
    check_password_hidden(folder);
    check_affiliation(folder);
    return oa::test::check_exit_status();
}
