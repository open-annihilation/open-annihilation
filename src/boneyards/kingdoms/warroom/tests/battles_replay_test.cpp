// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms War Room battles over Rover replays: the battles window the
// session opens, the dialogues a battle's news opens, swaps and closes, what
// they show, the host and join requests as the service receives them, and
// their end with the session.

#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/rover/profile.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards;
using namespace oa::boneyards::kingdoms_ui_screens_by_battles;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/boneyards/kingdoms/warroom/tests/cases/battles_replay_test.txt"
};

enum BattleNewsBuffer : int8_t {
    battle_news_console,
    battle_news_list,
    battle_news_row,
    battle_news_words,
    battle_news_session,
    battle_news_forming_panel,
    battle_news_progress_panel,
    battle_news_made
};

struct BattleNewsCase {
    const char* name{};
    int32_t event{};
    oa::test::Ref id{};
    oa::test::Ref name_text{};
    int32_t type{};
    int32_t forming{};
    uint32_t bag{};
    oa::test::Ref console_forming_panel{};
    oa::test::Ref console_progress_panel{};
    oa::test::Ref console_list{};
    int32_t row_forming{};
    uint32_t session_lobby{};
    oa::test::Ref open_console{};
    oa::test::Ref open_session{};
    /// Index into battle_news_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_news_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleNewsCalled : uint8_t {
    battle_news_calls_find_row,
    battle_news_calls_allocate,
    battle_news_calls_make_row,
    battle_news_calls_read_number,
    battle_news_calls_read_text,
    battle_news_calls_set_forming,
    battle_news_calls_tidy_text,
    battle_news_calls_room_text,
    battle_news_calls_redraw,
    battle_news_calls_make_forming_panel,
    battle_news_calls_make_progress_panel,
    battle_news_calls_remove_row,
    battle_news_calls_release,
    battle_news_calls_show_message
};

using BattleNewsCall = oa::test::Call<BattleNewsCalled, 6>;

inline const auto& battle_news_cases = reference_file.cases<BattleNewsCase, 19>("battle_news");
inline const auto& battle_news_changes = reference_file.changes<271>("battle_news");
inline const auto& battle_news_calls =
    reference_file.calls<BattleNewsCalled, 6, 145>("battle_news");

constexpr const char* kBattlesReplay = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_battles.replay";

void pump(WarRoomSession& session, int frames) {
    for (int frame = 0; frame < frames; ++frame)
        session.pump(0);
}

/// Asks for the login the player makes on the login console.
void log_in(WarRoomSession& session) {
    OA_CHECK(session.login({"oa_check", "", false, nullptr}) == ServiceResult::pending);
}

/// The battle requests the replay received, as the service gets them.
std::vector<std::string> battle_requests() {
    std::vector<std::string> texts;
    ReplaySent sent{};
    for (std::size_t i = 0; rover_replay_sent(i, &sent); ++i)
        if (sent.request == ReplayRequest::record &&
            std::string_view(sent.text).find("GameManager") != std::string_view::npos)
            texts.emplace_back(sent.text);
    return texts;
}

std::string last_request() {
    const std::vector<std::string> texts = battle_requests();
    return texts.empty() ? std::string() : texts.back();
}

/// Checks a request's text, and shows it when it differs.
void check_request(const std::string& expected) {
    const std::string sent = last_request();
    OA_CHECK(sent == expected);
    if (sent != expected)
        std::fprintf(stderr, "  sent %s\n", sent.c_str());
}

namespace shown = oa::kingdoms::ui::screens_multiplayer;
using oa::formats::gui::Widget;

/// Returns a panel with one control of each name, its caption on the first face.
Widget panel_with(const std::vector<std::string>& names) {
    Widget panel;
    for (const std::string& name : names) {
        auto& control = panel.children.emplace_back();
        control.kind = oa::formats::gui::Kind::static_widget;
        control.name.text = name;
    }
    return panel;
}

std::string caption(const Widget& panel, std::string_view name) {
    for (const Widget& control : panel.children)
        if (control.name.text == name && !control.texts.empty())
            return control.texts.front().text.text;
    return {};
}

/// The battles window's rows, as the multiplayer screens get them.
std::vector<shown::DialogueRow> window_rows(const shown::WarRoomDialogue& dialogue) {
    for (const shown::DialogueList& list : dialogue.lists())
        if (list.control == "BattleList")
            return {list.rows.begin(), list.rows.end()};
    return {};
}

/// Turns the console to the battles and shows what they have now.
void show_battles(shown::WarRoomDialogue& dialogue, const oa::AssetStore& files) {
    Widget panel;
    dialogue.press(panel, "Battles");
    static_cast<void>(dialogue.refresh(panel, files));
    OA_CHECK(dialogue.window().file == "bywarbattleswindow");
}

/// Opens the battle of a row, as a second click on it does.
void open_row(shown::WarRoomDialogue& dialogue, int32_t row) {
    Widget panel;
    dialogue.press_row(panel, "BattleList", {.row = row});
    dialogue.press_row(panel, "BattleList", {.row = row, .twice = true});
}

/// Types the password of the forming battle that is showing, and joins it.
void join(shown::WarRoomDialogue& dialogue, const char* password) {
    Widget panel = panel_with({"Password"});
    dialogue.press(panel, "Okay");
    OA_CHECK(dialogue.screen() == "oa_by_battle_password");
    panel.children.front().edit_text.text = password;
    dialogue.press(panel, "Ok");
}

/// One session over the checked-in replay, from the login to the list's end.
void check_session(const std::filesystem::path& folder) {
    const oa::AssetStore files(folder);
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = kBattlesReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    shown::WarRoomDialogue& dialogue = session.dialogue();
    // The update console shows until the login's dossier has come.
    OA_CHECK(dialogue.screen() == "byupdateconsole");
    log_in(session);
    pump(session, 16);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);

    // The battles asked for are those of the gathering the player has entered.
    check_request("{[GameManager<U:area_id=2c><S:command=enter_battles>]}");
    OA_CHECK(dialogue.screen() == "bywarconsole");
    show_battles(dialogue, files);
    const shown::DialogueIcon forming{"BYMetaGameForming.Gaf", "BYMetaGameForming", 0};
    shown::DialogueIcon running = forming;
    running.frame = 3;
    const auto named = [](const char* name, const shown::DialogueIcon& icon) {
        return shown::DialogueRow{
            .text = name, .before = icon, .words_from = 31, .picture_from = 4
        };
    };
    const std::vector<shown::DialogueRow> expected = {
        named("Pistols At Dawn", forming),
        named("Last One Standing", forming),
        named("Dawn Clash", forming),
        named("Unit Trial", forming),
        named("Balance Trial", forming),
        named("Night War", running),
    };
    OA_CHECK(window_rows(dialogue) == expected);

    // The locked battle's intel makes its dialogue ask for the password.
    open_row(dialogue, 2);
    OA_CHECK(dialogue.screen() == "bybattleformingdialogue");
    pump(session, 6);
    check_request(
        "{[GameManager<U:area_id=2c><S:command=get_battle><S:game_id=0c0ffee0d15ea504>]}"
    );
    Widget panel = panel_with({"GameName"});
    dialogue.opened(panel, files);
    OA_CHECK(caption(panel, "GameName") == "Dawn Clash");
    dialogue.press(panel, "Okay");
    OA_CHECK(dialogue.screen() == "oa_by_battle_password");
    OA_CHECK(dialogue.holds("bybattleformingdialogue") && dialogue.masked("Password"));
    dialogue.dismiss();
    dialogue.press(panel, "Cancel");
    OA_CHECK(dialogue.screen() == "bywarconsole");
    OA_CHECK(!dialogue.holds("bybattleformingdialogue"));

    // The battle in progress, with each player's line.
    open_row(dialogue, 5);
    OA_CHECK(dialogue.screen() == "bybattleinprogressdialogue");
    pump(session, 8);
    panel = panel_with(
        {"GameName",
         "TimeElapsed",
         "PlayerName1",
         "Kills1",
         "Losses1",
         "PlayerName2",
         "Kills2",
         "Losses2",
         "PlayerName3",
         "Playercolor1",
         "Playercolor2"}
    );
    for (Widget& control : panel.children)
        control.width = control.height = 2;
    dialogue.opened(panel, files);
    OA_CHECK(caption(panel, "GameName") == "Night War");
    OA_CHECK(caption(panel, "TimeElapsed") == "45 Minutes");
    OA_CHECK(caption(panel, "PlayerName1") == "Vex" && caption(panel, "PlayerName2") == "Mor");
    OA_CHECK(caption(panel, "Kills1") == "12" && caption(panel, "Losses1") == "3");
    OA_CHECK(caption(panel, "Kills2") == "3" && caption(panel, "Losses2") == "12");
    OA_CHECK(caption(panel, "PlayerName3").empty());
    // Ranks are asked for one at a time.
    OA_CHECK(dialogue.pictures().empty());
    for (std::size_t rank = 1; rank <= 2; ++rank) {
        pump(session, 8);
        OA_CHECK(dialogue.refresh(panel, files));
        OA_CHECK(dialogue.pictures().size() == rank);
    }
    OA_CHECK(std::string(rank_pictures(false).name) == "BYPlayerRankIcons");

    // Everything closes with the session.
    session.leave();
    OA_CHECK(dialogue.screen().empty() && dialogue.lists().empty());
    pump(session, 4);
    session.shutdown();
}

/// A login that names no area lists the battles of a gathering of the first area.
void check_first_area(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "login.replay";
    std::ofstream(path, std::ios::binary) << "progress 4 0 0 0\nprogress 7 0 0 0\n"
                                             "progress 8 0 1 0\ndossier USER_STATUS int 1\n"
                                             "dossier LOGINNAME string oa_check\n"
                                             "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\n"
                                             "entered 1 11 0\n";
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = path.string();
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    log_in(session);
    pump(session, 16);
    check_request("{[GameManager<U:area_id=b><S:command=enter_battles>]}");
    session.shutdown();
}

/// The shared service over a replay, without a login: host and join
/// requests as sent, and the launch replies they bring.
void check_requests(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "requests.replay";
    std::ofstream(path, std::ios::binary)
        << "answer enter_battles {[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n"
           "then {[Rover<S:command=battle_info><U:area_id=7><S:game_id=B-2><S:name=Dawn Clash>"
           "<I:type=4><I:forming=1><I:players=3>]}\n"
           "answer join_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-2>"
           "<S:address=127.0.0.1><S:password=open sesame><S:session=B-2><I:result=5>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-9>"
           "<S:address=127.0.0.1><S:password=s3same><S:session=B-9><I:creator=1><I:result=0>"
           "<S:mission=Dawn><I:5th_race=1>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=8><S:game_id=>"
           "<S:address=><S:password=><I:result=6>]}\n"
           "then {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-8>"
           "<S:address=><S:password=><I:result=0>]}\n"
           "then {[Rover<S:command=launch_game><U:area_id=7><S:game_id=>"
           "<S:address=><S:password=><I:result=1>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-10>"
           "<S:address=127.0.0.1><S:session=B-10><I:creator=1><I:result=0>]}\n";
    char error[0x200] = {};
    const bool installed = rover_replay_install(path.string().c_str(), error, sizeof error);
    OA_CHECK(installed);
    if (!installed)
        std::fprintf(stderr, "  %s\n", error);

    *rover_session() = RoverSession{};
    BoneyardsService service = rover_session_service(oa::rover::kingdoms_profile());
    screens::BattleList battles{};

    struct Requests {
        screens::BattleList* battles{};
        int32_t launch_result{-1};
    } requests{&battles, -1};

    int32_t& launch_result = requests.launch_result;
    ServiceEvents events{};
    events.user = &requests;
    events.battles_done = [](void* user, bool) {
        screens::battle_list_on_done(static_cast<Requests*>(user)->battles);
    };
    events.battle_listed = [](void* user, const BattleListing* battle) {
        auto* self = static_cast<Requests*>(user);
        screens::battle_list_on_battle_listed(self->battles, self->battles->area_id, battle);
    };
    events.battle_intel = [](void* user, const BattleIntel* intel) {
        screens::battle_list_on_battle_intel(static_cast<Requests*>(user)->battles, intel);
    };
    events.battle_report = [](void* user, const BattleReport* report) {
        screens::battle_list_on_battle_report(static_cast<Requests*>(user)->battles, report);
    };
    events.launch = [](void* user, const LaunchReport* launch) {
        static_cast<Requests*>(user)->launch_result = launch->result;
    };
    service.set_events(service.user, &events);
    OA_CHECK(service.activate(service.user) == ActivationResult::ok);

    screens::battle_list_init(&battles, &service, {}, battle_list_rules());
    screens::battle_list_open(&battles, 7);
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    screens::battle_list_rebuild_rows(&battles);
    OA_CHECK(battles.row_count == 1);

    // Joining the locked battle is refused, with the shared refusal text.
    OA_CHECK(service.join_game(service.user, 7, "B-2", "open sesame") == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<U:area_id=7><S:command=join_game><S:game_id=B-2>"
        "<S:password=open sesame>]}"
    );
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    OA_CHECK(launch_result == 5);
    OA_CHECK(std::string(launch_refusal_text(launch_result, false)) == "Wrong password for game");

    // Hosting carries every field, the fifth race included.
    HostGameRequest host{};
    host.area_id = 7;
    host.game_mode = 2;
    host.name = "Last Stand";
    host.password = "s3same";
    host.skill = 2;
    host.players = 2;
    host.commander_death = 2;
    host.fifth_race = true;
    OA_CHECK(service.host_game(service.user, &host) == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<I:5th_race=1><U:area_id=7><S:command=host_game><S:name=Last Stand>"
        "<I:on_death=2><S:password=s3same><I:players=4><I:skill=2><I:type=2>]}"
    );
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);
    OA_CHECK(launch_result == 0);

    // A battle of the Crusades names its type and its players alone.
    HostGameRequest crusade{};
    crusade.area_id = 7;
    crusade.game_mode = 5;
    crusade.name = "Night War";
    crusade.skill = 2;
    crusade.players = 2;
    crusade.commander_death = 2;
    crusade.players_only = true;
    OA_CHECK(service.host_game(service.user, &crusade) == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<U:area_id=7><S:command=host_game><S:name=Night War><I:players=4>"
        "<I:type=5>]}"
    );
    for (int frame = 0; frame < 8; ++frame)
        service.pump(service.user);

    // Neither another area's refusal nor an incomplete success answers this host.
    OA_CHECK(launch_result == 1);

    // Without the fifth race the field is not sent.
    host.fifth_race = false;
    host.password = nullptr;
    OA_CHECK(service.host_game(service.user, &host) == ServiceResult::pending);
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<U:area_id=7><S:command=host_game><S:name=Last Stand>"
        "<I:on_death=2><I:players=4><I:skill=2><I:type=2>]}"
    );
    screens::battle_list_release(&battles);
    service.close(service.user);
    service.pump(service.user);
    service.set_events(service.user, nullptr);
    rover_replay_uninstall();
}

std::string battle_record(
    const std::string& id, const std::string& name, int32_t forming, const std::string& more
) {
    return "{[Rover<S:command=battle_info><U:area_id=7><S:game_id=" + id + "><S:name=" + name +
           "><I:type=4>" + (forming == 1 ? "<I:forming=1>" : "") + more + "]}\n";
}

/// The battle dialogues in the Crusades, on the service alone.
struct Crusades {
    BoneyardsService service{};
    ServiceEvents events{};
    BattleDialogues dialogues{};

    explicit Crusades(const std::filesystem::path& replay) {
        char error[0x200] = {};
        OA_CHECK(rover_replay_install(replay.string().c_str(), error, sizeof error));
        *rover_session() = RoverSession{};
        service = rover_session_service(oa::rover::kingdoms_profile());
        events.user = this;
        events.battle_listed = [](void* user, const BattleListing* battle) {
            static_cast<Crusades*>(user)->dialogues.on_listed(*battle);
        };
        service.set_events(service.user, &events);
        OA_CHECK(service.activate(service.user) == ActivationResult::ok);
        dialogues.set_crusades(true);
        dialogues.open(service, 7);
    }

    ~Crusades() {
        dialogues.close();
        service.close(service.user);
        service.pump(service.user);
        service.set_events(service.user, nullptr);
        rover_replay_uninstall();
    }

    Crusades(const Crusades&) = delete;
    Crusades& operator=(const Crusades&) = delete;

    void pump(int frames) {
        for (int frame = 0; frame < frames; ++frame)
            service.pump(service.user);
    }
};

/// Returns a battle's place in the window; its row when the window has none.
std::size_t row_named(const std::vector<shown::DialogueRow>& rows, std::string_view start) {
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].text.starts_with(start))
            return i;
    return rows.size();
}

/// Battle news over a replay: a shown battle that starts swaps its dialogue,
/// and one that goes away closes the dialogue with the notice.
void check_news(const std::filesystem::path& folder) {
    for (const BattleNewsCase& c : battle_news_cases) {
        const std::string title = c.name;
        bool known = false;
        bool removed = false;
        bool message = false;
        bool forming_opens = false;
        bool progress_opens = false;
        for (std::size_t n = 0; n < c.call_count; ++n) {
            const BattleNewsCall& call = battle_news_calls[c.first_call + n];
            known = known || (call.called == battle_news_calls_find_row && call.result.buffer >= 0);
            removed = removed || call.called == battle_news_calls_remove_row;
            message = message || call.called == battle_news_calls_show_message;
            forming_opens = forming_opens || call.called == battle_news_calls_make_forming_panel;
            progress_opens = progress_opens || call.called == battle_news_calls_make_progress_panel;
        }
        // What the row's fields became; the rest stayed as made.
        int32_t locked = 0;
        int32_t players = 0;
        int32_t side = 0;
        int32_t fifth_race = 0;
        std::string written;
        for (std::size_t n = 0; n < c.change_count; ++n) {
            const oa::test::Change& change = battle_news_changes[c.first_change + n];
            if (change.buffer != battle_news_row)
                continue;
            if (change.offset >= 126 && change.offset < 126 + 32)
                written += static_cast<char>(change.value);
            else if (change.offset == 481)
                locked = change.value;
            else if (change.offset == 569)
                players = change.value;
            else if (change.offset == 477)
                side = change.value;
            else if (change.offset == 1070)
                fifth_race = change.value;
        }

        // The event's optional fields, which the case names.
        std::string more;
        if (title.rfind("number ", 0) == 0) {
            const std::string number = title.substr(7);
            more = "<I:password_required=" + number + "><I:players=" + number +
                   "><I:5th_race=" + number + ">";
        } else if (title.rfind("allegiance ", 0) == 0) {
            const std::string which = title.substr(11);
            more = "<S:host_alleg=" +
                   std::string(
                       which == "other"   ? "x"
                       : which == "empty" ? ""
                                          : which
                   ) +
                   ">";
        }
        if (c.event == 1)
            more += "<S:change=delete>";
        const std::string name = title == "new battle, long name"
                                     ? "Abcdefghijklmnopqrstuvwxyz0123456789"
                                     : "Dawn Clash";
        const bool forming_shown = c.console_forming_panel.buffer >= 0;
        const bool progress_shown = c.console_progress_panel.buffer >= 0;
        const bool other_shown = title.rfind("another ", 0) == 0 || title.rfind("unknown ", 0) == 0;

        std::string replay = "delay 1\nanswer enter_battles "
                             "{[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n";
        if (other_shown)
            replay += "then " + battle_record("B-2", "Other", forming_shown ? 1 : 0, "");
        if (known)
            replay += "then " + battle_record("A-1", "Dawn Clash", c.row_forming, "");
        replay += "delay 30\nthen " + battle_record("A-1", name, c.forming, more);

        const std::filesystem::path path = folder / "news.replay";
        std::ofstream(path, std::ios::binary) << replay;
        Crusades war(path);
        BattleDialogues& dialogue = war.dialogues;
        war.pump(8);
        const std::string_view window{};
        Widget console;
        static_cast<void>(dialogue.show_window(console));
        const std::string_view forming_screen = "bybattleformingdialogue";
        const std::string_view progress_screen = "bybattleinprogressdialogue";
        const std::string_view before = forming_shown    ? forming_screen
                                        : progress_shown ? progress_screen
                                                         : window;
        auto rows = window_rows(dialogue);
        if (before != window)
            open_row(
                dialogue,
                static_cast<int32_t>(row_named(rows, other_shown ? "Other" : "Dawn Clash"))
            );
        OA_CHECK(dialogue.screen() == before);
        war.pump(4);
        const std::size_t requests = battle_requests().size();
        war.pump(40);
        OA_CHECK(battle_requests().size() == requests);
        const std::string notice = dialogue.take_notice().text;
        OA_CHECK(notice == (message ? "The game formerly known as 'Dawn Clash' went away" : ""));
        OA_CHECK(
            dialogue.screen() == (message          ? window
                                  : forming_opens  ? forming_screen
                                  : progress_opens ? progress_screen
                                                   : before)
        );
        if (dialogue.screen() != window)
            dialogue.dismiss();
        const bool listed = (known || c.event == 0) && !removed;
        static_cast<void>(dialogue.show_window(console));
        rows = window_rows(dialogue);
        const std::string caption = name.substr(0, 32);
        const std::size_t at = row_named(rows, c.event == 0 ? caption : "Dawn Clash");
        OA_CHECK((at < rows.size()) == listed);
        if (at == rows.size() || c.event != 0)
            continue;
        if (written.size() >= caption.size())
            OA_CHECK(written == caption);
        const bool forming = c.forming == 1;
        const int32_t icon = !forming ? 3 : players == 2 ? 1 : players == 4 ? 2 : 0;
        // Red, green and blue of the side's colour, or of a battle for a race
        // the player does not have.
        std::optional<shown::DialogueColour> colour;
        if (fifth_race != 0 && icon == 0)
            colour = {0x99, 0x99, 0x99};
        else if (forming && side == 1)
            colour = {0xa6, 0x77, 0x5e};
        else if (forming && side != 0)
            colour = {0x9c, 0xad, 0x82};
        OA_CHECK(
            (rows[at] == shown::DialogueRow{
                             .text = caption,
                             .colour = colour,
                             .before = {"BYMetaGameForming.Gaf", "BYMetaGameForming", icon},
                             .words_from = 31,
                             .picture_from = 4
                         })
        );
        if (!forming)
            continue;
        // Only a locked battle asks for its password.
        open_row(dialogue, static_cast<int32_t>(at));
        Widget panel;
        dialogue.press(panel, "Okay");
        OA_CHECK(
            dialogue.screen() == (locked != 0 ? std::string_view("oa_by_battle_password") : window)
        );
    }
}

/// Another gathering's battles take the place of the last one's. The same gathering asks for
/// nothing.
void check_gathering(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "area.replay";
    std::ofstream(path, std::ios::binary)
        << "delay 1\nanswer enter_battles "
           "{[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n"
           "then " +
               battle_record("A-1", "Dawn Clash", 1, "");
    Crusades war(path);
    war.pump(8);
    Widget console;
    OA_CHECK(war.dialogues.show_window(console) && window_rows(war.dialogues).size() == 1);
    war.dialogues.enter_gathering(7);
    war.pump(4);
    OA_CHECK(battle_requests().size() == 1);
    war.dialogues.enter_gathering(9);
    war.pump(8);
    // The replay keeps no request to leave; the console's test checks it.
    OA_CHECK(battle_requests().size() == 2);
    check_request("{[GameManager<U:area_id=9><S:command=enter_battles>]}");
    OA_CHECK(war.dialogues.show_window(console) && window_rows(war.dialogues).empty());
}

/// Hosting through the shared host panel: the request as sent to the service.
void check_host_panel(const std::filesystem::path& folder) {
    const std::filesystem::path path = folder / "host-panel.replay";
    std::ofstream(path, std::ios::binary)
        << "answer enter_battles {[Rover<S:command=battles_entered><U:area_id=7><I:result=0>]}\n"
           "answer host_game {[Rover<S:command=launch_game><U:area_id=7><S:game_id=B-9>"
           "<S:address=127.0.0.1><S:session=B-9><I:creator=1><I:result=0>]}\n";
    char error[0x200] = {};
    OA_CHECK(rover_replay_install(path.string().c_str(), error, sizeof error));
    *rover_session() = RoverSession{};
    BoneyardsService service = rover_session_service(oa::rover::kingdoms_profile());
    ServiceEvents events{};
    service.set_events(service.user, &events);
    OA_CHECK(service.activate(service.user) == ActivationResult::ok);
    screens::GameSetupPanel panel{};
    screens::game_setup_init(&panel, &service, nullptr, nullptr);
    screens::game_setup_use_rules(&panel, &host_rules());
    panel.area_id = 7;
    const std::string long_name(63, 'n');
    const std::string long_password(63, 'p');
    std::snprintf(panel.game_name, sizeof panel.game_name, "%s", long_name.c_str());
    std::snprintf(panel.password, sizeof panel.password, "%s", long_password.c_str());
    panel.fifth_race = true;
    screens::game_setup_select_type(&panel, 0);
    screens::radio_set_index(&panel.skill, 2);
    screens::radio_set_index(&panel.players, 2);
    screens::radio_set_index(&panel.commander_death, 1);
    OA_CHECK(screens::game_setup_start(&panel));
    for (int frame = 0; frame < 4; ++frame)
        service.pump(service.user);
    check_request(
        "{[GameManager<I:5th_race=1><U:area_id=7><S:command=host_game><S:name=" + long_name +
        "><I:on_death=2><S:password=" + long_password + "><I:players=4><I:skill=2><I:type=0>]}"
    );
    service.close(service.user);
    service.pump(service.user);
    service.set_events(service.user, nullptr);
    rover_replay_uninstall();
}

/// A refused battle is told once, and not in the next session on the same object.
void check_refusal() {
    WarRoomSession session;
    SessionConfig config{};
    config.replay_file = kBattlesReplay;
    OA_CHECK(session.configure(config));
    const oa::AssetStore files(".");
    shown::WarRoomDialogue& dialogue = session.dialogue();
    for (const bool read : {false, true}) {
        OA_CHECK(session.open());
        log_in(session);
        pump(session, 16);
        OA_CHECK(dialogue.take_notice().text.empty());
        show_battles(dialogue, files);
        OA_CHECK(window_rows(dialogue).size() == 6);
        open_row(dialogue, 2);
        pump(session, 6);
        join(dialogue, "joinpass");
        OA_CHECK(dialogue.screen() == "bywarconsole");
        pump(session, 4);
        check_request(
            "{[GameManager<U:area_id=2c><S:command=join_game><S:game_id=0c0ffee0d15ea504>"
            "<S:password=joinpass>]}"
        );
        pump(session, 8);
        if (read) {
            OA_CHECK(dialogue.take_notice().text == "Wrong password for game");
            OA_CHECK(dialogue.take_notice().text.empty());
        }
        session.leave();
        pump(session, 4);
    }
    session.shutdown();
}

} // namespace

int main() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("kingdoms-battles");
    check_session(folder);
    check_first_area(folder);
    check_requests(folder);
    check_news(folder);
    check_gathering(folder);
    check_host_panel(folder);
    check_refusal();
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    return oa::test::check_exit_status();
}
