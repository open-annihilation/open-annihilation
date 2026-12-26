// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room console on the game's multiplayer screens, driven by a Rover
// replay through the War Room session. Everything is done with the pointer and
// the keys, and what is sent is read from the replay.

#include "oa/base/rand15.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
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
#include <span>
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
using oa::boneyards::kingdoms_ui_screens_by_houses::HouseDialogues;
using oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues;
using oa::boneyards::kingdoms_ui_screens_by_war::WarConsole;
using oa::boneyards::kingdoms_warroom::FrontDialogue;
using namespace oa::boneyards::war_room_stage;

constexpr const char* kReplay = OA_WAR_CONSOLE_TEST_DATA "/kingdoms_war_console.replay";
constexpr const char* kRefused = OA_WAR_CONSOLE_TEST_DATA "/kingdoms_war_refused.replay";
constexpr int32_t kBackspace = 8, kTab = 9;
constexpr int32_t kRight = 0x4000004f, kLeft = 0x40000050;

constexpr const char* kConsole = "bywarconsole";
constexpr const char* kPage = "bywarplayerpagedialogue";
constexpr const char* kMessage = "bypagemessagedialogue";
constexpr const char* kMenu = "rc3line";
constexpr const char* kProfile = "byviewprofiledialogue";

/// The server the replay logs in to, over the gatherings.
constexpr const char* kServer = "CorePrime (Alpha)";

/// The cells of a person's row.
enum PersonCell : std::size_t { chosen, locked, rank, name, latency, silenced, person_cells };

/// A stage on a replayed session.
struct Yard : private Replayed, public Stage {
    using Replayed::session;

    Yard(oa::AssetStore& files, const char* replay, int frames)
        : Replayed(replay), Stage(
                                files,
                                session.dialogue(),
                                [this](uint32_t now) { session.pump(now); },
                                [this] { return &session.dialogue(); }
                            ) {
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
    OA_CHECK(yard.text("GatheringName") == "War Room: great hall");
    // The strip at the top shows the first of the installed pictures.
    const Widget& strip = yard.at("AdBanner");
    const auto face = static_cast<std::size_t>(strip.state);
    OA_CHECK(face < strip.frames.size());
    if (face < strip.frames.size())
        OA_CHECK(
            strip.frames[face].sequence.text == "BYAdBanners" && strip.frames[face].frame == 0
        );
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
    // The first line takes three rows. The further ones are set in.
    const Rows rows = yard.rows("ChatResults");
    OA_CHECK(rows.size() > 3 && rows[1].starts_with("  BETA.") && rows[2].starts_with("  corner"));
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

    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "elsin", "Kirenna", "oa_check"}));
    const auto& cells = yard.at("PeopleList").children;
    OA_CHECK(cells.size() == 4 * person_cells);
    // The battles' line stands at the list's edge, in the letters of the chat.
    OA_CHECK(cells[name].x == 432 && cells[name].y == 141 && cells[rank].frames.empty());
    OA_CHECK(cells[name].font.name.text == "Times New Roman (100).gaf");
    const auto people = std::span(cells).subspan(person_cells);
    OA_CHECK(people[rank].frames[0].frame == 3);
    OA_CHECK(people[rank].x == 432 && people[rank].y == 161);
    OA_CHECK(people[name].x == 446 && people[name].y == 158);
    OA_CHECK(people[latency].frames[0].sequence.text == "Latency_Icons");
    OA_CHECK(people[latency].frames[0].frame == 1);
    OA_CHECK(people[latency].x == 562 && people[latency].y == 161);
    OA_CHECK(people[person_cells + rank].frames[0].frame == 9);
    OA_CHECK(people[person_cells + rank].y == 178);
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

    // A long line keeps 255 characters. The caret is in the entry at its end,
    // though the lists had the pointer last.
    const std::string many(300, 'x');
    yard.screens.type(many);
    OA_CHECK(yard.screens.shown_text(yard.at("ChatEntry")) == many.substr(0, 255));
    OA_CHECK(yard.screens.caret_in(yard.at("ChatEntry")) == 255U);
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
    // Nobody is answered, so the box has OK alone.
    OA_CHECK(yard.on("ok"));
    OA_CHECK(yard.text("Message") == "User 'nobody' not found in this chat room.");
    yard.key(kEnter);
    OA_CHECK(yard.on(kConsole));

    yard.say("+page Kirenna wait for me");
    const ReplaySent page = last_sent(ReplayRequest::page);
    OA_CHECK(std::string(page.name) == "Kirenna" && page.target_user_id == 0);
    OA_CHECK(std::string(page.text) == "wait for me");

    yard.say("+sortpeoplebyrank");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Rank>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "Kirenna", "oa_check", "elsin"}));
    yard.say("+SortPeopleByTime");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Time on>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "oa_check", "Kirenna", "elsin"}));
    yard.say("+sortpeoplebyname");
    OA_CHECK(yard.rows("ChatResults").back() == "<Sorting people list by Name>");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "elsin", "Kirenna", "oa_check"}));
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
    // The battles' line has no menu.
    yard.click(yard.row("PeopleList", 0), true);
    OA_CHECK(yard.on(kConsole));
    const Point elsin = yard.row("PeopleList", 1);
    yard.click(elsin, true);
    OA_CHECK(yard.on(kMenu));
    const Widget& menu = yard.screens.panels().back();
    OA_CHECK(menu.x == elsin.x && menu.y == elsin.y);
    OA_CHECK(captions() == (Rows{"View Profile", "Whisper Lock", "Mute User"}));
    // The chosen person's row is shaded under the menu.
    const auto shade = [&](PersonCell cell) {
        const Widget& w = yard.at("PeopleList").children.at(person_cells + cell);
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
    // The boxes stand where the original's do.
    const auto stands = [&](int32_t x, int32_t y) {
        const Widget& box = yard.screens.panels().back();
        return box.x == x && box.y == y;
    };
    OA_CHECK(stands(77, 119));
    OA_CHECK(yard.find("PageAll") == nullptr);
    OA_CHECK(yard.find("invisostatic") == nullptr);
    // The line at the bottom tells what each entry is for.
    for (const auto& [entry, tells] :
         {std::pair{"Name", "Recipient of Message"}, {"Message", "Message to Send"}}) {
        yard.screens.hover(yard.centre(entry).x, yard.centre(entry).y);
        OA_CHECK(yard.text("HelpText") == tells);
    }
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
                                         kServer,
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
    // Five cells a row: the server's, the area's, then the gatherings'.
    const auto& cells = yard.at("ChatRoomList").children;
    OA_CHECK(cells[15 + 3].font.name.text == "Times New Roman (100).gaf");
    OA_CHECK(cells[10 + 3].font.name.text == "B_Times New Roman (100).gaf");
    OA_CHECK(cells[10 + 4].x == 552 && cells[10 + 4].width == 22);

    yard.click(yard.row("ChatRoomList", 4));
    OA_CHECK(yard.on("oa_by_gathering_password"));
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole));
    yard.click(yard.row("ChatRoomList", 3));
    OA_CHECK(sent_count(ReplayRequest::leave_room) == 0);
    OA_CHECK(sent_count(ReplayRequest::enter_room) == 1);

    // One that turns the player away brings them back to the last.
    yard.click(yard.row("ChatRoomList", 5));
    yard.step();
    OA_CHECK(
        yard.text("Message") == "Failed to enter Gathering.\nReturning to Previous Gathering."
    );
    yard.click("Ok");
    yard.step();
    // Entering again brings the page again.
    OA_CHECK(yard.text("Message") == "Page from Kirenna: will you join us?");
    yard.click("Ok");
    OA_CHECK(yard.on(kConsole) && yard.text("GatheringName") == "War Room: great hall");
    OA_CHECK(yard.rows("ChatRoomList")[5] == "3");

    yard.click(yard.row("ChatRoomList", 6));
    yard.step();
    OA_CHECK(yard.rows("ChatRoomList").size() == 13);
    yard.click(yard.row("ChatRoomList", 7));
    const ReplaySent moved = last_sent(ReplayRequest::enter_room);
    OA_CHECK(moved.area_id == 2 && moved.room_id == 21);
    const ReplaySent left = last_sent(ReplayRequest::leave_room);
    OA_CHECK(left.area_id == 1 && left.room_id == 11);
    OA_CHECK(sent_count(ReplayRequest::switch_room) == 0);
    yard.step();
    OA_CHECK(yard.text("GatheringName") == "War Room: veruna docks");
    const Rows lines = yard.rows("ChatResults");
    OA_CHECK(lines[lines.size() - 2] == "<Entered Gathering: Veruna Docks>");
    OA_CHECK(lines.back() == "elsin: There you are.");
    OA_CHECK(
        yard.rows("ChatRoomList") ==
        (Rows{kServer, "Halls of Darien", "Tournament Halls", "Veruna Docks", "2"})
    );
    yard.click("People");
    OA_CHECK(yard.rows("PeopleList") == (Rows{"No Battles", "elsin", "oa_check"}));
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
        const char* screen;
    };

    constexpr Control controls[] = {
        {"News", "News and Information", "bynniconsole"},
        {"Help", "Help", "byhelpconsole"},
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
        OA_CHECK(yard.on(control.screen) && !yard.session.console().is_open());
        // The way back enters the last gathering again.
        yard.click("WarRoom");
        yard.step(4);
        OA_CHECK(yard.on(kConsole) && yard.text("GatheringName") == "War Room: veruna docks");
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
    OA_CHECK(yard.screens.panels().back().x == 77 && yard.screens.panels().back().y == 68);
    // All four kinds of battle show at once.
    OA_CHECK(yard.at("GameType").item_count == 4 && yard.at("GameType").last_row == 3);
    // The box for Creon has a picture for each of its states, and is ticked.
    OA_CHECK(yard.at("Creon_CB").frames.size() == 5 && yard.at("Creon_CB").state == 4);
    yard.key(kEscape);
    OA_CHECK(yard.on(kConsole) && yard.find("BattleList") != nullptr);
    yard.click("People");
    OA_CHECK(yard.at("Battles").state == 2 && yard.at("People").state == 1);
    OA_CHECK(help("PageAction") == "Page a Player");

    // A double click opens a person's profile. After a click, letters still go to the chat.
    yard.click(yard.row("PeopleList", 1));
    OA_CHECK(yard.on(kConsole));
    yard.click(yard.row("PeopleList", 1));
    OA_CHECK(yard.on(kProfile));
    yard.key(kEscape);
    yard.click(yard.row("PeopleList", 2));
    yard.screens.type("a");
    yard.click(yard.row("PeopleList", 1));
    yard.key('b');
    OA_CHECK(yard.typed("ChatEntry") == "ab");

    // The Crusades button opens the meta console, which says at once that a
    // session with no territory map has no Crusades; its public War Room
    // button returns here.
    OA_CHECK(help("Metagame") == "Darien Crusades");
    yard.click("Metagame");
    OA_CHECK(
        yard.on("ok") &&
        yard.text("Message") == "The Crusades service is not available in this build."
    );
    yard.click("Ok");
    OA_CHECK(yard.on("bymetaconsole"));
    yard.click("WarRoom");
    OA_CHECK(yard.on("bymetaleave"));
    yard.click("Ok");
    yard.step(4);
    // Out of the Crusades the player enters the first gathering, whose recording pages again.
    OA_CHECK(yard.text("Message") == "Page from Kirenna: will you join us?");
    yard.sounds.clear();
    yard.click("Cancel");
    OA_CHECK(yard.sounds == Rows{"cancel.wav"});
    OA_CHECK(yard.on(kConsole));
    // A button let go elsewhere does nothing.
    OA_CHECK(help("Back") == "Exit Boneyards");
    yard.press(yard.centre("Back"));
    yard.release({300, 200});
    OA_CHECK(yard.on(kConsole));
    // Escape closes the box in front. Pressed again it does nothing: only Back leaves.
    yard.click("PageAction");
    OA_CHECK(yard.on(kPage));
    for (int press = 0; press < 3; ++press) {
        yard.key(kEscape);
        OA_CHECK(yard.on(kConsole) && yard.session.console().is_open());
    }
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

    struct Asked {
        oa::boneyards::ProfileCallback profile{};
        void* context{};
    };

    std::vector<Asked> asked{}; ///< the profiles asked for, which the test answers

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
        t.join_room =
            [](void* user, uint32_t area, uint32_t room, const char* password, const char* name) {
                of(user).calls.push_back(
                    "join " + std::to_string(area) + " " + std::to_string(room) + " " + name +
                    (password != nullptr ? std::string(" by ") + password : "")
                );
                return ServiceResult{};
            };
        // A battle's dialogue asks for its intel; no check here needs the answer.
        t.get_battle = [](void*, uint32_t, const char*) { return ServiceResult{}; };
        t.join_game = [](void* user, uint32_t area, const char* game, const char* password) {
            of(user).calls.push_back(
                "battle " + std::to_string(area) + " " + game +
                (password != nullptr ? std::string(" by ") + password : "")
            );
            return ServiceResult{};
        };
        t.leave_room = [](void* user, uint32_t area, uint32_t room) {
            of(user).calls.push_back("leave " + std::to_string(area) + " " + std::to_string(room));
            return ServiceResult{};
        };
        t.request_profile = [](void* user,
                               uint32_t id,
                               oa::boneyards::ProfileCallback profile,
                               oa::boneyards::LadderCallback,
                               void* context) {
            of(user).calls.push_back("profile " + std::to_string(id));
            of(user).asked.push_back({profile, context});
            return ServiceResult{};
        };
        t.set_affiliation = [](void* user, int32_t side) {
            of(user).calls.push_back("side " + std::to_string(side));
            return ServiceResult{};
        };
        t.set_house_member_info = [](void* user, const char* type, uint32_t id, uint32_t house) {
            of(user).calls.push_back(
                std::string(type) + " " + std::to_string(id) + " " + std::to_string(house)
            );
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
    HouseDialogues houses;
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

    battles.open(table, 0);
    console.request_login_areas(table);
    OA_CHECK(calls() == Rows{"areas 8192 0"});
    // The area can arrive before the login's own profile.
    console.area_listed(1, "Halls of Darien");
    console.open(table, record, profiles, battles, gatherings, houses);
    // Neither the areas nor the profile are asked for twice.
    OA_CHECK(calls() == Rows{"list 1"});
    // A message that is there before the console waits until the console stands.
    console.alert({1, "The yard closes at noon.", 7, ""});
    stage.step(1);
    OA_CHECK(stage.find("GatheringName") != nullptr && stage.text("GatheringName") == "War Room");
    stage.step(1);
    // It is no page, so the box has OK alone.
    OA_CHECK(stage.on("ok") && stage.text("Message") == "The yard closes at noon.");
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
    // The battles are those of the gathering, not of its area.
    OA_CHECK(calls() == Rows{"battles 12"});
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
    OA_CHECK(
        stage.text("GatheringName") == "War Room: anvil" &&
        stage.rows("PeopleList") == (Rows{"2 Battles", "me"})
    );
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
    OA_CHECK(calls() == (Rows{"leave 1 12", "leave battles 12", "join 1 11 Great Hall"}));
    // A second choice waits for the first one's answer.
    stage.click(stage.row("ChatRoomList", 1));
    OA_CHECK(calls().empty());
    console.room_entered(0);
    stage.step(1);
    OA_CHECK(stage.rows("ChatRoomList") == (Rows{"Halls", "Anvil", "0", "Great Hall", "0"}));
    stage.click("People");
    // The battles of the last gathering are off the list, and the next one's come.
    OA_CHECK(stage.rows("PeopleList").front() == "No Battles");
    for (const char* name : {"Dusk", "Dawn"}) {
        battle.game_id = battle.name = name;
        battles.on_listed(battle);
    }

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
    OA_CHECK(stage.rows("PeopleList") == (Rows{"2 Battles", "Kirenna", "Abel"}));
    stage.say("+sortpeoplebyname");
    OA_CHECK(stage.rows("PeopleList") == (Rows{"2 Battles", "Abel", "Kirenna"}));
    OA_CHECK(!front.holds(kMenu) && front.holds(kConsole));
    stage.click(stage.row("PeopleList", 2), true);
    OA_CHECK(front.holds(kMenu));
    console.room_member(true, 5, "Abel", 1, 9, 1, "A");
    stage.step(1);
    OA_CHECK(stage.on(kMenu));
    console.room_member(true, 7, "Kirenna", 1, 9, 1, "A");
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("PeopleList") == Rows{"2 Battles"});
    // The line follows the battles.
    battle.change = 1;
    battles.on_listed(battle);
    stage.step(1);
    OA_CHECK(stage.rows("PeopleList") == Rows{"1 Battle"});

    // Fifteen people and the battles' line are four more than the list shows: the wheel, the
    // buttons and the thumb.
    for (uint32_t id = 10; id < 25; ++id)
        member(id, "Player " + std::to_string(id), 1);
    const auto first = [&] { return stage.rows("PeopleList").front(); };
    OA_CHECK(first() == "1 Battle" && stage.rows("PeopleList").size() == 12);
    OA_CHECK(stage.screens.wheel(480, 200, 2));
    OA_CHECK(first() == "Player 11");
    const Point down{587, 338};
    stage.click(down);
    OA_CHECK(first() == "Player 12");
    stage.click({587, 151});
    OA_CHECK(first() == "Player 11");
    // The few lines of the chat leave its own slider idle.
    OA_CHECK(stage.at("decbutton").x < 400 && stage.at("decbutton").state == 0);
    // A name wider than its room is cut.
    member(9, "A name that no row of this list has the room to show", 1);
    OA_CHECK(stage.screens.wheel(480, 200, -100));
    OA_CHECK(stage.screens.wheel(480, 200, 1));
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
    console.open(table, record, profiles, battles, gatherings, houses);
    stage.step(1);
    OA_CHECK(stage.on(kConsole) && stage.rows("PeopleList") == Rows{"No Battles"});
}

/// The rows of the gathering list: the server's name over them, the arrows of the areas, and
/// the shades of the player's own gathering and of the one whose menu is open.
void check_gathering_rows(oa::AssetStore& store) {
    Service service;
    WarConsole console;
    ProfileDialogues profiles;
    Gatherings gatherings;
    BattleDialogues battles;
    HouseDialogues houses;
    Stage stage(store, console, [&](uint32_t now) { console.pump(now); });
    oa::boneyards::SessionRecord record{};
    record.user_id = 1;
    auto table = service.table();
    table.current_server = [](void*) { return "CorePrime (Alpha)"; };
    const auto calls = [&] { return std::exchange(service.calls, {}); };
    console.open(table, record, profiles, battles, gatherings, houses);
    console.area_listed(1, "Halls");
    console.area_listed(2, "Docks");
    console.room_listed(false, {1, 11, "Great Hall", 2}, false);
    console.room_listed(false, {1, 12, "Anvil", 3}, true);
    console.room_entered(0);
    stage.step(1);
    stage.click("Gatherings");
    OA_CHECK(
        stage.rows("ChatRoomList") ==
        (Rows{"CorePrime (Alpha)", "Halls", "Anvil", "0", "Great Hall", "2", "Docks"})
    );

    enum RoomCell : std::size_t { menu_open, own, arrow, words, people, room_cells };

    const std::size_t cells = stage.at("ChatRoomList").children.size();
    OA_CHECK(cells == 5 * room_cells);
    if (cells != 5 * room_cells)
        return;
    const auto cell = [&](std::size_t row, RoomCell which) -> const Widget& {
        return stage.at("ChatRoomList").children.at(row * room_cells + which);
    };
    const Widget& list = stage.at("ChatRoomList");
    OA_CHECK(cell(0, words).x == list.x + 3 && cell(0, arrow).frames.empty());
    OA_CHECK(cell(0, words).font.name.text == "Times New Roman (100).gaf");
    const auto picture = [&](std::size_t row) {
        const Widget& w = cell(row, arrow);
        return w.frames.empty() ? std::string{} : w.frames[0].sequence.text;
    };
    OA_CHECK(picture(1) == "Icon_Arrow_Down" && picture(4) == "Icon_Arrow_Up");
    OA_CHECK(picture(2).empty() && picture(3).empty());
    OA_CHECK(cell(1, words).x == list.x + 14 && cell(2, words).x == list.x + 17);
    const auto shade = [&](std::size_t row, RoomCell which) {
        const Widget& w = cell(row, which);
        return w.colour.kind == 3 ? w.colour.component[0] : -1;
    };
    OA_CHECK(shade(2, own) == 0xbe && shade(3, own) == -1 && shade(1, own) == -1);
    stage.click(stage.row("ChatRoomList", 3), true);
    OA_CHECK(stage.on(kMenu) && shade(3, menu_open) == 0x50 && shade(2, menu_open) == -1);
    stage.key(kEscape);
    OA_CHECK(shade(3, menu_open) == -1);
    // A line over the gatherings has no menu and is no way in.
    (void)calls();
    stage.click(stage.row("ChatRoomList", 0), true);
    stage.click(stage.row("ChatRoomList", 0));
    OA_CHECK(stage.on(kConsole) && calls().empty());

    // The Crusades territory has no heading among the areas the server sent.
    console.close();
    console.set_crusades(true);
    record.area_id = 8195;
    console.open(table, record, profiles, battles, gatherings, houses);
    console.area_listed(1, "Halls of Darien");
    console.area_listed(2, "Tournament Halls");
    console.room_listed(false, {8195, 1024, "Hall 01", 1}, true);
    console.room_entered(0);
    stage.step(2);
    stage.click("Gatherings");
    OA_CHECK(stage.text("GatheringName") == "War Room: hall 01");
    OA_CHECK(
        stage.rows("ChatRoomList") ==
        (Rows{"CorePrime (Alpha)", "Halls of Darien", "Tournament Halls"})
    );
    OA_CHECK(picture(1) == "Icon_Arrow_Up" && picture(2) == "Icon_Arrow_Up");
}

/// A gathering that turns the player away: the last one is asked for a frame after the answer,
/// because the client forgets a request made while it hands the answer over.
void check_turned_away(oa::AssetStore& store) {
    Service service;
    WarConsole console;
    ProfileDialogues profiles;
    Gatherings gatherings;
    BattleDialogues battles;
    HouseDialogues houses;
    Stage stage(store, console, [&](uint32_t now) { console.pump(now); });
    oa::boneyards::SessionRecord record{};
    record.user_id = 1;
    const auto calls = [&] { return std::exchange(service.calls, {}); };
    battles.open(service.table(), 0);
    console.open(service.table(), record, profiles, battles, gatherings, houses);
    console.area_listed(1, "Halls");
    console.room_listed(false, {1, 11, "Great Hall", 2}, false);
    console.room_listed(false, {1, 12, "Anvil", 3}, true);
    console.room_entered(0);
    stage.step(1);
    stage.click("Gatherings");
    (void)calls();
    stage.click(stage.row("ChatRoomList", 2));
    OA_CHECK(calls() == (Rows{"leave 1 12", "leave battles 12", "join 1 11 Great Hall"}));
    console.room_entered(1);
    OA_CHECK(calls() == Rows{"leave 1 11"});
    stage.step(1);
    OA_CHECK(calls() == Rows{"join 1 12 Anvil"});
    console.room_entered(0);
    stage.step(1);
    OA_CHECK(
        stage.on("ok") &&
        stage.text("Message") == "Failed to enter Gathering.\nReturning to Previous Gathering."
    );
    // The console behind the box shows the gathering entered again.
    OA_CHECK(stage.text("GatheringName") == "War Room: anvil");
    OA_CHECK(stage.rows("ChatResults").back() == "<Entered Gathering: Anvil>");
    stage.key(kEnter);
    OA_CHECK(stage.on(kConsole));
}

/// Leaving the console for a page, the Crusades or a battle leaves the gathering and its
/// battles, once. Coming back enters the last gathering again, unless it was forgotten.
void check_left_and_entered_again(oa::AssetStore& store) {
    Service service;
    WarConsole console;
    ProfileDialogues profiles;
    Gatherings gatherings;
    BattleDialogues battles;
    HouseDialogues houses;
    Stage stage(store, console, [&](uint32_t now) { console.pump(now); });
    oa::boneyards::SessionRecord record{};
    record.user_id = 1;
    const auto table = service.table();
    const auto calls = [&] { return std::exchange(service.calls, {}); };
    const auto open = [&] {
        console.close();
        console.open(table, record, profiles, battles, gatherings, houses);
    };
    const auto list_halls = [&](uint32_t area) {
        (void)calls();
        console.area_listed(area, "Halls");
        console.room_listed(false, {area, 11, "Great Hall", 2}, false);
        console.room_listed(false, {area, 14, "Vault", 0, true}, false);
        console.room_listed(false, {area, 12, "Anvil", 3}, true);
    };
    battles.open(table, 0);
    open();
    list_halls(1);
    OA_CHECK(calls() == Rows{"join 1 12 Anvil"});
    console.room_entered(0);
    console.room_member(false, 7, "Kirenna", 1, 9, 1, "A");
    // A gathering the player makes is entered the same way.
    gatherings.create();
    console.room_created(1, 14, "Vault");
    OA_CHECK(calls() == (Rows{"battles 12", "leave 1 12", "leave battles 12", "join 1 14 Vault"}));
    console.room_entered(0);
    (void)calls();

    console.leave_gathering();
    OA_CHECK(calls() == (Rows{"leave 1 14", "leave battles 14"}));
    // Whoever is still there is no longer listed.
    stage.step(1);
    OA_CHECK(stage.rows("PeopleList") == Rows{"No Battles"});
    console.leave_gathering();
    OA_CHECK(calls().empty());

    // Back in the same area, the last gathering is entered and not the default one.
    open();
    OA_CHECK(calls() == (Rows{"areas 8192 0", "profile 1", "list 1"}));
    list_halls(1);
    OA_CHECK(calls() == Rows{"join 1 14 Vault"});
    // One the player is still entering is left too.
    console.leave_gathering();
    OA_CHECK(calls() == Rows{"leave 1 14"});

    // A confirmation after leaving cannot open the old list.
    console.room_entered(0);
    OA_CHECK(calls().empty());

    // The public list finishes behind the map. Neither chat nor battles reopens.
    console.forget_gathering();
    open();
    (void)calls();
    console.leave_gathering();
    console.forget_gathering();
    console.room_listed(false, {1, 11, "Great Hall", 2}, true);
    console.room_entered(0);
    OA_CHECK(calls().empty());
    console.set_crusades(true);
    record.area_id = 8193;
    console.open(table, record, profiles, battles, gatherings, houses);
    OA_CHECK(calls() == (Rows{"areas 8192 8192", "profile 1", "list 8193"}));
    console.room_listed(false, {8193, 1024, "First Hall", 2}, true);
    console.room_entered(0);
    OA_CHECK(calls() == (Rows{"join 8193 1024 First Hall", "battles 1024"}));
    console.leave_gathering();

    // Out of the Crusades, the default gathering is entered.
    record.area_id = 1;
    console.forget_gathering();
    open();
    list_halls(1);
    OA_CHECK(calls() == Rows{"join 1 12 Anvil"});
}

/// The button at the bottom right leads to Quick Play in the War Room and to
/// the player's house in the Crusades' war room, which an ordinary account
/// does not get.
void check_houses_button(oa::AssetStore& store) {
    const struct {
        bool crusades;
        uint8_t unfinished;
        std::string_view screen;
        Rows calls;
    } cases[] = {
        {true, 1, "bymetawarconsole", {"profile 1"}},
        {true, 0, "bymetawarconsole", {}},
        {false, 1, "oa_by_quickplay", {}},
    };

    for (const auto& c : cases) {
        Service service;
        WarConsole console;
        ProfileDialogues profiles;
        Gatherings gatherings;
        BattleDialogues battles;
        HouseDialogues houses;
        FrontDialogue front(gatherings, console);
        Stage stage(store, front, [&](uint32_t now) { console.pump(now); });
        oa::boneyards::SessionRecord record{};
        record.user_id = 1;
        record.matchmaking_enabled = c.unfinished;
        const auto table = service.table();
        houses.bind(&table);
        houses.set_player(1);
        console.set_crusades(c.crusades);
        console.open(table, record, profiles, battles, gatherings, houses);
        stage.step(1);
        const bool off = c.crusades && c.unfinished == 0;
        OA_CHECK((stage.at("Quickplay").state == 0) == off);
        OA_CHECK((stage.at("Quickplay").help.text.text == "Houses (Coming Soon)") == off);
        service.calls.clear();
        stage.click("Quickplay");
        OA_CHECK(stage.on(c.screen) && service.calls == c.calls);
    }
}

/// The War Room's locator offers someone in the Crusades the way there, on this
/// server or another. The Crusades' own names have no menu.
void check_found_crusader(oa::AssetStore& store) {
    using oa::boneyards::LocateStatus;
    static LocateStatus status{};
    constexpr std::pair<bool, LocateStatus> cases[] = {
        {false, LocateStatus::chatting},
        {false, LocateStatus::other_server},
        {true, LocateStatus::chatting},
    };
    for (const auto& [crusades, found] : cases) {
        status = found;
        Service service;
        WarConsole console;
        ProfileDialogues profiles;
        Gatherings gatherings;
        BattleDialogues battles;
        HouseDialogues houses;
        FrontDialogue front(gatherings, console);
        Stage stage(store, front, [&](uint32_t now) { console.pump(now); });
        oa::boneyards::SessionRecord record{};
        record.user_id = 1;
        auto table = service.table();
        table.locate_user =
            [](void*, const char* name, oa::boneyards::LocateCallback answer, void* context) {
                oa::boneyards::LocateReport report{};
                report.status = static_cast<int32_t>(status);
                report.area_id = 0x2001;
                std::snprintf(report.user_name, sizeof report.user_name, "%s", name);
                answer(context, &report);
                return oa::boneyards::ServiceResult::pending;
            };
        console.set_crusades(crusades);
        console.open(table, record, profiles, battles, gatherings, houses);
        stage.step(1);
        stage.click("Locator");
        stage.click("ActionButton");
        stage.say("kirenna");
        stage.step(1);
        OA_CHECK(stage.rows("List").front() == "kirenna");
        stage.click(stage.row("List", 0), true);
        OA_CHECK(stage.on(crusades ? "bymetawarconsole" : "rc1line"));
        if (crusades)
            continue;
        OA_CHECK(stage.find("Darien Crusades") != nullptr && !console.takes_crusades());
        stage.click("1");
        OA_CHECK(stage.on(kConsole) && console.takes_crusades());
    }
}

// clang-format off
// Reference cases, generated: set wptkprzqmj, 18 cases. Do not edit by hand.
enum PersonMenuBuffer : int8_t { person_menu_console, person_menu_people, person_menu_person, person_menu_menu, person_menu_desktop };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PersonMenuRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PersonMenuCase {
    const char* name{};
    PersonMenuRef self{};
    int32_t x{};
    int32_t y{};
    int32_t kind{};
    PersonMenuRef clicked{};
    PersonMenuRef console_people{};
    uint32_t console_house{};
    uint8_t console_crusades{};
    uint32_t person_house{};
    uint8_t person_silenced{};
    uint8_t person_locked{};
    int32_t desktop_columns{};
    int32_t desktop_rows{};
    PersonMenuRef open_desktop{};
    /// Index into person_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PersonMenuCase person_menu_cases[] = {
    {"crusades 0 house 0 theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 0u, 0u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 0, 10},
    {"crusades 0 house 0 theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 0u, 0u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 10, 10},
    {"crusades 0 house 2a theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 42u, 0u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 20, 10},
    {"crusades 0 house 2a theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 42u, 0u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 30, 10},
    {"crusades 1 house 0 theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 0u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 40, 10},
    {"crusades 1 house 0 theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 0u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 50, 10},
    {"crusades 1 house 1 theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 1u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 60, 10},
    {"crusades 1 house 1 theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 1u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 70, 10},
    {"crusades 1 house 2a theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 42u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 80, 10},
    {"crusades 1 house 2a theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 42u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 90, 10},
    {"crusades 1 house 3000000 theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 50331648u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 100, 10},
    {"crusades 1 house 3000000 theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 50331648u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 110, 10},
    {"crusades 1 house fffffff theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 268435455u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 120, 10},
    {"crusades 1 house fffffff theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 268435455u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 130, 10},
    {"crusades 1 house 10000000 theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 268435456u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 140, 10},
    {"crusades 1 house 10000000 theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 268435456u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 150, 10},
    {"crusades 1 house ffffffff theirs 0", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 4294967295u, 1u, 0u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 160, 10},
    {"crusades 1 house ffffffff theirs 2a", {person_menu_console, 0}, 100, 120, 1, {person_menu_person, 0}, {person_menu_people, 0}, 4294967295u, 1u, 42u, 0u, 0u, 640, 480, {person_menu_desktop, 0}, 170, 10},
};
enum PersonMenuCalled : uint8_t { person_menu_calls_clear_text, person_menu_calls_make_room, person_menu_calls_cast, person_menu_calls_allocate, person_menu_calls_make_menu, person_menu_calls_load_panel, person_menu_calls_four_lines, person_menu_calls_three_lines };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PersonMenuCall {
    PersonMenuCalled called{};
    uint8_t argument_count{};
    PersonMenuRef arguments[10]{};
    PersonMenuRef result{};
};
inline constexpr PersonMenuCall person_menu_calls[] = {
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_four_lines, 10, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_four_lines, 10, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_four_lines, 10, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_four_lines, 10, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_clear_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_person, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_make_room, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {person_menu_calls_allocate, 1, {{-1, 205}}, {person_menu_menu, 0}},
    {person_menu_calls_make_menu, 1, {{person_menu_menu, 0}}, {-1, 0}},
    {person_menu_calls_load_panel, 2, {{person_menu_menu, 0}, {-3, 0}}, {-1, 0}},
    {person_menu_calls_cast, 5, {{person_menu_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {person_menu_menu, 0}},
    {person_menu_calls_three_lines, 8, {{person_menu_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases wptkprzqmj.
// clang-format on

constexpr const char* kCrusadesConsole = "bymetawarconsole";
constexpr const char* kInviteMenu = "rc4line";
constexpr const char* kSides = "byeditaffiliationdialogue";
constexpr const char* kForming = "bybattleformingdialogue";
constexpr const char* kBattlePassword = "oa_by_battle_password";
constexpr uint32_t kKirenna = 7;

/// The Crusades' war room over a service of the test's own. The player is in
/// its gathering Anvil with Kirenna.
struct Crusade {
    Service service{};
    WarConsole console{};
    ProfileDialogues profiles{};
    Gatherings gatherings{};
    BattleDialogues battles{};
    HouseDialogues houses{};
    FrontDialogue over_battles{battles, console};
    FrontDialogue over_gatherings{gatherings, over_battles};
    FrontDialogue over_houses{houses, over_gatherings};
    FrontDialogue front{profiles, over_houses};
    oa::boneyards::BoneyardsService table = service.table();
    Stage stage;

    explicit Crusade(oa::AssetStore& store, bool crusades = true)
        : stage(store, front, [this](uint32_t now) { console.pump(now); }) {
        profiles.bind(&table);
        profiles.set_player(1);
        houses.bind(&table);
        houses.set_player(1);
        battles.set_crusades(crusades);
        battles.open(table, 0);
        open(crusades);
        console.area_listed(1, "Halls");
        console.room_listed(false, {1, 11, "Great Hall", 2}, false);
        // No gathering asks for a side.
        service.calls.clear();
        console.room_listed(false, {1, 12, "Anvil", 3}, true);
        OA_CHECK(calls() == Rows{"join 1 12 Anvil"});
        console.room_entered(0);
        console.room_member(false, 1, "me", 1, 5, 1, "A");
        console.room_member(false, kKirenna, "Kirenna", 1, 5, 1, "A");
        stage.step(2);
        (void)calls();
    }

    void open(bool crusades) {
        oa::boneyards::SessionRecord record{};
        record.user_id = 1;
        console.set_crusades(crusades);
        console.open(table, record, profiles, battles, gatherings, houses);
    }

    /// The requests since the last call.
    Rows calls() { return std::exchange(service.calls, {}); }

    /// Answers the last request for a profile.
    void answer(const std::vector<std::pair<std::string, std::string>>& texts, bool ok = true) {
        OA_CHECK(!service.asked.empty());
        if (service.asked.empty())
            return;
        Answer reply{texts};
        const auto fields = reply.fields();
        const auto asked = service.asked.back();
        asked.profile(asked.context, ok, &fields);
        stage.step(2);
    }

    /// Delivers the server's answer to a choice of a side.
    void answer_side(const char* result) {
        oa::boneyards::HouseReply reply{};
        std::snprintf(reply.command, sizeof reply.command, "set_affiliation_conf");
        std::snprintf(reply.fields[0].key, sizeof reply.fields[0].key, "result");
        std::snprintf(reply.fields[0].value, sizeof reply.fields[0].value, "%s", result);
        reply.field_count = 1;
        profiles.take(reply);
        stage.step(2);
    }

    /// Opens a forming battle of the gathering, as a search finds it, and presses its Okay.
    ///
    /// @param password the battle's password; null for a battle without one
    void ask_to_join(const char* password) {
        const bool locked = password != nullptr;
        oa::boneyards::GameLocateReport battle{};
        battle.area_id = 12;
        std::snprintf(battle.game_id, sizeof battle.game_id, "%s", locked ? "ga2" : "ga1");
        std::snprintf(battle.name, sizeof battle.name, "%s", locked ? "Vault" : "Open Field");
        battle.forming = true;
        battle.pass_required = locked;
        battles.view(battle, false);
        stage.step(2);
        OA_CHECK(stage.on(kForming));
        stage.click("Okay");
        if (password == nullptr)
            return;
        OA_CHECK(stage.on(kBattlePassword));
        stage.screens.type(password);
        stage.click("Ok");
    }

    /// Opens the menu of Kirenna, who comes first in the list.
    void open_menu() { stage.click(stage.row("PeopleList", 1), true); }
};

/// The menu of a person offers an invitation where the recorded cases do.
void check_invitation_menus(oa::AssetStore& store) {
    for (const bool crusades : {false, true}) {
        Crusade war(store, crusades);
        OA_CHECK(!war.service.asked.empty());
        for (const auto& c : person_menu_cases) {
            if ((c.console_crusades != 0) != crusades)
                continue;
            if (crusades)
                war.answer({{"TEAM_ID", std::to_string(c.console_house)}});
            war.console.member_house(kKirenna, c.person_house);
            war.open_menu();
            bool invites = false;
            for (uint32_t i = 0; i < c.call_count; ++i)
                invites = invites || person_menu_calls[c.first_call + i].called ==
                                         person_menu_calls_four_lines;
            Rows lines{"View Profile", "Whisper Lock", "Mute User"};
            if (invites)
                lines.emplace_back("Invite into House");
            const bool same = war.stage.on(invites ? kInviteMenu : kMenu) &&
                              war.stage.menu() == lines && war.console.holds(kMenu) != invites &&
                              war.console.holds(kInviteMenu) == invites;
            if (!same)
                std::fprintf(stderr, "person menu: %s\n", c.name);
            OA_CHECK(same);
            war.stage.key(kEscape);
        }
    }
}

/// The invitation is asked first, and goes out in the name of the player's house.
void check_invitation(oa::AssetStore& store) {
    Crusade war(store);
    auto& stage = war.stage;
    // Before the player's profile has come there is no house to invite into.
    war.open_menu();
    OA_CHECK(stage.on(kMenu));
    stage.key(kEscape);
    war.answer({{"TEAM_ID", "42"}, {"CRUSADES_ALLEGIANCE", "1"}});
    for (const bool accepts : {false, true}) {
        war.open_menu();
        stage.click("4");
        OA_CHECK(stage.on("okcancel"));
        OA_CHECK(
            stage.text("Message") ==
            "Invite Kirenna into your House?\n\nYou will be notified when Kirenna "
            "accepts/rejects your invitation."
        );
        OA_CHECK(war.calls().empty());
        stage.click(accepts ? "Ok" : "Cancel");
        stage.step(2);
        OA_CHECK(stage.on(kCrusadesConsole));
        OA_CHECK(war.calls() == (accepts ? Rows{"Nominate 7 42"} : Rows{}));
    }
    // The other lines of the longer menu do what those of the shorter one do.
    war.open_menu();
    stage.click("1");
    OA_CHECK(stage.on(kProfile) && war.calls() == Rows{"profile 7"});
    stage.key(kEscape);
    war.console.member_house(kKirenna, 42);
    war.open_menu();
    OA_CHECK(stage.on(kMenu));
}

/// What the Crusades want a side for: the way there, and where it leads.
struct SideErrand {
    const char* name{};
    void (*ask)(Crusade& war){};
    const char* screen{};
    Rows calls{};
};

const SideErrand kSideErrands[] = {
    {"host",
     [](Crusade& war) {
         war.stage.click("Battles");
         war.stage.click("BattleAction");
     },
     "bymetabattlehostdialogue",
     {}},
    {"battle", [](Crusade& war) { war.ask_to_join(nullptr); }, kCrusadesConsole, {"battle 12 ga1"}},
    {"locked battle",
     [](Crusade& war) { war.ask_to_join("oak"); },
     kCrusadesConsole,
     {"battle 12 ga2 by oak"}},
};

/// A battle to host and one to join wait for the player's side.
void check_sides(oa::AssetStore& store) {
    const std::vector<std::pair<std::string, std::string>> honour{{"CRUSADES_ALLEGIANCE", "1"}};
    const std::vector<std::pair<std::string, std::string>> none{{"TEAM_ID", "0"}};
    for (const auto& errand : kSideErrands) {
        const auto check = [&](Crusade& war, std::string_view screen, const Rows& calls) {
            const bool same = war.stage.on(screen) && war.calls() == calls;
            if (!same)
                std::fprintf(stderr, "a side for: %s\n", errand.name);
            OA_CHECK(same);
        };
        {
            // A player with a side is asked nothing, nor is anybody in the War Room.
            Crusade war(store);
            war.answer(honour);
            errand.ask(war);
            check(war, errand.screen, errand.calls);
        }
        {
            // A profile that has not come is no missing side: it is asked for again.
            Crusade war(store);
            errand.ask(war);
            check(war, kCrusadesConsole, {"profile 1"});
            war.answer(honour);
            check(war, errand.screen, errand.calls);
        }
        {
            Crusade war(store);
            errand.ask(war);
            check(war, kCrusadesConsole, {"profile 1"});
            war.answer(none);
            check(war, kSides, {});
            // Without a choice nothing goes on, now or later.
            war.stage.click("Cancel");
            check(war, kCrusadesConsole, {});
            errand.ask(war);
            check(war, kSides, {});
            war.stage.click("Ok");
            check(war, kSides, {"side 1"});
            war.answer_side("1");
            OA_CHECK(
                war.stage.text("Message") == "Affiliation could not be changed.\nTry again later."
            );
            war.stage.click("Ok");
            check(war, kCrusadesConsole, {});
            errand.ask(war);
            war.stage.click("Terror");
            war.stage.click("Ok");
            check(war, kSides, {"side 2"});
            war.answer_side("0");
            OA_CHECK(war.stage.text("Message") == "Affiliation changed successfully.");
            war.stage.click("Ok");
            check(war, errand.screen, errand.calls);
        }
    }

    Crusade open_to_all(store, false);
    open_to_all.ask_to_join(nullptr);
    OA_CHECK(open_to_all.stage.on(kConsole) && open_to_all.calls() == Rows{"battle 12 ga1"});
    kSideErrands[0].ask(open_to_all);
    OA_CHECK(open_to_all.stage.on("bybattlehostdialogue") && open_to_all.calls().empty());

    // A gathering is entered without a side.
    Crusade war(store);
    war.answer(none);
    war.stage.click("Gatherings");
    war.stage.click(war.stage.row("ChatRoomList", 2));
    OA_CHECK(war.stage.on(kCrusadesConsole));
    OA_CHECK(war.calls() == (Rows{"leave 1 12", "leave battles 12", "join 1 11 Great Hall"}));
}

/// An answer to a console closed since, or opened as the War Room's, does nothing.
void check_late_side(oa::AssetStore& store) {
    const std::vector<std::pair<std::string, std::string>> honour{{"CRUSADES_ALLEGIANCE", "1"}};
    const auto& enter = kSideErrands[1];
    {
        Crusade war(store);
        enter.ask(war);
        war.console.close();
        war.answer(honour);
        war.open(false);
        war.answer(honour);
        war.stage.step(2);
        OA_CHECK(war.calls() == (Rows{"profile 1", "areas 8192 0", "profile 1", "list 1"}));
    }
    {
        Crusade war(store);
        war.answer({{"TEAM_ID", "0"}});
        enter.ask(war);
        OA_CHECK(war.stage.on(kSides));
        war.stage.click("Ok");
        (void)war.calls();
        war.console.close();
        war.answer_side("0");
        OA_CHECK(war.calls().empty() && !war.console.is_open());
    }
    {
        // A profile that could not be read ends what waited for it.
        Crusade war(store);
        enter.ask(war);
        war.answer({}, false);
        OA_CHECK(war.stage.on(kCrusadesConsole));
        (void)war.calls();
        war.answer(honour);
        OA_CHECK(war.calls().empty() && war.stage.on(kCrusadesConsole));
    }
}

/// The top strip chooses an installed tip on its own or when pressed.
void check_tips(oa::AssetStore& store) {
    const auto source = store.read_if_present("KINGDOMS.icd", oa::LoosePolicy::prefer_loose);
    if (source) {
        const std::string_view data(
            reinterpret_cast<const char*>(source->bytes.data()), source->bytes.size()
        );
        // Read the words in file order, skipping the padding between strings.
        std::array<std::string_view, 21> words{};
        auto end = data.find('\0', data.find("MarquiCorners"));
        for (auto& word : words) {
            const auto start = data.find_first_not_of('\0', end);
            end = data.find('\0', start);
            OA_CHECK(end != data.npos);
            if (end == data.npos)
                break;
            word = data.substr(start, end - start);
        }

        // Each first idle pulse chooses a scrolling line. The profile moves more slowly.
        struct Choice {
            uint32_t seed;
            std::size_t row;
            int32_t speed;
        };

        for (const auto choice : {Choice{3497, 18, 2}, Choice{11328, 0, 2}, Choice{46548, 15, 1}}) {
            oa::base::rand15::rand15_seed(choice.seed);
            Yard yard(store, kReplay, 16);
            yard.key(kEscape);
            OA_CHECK(yard.on(kConsole));
            OA_CHECK(yard.text("WarRoomTip") == words[choice.row]);
            const auto x = yard.at("WarRoomTip").x;
            yard.step(1);
            OA_CHECK(yard.at("WarRoomTip").x == x - choice.speed);
            OA_CHECK(yard.at("WarRoomTip").y == 2);
        }
        Yard yard(store, kReplay, 16);
        yard.key(kEscape);
        OA_CHECK(yard.on(kConsole));
        yard.click(Point{310, 6});
        yard.step(35);
        const auto& tip = yard.at("WarRoomTip");
        const auto text = yard.text("WarRoomTip");
        OA_CHECK(!text.empty() && std::ranges::find(words, text) != words.end());
        OA_CHECK(tip.x < 640 && tip.y == 2);
        OA_CHECK(tip.font.name.text == "B_Times New Roman (100).gaf");
    }

    // The same panels and fonts without the loose file, then with its tip list cut short.
    const auto folder = oa::test::make_scratch_directory("oa-war-room-tips");
    for (bool truncated : {false, true}) {
        if (truncated)
            std::ofstream(folder / "KINGDOMS.icd", std::ios::binary)
                << "MarquiCorners" << '\0' << '\0' << '\0' << "Unfinished";
        oa::AssetStore files(folder);
        for (const auto& archive : store.mount_paths())
            files.mount(archive);
        Yard yard(files, kReplay, 16);
        yard.key(kEscape);
        yard.click(Point{310, 6});
        yard.step(110);
        OA_CHECK(yard.on(kConsole) && !yard.find("WarRoomTip"));
    }
    std::filesystem::remove_all(folder);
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
        HouseDialogues houses;
        Stage stage(store, console, [&](uint32_t now) { console.pump(now); });
        console.open(service.table(), {}, profiles, battles, gatherings, houses);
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
    OA_CHECK(yard.text("GatheringName") == "War Room: war room");
    yard.click("Ok");
    OA_CHECK(
        yard.text("Message") == "The Boneyards is too busy right now.\nPlease try again, later."
    );
    yard.click("Ok");
    OA_CHECK(yard.on("selectgame"));
}

/// Every installed panel of the War Room and the Crusades says all of its own words.
/// Two need their console for it, whose own tests read them once it has opened them.
void check_installed_words(oa::AssetStore& files) {
    constexpr std::string_view panels[] = {
        "byloginconsole",
        "byviewprofiledialogue",
        "byprofileeditdialogue",
        "byeditregistrationdialogue",
        "byeditaffiliationdialogue",
        "bywarconsole",
        "bywarplayerpagedialogue",
        "bypagemessagedialogue",
        "rc1line",
        "rc2line",
        "rc3line",
        "rc4line",
        "bygatheringcreatedialogue",
        "byviewgatheringdialogue",
        "entergamepassword",
        "bylocatordialogue",
        "bymetamovie",
        "bymovieviewerdialogue",
        "bybattlehostdialogue",
        "bymetabattlehostdialogue",
        "bybattleformingdialogue",
        "bybattleinprogressdialogue",
        "choosemap",
        "bymetaconsole",
        "bymetaleave",
        "bymetawarconsole",
        "bymetawarpeoplewindow",
        "bymetawargatheringwindow",
        "bymetawarbattleswindow",
        "bymetawarfinderwindow",
        "bynniconsole",
        "byhelpconsole",
        "byladdersearchdialogue",
        "byhouseconsole_honor",
        "byhouseconsole_terror",
        "byhousenonmember",
        "byacceptorrejectalldialogue",
        "byhcrestdialogue",
        "byhcreate1dialogue",
        "byhcreate2dialogue",
    };

    struct Worded {
        std::string_view panel{};
        std::string_view control{};
    };

    constexpr Worded worded_by_console[] = {
        {"bypagemessagedialogue", "Message"},
        {"bymetaleave", "DontShow"},
    };
    oa::kingdoms::app::fixture::CutWords reader(files);
    namespace languages = oa::kingdoms::data::languages;
    languages::TranslationTable words{};
    OA_CHECK(languages::load_translation_table(&words, files, ""));
    const auto wording = [&](const char* id) { return languages::translate(&words, id); };
    for (const auto panel : panels) {
        Widget shown;
        OA_CHECK(oa::kingdoms::ui::screens_skirmish::load_screen(files, panel, shown));
        oa::kingdoms::ui::gui::panel::flatten(shown);
        oa::kingdoms::ui::gui::panel::word_captions(shown, wording);
        const auto worded = std::ranges::find(worded_by_console, panel, &Worded::panel);
        const auto unread = reader.find(shown);
        const bool expected = worded == std::end(worded_by_console)
                                  ? unread.empty()
                                  : unread.starts_with(worded->control);
        if (!expected)
            std::fprintf(stderr, "%s: %s\n", std::string(panel).c_str(), unread.c_str());
        OA_CHECK(expected);
    }
    languages::translation_table_free(&words);
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the War Room console");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    check_damaged(folder);
    check_tips(store);
    check_installed_words(store);
    check_reports(store);
    check_gathering_rows(store);
    check_turned_away(store);
    check_left_and_entered_again(store);
    check_houses_button(store);
    check_found_crusader(store);
    check_invitation_menus(store);
    check_invitation(store);
    check_sides(store);
    check_late_side(store);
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
