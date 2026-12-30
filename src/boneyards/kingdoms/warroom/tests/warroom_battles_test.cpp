// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battles window and its dialogues in the running game. Mouse and keys
// host a battle, join a locked one and look at one in progress, over a
// recorded Rover session. It checks the screens the game goes through, the
// requests the server receives, what the player reads and the picture.

#include "war_room_run.hpp"

#include "oa/boneyards/rover_session.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"

#include <set>
#include <utility>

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

const std::string kReplay = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_battles.replay";
constexpr const char* kBattleRequest = "[GameManager<";

/// Rows of the battles window, in the order the recorded list gives them.
constexpr int kLockedRow = 2, kRunningRow = 5;

const std::string kEscape = key(27, 41);
const std::string kDown = key(0x40000051, 81);
const std::string kEnd = key(0x4000004d, 77);
const std::string kLeft = key(0x40000050, 80);
/// The window's button, and a dialogue's Okay.
const std::string kHost = click(510, 368);
const std::string kOkay = click(503, 376);

std::string row_click(int row) {
    return click(460, 141 + row * 17 + 8);
}

/// Clicks a row twice within one frame.
std::string open_row(int row) {
    return row_click(row) + "," + row_click(row);
}

void add(std::vector<Step>& steps, const std::string& events, std::size_t frames = 3) {
    steps.push_back({events});
    wait(steps, frames);
}

struct Box {
    int x{}, y{}, width{}, height{};
};

/// Finds a control among another's, at any depth.
const oa::formats::gui::Widget*
find(const oa::formats::gui::Widget& control, std::string_view name) {
    if (control.name.text == name)
        return &control;
    for (const auto& child : control.children)
        if (const auto* found = find(child, name))
            return found;
    return nullptr;
}

/// Returns a control's place when its installed panel stands in the middle of the screen.
Box place(const std::filesystem::path& folder, const std::string& screen, std::string_view name) {
    oa::AssetStore files(folder);
    files.discover(oa::kingdoms_discovery_plan());
    const auto data = files.read_if_present("guis/" + screen + ".gui");
    OA_CHECK(data.has_value());
    if (!data)
        return {};
    const auto panel = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(data->bytes.data()), data->bytes.size()}
    );
    OA_CHECK(panel.ok() && panel.value->roots.size() == 1);
    if (!panel.ok() || panel.value->roots.empty())
        return {};
    const auto& root = panel.value->roots.front();
    const auto* control = find(root, name);
    OA_CHECK(control != nullptr);
    if (!control)
        return {};
    return {
        control->x - root.x + (kColumns - root.width) / 2,
        control->y - root.y + (kRows - root.height) / 2,
        control->width,
        control->height
    };
}

/// Writes a recording whose login finds the named battles records.
std::string recording(const std::filesystem::path& file, const std::string& records) {
    std::ofstream(file) << "delay 1\nprogress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 7\n"
                           "dossier USER_STATUS int 1\ndossier LOGINNAME string oa_check\n"
                           "area 7 1 Halls of Darien\nroom 7 44 1 1 0 Great Hall\n"
                           "entered 7 44 0\n"
                           "answer enter_battles "
                           "{[Rover<S:command=battles_entered><U:area_id=2c><I:result=0>]}\n"
                        << records;
    return file.string();
}

/// Enters the War Room and opens the console's battles.
std::vector<Step> on_battles(const std::filesystem::path& folder) {
    const Box tab = place(folder, "bywarconsole", "Battles");
    auto steps = entered();
    add(steps, click(tab.x + tab.width / 2, tab.y + tab.height / 2));
    return steps;
}

Run battles(const std::filesystem::path& folder, const std::vector<Step>& steps) {
    return play(folder, steps, kReplay, kBattleRequest);
}

void check_requests(const Run& run, const std::vector<std::string>& expected) {
    OA_CHECK(run.requests == expected);
    if (run.requests != expected)
        for (const auto& sent : run.requests)
            std::fprintf(stderr, "  sent %s\n", sent.c_str());
}

const std::string kEntered = "{[GameManager<U:area_id=2c><S:command=enter_battles>]}";

/// A locked battle: its page, its password, and the service's refusal.
void check_join(const std::filesystem::path& folder) {
    auto steps = on_battles(folder);
    add(steps, row_click(kLockedRow), 40);
    add(steps, open_row(kLockedRow), 5);
    add(steps, kOkay);
    // Nothing is sent while the password is empty.
    add(steps, click(400, 291));
    add(steps, letters("joinpass"));
    add(steps, click(400, 291), 6);
    const Run run = battles(folder, steps);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bybattleformingdialogue\n"
        "Multiplayer screen oa_by_battle_password\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen ok\n"
        "Wrong password for game\n"
    );
    check_requests(
        run,
        {kEntered,
         "{[GameManager<U:area_id=2c><S:command=get_battle><S:game_id=0c0ffee0d15ea504>]}",
         "{[GameManager<U:area_id=2c><S:command=join_game><S:game_id=0c0ffee0d15ea504>"
         "<S:password=joinpass>]}"}
    );
}

/// Drops the link through the same two events the client publishes for an open connection.
void drop_link(WarRoomSession&) {
    auto& client = *oa::boneyards::rover_session();
    client.record.level = oa::boneyards::SessionLevel::disconnected;
    client.events.session_changed(client.events.user, &client.record);
    if (client.events.battle_active && client.events.battle_active(client.events.user)) {
        for (int i = 0; i < 3; ++i)
            client.events.battle_message(
                client.events.user, "Boneyards: WARNING! DISCONNECTED FROM THE BONEYARDS!"
            );
        return;
    }
    client.events.notice(client.events.user, "An unexpected network\ndisconnect has occurred.");
}

/// The box stays until acknowledged. The list that follows accepts another War Room visit.
void check_disconnect(
    const std::filesystem::path& folder, std::vector<Step> steps, const char* screen
) {
    steps.push_back({{}, drop_link});
    wait(steps, 5);
    add(steps, kEnter);
    add(steps, click(450, 43));
    const auto run = battles(folder, steps);
    const auto before = run.output.find(std::string("Multiplayer screen ") + screen);
    const auto box = run.output.find(
        "Multiplayer screen ok\nAn unexpected network\ndisconnect has occurred.", before
    );
    const auto list = run.output.find("Multiplayer screen selectgame", box);
    const auto again = run.output.find("Multiplayer screen byupdateconsole", list);
    OA_CHECK(before < box && box < list && list < again && again != std::string::npos);
    if (again == std::string::npos)
        std::fprintf(stderr, "%s\n", run.output.c_str());
}

/// A second visit with the service still holding the login warns once, then shows the map.
void check_return(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("oa-crusades-return");
    const auto file = recording(
        home / "return.replay",
        "answer enter_metagame {[Rover<S:command=metagame_enter_conf><I:result=0>]}\n"
        "answer leave_metagame {[Rover<S:command=metagame_leave_conf><I:result=0>]}\n"
        "answer enter_metagame {[Rover<S:command=metagame_enter_conf><I:result=2>]}\n"
    );
    auto steps = entered();
    add(steps, click(141, 432), 8);
    const auto leave = place(folder, "bymetaconsole", "WarRoom");
    add(steps, click(leave.x + leave.width / 2, leave.y + leave.height / 2));
    const auto ok = place(folder, "bymetaleave", "Ok");
    add(steps, click(ok.x + ok.width / 2, ok.y + ok.height / 2), 8);
    add(steps, click(141, 432), 8);
    add(steps, kEnter);
    check_told(
        play(folder, steps, file, "command=enter_metagame"),
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bymetaconsole\n"
        "Multiplayer screen bymetaleave\n"
        "Multiplayer screen bymetaconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bymetaconsole\n"
        "Multiplayer screen ok\n"
        "Warning: While attempting to login to metagame, you were already logged in\n"
        "Multiplayer screen bymetaconsole\n"
    );
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
}

/// The choices the player makes are the ones the service gets.
void check_host(const std::filesystem::path& folder) {
    auto steps = on_battles(folder);
    add(steps, kHost);
    add(steps, letters("dawn"));
    add(steps, kTab);
    add(steps, letters("oak"));
    // Winner Takes All, for which two players are too few.
    add(steps, click(170, 257 + 2 * 17 + 8));
    add(steps, click(365, 233));
    add(steps, click(448, 233));
    add(steps, click(365, 180));
    add(steps, click(365, 281));
    add(steps, kOkay, 6);
    const Run chosen = battles(folder, steps);
    // The service's answer launches the battle, whose room is hosted at the
    // answer's address. The room is shown at once, with its host alone in it.
    const std::string told = "Multiplayer screen byupdateconsole\n"
                             "Multiplayer screen byloginconsole\n"
                             "Multiplayer screen bywarconsole\n"
                             "Multiplayer screen bybattlehostdialogue\n"
                             "Multiplayer screen bywarconsole\n"
                             "Kingdoms war room launch: host session 0c0ffee0d15ea510 address "
                             "127.0.0.1 plain\n"
                             "Kingdoms war room launch: unit limit absent creator mission\n"
                             "Kingdoms host listening\n"
                             "Kingdoms war room launch: the battle room is hosted\n"
                             "Multiplayer screen bybattlemenumulti\n"
                             "OA screen bybattlemenumulti\n"
                             "Kingdoms war room launch: cancelled with the War Room\n";
    check_told(chosen, told);
    check_requests(
        chosen,
        {kEntered,
         "{[GameManager<I:5th_race=1><U:area_id=2c><S:command=host_game><S:name=dawn>"
         "<I:on_death=2><S:password=oak><I:players=4><I:skill=2><I:type=2>]}"}
    );

    // The first choices, without Creon and without a password. Neither Okay
    // nor Enter does anything before the battle has a name.
    steps = on_battles(folder);
    add(steps, kHost);
    add(steps, kOkay);
    add(steps, kEnter);
    add(steps, click(366, 328));
    add(steps, letters("dusk"));
    add(steps, kEnter, 6);
    const Run plain = battles(folder, steps);
    check_told(plain, told);
    check_requests(
        plain,
        {kEntered,
         "{[GameManager<U:area_id=2c><S:command=host_game><S:name=dusk>"
         "<I:on_death=1><I:players=2><I:skill=1><I:type=0>]}"}
    );

    // A dropped service leaves the battle room itself open until Previous.
    steps.push_back({{}, drop_link});
    wait(steps, 6);
    add(steps, click(79, 432), 70);
    add(steps, click(142, 376));
    const Run lost = battles(folder, steps);
    const std::string warning =
        "Kingdoms war room chat Boneyards: WARNING! DISCONNECTED FROM THE BONEYARDS!\n";
    const auto room = lost.output.find("Multiplayer screen bybattlemenumulti");
    const auto warnings = lost.output.find(warning + warning + warning, room);
    const auto left_room = lost.output.find("left the battle room", room);
    const auto login = lost.output.find("Multiplayer screen byloginconsole", left_room);
    const auto list = lost.output.find("Multiplayer screen selectgame", login);
    OA_CHECK(room < warnings && warnings < left_room && left_room < login && login < list);
    if (warnings != std::string::npos)
        OA_CHECK(lost.output.find(warning, warnings + 3 * warning.size()) == std::string::npos);
    OA_CHECK(list != std::string::npos);
    if (list == std::string::npos || warnings == std::string::npos)
        std::fprintf(stderr, "%s\n", lost.output.c_str());

    // Cancel and Escape send nothing, and leave the console as it was.
    steps = on_battles(folder);
    add(steps, kHost);
    add(steps, letters("dusk"));
    add(steps, click(142, 376));
    add(steps, kHost);
    add(steps, kEscape);
    const Run left = battles(folder, steps);
    check_told(
        left,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bybattlehostdialogue\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bybattlehostdialogue\n"
        "Multiplayer screen bywarconsole\n"
    );
    check_requests(left, {kEntered});
}

using Pixel = std::pair<int, int>;

/// Returns the pixels inside a box that two pictures differ in, from the
/// first column and row with one.
std::set<Pixel> shape(const Run& a, const Run& b, const Box& box) {
    std::set<Pixel> pixels;
    int left = kColumns, top = kRows;
    for (int y = box.y; y < box.y + box.height; ++y)
        for (int x = box.x; x < box.x + box.width; ++x) {
            const auto at = static_cast<std::size_t>(y * kColumns + x) * 3;
            if (a.picture.compare(at, 3, b.picture, at, 3) == 0)
                continue;
            pixels.emplace(x, y);
            left = std::min(left, x);
            top = std::min(top, y);
        }
    std::set<Pixel> moved;
    for (const auto& [x, y] : pixels)
        moved.emplace(x - left, y - top);
    return moved;
}

/// The lamp joins and leaves the gathering. Its first line stands at the foot of the list.
void check_public_chat(const std::filesystem::path& folder) {
    auto steps = on_battles(folder);
    steps.push_back({"", [](WarRoomSession& session) {
                         bool marked = false;
                         for (const auto& list : session.console().lists())
                             if (list.control == "ChatResults")
                                 for (const auto& row : list.rows)
                                     marked |= row.text == "Kirenna: hello";
                         OA_CHECK(marked);
                     }});
    add(steps, kHost);
    add(steps, letters("dawn"));
    add(steps, kOkay, 10);
    const auto lamp = click(366, 376);
    const auto away = R"({"kind":"pointer_move","x":300,"y":408})";
    add(steps, away);
    const Run alone = battles(folder, steps);
    OA_CHECK(alone.output.find("Multiplayer screen bybattlemenumulti") != std::string::npos);
    const auto hosted = steps;
    add(steps, lamp, 8);
    add(steps, lamp); // The first hint takes this press and keeps the gathering on.
    add(steps, away);
    const Run together = battles(folder, steps);
    constexpr Box people{408, 273, 145, 114}, first{67, 345, 220, 17}, above{67, 190, 220, 155};
    OA_CHECK(!shape(alone, together, {360, 370, 12, 12}).empty());
    OA_CHECK(!shape(alone, together, people).empty());
    OA_CHECK(!shape(alone, together, first).empty());
    OA_CHECK(shape(alone, together, above).empty());
    const auto joined = steps;
    add(steps, letters("hello"));
    add(steps, kEnter, 5);
    add(steps, lamp, 5);
    add(steps, away);
    add(steps, letters("private"));
    add(steps, kEnter);
    using Request = oa::boneyards::ReplayRequest;
    std::vector<Request> requests;
    steps.push_back({"", [&](WarRoomSession&) {
                         oa::boneyards::ReplaySent sent{};
                         for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &sent); ++i) {
                             if (sent.request == Request::say)
                                 OA_CHECK(std::string_view(sent.text) == "<Eg91>hello");
                             else if (
                                 sent.request != Request::enter_room &&
                                 sent.request != Request::leave_room
                             )
                                 continue;
                             OA_CHECK(sent.area_id == 7 && sent.room_id == 44);
                             requests.push_back(sent.request);
                         }
                     }});
    const Run left = battles(folder, steps);
    const std::vector<Request> expected{
        Request::enter_room,
        Request::leave_room,
        Request::enter_room,
        Request::say,
        Request::leave_room
    };
    OA_CHECK(requests == expected);
    OA_CHECK(shape(alone, left, {360, 370, 12, 12}).empty());
    OA_CHECK(shape(alone, left, people).empty());
    OA_CHECK(!shape(alone, left, {67, 311, 220, 17}).empty());
    OA_CHECK(shape(alone, left, {67, 190, 220, 121}).empty());

    // Only the ordinary greeting reaches the room from the hall. Read the
    // feed after each pump, before the room takes the lines for its list.
    steps = hosted;
    std::vector<std::string> heard;
    const auto listen = [&](WarRoomSession& session) {
        for (const auto& line : session.dialogue().take_gathering_chat())
            heard.push_back(line.text);
    };
    steps.push_back({lamp});
    for (int i = 0; i < 8; ++i)
        steps.push_back({"", listen});
    battles(folder, steps);
    OA_CHECK(heard == std::vector<std::string>{"Kirenna: Welcome, traveller."});

    // The room's Enter key must consume even an unsuccessful directed command.
    const auto send = [&](const std::string& line) {
        add(steps, R"({"kind":"text","text":")" + line + R"("},)" + kEnter);
    };
    steps = joined;
    send("+whisper Kirenna secret");
    send("+w Kirenna second");
    send("+page Mor meet here");
    send("+p Vex wait");
    // The leading plus is outside the 126 bytes available before the hash.
    const std::string full_page = std::string(116, 'x') + "z";
    send("+page Mor " + full_page + "#");
    send("+w nobody missing");
    std::vector<std::string> messages;
    const auto collect = [&](WarRoomSession&) {
        oa::boneyards::ReplaySent sent{};
        for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &sent); ++i) {
            if (sent.request == Request::say) {
                OA_CHECK(sent.area_id == 7 && sent.room_id == 44);
                messages.push_back(std::to_string(sent.target_user_id) + " " + sent.text);
            } else if (sent.request == Request::page)
                messages.push_back(std::string("page ") + sent.name + " " + sent.text);
        }
    };
    steps.push_back({"", collect});
    const Run directed = battles(folder, steps);
    const std::vector<std::string> wanted{
        "7 <Eg95> secret",
        "7 <Eg95> second",
        "page Mor meet here",
        "page Vex wait",
        "page Mor " + full_page
    };
    OA_CHECK(messages == wanted);
    OA_CHECK(directed.output.find("Kingdoms war room chat ") == std::string::npos);
    // The greeting, two whisper echoes and the missing user's notice.
    OA_CHECK(!shape(alone, directed, {67, 294, 220, 17}).empty());

    // The battle room accepts a longer whisper verb and a page with just a recipient.
    steps = joined;
    messages.clear();
    send("+whispers Kirenna secret");
    send("+page Mor");
    steps.push_back({"", collect});
    const Run private_lines = battles(folder, steps);
    OA_CHECK(messages.size() == 2);
    OA_CHECK(std::ranges::count(messages, "7 <Eg95> secret") == 1);
    OA_CHECK(std::ranges::count(messages, "page Mor ") == 1);
    OA_CHECK(private_lines.output.find("Kingdoms war room chat ") == std::string::npos);

    // A hash ends a page even inside the recipient's name.
    steps = joined;
    heard.clear();
    messages.clear();
    send("+page #");
    steps.push_back({"", [&](WarRoomSession& session) {
                         collect(session);
                         OA_CHECK(messages.empty());
                         messages.clear();
                         // Read the same notice before the room takes it for display.
                         OA_CHECK(session.dialogue().battle_command("+page #"));
                         listen(session);
                     }});
    send("+page Mor#note");
    steps.push_back({"", collect});
    const Run pages = battles(folder, steps);
    OA_CHECK(heard == std::vector<std::string>{"Usage:\n\n+page username msg ..."});
    OA_CHECK(messages == std::vector<std::string>{"page Mor "});
    OA_CHECK(pages.output.find("Kingdoms war room chat ") == std::string::npos);
    // The usage notice includes a blank line between its heading and the syntax.
    OA_CHECK(!shape(alone, pages, above).empty());

    // With the lamp off, read the local answers before the room takes them.
    steps = hosted;
    heard.clear();
    messages.clear();
    send("+whispers Kirenna secret");
    steps.push_back({"", [&](WarRoomSession& session) {
                         OA_CHECK(session.dialogue().battle_command("+WhIsPeRs Kirenna secret"));
                         OA_CHECK(session.dialogue().battle_command("+page"));
                         listen(session);
                         collect(session);
                     }});
    const Run disabled = battles(folder, steps);
    const std::vector<std::string> notices{
        "<Whisper disabled while not in gathering. Click the button at the end of the chat line "
        "to re-enter the gathering>",
        "Usage:\n\n+page username msg ..."
    };
    OA_CHECK(heard == notices);
    OA_CHECK(messages.empty());
    OA_CHECK(disabled.output.find("Kingdoms war room chat ") == std::string::npos);

    // The replay normally accepts every visit. Refuse just the second,
    // leaving its late member and chat reports in flight.
    steps = hosted;
    decltype(oa::boneyards::rover_session()->events.room_entered) entered_room{};
    steps.push_back({lamp, [&](WarRoomSession&) {
                         auto& events = oa::boneyards::rover_session()->events;
                         entered_room = events.room_entered;
                         events.room_entered = [](void* user, int32_t) {
                             static_cast<WarRoomSession*>(user)->console().room_entered(1);
                         };
                     }});
    heard.clear();
    for (int i = 0; i < 8; ++i)
        steps.push_back({"", listen});
    add(steps, lamp); // Dismiss the hint even when re-entry failed.
    steps.push_back({away, [&](WarRoomSession& session) {
                         oa::boneyards::rover_session()->events.room_entered = entered_room;
                         OA_CHECK(session.console().area() == 0);
                     }});
    const Run refused = battles(folder, steps);
    OA_CHECK(
        heard ==
        std::vector<std::string>{"<Couldn't re-enter gathering. Chat temporarily disabled>"}
    );
    OA_CHECK(shape(alone, refused, people).empty());
    messages.clear();
    send("room only");
    send("+whisper Kirenna unavailable");
    add(steps, lamp);
    add(steps, lamp, 8);
    add(steps, away);
    send("back");
    steps.push_back({"", collect});
    const Run retried = battles(folder, steps);
    OA_CHECK(messages == std::vector<std::string>{"0 <Eg91>back"});
    OA_CHECK(retried.output.find("unavailable") == std::string::npos);
    OA_CHECK(shape(together, retried, people).empty());
}

/// The password dialogue draws as many asterisks as letters typed: the marks
/// the battle in progress draws for a player with that name.
void check_asterisks(const std::filesystem::path& folder) {
    const std::string away = "{\"kind\":\"pointer_move\",\"x\":5,\"y\":5}";
    const auto password = [&](const char* text) {
        auto steps = on_battles(folder);
        add(steps, open_row(kLockedRow), 45);
        add(steps, kOkay);
        if (*text != '\0')
            add(steps, letters(text));
        // The caret stands at the same place whatever was typed.
        for (std::size_t i = 0; i < std::string_view(text).size(); ++i)
            add(steps, kLeft, 0);
        wait(steps, 2);
        add(steps, away, 1);
        return battles(folder, steps);
    };
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room-marks");
    const auto player = [&](const std::string& name) {
        const std::string replay = recording(
            home / "marks.replay",
            "then {[Rover<S:command=battle_info><U:area_id=2c><S:game_id=B-1><S:name=Night>"
            "<I:type=0><I:players=2>]}\n"
            "answer get_battle {[Rover<S:command=battle_intel><U:area_id=2c><S:game_id=B-1>"
            "<U:user_id=47><S:username=Vex><I:password=0><I:result=0>]}\n"
            "then {[Rover<S:command=battle_report><U:area_id=2c><S:game_id=B-1><U:user_id=47>"
            "<S:username=" +
                name + "><I:kills=1><I:losses=1><S:message=>]}\n"
        );
        auto steps = on_battles(folder);
        add(steps, open_row(0), 8);
        add(steps, away, 1);
        return play(folder, steps, replay, kBattleRequest);
    };
    const Run narrow = password("iii");
    const auto entry = place(folder, "entergamepassword", "Password");
    OA_CHECK(shape(narrow, password("mwm"), entry).empty());
    const auto typed = shape(narrow, password(""), entry);
    OA_CHECK(!typed.empty());
    // The caret stands before the first mark and covers none of it.
    const auto marks = shape(
        player("***"), player(""), place(folder, "bybattleinprogressdialogue", "PlayerName1")
    );
    OA_CHECK(typed == marks);
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
}

/// A battle in progress: each player's rank is asked for and drawn.
void check_progress(const std::filesystem::path& folder) {
    struct Rank {
        std::string control{};
        std::vector<uint16_t> samples{};
    };

    std::vector<Rank> ranks;
    auto steps = on_battles(folder);
    // The recording gives the locked battle's settings first.
    add(steps, open_row(kLockedRow), 45);
    add(steps, kEscape);
    add(steps, open_row(kRunningRow), 10);
    steps.push_back({"{\"kind\":\"pointer_move\",\"x\":5,\"y\":5}"});
    wait(steps, 2);
    steps.push_back({"", [&](WarRoomSession& session) {
                         for (const auto& picture : session.dialogue().pictures())
                             ranks.push_back(
                                 {std::string(picture.control),
                                  {picture.samples.begin(), picture.samples.end()}}
                             );
                     }});
    const Run run = battles(folder, steps);
    check_told(
        run,
        "Multiplayer screen byupdateconsole\n"
        "Multiplayer screen byloginconsole\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bybattleformingdialogue\n"
        "Multiplayer screen bywarconsole\n"
        "Multiplayer screen bybattleinprogressdialogue\n"
    );
    OA_CHECK(ranks.size() == 2);
    if (ranks.size() != 2)
        return;
    OA_CHECK(ranks[0].control == "Playercolor1" && ranks[1].control == "Playercolor2");
    OA_CHECK(ranks[0].samples != ranks[1].samples);
    for (std::size_t player = 0; player < ranks.size(); ++player) {
        std::size_t shown = 0, wrong = 0;
        const auto& samples = ranks[player].samples;
        const Box box = place(folder, "bybattleinprogressdialogue", ranks[player].control);
        OA_CHECK(samples.size() == static_cast<std::size_t>(box.width) * box.height);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            if (samples[i] == 0x7c1f)
                continue;
            const int pixel = static_cast<int>(i);
            const int row = box.y + pixel / box.width, column = box.x + pixel % box.width;
            const auto at = static_cast<std::size_t>(row * kColumns + column) * 3;
            const auto level = [&](std::size_t channel) {
                return static_cast<unsigned char>(run.picture[at + channel]) >> 3;
            };
            ++shown;
            wrong += level(0) != (samples[i] >> 10 & 31) || level(1) != (samples[i] >> 5 & 31) ||
                     level(2) != (samples[i] & 31);
        }
        OA_CHECK(shown > 20 && wrong == 0);
    }
    // Okay closes it, and nothing is sent.
    add(steps, kOkay);
    steps.push_back({"", [](WarRoomSession& session) {
                         bool reported = false;
                         for (const auto& list : session.dialogue().lists())
                             if (list.control == "ChatResults")
                                 for (const auto& row : list.rows)
                                     reported |= row.text == "<Game: Fog on the northern ridge>";
                         OA_CHECK(reported);
                     }});
    const Run closed = battles(folder, steps);
    OA_CHECK(closed.requests == run.requests);
    const auto last = closed.output.rfind("Multiplayer screen ");
    OA_CHECK(closed.output.substr(last).starts_with("Multiplayer screen bywarconsole\n"));
}

/// More battles than rows: the keys, the slider and a double click reach them all.
void check_long_list(const std::filesystem::path& folder) {
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-war-room-battles");
    constexpr int count = 30;
    // The latest reported stands first.
    std::string records;
    for (int i = count - 1; i >= 0; --i)
        records += "then {[Rover<S:command=battle_info><U:area_id=2c><S:game_id=B-" +
                   std::to_string(i) + "><S:name=Battle " + std::to_string(i) +
                   "><I:type=0><I:forming=1>]}\n";
    const std::string path = recording(home / "long.replay", records);
    const auto run = [&](const std::vector<Step>& steps) {
        return play(folder, steps, path, "command=get_battle>");
    };
    const auto wanted = [](int battle) {
        return std::vector<std::string>{
            "{[GameManager<U:area_id=2c><S:command=get_battle><S:game_id=B-" +
            std::to_string(battle) + ">]}"
        };
    };
    // The keys go to the list once a row has been clicked.
    const auto start = [&] {
        auto steps = on_battles(folder);
        wait(steps, 40);
        add(steps, row_click(0), 30);
        return steps;
    };
    // The window has twelve whole rows.
    auto steps = start();
    add(steps, kEnd);
    add(steps, open_row(11));
    check_requests(run(steps), wanted(count - 1));

    steps = start();
    for (int i = 0; i < 12; ++i)
        add(steps, kDown, 0);
    add(steps, open_row(0));
    check_requests(run(steps), wanted(1));

    // The slider's lower button, two steps.
    steps = start();
    add(steps, click(583, 340), 1);
    add(steps, click(583, 340), 1);
    add(steps, open_row(0));
    check_requests(run(steps), wanted(2));

    // Clicks on two rows are not a second click on either.
    steps = start();
    add(steps, row_click(3) + "," + row_click(4));
    check_requests(run(steps), {});
    std::error_code ignored;
    std::filesystem::remove_all(home, ignored);
}

} // namespace

/// Plays the part named, or every part: each takes the game's whole start
/// several times over, so the suite runs them side by side.
int main(int argc, char** argv) {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room's battles");
    const std::string_view part = argc > 1 ? argv[1] : "";
    OA_CHECK(part.empty() || part == "requests" || part == "marks" || part == "lists");
    if (part.empty() || part == "requests") {
        check_return(folder);
        auto steps = entered();
        check_disconnect(folder, steps, "bywarconsole");
        add(steps, click(141, 432), 8);
        check_disconnect(folder, steps, "bymetaconsole");
        check_join(folder);
        check_host(folder);
        check_public_chat(folder);
    }
    if (part.empty() || part == "marks")
        check_asterisks(folder);
    if (part.empty() || part == "lists") {
        check_progress(folder);
        check_long_list(folder);
    }
    return oa::test::check_exit_status();
}
