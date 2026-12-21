// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every control of the gathering, locator and Quick Play screens, pressed on
// the game's multiplayer screens in a War Room session that a Rover replay
// answers.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards;
using oa::formats::gui::Widget;
namespace mp = oa::kingdoms::ui::screens_multiplayer;

constexpr const char* kReplay = OA_KINGDOMS_GATHERINGS_TEST_DATA "/kingdoms_gatherings.replay";
constexpr int32_t kEnter = 13;
constexpr int32_t kEscape = 27;
constexpr int32_t kErase = 8;
constexpr int32_t kRight = 0x4000004f;
constexpr int32_t kLeft = 0x40000050;
constexpr int32_t kDown = 0x40000051;

// Reference cases, generated: set wmpywzqyss, 8 cases. Do not edit by hand.
enum CreateReadyBuffer : int8_t {
    create_ready_dialogue,
    create_ready_edit,
    create_ready_button,
    create_ready_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateReadyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreateReadyCase {
    const char* name{};
    CreateReadyRef shown{};
    CreateReadyRef dialogue_edit{};
    CreateReadyRef dialogue_button{};
    CreateReadyRef edit_letters{};
    uint32_t edit_length{};
    uint32_t edit_room{};
    int32_t button_state{};
    uint8_t text_first{};
    /// Index into create_ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreateReadyCase create_ready_cases[] = {
    {"empty, state 0",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {-1, 0},
     0u,
     0u,
     0,
     0u,
     0,
     0},
    {"empty, state 2",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {-1, 0},
     0u,
     0u,
     2,
     0u,
     0,
     1},
    {"one letter, state 0",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     1u,
     63u,
     0,
     104u,
     1,
     1},
    {"one letter, state 2",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     1u,
     63u,
     2,
     104u,
     2,
     0},
    {"a name, state 0",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     9u,
     63u,
     0,
     104u,
     2,
     1},
    {"a name, state 2",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     9u,
     63u,
     2,
     104u,
     3,
     0},
    {"longest, state 0",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     63u,
     63u,
     0,
     104u,
     3,
     1},
    {"longest, state 2",
     {create_ready_dialogue, 0},
     {create_ready_edit, 0},
     {create_ready_button, 0},
     {create_ready_text, 1},
     63u,
     63u,
     2,
     104u,
     4,
     0},
};

enum CreateReadyCalled : uint8_t { create_ready_calls_set_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateReadyCall {
    CreateReadyCalled called{};
    uint8_t argument_count{};
    CreateReadyRef arguments[2]{};
    CreateReadyRef result{};
};

inline constexpr CreateReadyCall create_ready_calls[] = {
    {create_ready_calls_set_state, 2, {{create_ready_button, 0}, {-1, 0}}, {-1, 0}},
    {create_ready_calls_set_state, 2, {{create_ready_button, 0}, {-1, 2}}, {-1, 0}},
    {create_ready_calls_set_state, 2, {{create_ready_button, 0}, {-1, 2}}, {-1, 0}},
    {create_ready_calls_set_state, 2, {{create_ready_button, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases wmpywzqyss.

// Reference cases, generated: set vnswqgnpkv, 8 cases. Do not edit by hand.
enum PasswordReadyBuffer : int8_t {
    password_ready_dialogue,
    password_ready_edit,
    password_ready_button,
    password_ready_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PasswordReadyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PasswordReadyCase {
    const char* name{};
    PasswordReadyRef shown{};
    PasswordReadyRef dialogue_edit{};
    PasswordReadyRef dialogue_button{};
    PasswordReadyRef edit_letters{};
    uint32_t edit_length{};
    uint32_t edit_room{};
    int32_t button_state{};
    uint8_t text_first{};
    /// Index into password_ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PasswordReadyCase password_ready_cases[] = {
    {"empty, state 0",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {-1, 0},
     0u,
     0u,
     0,
     0u,
     0,
     0},
    {"empty, state 2",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {-1, 0},
     0u,
     0u,
     2,
     0u,
     0,
     1},
    {"one letter, state 0",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     1u,
     63u,
     0,
     104u,
     1,
     1},
    {"one letter, state 2",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     1u,
     63u,
     2,
     104u,
     2,
     0},
    {"a name, state 0",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     9u,
     63u,
     0,
     104u,
     2,
     1},
    {"a name, state 2",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     9u,
     63u,
     2,
     104u,
     3,
     0},
    {"longest, state 0",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     63u,
     63u,
     0,
     104u,
     3,
     1},
    {"longest, state 2",
     {password_ready_dialogue, 0},
     {password_ready_edit, 0},
     {password_ready_button, 0},
     {password_ready_text, 1},
     63u,
     63u,
     2,
     104u,
     4,
     0},
};

enum PasswordReadyCalled : uint8_t { password_ready_calls_set_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PasswordReadyCall {
    PasswordReadyCalled called{};
    uint8_t argument_count{};
    PasswordReadyRef arguments[2]{};
    PasswordReadyRef result{};
};

inline constexpr PasswordReadyCall password_ready_calls[] = {
    {password_ready_calls_set_state, 2, {{password_ready_button, 0}, {-1, 0}}, {-1, 0}},
    {password_ready_calls_set_state, 2, {{password_ready_button, 0}, {-1, 2}}, {-1, 0}},
    {password_ready_calls_set_state, 2, {{password_ready_button, 0}, {-1, 2}}, {-1, 0}},
    {password_ready_calls_set_state, 2, {{password_ready_button, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases vnswqgnpkv.

/// A War Room visit driven through the game's multiplayer screens.
struct Visit {
    kingdoms_warroom::WarRoomSession session{};
    mp::Screens screens;
    uint32_t clock{};

    explicit Visit(oa::AssetStore& files) : screens(files, settings(session, files)) {
        kingdoms_warroom::SessionConfig config;
        config.replay_file = kReplay;
        std::string error;
        OA_CHECK(session.configure(config, &error));
        OA_CHECK(session.open(&error));
        // The login the player makes on the login console.
        OA_CHECK(
            session.login({"oa_check", "", false, nullptr}) == oa::boneyards::ServiceResult::pending
        );
        OA_CHECK(screens.activate(place("Boneyards")) == mp::Action::online);
        wait();
    }

    static mp::Session settings(kingdoms_warroom::WarRoomSession& session, oa::AssetStore& files) {
        mp::Session result;
        result.context = &session;
        result.connected = [](void*) { return true; };
        result.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
            return &static_cast<kingdoms_warroom::WarRoomSession*>(context)->dialogue();
        };
        oa::kingdoms::app::fixture::bind_chat_font(result, files);
        oa::kingdoms::app::fixture::bind_measures(result, files);
        return result;
    }

    void wait(int frames = 8) {
        for (int i = 0; i < frames; ++i) {
            clock += 34;
            session.pump(clock);
            static_cast<void>(screens.update());
        }
    }

    [[nodiscard]] std::size_t place(std::string_view name) const {
        const auto controls = screens.controls();
        const auto at =
            std::ranges::find_if(controls, [&](const Widget& w) { return w.name.text == name; });
        if (at == controls.end())
            std::cerr << "no control " << name << " on " << screens.current() << '\n';
        OA_CHECK(at != controls.end());
        return at == controls.end() ? 0 : static_cast<std::size_t>(at - controls.begin());
    }

    [[nodiscard]] const Widget& at(std::string_view name) const {
        return screens.controls()[place(name)];
    }

    void click_at(int32_t x, int32_t y, bool secondary = false) {
        OA_CHECK(screens.pointer(x, y, true, secondary) == mp::Action::none);
        OA_CHECK(screens.pointer(x, y, false, secondary) == mp::Action::none);
        static_cast<void>(screens.update());
    }

    void click(std::string_view name) {
        const Widget& w = at(name);
        click_at(w.x + w.width / 2, w.y + w.height / 2);
    }

    /// Presses a list's row, counted from the first one showing.
    void click_row(std::string_view list, int32_t row, bool secondary = false) {
        const Widget& box = at(list);
        const auto shown = std::ranges::find_if(box.children, [](const Widget& cell) {
            return cell.enabled != 0;
        });
        OA_CHECK(shown != box.children.end());
        if (shown != box.children.end())
            click_at(box.x + 20, shown->y + row * shown->height + 5, secondary);
    }

    /// Opens a gathering's menu and presses one of its lines.
    void menu(int32_t row, std::string_view line) {
        click_row("ChatRoomList", row, true);
        OA_CHECK(on("rc3line"));
        click(line);
    }

    void key(int32_t code) {
        OA_CHECK(screens.key(code) == mp::Action::none);
        static_cast<void>(screens.update());
    }

    void type(std::string_view text) {
        for (const char c : text)
            key(c);
    }

    [[nodiscard]] bool on(std::string_view screen) const {
        if (screens.current() != screen)
            std::cerr << "on " << screens.current() << ", not " << screen << '\n';
        return screens.current() == screen;
    }

    [[nodiscard]] int32_t state(std::string_view name) const { return at(name).state; }

    [[nodiscard]] std::string caption(std::string_view name) const {
        const Widget& w = at(name);
        return w.texts.at(static_cast<std::size_t>(w.state)).text.text;
    }

    /// Returns the words of a list's rows, joined with spaces.
    [[nodiscard]] std::string rows(std::string_view list) const {
        std::string all;
        for (const auto& cell : at(list).children)
            all += (all.empty() ? "" : " ") + cell.texts.front().text.text;
        return all;
    }

    /// Counts the requests of one kind, keeping the last.
    int sent(ReplayRequest kind, ReplaySent* last) const {
        int count = 0;
        ReplaySent one{};
        for (std::size_t i = 0; rover_replay_sent(i, &one); ++i)
            if (one.request == kind) {
                ++count;
                *last = one;
            }
        return count;
    }

    /// Counts the records sent that hold a text.
    int records(const char* text) const {
        int count = 0;
        ReplaySent one{};
        for (std::size_t i = 0; rover_replay_sent(i, &one); ++i)
            if (one.request == ReplayRequest::record && std::strstr(one.text, text) != nullptr)
                ++count;
        return count;
    }
};

/// The gatherings and the locator take each other's place on the console.
void check_windows(Visit& visit) {
    OA_CHECK(visit.on("bywarconsole"));
    visit.click("Gatherings");
    const auto controls = visit.screens.controls().size();
    OA_CHECK(visit.rows("ChatRoomList") == "Athri Hall 2 Locked Keep 2");
    visit.click("Locator");
    OA_CHECK(
        visit.state("People") == 2 && visit.state("Gatherings") == 2 && visit.state("Locator") == 1
    );
    OA_CHECK(
        visit.rows("List") ==
        "Press locator button located directly below to search for users or games."
    );
    const Widget& action = visit.at("ActionButton");
    visit.screens.hover(action.x + 5, action.y + 5);
    OA_CHECK(visit.caption("HelpText") == "Find Player/Game");
    visit.click("Gatherings");
    OA_CHECK(visit.state("Gatherings") == 1 && visit.state("Locator") == 2);
    OA_CHECK(visit.screens.controls().size() == controls);
    OA_CHECK(visit.rows("ChatRoomList") == "Athri Hall 2 Locked Keep 2");
}

/// Checks the accept button of the dialogue shown against the recorded cases.
///
/// @param visit the visit, on a dialogue whose entry is empty
/// @param button the accept button
/// @param cases the recorded cases
/// @param calls the state changes the cases made
template <typename Case, std::size_t kCases, typename Call, std::size_t kCalls>
void check_ready(
    Visit& visit, const char* button, const Case (&cases)[kCases], const Call (&calls)[kCalls]
) {
    for (const Case& one : cases) {
        // A raised button has followed a letter that the case then replaces.
        if (one.button_state != 0) {
            visit.key('x');
            OA_CHECK(visit.state(button) == one.button_state);
            visit.key(kErase);
        }
        OA_CHECK(visit.state(button) == 0);
        for (uint32_t i = 0; i < one.edit_length; ++i)
            visit.key(one.text_first);
        const auto expected = one.call_count == 0 ? int64_t{one.button_state}
                                                  : calls[one.first_call].arguments[1].offset;
        if (visit.state(button) != expected)
            std::cerr << button << ", " << one.name << '\n';
        OA_CHECK(visit.state(button) == expected);
        for (uint32_t i = 0; i < one.edit_length; ++i)
            visit.key(kErase);
    }
}

/// Tells whether the page showing is the installed one with these fields in it.
bool shows_page(
    Visit& visit,
    const oa::AssetStore& files,
    const kingdoms_ui_screens_by_profile::PageFields& fields,
    int32_t position = 0
) {
    kingdoms_ui_screens_by_profile::ProfilePage page("boneyards/Templates/gathering.htm");
    page.set_font_folder(OA_FONTS_DIR);
    page.load(files, fields);
    page.scroll_to(position);
    return std::ranges::equal(
        visit.session.dialogue().pictures(),
        page.pictures(),
        [](const mp::DialoguePicture& a, const mp::DialoguePicture& b) {
            return a.width == b.width && a.height == b.height &&
                   std::ranges::equal(a.samples, b.samples);
        }
    );
}

/// A gathering's page, its password, and the refusal of a wrong one.
void check_password(Visit& visit, const oa::AssetStore& files) {
    visit.menu(1, "1");
    OA_CHECK(visit.on("byviewgatheringdialogue"));
    OA_CHECK(visit.caption("GatheringName") == "Locked Keep");
    kingdoms_ui_screens_by_profile::PageFields fields{
        {"GATHERING_NAME", "Locked Keep"},
        {"POPULATION", "2"},
        {"CREATOR", "vera"},
        {"ROOMTYPE", "User Created"},
        {"PASSWORD", "Required"},
        {"DESCRIPTION", "Friends only"}
    };
    OA_CHECK(shows_page(visit, files, fields));
    fields["POPULATION"] = "3";
    OA_CHECK(!shows_page(visit, files, fields));
    visit.click("Cancel");
    OA_CHECK(visit.on("bywarconsole"));

    // A press on the row, the menu's second line and the page's button all ask for the password.
    visit.click_row("ChatRoomList", 1);
    OA_CHECK(visit.on("oa_by_gathering_password"));
    visit.click("Cancel");
    visit.menu(1, "2");
    OA_CHECK(visit.on("oa_by_gathering_password"));
    visit.key(kEscape);
    OA_CHECK(visit.on("bywarconsole"));
    visit.menu(1, "1");
    visit.key(kEnter);
    OA_CHECK(visit.on("oa_by_gathering_password"));
    OA_CHECK(visit.screens.panels().size() == 4);
    const auto& box = visit.screens.panels().back();
    OA_CHECK(box.x == (640 - box.width) / 2 && box.y == (480 - box.height) / 2);
    check_ready(visit, "Ok", password_ready_cases, password_ready_calls);
    visit.key(kEnter);
    visit.click("Ok");
    OA_CHECK(visit.on("oa_by_gathering_password"));
    visit.type("nope");
    OA_CHECK(visit.screens.shown_text(visit.at("Password")) == "****");
    visit.click("Ok");
    visit.wait();
    ReplaySent request{};
    OA_CHECK(visit.sent(ReplayRequest::switch_room, &request) == 1);
    OA_CHECK(request.area_id == 1 && request.room_id == 102);
    OA_CHECK(request.old_area_id == 1 && request.old_room_id == 101);
    OA_CHECK(std::strcmp(request.password, "nope") == 0);
    OA_CHECK(visit.on("bypagemessagedialogue"));
    OA_CHECK(
        visit.caption("Message") == "Failed to enter Gathering.\nReturning to Previous Gathering."
    );
    visit.click("Ok");
    OA_CHECK(visit.on("bywarconsole"));
    OA_CHECK(visit.rows("ChatRoomList") == "Athri Hall 2 Locked Keep 2");

    // The gathering the player is in closes the page and sends nothing.
    visit.menu(0, "1");
    OA_CHECK(visit.caption("GatheringName") == "Athri Hall");
    visit.click("Okay");
    OA_CHECK(visit.on("bywarconsole"));
    OA_CHECK(visit.sent(ReplayRequest::switch_room, &request) == 1);

    // The menu's last line takes a gathering off the list, but not the player's own.
    visit.menu(0, "3");
    visit.menu(1, "3");
    OA_CHECK(visit.on("bywarconsole") && visit.rows("ChatRoomList") == "Athri Hall 2");
}

void check_locator(Visit& visit) {
    visit.click("Locator");
    visit.click("ActionButton");
    OA_CHECK(visit.on("bylocatordialogue"));
    OA_CHECK(visit.state("Player") == 1 && visit.state("Game") == 2 && visit.state("Ok") == 0);
    visit.click("Cancel");
    OA_CHECK(visit.on("bywarconsole"));

    const auto search = [&](bool battle, std::string_view text) {
        visit.click("ActionButton");
        visit.click(battle ? "Game" : "Player");
        OA_CHECK(visit.state("Game") == (battle ? 1 : 2));
        visit.click("Name");
        visit.type(text);
        visit.click("Ok");
        visit.wait();
        OA_CHECK(visit.on("bywarconsole"));
        return visit.rows("List");
    };
    OA_CHECK(
        search(false, "vera") == "vera This person is chatting. Area: Veruna Coast Gathering: "
                                 "Athri Hall Right click for quick access."
    );
    OA_CHECK(
        search(false, "kirenna") == "kirenna This person is in the Darien Crusades. Area: "
                                    "Crusades Front Gathering: War Council"
    );
    OA_CHECK(search(false, "nobody") == "nobody This person does not exist.");
    OA_CHECK(
        search(true, "Lake") == "Lake Siege Right click for quick access. Lake Crusade This is a "
                                "Darien Crusades battle."
    );
    OA_CHECK(search(true, "swamp") == "Unable to find game: swamp.");
    // The dialogue opens for a player each time.
    visit.click("ActionButton");
    OA_CHECK(visit.state("Player") == 1 && visit.state("Game") == 2);
    visit.click("Cancel");
    visit.click("Gatherings");
}

void check_quick_play(Visit& visit) {
    visit.click("Quickplay");
    OA_CHECK(visit.on("oa_by_quickplay"));
    OA_CHECK(visit.rows("GameType") == "For Fun Duel Winner Takes All Clash of Nations");
    for (const char* side :
         {"Any side", "Aramon", "Veruna", "Taros", "Zhon", "Creon", "Any side"}) {
        OA_CHECK(visit.caption("SideText") == side);
        visit.click("Side");
    }
    OA_CHECK(visit.caption("FavouriteMapText") == "Any map");
    visit.click("FavouriteMap");
    OA_CHECK(visit.on("ok") && visit.screens.notice() == "Choosing a map is not implemented.");
    visit.key(kEnter);
    const std::vector<std::vector<const char*>> groups{
        {"Expert", "Novice", "Seasoned"},
        {"Three", "Four", "Two", "ThreePlus"},
        {"Continues", "Ends"}
    };
    for (const auto& group : groups)
        for (const char* chosen : group) {
            visit.click(chosen);
            for (const char* one : group)
                OA_CHECK(visit.state(one) == (one == chosen ? 1 : 2));
        }

    // The list holds three lines at a time. A key, the bar's button and a press move it.
    OA_CHECK(visit.at("GameType").selection == 0 && visit.at("GameType").last_row == 2);
    for (int i = 0; i < 3; ++i)
        visit.key(kDown);
    OA_CHECK(visit.at("GameType").selection == 3 && visit.at("GameType").first_row == 1);
    visit.click("incbutton");
    OA_CHECK(visit.at("GameType").first_row == 0);
    visit.click_row("GameType", 1);
    OA_CHECK(visit.at("GameType").selection == 1);

    visit.click("Okay");
    OA_CHECK(visit.on("oa_by_quickplay_searching"));
    OA_CHECK(visit.state("Okay") == 0 && visit.at("GameType").selection == 1);
    for (const char* chosen : {"Seasoned", "ThreePlus", "Ends"})
        OA_CHECK(visit.state(chosen) == 1);
    // A picture of the ball stays a tenth of a second, and only another one draws the screen again.
    const auto ball = [&](uint32_t ms, int32_t frame, bool drawn) {
        visit.session.pump(visit.clock += ms);
        OA_CHECK(visit.screens.update() == drawn);
        OA_CHECK(visit.at("CrystalBallEffect").frames.front().frame == frame);
    };
    ball(99, 0, false);
    ball(1, 1, true);
    OA_CHECK(visit.records("command=quickplay_join") == 1);
    for (const char* field : {"<I:game_type=1>", "<I:skill=1>", "<I:side=3>"})
        OA_CHECK(visit.records(field) == 1);
    OA_CHECK(visit.on("oa_by_quickplay_searching"));
    visit.click("Cancel");
    visit.wait();
    OA_CHECK(visit.records("command=quickplay_cancel") == 1);
    OA_CHECK(visit.on("oa_by_quickplay"));
    visit.key(kEscape);
    OA_CHECK(visit.on("bywarconsole"));
}

void check_create(Visit& visit, const oa::AssetStore& files) {
    visit.click("GatherAction");
    OA_CHECK(visit.on("bygatheringcreatedialogue"));
    check_ready(visit, "Okay", create_ready_cases, create_ready_calls);
    visit.click("Cancel");
    OA_CHECK(visit.on("bywarconsole"));
    visit.click("GatherAction");
    visit.type("bd");
    visit.key(kLeft);
    visit.type("c");
    visit.key(kRight);
    visit.type("e");
    OA_CHECK(visit.at("Name").edit_text.text == "bcde");
    visit.type("\b\b\b\bhalls\b");
    OA_CHECK(visit.at("Name").edit_text.text == "hall");
    visit.click("Password");
    visit.type("key");
    OA_CHECK(visit.screens.shown_text(visit.at("Password")) == "***");
    visit.key('\t');
    // The description shows all its lines, not the end of one.
    std::string about = "well met";
    for (int i = 0; i < 9; ++i)
        about += ", well met";
    visit.type(about);
    OA_CHECK(visit.at("GatheringDesc").edit_text.text == about);
    OA_CHECK(visit.screens.shown_text(visit.at("GatheringDesc")) == about);
    visit.key(kEnter);
    visit.wait(12);
    ReplaySent request{};
    OA_CHECK(visit.sent(ReplayRequest::create_room, &request) == 1);
    OA_CHECK(request.area_id == 4097);
    OA_CHECK(std::strcmp(request.name, "hall") == 0);
    OA_CHECK(request.text == about);
    OA_CHECK(std::strcmp(request.password, "key") == 0);
    OA_CHECK(visit.sent(ReplayRequest::switch_room, &request) == 2);
    OA_CHECK(request.area_id == 4097 && request.room_id == 900);
    OA_CHECK(std::strcmp(request.password, "key") == 0);
    OA_CHECK(visit.on("bywarconsole"));
    OA_CHECK(visit.rows("ChatRoomList") == "hall 1");
    OA_CHECK(visit.rows("ChatResults").ends_with("<Entered Gathering: hall>"));
    OA_CHECK(visit.caption("GatheringName") == "War Room: hall");
    visit.menu(0, "1");
    OA_CHECK(visit.on("byviewgatheringdialogue") && visit.caption("GatheringName") == "hall");
    visit.key(kEscape);

    // An empty gathering keeps the page's own word for its players, and a long
    // description moves under the slider.
    std::string words;
    while (words.size() < 250)
        words += "marsh ";
    visit.session.console().room_listed(false, {4097, 901, "Moor", 0, false, words, 3}, true);
    visit.wait();
    visit.menu(1, "1");
    OA_CHECK(visit.on("byviewgatheringdialogue"));
    kingdoms_ui_screens_by_profile::PageFields fields{
        {"GATHERING_NAME", "Moor"}, {"ROOMTYPE", "User Created"}, {"DESCRIPTION", words}
    };
    OA_CHECK(shows_page(visit, files, fields, 0));
    visit.click("decbutton");
    OA_CHECK(visit.session.dialogue().scroll().position == 1);
    OA_CHECK(shows_page(visit, files, fields, 1) && !shows_page(visit, files, fields, 0));
    visit.key(kEscape);
}

/// The way out ends the visit; the session closes its screens.
void check_leaving(Visit& visit) {
    visit.click("Back");
    OA_CHECK(visit.on("selectgame") && !visit.screens.in_war_room());
    visit.session.leave();
    OA_CHECK(visit.session.dialogue().screen().empty());
    visit.session.shutdown();
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("War Room gatherings"));
    store.discover(oa::kingdoms_discovery_plan());
    Visit visit(store);
    check_windows(visit);
    check_password(visit, store);
    check_locator(visit);
    check_quick_play(visit);
    check_create(visit, store);
    check_leaving(visit);
    return oa::test::check_exit_status();
}
