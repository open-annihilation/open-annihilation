// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room console on the game's multiplayer screens, driven by a Rover
// replay through the War Room session. Everything is done with the pointer and
// the keys, and what is sent is read from the replay.

#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using oa::boneyards::ReplayRequest;
using oa::boneyards::ReplaySent;
using oa::boneyards::kingdoms_ui_screens_by_gatherings::Gatherings;
using oa::boneyards::kingdoms_ui_screens_by_battles::BattleDialogues;
using oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues;
using oa::boneyards::kingdoms_ui_screens_by_war::WarConsole;
using oa::boneyards::kingdoms_warroom::FrontDialogue;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;
using oa::formats::gui::Widget;
namespace mp = oa::kingdoms::ui::screens_multiplayer;
using Rows = std::vector<std::string>;

constexpr const char* kReplay = OA_WAR_CONSOLE_TEST_DATA "/kingdoms_war_console.replay";
constexpr const char* kRefused = OA_WAR_CONSOLE_TEST_DATA "/kingdoms_war_refused.replay";
constexpr int32_t kEnter = 13, kEscape = 27, kBackspace = 8, kTab = 9;
constexpr int32_t kRight = 0x4000004f, kLeft = 0x40000050;

constexpr const char* kConsole = "bywarconsole";
constexpr const char* kPage = "bywarplayerpagedialogue";
constexpr const char* kMessage = "bypagemessagedialogue";
constexpr const char* kMenu = "rc3line";
constexpr const char* kProfile = "byviewprofiledialogue";

/// The cells of a person's row.
enum PersonCell : std::size_t { chosen, locked, rank, name, latency, silenced, person_cells };

struct Point {
    int32_t x{};
    int32_t y{};
};

/// The game's screens over a dialogue, worked by pointer and keys.
struct Stage {
    mp::WarRoomDialogue& dialogue;
    /// Runs what feeds the dialogue for one frame.
    std::function<void(uint32_t)> feed;
    std::vector<std::string> sounds{};
    uint32_t clock{};
    bool changed{}; ///< the last frame is to be drawn
    mp::Screens screens;

    Stage(oa::AssetStore& files, mp::WarRoomDialogue& shown, std::function<void(uint32_t)> frame)
        : dialogue(shown), feed(std::move(frame)), screens(files, settings(files)) {
        (void)screens.activate(place("Boneyards"));
        OA_CHECK(screens.current() == "byupdateconsole");
    }

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    mp::Session settings(oa::AssetStore& files) {
        mp::Session result;
        result.context = this;
        result.connected = [](void*) { return true; };
        result.war_room_dialogue = [](void* context) {
            return &static_cast<Stage*>(context)->dialogue;
        };
        result.sound = [](void* context, std::string_view file) {
            static_cast<Stage*>(context)->sounds.emplace_back(file);
        };
        oa::kingdoms::app::fixture::bind_chat_font(result, files);
        oa::kingdoms::app::fixture::bind_measures(result, files);
        return result;
    }

    /// Runs as many frames as the game would.
    void step(int frames = 4) {
        for (int frame = 0; frame < frames; ++frame) {
            feed(clock += 33);
            changed = screens.update();
        }
    }

    [[nodiscard]] bool on(std::string_view screen) const {
        if (screens.current() != screen)
            std::fprintf(
                stderr,
                "on %s, not %s\n",
                std::string(screens.current()).c_str(),
                std::string(screen).c_str()
            );
        return screens.current() == screen;
    }

    /// Finds a control of the panels on the screen, the front one first.
    [[nodiscard]] const Widget* find(std::string_view control) const {
        const auto panels = screens.panels();
        for (std::size_t i = panels.size(); i-- > 0;)
            for (const Widget& w : panels[i].children)
                if (w.name.text == control)
                    return &w;
        return nullptr;
    }

    [[nodiscard]] const Widget& at(std::string_view control) const {
        static const Widget none{};
        const Widget* w = find(control);
        if (w == nullptr)
            std::fprintf(stderr, "no control %s\n", std::string(control).c_str());
        OA_CHECK(w != nullptr);
        return w != nullptr ? *w : none;
    }

    [[nodiscard]] std::size_t place(std::string_view control) const {
        const auto all = screens.controls();
        const auto found =
            std::ranges::find_if(all, [&](const Widget& w) { return w.name.text == control; });
        OA_CHECK(found != all.end());
        return static_cast<std::size_t>(found - all.begin());
    }

    [[nodiscard]] Point centre(std::string_view control) const {
        const Widget& w = at(control);
        return {w.x + w.width / 2, w.y + w.height / 2};
    }

    void press(Point where) { (void)screens.pointer(where.x, where.y, true); }

    void release(Point where) {
        (void)screens.pointer(where.x, where.y, false);
        step(1);
    }

    void click(Point where, bool secondary = false) {
        (void)screens.pointer(where.x, where.y, true, secondary);
        (void)screens.pointer(where.x, where.y, false, secondary);
        step(1);
    }

    void click(std::string_view control) { click(centre(control)); }

    void key(int32_t code) {
        (void)screens.key(code);
        step(1);
    }

    void say(std::string_view text) {
        screens.type(text);
        key(kEnter);
    }

    /// The words in view in a list's rows.
    [[nodiscard]] Rows rows(std::string_view list) const {
        Rows found;
        for (const Widget& cell : at(list).children)
            if (cell.enabled != 0 && !cell.texts.empty() && !cell.texts.front().text.text.empty())
                found.push_back(cell.texts.front().text.text);
        return found;
    }

    /// The last line of the chat, its rows joined again.
    [[nodiscard]] std::string chat() const {
        std::string all;
        for (const auto& row : rows("ChatResults"))
            all += (all.empty() ? "" : " ") + row;
        return all;
    }

    /// The point of a list's row, counted from the first in view.
    [[nodiscard]] Point row(std::string_view list, int32_t index) const {
        const Widget& w = at(list);
        return {w.x + 40, w.y + 17 * index + 8};
    }

    [[nodiscard]] std::string text(std::string_view control) const {
        const Widget& w = at(control);
        const auto state = static_cast<std::size_t>(w.state);
        return state < w.texts.size() ? w.texts[state].text.text : std::string{};
    }

    /// What is typed in an entry.
    [[nodiscard]] std::string typed(std::string_view entry) const {
        return at(entry).edit_text.text;
    }
};

/// The session a replay answers, which feeds its console as the game does.
struct Replayed {
    std::filesystem::path home{oa::test::make_scratch_directory("oa-kingdoms-war-console")};
    WarRoomSession session{};

    explicit Replayed(const char* replay) {
        SessionConfig config;
        config.player_folder = oa::platform::path_to_utf8(home);
        config.replay_file = replay;
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
    }

    ~Replayed() {
        session.shutdown();
        std::error_code ignored;
        std::filesystem::remove_all(home, ignored);
    }

    Replayed(const Replayed&) = delete;
    Replayed& operator=(const Replayed&) = delete;
};

/// A stage on a replayed session.
struct Yard : private Replayed, public Stage {
    using Replayed::session;

    Yard(oa::AssetStore& files, const char* replay, int frames)
        : Replayed(replay),
          Stage(files, session.dialogue(), [this](uint32_t now) { session.pump(now); }) {
        step(frames);
    }
};

/// The last request of a kind the replay received.
ReplaySent last_sent(ReplayRequest request, int* count = nullptr) {
    ReplaySent sent{};
    ReplaySent found{};
    int total = 0;
    for (std::size_t index = 0; oa::boneyards::rover_replay_sent(index, &sent); ++index)
        if (sent.request == request) {
            found = sent;
            ++total;
        }
    if (count)
        *count = total;
    return found;
}

int sent_count(ReplayRequest request) {
    int count = 0;
    (void)last_sent(request, &count);
    return count;
}

void check_said(uint32_t area, uint32_t room, uint32_t target, const char* text) {
    const ReplaySent sent = last_sent(ReplayRequest::say);
    OA_CHECK(sent.area_id == area);
    OA_CHECK(sent.room_id == room);
    OA_CHECK(sent.target_user_id == target);
    OA_CHECK(std::string(sent.text) == text);
}

bool coloured(const Widget& row, std::array<int32_t, 4> rgb) {
    return row.text_colour.kind == 3 &&
           std::equal(rgb.begin(), rgb.end(), std::begin(row.text_colour.component));
}

/// The gathering a player lands in: its name, the lines in order, the people and the page.
void check_arrival(Yard& yard) {
    // The page waits in front of the console.
    OA_CHECK(yard.on(kMessage));
    OA_CHECK(yard.text("Message") == "Page from Kirenna: will you join us?");
    OA_CHECK(yard.text("GatheringName") == "Great Hall");
    OA_CHECK(!yard.screens.takes_text());
    (void)yard.screens.pointer(yard.centre("Ok").x, yard.centre("Ok").y, true);
    OA_CHECK(yard.text("HelpText") == "OK");
    (void)yard.screens.pointer(5, 5, false);
    OA_CHECK(yard.on(kMessage));

    // Reply: tick it, press OK, and the page goes to its sender's id.
    OA_CHECK(yard.at("Reply").state == 3);
    OA_CHECK(yard.text("ReplyCaption") == "Reply to Page");
    OA_CHECK(yard.at("ReplyCaption").y == yard.at("Reply").y);
    yard.click("Reply");
    OA_CHECK(yard.at("Reply").state == 4);
    yard.click("Ok");
    OA_CHECK(yard.on(kPage));
    OA_CHECK(yard.text("Name") == "<Reply to Page>");
    const Widget& recipient = yard.at("Name");
    OA_CHECK(recipient.texts.at(static_cast<std::size_t>(recipient.state)).alignment == 1);
    OA_CHECK(yard.at("Okay").state == 0);
    // The message has the keys: a page's sender is not to be changed.
    yard.click("Name");
    yard.screens.type("I will.");
    OA_CHECK(yard.typed("Message") == "I will." && yard.typed("Name").empty());
    OA_CHECK(yard.at("Okay").state == 2);
    // The wheel leaves the lists under a dialogue alone.
    OA_CHECK(!yard.screens.wheel(480, 200, 3));
    yard.click("Okay");
    const ReplaySent page = last_sent(ReplayRequest::page);
    OA_CHECK(page.target_user_id == 7);
    OA_CHECK(std::string(page.name).empty());
    OA_CHECK(std::string(page.text) == "I will.");

    OA_CHECK(yard.on(kConsole));
    OA_CHECK(yard.screens.takes_text());
    OA_CHECK(
        yard.chat() == "<Welcome to the TA Kingdoms Boneyards OPEN BETA. Use the help in the lower "
                       "right hand corner of the screen if you get stuck.> "
                       "<Entered Gathering: Great Hall> Kirenna: Welcome, traveller. "
                       "elsin: <Whispered> Meet me at the docks. Kirenna: The battle starts soon."
    );
    const auto& lines = yard.at("ChatResults").children;
    const auto line = [&](std::size_t from_end) -> const Widget& {
        return lines.at(lines.size() - 1 - from_end);
    };
    OA_CHECK(coloured(lines.front(), {0x99, 0x99, 0x99, 255}));
    OA_CHECK(coloured(line(3), {0x99, 0x99, 0x99, 255}));
    OA_CHECK(line(2).text_colour.kind == 0);
    // A host's rank is the staff's, whose lines are green even when whispered.
    OA_CHECK(coloured(line(1), {0x99, 0xe4, 0x59, 255}));
    OA_CHECK(lines[1].x == 49 && lines[1].y == 158 && lines[1].height == 17);

    OA_CHECK(yard.rows("PeopleList") == (Rows{"elsin", "Kirenna", "oa_check"}));
    const auto& people = yard.at("PeopleList").children;
    OA_CHECK(people.size() == 3 * person_cells);
    OA_CHECK(people[rank].frames[0].frame == 3);
    OA_CHECK(people[rank].x == 432 && people[rank].y == 144);
    OA_CHECK(people[name].x == 446 && people[name].y == 141);
    OA_CHECK(people[latency].frames[0].sequence.text == "Latency_Icons");
    OA_CHECK(people[latency].frames[0].frame == 1);
    OA_CHECK(people[latency].x == 562 && people[latency].y == 144);
    OA_CHECK(people[person_cells + rank].frames[0].frame == 9);
    OA_CHECK(people[person_cells + rank].y == 161);
}

/// Typed lines, in any language, and the commands.
void check_typing(Yard& yard) {
    yard.say("Hail all");
    check_said(1, 11, 0, "Hail all");
    OA_CHECK(yard.typed("ChatEntry").empty());

    yard.screens.type("\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5\xd1\x82!");
    yard.key(kBackspace);
    yard.key(kBackspace);
    yard.key(kEnter);
    check_said(1, 11, 0, "\xd0\x9f\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb5");

    // The arrows move the caret by whole letters.
    yard.screens.type("a\xd0\xb8");
    yard.key(kLeft);
    yard.screens.type("b");
    yard.key(kRight);
    yard.screens.type("c");
    OA_CHECK(
        yard.typed("ChatEntry") == "ab\xd0\xb8"
                                   "c"
    );
    yard.key(kEnter);

    // A long line keeps 255 characters and shows its end, which the entry holds.
    const std::string many(300, 'x');
    yard.screens.type(many);
    const auto shown = yard.screens.shown_text(yard.at("ChatEntry"));
    OA_CHECK(!shown.empty() && shown.size() < 255 && many.starts_with(shown));
    yard.key(kEnter);
    check_said(1, 11, 0, many.substr(0, 255).c_str());

    const int said = sent_count(ReplayRequest::say);
    yard.key(kBackspace);
    yard.key(kEnter);
    OA_CHECK(sent_count(ReplayRequest::say) == said);

    yard.say("+whisper ELSIN on my way");
    check_said(1, 11, 9, "<Eg95> on my way");
    OA_CHECK(yard.rows("ChatResults").back() == "<You whispered to ELSIN> on my way");
    OA_CHECK(coloured(yard.at("ChatResults").children.back(), {0x69, 0xb3, 0xd6, 255}));
    yard.say("+whisper nobody hello");
    OA_CHECK(yard.on(kMessage));
    OA_CHECK(yard.text("Message") == "User 'nobody' not found in this chat room.");
    // Nobody is answered, so there is no Reply.
    OA_CHECK(yard.at("Reply").width == 0 && yard.text("ReplyCaption").empty());
    yard.key(kEnter);
    OA_CHECK(yard.on(kConsole));

    yard.say("+page Kirenna wait for me");
    const ReplaySent page = last_sent(ReplayRequest::page);
    OA_CHECK(std::string(page.name) == "Kirenna" && page.target_user_id == 0);
    OA_CHECK(std::string(page.text) == "wait for me");

    yard.say("+sortpeoplebyrank");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Rank>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"Kirenna", "oa_check", "elsin"}));
    yard.say("+SortPeopleByTime");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Time on>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"oa_check", "Kirenna", "elsin"}));
    yard.say("+sortpeoplebyname");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Name>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"elsin", "Kirenna", "oa_check"}));
}

/// The menu on a person's row: profile, whisper lock and mute, each with its way back.
void check_person_menu(Yard& yard) {
    const auto captions = [&] {
        Rows found;
        for (const Widget& w : yard.screens.controls())
            if (!w.texts.empty() && !w.texts.front().text.text.empty())
                found.push_back(w.texts.front().text.text);
        return found;
    };
    const Point elsin = yard.row("PeopleList", 0);
    yard.click(elsin, true);
    OA_CHECK(yard.on(kMenu));
    const Widget& menu = yard.screens.panels().back();
    OA_CHECK(menu.x == elsin.x && menu.y == elsin.y);
    OA_CHECK(captions() == (Rows{"View Profile", "Whisper Lock", "Mute User"}));
    // The chosen person's row is shaded under the menu.
    const auto shade = [&](PersonCell cell) {
        const Widget& w = yard.at("PeopleList").children.at(cell);
        return w.fill_client == 1 && w.colour.kind == 3 ? w.colour.component[0] : -1;
    };
    OA_CHECK(shade(chosen) == 0x50 && shade(locked) == -1 && shade(silenced) == -1);
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole) && shade(chosen) == -1);

    // A press beside the menu closes it.
    yard.click(elsin, true);
    yard.click({10, 470});
    OA_CHECK(yard.on(kConsole));

    // The line under the pointer is shaded, and only the line that was pressed runs.
    yard.click(elsin, true);
    yard.screens.hover(yard.centre("2").x, yard.centre("2").y);
    OA_CHECK(yard.at("MenuShade").y == yard.at("2").y && yard.at("MenuShade").height == 20);
    yard.press(yard.centre("1"));
    yard.release(yard.centre("2"));
    OA_CHECK(yard.on(kMenu));
    yard.sounds.clear();
    yard.click("2");
    OA_CHECK(yard.on(kConsole) && yard.sounds == Rows{"menubutton.wav"});
    OA_CHECK(shade(locked) == 0xbe);
    yard.say("just us");
    check_said(1, 11, 9, "<Eg95> just us");
    yard.click(elsin, true);
    OA_CHECK(captions()[1] == "Whisper UnLock");
    yard.click("2");
    yard.say("everyone");
    check_said(1, 11, 0, "everyone");

    yard.click(elsin, true);
    yard.click("3");
    OA_CHECK(shade(silenced) == 0x32);
    yard.click(elsin, true);
    OA_CHECK(captions()[2] == "Un-Mute User");
    yard.click("3");
    yard.click(elsin, true);
    OA_CHECK(captions()[2] == "Mute User");
    yard.click("1");
    OA_CHECK(yard.on(kProfile));
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole));
}

/// A page by name from the people window.
void check_page_by_name(Yard& yard) {
    yard.click("PageAction");
    OA_CHECK(yard.on(kPage));
    OA_CHECK(yard.find("PageAll") == nullptr);
    OA_CHECK(yard.find("invisostatic") == nullptr);
    yard.screens.type("A name far too long");
    OA_CHECK(yard.typed("Name") == "A name far too ");
    for (int i = 0; i < 15; ++i)
        yard.key(kBackspace);
    yard.screens.type("elsin");
    OA_CHECK(yard.at("Okay").state == 0);
    const int before = sent_count(ReplayRequest::page);
    yard.key(kEnter);
    OA_CHECK(sent_count(ReplayRequest::page) == before);
    yard.key(kTab);
    yard.screens.type("Ready?");
    yard.key(kEnter);
    const ReplaySent page = last_sent(ReplayRequest::page);
    OA_CHECK(std::string(page.name) == "elsin" && std::string(page.text) == "Ready?");
    // The next page starts with the last one's name, and Cancel sends nothing.
    yard.click("PageAction");
    OA_CHECK(yard.typed("Name") == "elsin" && yard.typed("Message").empty());
    yard.click("Message");
    yard.screens.type("never mind");
    OA_CHECK(yard.typed("Message") == "never mind");
    yard.click("Cancel");
    OA_CHECK(sent_count(ReplayRequest::page) == before + 1);
    OA_CHECK(yard.on(kConsole));
}

/// The gathering list: areas open and close, and choosing a gathering goes there.
void check_gatherings(Yard& yard) {
    yard.click("Gatherings");
    OA_CHECK(yard.at("Gatherings").state == 1 && yard.at("People").state == 2);
    OA_CHECK(
        yard.rows("ChatRoomList") == (Rows{
                                         "Halls of Darien",
                                         "Anvil",
                                         "20",
                                         "Great Hall",
                                         "3",
                                         "Locked Tower",
                                         "1",
                                         "Shut Gate",
                                         "5",
                                         "Tournament Halls"
                                     })
    );
    // The gathering the player is in has a lighter font.
    const auto& cells = yard.at("ChatRoomList").children;
    OA_CHECK(cells[4].font.name.text == "Times New Roman (100).gaf");
    OA_CHECK(cells[2].font.name.text == "B_Times New Roman (100).gaf");
    OA_CHECK(cells[3].x == 552 && cells[3].width == 22);

    yard.click(yard.row("ChatRoomList", 3));
    OA_CHECK(yard.on("oa_by_gathering_password"));
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole));
    yard.click(yard.row("ChatRoomList", 2));
    OA_CHECK(sent_count(ReplayRequest::switch_room) == 0);

    // One that turns the player away brings them back to the last.
    yard.click(yard.row("ChatRoomList", 4));
    yard.step();
    OA_CHECK(
        yard.text("Message") == "Failed to enter Gathering.\nReturning to Previous Gathering."
    );
    yard.click("Ok");
    yard.step();
    // Entering again brings the page again.
    OA_CHECK(yard.text("Message") == "Page from Kirenna: will you join us?");
    yard.click("Ok");
    OA_CHECK(yard.on(kConsole) && yard.text("GatheringName") == "Great Hall");
    OA_CHECK(yard.rows("ChatRoomList")[4] == "3");

    yard.click(yard.row("ChatRoomList", 5));
    yard.step();
    OA_CHECK(yard.rows("ChatRoomList").size() == 12);
    yard.click(yard.row("ChatRoomList", 6));
    const ReplaySent moved = last_sent(ReplayRequest::switch_room);
    OA_CHECK(moved.area_id == 2 && moved.room_id == 21);
    OA_CHECK(moved.old_area_id == 1 && moved.old_room_id == 11);
    yard.step();
    OA_CHECK(yard.text("GatheringName") == "Veruna Docks");
    const Rows lines = yard.rows("ChatResults");
    OA_CHECK(lines[lines.size() - 2] == "<Entered Gathering: Veruna Docks>");
    OA_CHECK(lines.back() == "elsin: There you are.");
    OA_CHECK(
        yard.rows("ChatRoomList") ==
        (Rows{"Halls of Darien", "Tournament Halls", "Veruna Docks", "2"})
    );
    yard.click("People");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"elsin", "oa_check"}));
    yard.say("Here I am");
    check_said(2, 21, 0, "Here I am");
}

/// The chat list's slider, buttons and wheel, and the end it keeps to.
void check_scrolling(Yard& yard) {
    for (int i = 0; i < 12; ++i)
        yard.say("+sortpeoplebyname");
    OA_CHECK(yard.rows("ChatResults") == Rows(12, "<Sorting people list by Name>"));
    OA_CHECK(yard.screens.wheel(100, 200, -3));
    OA_CHECK(yard.rows("ChatResults")[2] == "elsin: There you are.");
    // Beside the list and above it the wheel does nothing.
    OA_CHECK(!yard.screens.wheel(20, 200, -3) && !yard.screens.wheel(100, 100, -3));
    // A new line leaves the rows alone while the player reads above the end.
    yard.say("+sortpeoplebyrank");
    OA_CHECK(yard.rows("ChatResults")[2] == "elsin: There you are.");
    const Point down = {368, 338}, up = {368, 151};
    yard.click(down);
    OA_CHECK(yard.rows("ChatResults")[1] == "elsin: There you are.");
    yard.click(up);
    OA_CHECK(yard.rows("ChatResults")[2] == "elsin: There you are.");
    OA_CHECK(yard.screens.wheel(100, 200, -100));
    OA_CHECK(yard.rows("ChatResults").front().starts_with("<Welcome to the TA Kingdoms"));
    OA_CHECK(yard.screens.wheel(100, 200, 100));
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Rank>");
    // At the end again, the list follows what is said.
    yard.say("+sortpeoplebytime");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Time on>");
}

/// Every control of the console: its help line, its sound and what it does.
void check_every_control(Yard& yard) {
    struct Control {
        const char* name;
        const char* help;
        const char* message;
    };

    constexpr Control controls[] = {
        {"Metagame", "Darien Crusades", "The Darien Crusades are not in this build."},
        {"News", "News and Information", "The news is not in this build."},
        {"Help", "Help", "The online help is not in this build."},
    };
    const auto help = [&](std::string_view control) {
        yard.screens.hover(yard.centre(control).x, yard.centre(control).y);
        return yard.text("HelpText");
    };
    for (const auto& control : controls) {
        OA_CHECK(help(control.name) == control.help);
        yard.sounds.clear();
        yard.click(control.name);
        OA_CHECK(yard.sounds == Rows{"menubutton.wav"});
        OA_CHECK(yard.on(kMessage) && yard.text("Message") == control.message);
        yard.sounds.clear();
        yard.click("Cancel");
        OA_CHECK(yard.sounds == Rows{"cancel.wav"});
        OA_CHECK(yard.on(kConsole));
    }
    OA_CHECK(help("Quickplay") == "Quick Play" && help("Locator") == "Locator");
    yard.click("Gatherings");
    OA_CHECK(help("GatherAction") == "Create a Gathering");
    OA_CHECK(help("Battles") == "Battles");
    yard.click("Battles");
    OA_CHECK(yard.on(kConsole) && yard.find("BattleList") != nullptr);
    OA_CHECK(yard.find("PeopleList") == nullptr && yard.find("GatherAction") == nullptr);
    OA_CHECK(yard.at("Battles").state == 1 && yard.at("People").state == 2);
    yard.click("BattleAction");
    OA_CHECK(yard.on("bybattlehostdialogue"));
    // The box for Creon has a picture for each of its states, and is ticked.
    OA_CHECK(yard.at("Creon_CB").frames.size() == 5 && yard.at("Creon_CB").state == 4);
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole) && yard.find("BattleList") != nullptr);
    yard.click("People");
    OA_CHECK(yard.at("Battles").state == 2 && yard.at("People").state == 1);
    OA_CHECK(help("PageAction") == "Page a Player");

    // A double click opens a person's profile. After a click, letters still go to the chat.
    yard.click(yard.row("PeopleList", 0));
    OA_CHECK(yard.on(kConsole));
    yard.click(yard.row("PeopleList", 0));
    OA_CHECK(yard.on(kProfile));
    yard.key(kEscape);
    yard.click(yard.row("PeopleList", 1));
    yard.screens.type("a");
    yard.click(yard.row("PeopleList", 0));
    yard.key('b');
    OA_CHECK(yard.typed("ChatEntry") == "ab");

    // A button let go elsewhere does nothing.
    OA_CHECK(help("Back") == "Exit Boneyards");
    yard.press(yard.centre("Back"));
    yard.release({300, 200});
    OA_CHECK(yard.on(kConsole));
    yard.click("Back");
    OA_CHECK(yard.on("selectgame") && !yard.screens.in_war_room());
    yard.session.leave();
    OA_CHECK(!yard.session.console().is_open());
    OA_CHECK(yard.dialogue.screen().empty());
}

/// The calls a console makes, written down, with the silenced players it keeps.
struct Service {
    std::vector<std::string> calls{};
    std::vector<uint32_t> silenced{};

    static Service& of(void* user) { return *static_cast<Service*>(user); }

    [[nodiscard]] oa::boneyards::BoneyardsService table() {
        using oa::boneyards::ServiceResult;
        oa::boneyards::BoneyardsService t{};
        t.user = this;
        t.request_areas = [](void* user, uint32_t mask, uint32_t area) {
            of(user).calls.push_back("areas " + std::to_string(mask) + " " + std::to_string(area));
            return ServiceResult{};
        };
        t.request_room_list = [](void* user, uint32_t area) {
            of(user).calls.push_back("list " + std::to_string(area));
            return ServiceResult{};
        };
        t.enter_battles = [](void* user, uint32_t area) {
            of(user).calls.push_back("battles " + std::to_string(area));
            return ServiceResult{};
        };
        t.leave_battles = [](void* user, uint32_t area) {
            of(user).calls.push_back("leave battles " + std::to_string(area));
            return ServiceResult{};
        };
        t.join_room = [](void* user, uint32_t area, uint32_t room, const char*, const char* name) {
            of(user).calls.push_back(
                "join " + std::to_string(area) + " " + std::to_string(room) + " " + name
            );
            return ServiceResult{};
        };
        t.switch_room = [](void* user,
                           uint32_t area,
                           uint32_t room,
                           const char*,
                           uint32_t old_area,
                           uint32_t old_room,
                           const char* name) {
            of(user).calls.push_back(
                "switch " + std::to_string(area) + " " + std::to_string(room) + " from " +
                std::to_string(old_area) + " " + std::to_string(old_room) + " " + name
            );
            return ServiceResult{};
        };
        t.request_profile = [](void* user,
                               uint32_t id,
                               oa::boneyards::ProfileCallback,
                               oa::boneyards::LadderCallback,
                               void*) {
            of(user).calls.push_back("profile " + std::to_string(id));
            return ServiceResult{};
        };
        t.peoplelist_contains = [](void* user, const char*, uint32_t id) {
            return std::ranges::count(of(user).silenced, id) != 0;
        };
        t.peoplelist_insert = [](void* user, const char*, uint32_t id) {
            of(user).silenced.push_back(id);
        };
        t.peoplelist_erase = [](void* user, const char*, uint32_t id) {
            std::erase(of(user).silenced, id);
        };
        return t;
    }
};

/// What the client reports, one report at a time, with no session behind the console.
void check_reports(oa::AssetStore& store) {
    Service service;
    WarConsole console;
    ProfileDialogues profiles;
    Gatherings gatherings;
    BattleDialogues battles;
    FrontDialogue under(gatherings, console);
    FrontDialogue front(profiles, under);
    Stage stage(store, front, [&](uint32_t now) { console.pump(now); });
    oa::boneyards::SessionRecord record{};
    record.user_id = 1;
    const auto table = service.table();
    profiles.bind(&table);
    profiles.set_player(1);
    const auto calls = [&] { return std::exchange(service.calls, {}); };
    const auto member = [&](uint32_t id, const std::string& who, int32_t icon) {
        console.room_member(false, id, who.c_str(), 1, icon, 1, "A");
        stage.step(1);
    };

    // Closed, it shows nothing and keeps nothing.
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole"));
    console.chat_message(7, "early");
    console.alert({1, "early", 0, ""});
    console.room_entered(0);

    battles.open(table, 2);
    console.open(table, record, profiles, battles, gatherings);
    OA_CHECK(calls() == (Rows{"battles 2", "areas 8192 0", "list 1"}));
    // A message that is there before the console waits until the console stands.
    console.alert({1, "The yard closes at noon.", 7, ""});
    stage.step(1);
    OA_CHECK(stage.find("GatheringName") != nullptr && stage.text("GatheringName") == "War Room");
    stage.step(1);
    OA_CHECK(stage.on(kMessage) && stage.text("Message") == "The yard closes at noon.");
    // It is no page, so it has no reply.
    OA_CHECK(stage.at("Reply").width == 0);
    stage.key(kEnter);
    OA_CHECK(stage.on(kConsole));

    // The gathering is entered when the list of its own area is complete.
    console.area_listed(1, "Halls");
    console.room_listed(false, {1, 11, "Great Hall", 2}, false);
    console.room_listed(false, {2, 21, "Docks", 2}, true);
    OA_CHECK(calls().empty());
    console.room_listed(false, {1, 12, "Anvil", 3}, true);
    OA_CHECK(calls() == Rows{"join 1 12 Anvil"});
    console.room_entered(0);
    // The battles are those of the gathering's area.
    OA_CHECK(calls() == (Rows{"leave battles 2", "battles 1"}));
    // A click, then the keys, choose a battle.
    oa::boneyards::BattleListing battle{};
    battle.forming = 1;
    for (const char* name : {"Dusk", "Dawn"}) {
        battle.game_id = battle.name = name;
        battles.on_listed(battle);
    }
    stage.click("Battles");
    OA_CHECK(stage.rows("BattleList") == (Rows{"Dawn", "Dusk"}));
    stage.click(stage.row("BattleList", 0));
    OA_CHECK(battles.lists()[0].selected == 0);
    constexpr int32_t key_down = 0x40000051;
    stage.key(key_down);
    OA_CHECK(battles.lists()[0].selected == 1);
    stage.click("People");
    member(1, "me", 5);
    // An answer nobody waits for changes nothing.
    console.room_entered(0);
    stage.step(1);
    OA_CHECK(stage.text("GatheringName") == "Anvil" && stage.rows("PeopleList") == Rows{"me"});
    stage.step(1);
    OA_CHECK(!stage.changed);

    // A gathering without a number was not made, and its dialogue stays.
    gatherings.create();
    console.room_created(1, 0, "");
    OA_CHECK(gatherings.screen() == "bygatheringcreatedialogue");
    OA_CHECK(gatherings.take_notice().text == "The gathering could not be created.");
    gatherings.dismiss();
    OA_CHECK(calls().empty());

    // Alone in a gathering, the player leaves it empty.
    stage.click("Gatherings");
    OA_CHECK(stage.rows("ChatRoomList") == (Rows{"Halls", "Anvil", "1", "Great Hall", "2"}));
    // The right button opens the menu of a gathering, which closes with it. An area has none.
    stage.click(stage.row("ChatRoomList", 0), true);
    OA_CHECK(stage.on(kConsole));
    stage.click(stage.row("ChatRoomList", 2), true);
    OA_CHECK(stage.on(kMenu) && calls().empty());
    console.room_listed(true, {1, 13}, false);
    stage.step(1);
    OA_CHECK(stage.on(kMenu));
    console.room_listed(true, {1, 11}, false);
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("ChatRoomList") == (Rows{"Halls", "Anvil", "1"}));
    console.room_listed(false, {1, 11, "Great Hall", 2}, false);
    stage.step(1);
    stage.click(stage.row("ChatRoomList", 2));
    OA_CHECK(calls() == Rows{"switch 1 11 from 1 12 Great Hall"});
    // A second choice waits for the first one's answer.
    stage.click(stage.row("ChatRoomList", 1));
    OA_CHECK(calls().empty());
    console.room_entered(0);
    stage.step(1);
    OA_CHECK(stage.rows("ChatRoomList") == (Rows{"Halls", "Anvil", "0", "Great Hall", "0"}));
    stage.click("People");

    member(7, "Kirenna", 9);
    console.chat_message(7, "Hail");
    stage.step(1);
    OA_CHECK(stage.rows("ChatResults").back() == "Kirenna: Hail");
    console.chat_message(8, "Who?");
    stage.step(1);
    OA_CHECK(stage.rows("ChatResults").back() == "UNK: Who?");
    // A report without words, a ticker line, and a silenced player show nothing.
    console.chat_message(7, nullptr);
    console.alert({2, nullptr, 7, ""});
    console.alert({0, "ticker", 0, ""});
    service.silenced = {7};
    console.chat_message(7, "Hello?");
    console.alert({2, "Page from Kirenna", 7, ""});
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("ChatResults").back() == "UNK: Who?");
    service.silenced.clear();

    // The menu closes when its person leaves, and only then.
    member(5, "Abel", 9);
    // Equal ranks stay in the order they came.
    stage.say("+sortpeoplebyrank");
    OA_CHECK(stage.rows("PeopleList") == (Rows{"Kirenna", "Abel"}));
    stage.say("+sortpeoplebyname");
    OA_CHECK(stage.rows("PeopleList") == (Rows{"Abel", "Kirenna"}));
    OA_CHECK(!front.holds(kMenu) && front.holds(kConsole));
    stage.click(stage.row("PeopleList", 1), true);
    OA_CHECK(front.holds(kMenu));
    console.room_member(true, 5, "Abel", 1, 9, 1, "A");
    stage.step(1);
    OA_CHECK(stage.on(kMenu));
    console.room_member(true, 7, "Kirenna", 1, 9, 1, "A");
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("PeopleList").empty());

    // Fifteen people are three more than the list shows: the wheel, the buttons and the thumb.
    for (uint32_t id = 10; id < 25; ++id)
        member(id, "Player " + std::to_string(id), 1);
    const auto first = [&] { return stage.rows("PeopleList").front(); };
    OA_CHECK(first() == "Player 10" && stage.rows("PeopleList").size() == 12);
    OA_CHECK(stage.screens.wheel(480, 200, 2));
    OA_CHECK(first() == "Player 12");
    const Point down{587, 338};
    stage.click(down);
    OA_CHECK(first() == "Player 13");
    stage.click({587, 151});
    OA_CHECK(first() == "Player 12");
    // The few lines of the chat leave its own slider idle.
    OA_CHECK(stage.at("decbutton").x < 400 && stage.at("decbutton").state == 0);
    // A name wider than its room is cut.
    member(9, "A name that no row of this list has the room to show", 1);
    OA_CHECK(stage.screens.wheel(480, 200, -100));
    OA_CHECK(first().size() > 5 && first().size() < 40 && first().starts_with("A name"));
    member(7, "Kirenna", 1);

    // The menu of a person near the right edge stays on the screen.
    stage.click({585 - 12, 141 + 8}, true);
    OA_CHECK(stage.on(kMenu) && stage.screens.panels().back().x == 640 - 132);
    OA_CHECK(stage.screens.panels().back().y == 149);
    stage.key(kEscape);

    // The menu's first line and a double click ask for that person's profile.
    (void)calls();
    const Point person = stage.row("PeopleList", 1);
    stage.click(person, true);
    stage.click("1");
    OA_CHECK(stage.on(kProfile) && calls() == Rows{"profile 7"});

    // What happens meanwhile shows on the console behind the profile.
    console.chat_message(7, "Behind you");
    stage.step(1);
    OA_CHECK(stage.on(kProfile) && stage.rows("ChatResults").back() == "Kirenna: Behind you");

    // Opened again, the console starts afresh.
    console.close();
    profiles.dismiss();
    stage.step(1);
    OA_CHECK(stage.on("byupdateconsole") && !console.is_open());
    console.open(table, record, profiles, battles, gatherings);
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("PeopleList").empty());
}

/// An installation whose console screen is damaged says so once and shows no console.
void check_damaged(const std::filesystem::path& installed) {
    const auto folder = oa::test::make_scratch_directory("oa-kingdoms-war-damaged");
    std::filesystem::create_directories(folder / "guis");
    {
        std::ofstream out(folder / "guis" / "bywarconsole.gui", std::ios::binary);
        out << "damaged";
    }
    {
        oa::AssetStore store(std::vector{folder, installed});
        store.discover(oa::kingdoms_discovery_plan());
        Service service;
        WarConsole console;
        ProfileDialogues profiles;
        Gatherings gatherings;
        BattleDialogues battles;
        Stage stage(store, console, [&](uint32_t now) { console.pump(now); });
        console.open(service.table(), {}, profiles, battles, gatherings);
        stage.step(1);
        OA_CHECK(stage.screens.notice() == "Could not open bywarconsole");
        OA_CHECK(console.screen().empty());
        stage.step(1);
        OA_CHECK(stage.on("byupdateconsole"));
    }
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

/// A player no gathering takes: the first area's is tried last, then only the way out is left.
void check_refused(oa::AssetStore& store) {
    // The dossier takes four frames, the lists another, and the answer twenty more.
    Yard yard(store, kRefused, 8);
    OA_CHECK(yard.on(kConsole));
    if (!yard.on(kConsole))
        return;
    const auto turn = [&] { return yard.at("Back").frames[2].frame; };
    const int32_t first = turn();
    OA_CHECK(first >= 3 && first <= 0x15);
    yard.step(1);
    OA_CHECK(turn() == (first == 0x15 ? 3 : first + 1) && yard.changed);
    OA_CHECK(yard.text("GatheringName") == "War Room");
    // An ordinary account has no Quick Play until its release.
    if (OA_BONEYARDS_QUICKPLAY_RELEASED == 0) {
        OA_CHECK(yard.at("Quickplay").state == 0);
        yard.screens.hover(yard.centre("Quickplay").x, yard.centre("Quickplay").y);
        OA_CHECK(yard.text("HelpText") == "Quick Play (Coming Soon)");
        yard.click("Quickplay");
        OA_CHECK(yard.on(kConsole));
    }

    yard.step(50);
    OA_CHECK(yard.text("Message") == "Failed to enter Gathering.\nReturning to default gathering.");
    yard.click("Ok");
    OA_CHECK(
        yard.text("Message") == "The Boneyards is too busy right now.\nPlease try again, later."
    );
    yard.click("Ok");
    OA_CHECK(yard.on("selectgame"));
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room console");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    check_damaged(folder);
    check_reports(store);
    check_refused(store);
    Yard yard(store, kReplay, 16);
    check_arrival(yard);
    if (yard.on(kConsole)) {
        check_typing(yard);
        check_person_menu(yard);
        check_page_by_name(yard);
        check_gatherings(yard);
        check_scrolling(yard);
        check_every_control(yard);
    }
    return oa::test::check_exit_status();
}
