// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The profile dialogues in the running game. The program starts Kingdoms
// without a window, enters the War Room over a recorded Rover session and
// opens a profile as the consoles do; mouse and keys do the rest. It checks
// the screens the game goes through, the changes the server receives, what the
// player reads, and the picture on the screen.

#include "war_room_run.hpp"

namespace {

/// Gives the War Room the recorded session to play, as the command line does.
void take_replay_option(const char* file) {
    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    const oa::app::OptionValues values{&file, nullptr, [](void* arguments) {
                                           return *static_cast<const char**>(arguments);
                                       }};
    uint32_t effects = 0;
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", values, effects));
}

const std::string kReplay = OA_PROFILES_REPLAY;
constexpr const char* kChange = "command=set_profile>";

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
    const Run run = play(folder, steps, kReplay, kChange);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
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
    const Run run = play(folder, steps, kReplay, kChange);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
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
        run.requests ==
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
    return play(folder, steps, kReplay, kChange);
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
    const Run asked = play(folder, steps, kReplay, kChange);
    check_told(
        asked,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen byprofileeditdialogue\n"
        "Multiplayer screen okcancel\n"
        "You are currently a member of a house. You may not change your affiliation while you "
        "are a house member. To resign from your house press ok.\n"
    );
    OA_CHECK(asked.requests.empty());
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
