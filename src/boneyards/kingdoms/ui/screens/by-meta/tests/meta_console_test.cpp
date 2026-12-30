// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console on the game's multiplayer screens,
// driven by a Rover replay through the War Room session: a new and a
// returning player's welcome, the requests sent on entering, asking and
// leaving (read from the replay), the settings kept between visits, every
// control of the screens shown, and a territory's war room with the ranks'
// pictures of the Crusades. Everything is done with the pointer
// and the keys.

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards::war_room_stage;
using oa::boneyards::ReplayRequest;

constexpr const char* kReplay = OA_META_TEST_DATA "/kingdoms_meta_console.replay";
constexpr const char* kRefusedReplay = OA_META_TEST_DATA "/kingdoms_meta_refused.replay";
constexpr const char* kSlowReplay = OA_META_TEST_DATA "/kingdoms_meta_slow.replay";

// The game's own words.
constexpr std::string_view kNoReplay = "No replay is available for this war.";
constexpr std::string_view kContestedHelp =
    "This is a contested territory. This is the only place where battles may be fought. Your "
    "victories and defeats will count for control of this land. Right click on the territory to "
    "battle here. The ~ key will cycle through additional information about the territories.";
constexpr std::string_view kStandingHelp =
    "This gives additional information about the contested territory you have selected. The scale "
    "at the bottom measures how close the territory is from being captured by Honor (green) or "
    "Terror (brown).";
constexpr std::string_view kNowReady =
    "The epic battle of honor and terror, the Darien Crusades, is now ready for action. Come and "
    "get it!";
constexpr std::string_view kBegunAnew = "The Darien Crusades has begun anew since your last visit. "
                                        "Click this button to see what you missed.";
constexpr std::string_view kDarienWelcome = "<Welcome to the Darien Crusades.>";
constexpr std::string_view kLeaveText =
    "You are about to exit the Darien Crusades.  Are you sure you want to do this?";

/// A stage on a replayed session.
struct Yard : public Replayed, public Stage {
    std::size_t heard{}; ///< the records of the replay already read

    /// @param last_darien the war the player's settings remember; empty for a new player
    /// @param told_of_crusades 1 when the player has been told of the Crusades
    /// @param last_territory the territory the player saw last; empty for none
    Yard(
        oa::AssetStore& files,
        const char* replay,
        int frames,
        const char* install,
        std::string_view last_darien = {},
        std::string_view told_of_crusades = "1",
        std::string_view last_territory = {}
    )
        : Replayed(
              replay,
              install,
              [&](const std::filesystem::path& folder) {
                  keep(folder, kToldOfCrusades, told_of_crusades);
                  if (!last_darien.empty())
                      keep(folder, "BYLastDarien", last_darien);
                  if (!last_territory.empty())
                      keep(folder, "BYMetaConsole_LastTerr", last_territory);
              }
          ),
          Stage(files, session.dialogue(), [this](uint32_t now) { session.pump(now); }) {
        oa::kingdoms::app::Extension table{};
        oa::boneyards::kingdoms_warroom::fill_kingdoms_extension(&table);
        live_dialogue = [this, dialogue = table.war_room->dialogue] { return dialogue(&session); };
        step(frames);
    }

    /// A setting the War Room kept in the player's folder; empty when none.
    [[nodiscard]] std::string kept(std::string_view name) const {
        const auto values = oa::platform::preferences::load(home / kSettingsFile);
        const auto found = values.find(std::string(kSettingPrefix) + std::string(name));
        return found == values.end() ? std::string{} : found->second;
    }

    /// The requests of one kind sent to the online service since the last call.
    [[nodiscard]] Rows sent(ReplayRequest kind = ReplayRequest::record) {
        Rows found;
        oa::boneyards::ReplaySent request{};
        for (; oa::boneyards::rover_replay_sent(heard, &request); ++heard)
            if (request.request == kind)
                found.emplace_back(request.text);
        return found;
    }

    /// The sentence on a notice or the lines of a help panel.
    [[nodiscard]] std::string told() const {
        if (screens.current() == "rc1line") {
            std::string words;
            for (const auto& line : menu()) {
                if (!words.empty())
                    words += ' ';
                words += line;
            }
            return words;
        }
        for (const char* label : {"Message", "HelpText"})
            if (find(label) != nullptr && !text(label).empty())
                return text(label);
        return {};
    }
};

/// Reads and closes the pages other players sent, as they arrive.
void read_pages(Yard& yard) {
    while (yard.screens.current() == "bypagemessagedialogue" &&
           yard.told().starts_with("Page from")) {
        yard.click("Ok");
        yard.step(2);
    }
}

/// Tells whether a record holds every one of the words.
[[nodiscard]] bool holds(const std::string& record, std::initializer_list<std::string_view> words) {
    return std::ranges::all_of(words, [&](std::string_view w) {
        return record.find(w) != std::string::npos;
    });
}

/// Tells whether the records are, in order, one holding each set of words.
[[nodiscard]] bool sent_in_order(
    const Rows& records, std::initializer_list<std::initializer_list<std::string_view>> wanted
) {
    if (records.size() != wanted.size()) {
        for (const auto& r : records)
            std::fprintf(stderr, "sent: %s\n", r.c_str());
        return false;
    }
    std::size_t at = 0;
    for (const auto& words : wanted)
        if (!holds(records[at++], words)) {
            std::fprintf(stderr, "sent: %s\n", records[at - 1].c_str());
            return false;
        }
    return true;
}

/// The front panel: the last one that holds a control.
[[nodiscard]] const Widget* panel_with(const Yard& yard, std::string_view control) {
    const auto panels = yard.screens.panels();
    for (std::size_t i = panels.size(); i-- > 0;)
        for (const Widget& w : panels[i].children)
            if (w.name.text == control)
                return &panels[i];
    return nullptr;
}

/// Clicks a control of the panel that holds a control only it has.
void click_on(Yard& yard, std::string_view unique, std::string_view control) {
    const Widget* panel = panel_with(yard, unique);
    OA_CHECK(panel != nullptr);
    if (panel == nullptr)
        return;
    for (const Widget& w : panel->children)
        if (w.name.text == control) {
            yard.click({w.x + w.width / 2, w.y + w.height / 2});
            return;
        }
    std::fprintf(stderr, "no control %s\n", std::string(control).c_str());
    OA_CHECK(false);
}

/// Where a control of a screen goes when clicked, and the sentence it tells.
struct Way {
    std::string_view control;
    std::string_view screen; ///< the screen in front afterwards
    std::string_view told{}; ///< the notice's sentence, when it opens one
};

/// Clicks every control of a screen once, from that screen, and checks where
/// each goes. A control the table does not name keeps the screen. Each is
/// brought back with `back` before the next.
void walk(
    Yard& yard,
    std::string_view screen,
    std::span<const std::string_view> controls,
    std::span<const Way> ways,
    const std::function<void(std::string_view)>& back
) {
    for (const std::string_view name : controls) {
        OA_CHECK(yard.on(screen));
        const auto way =
            std::ranges::find_if(ways, [&](const Way& w) { return w.control == name; });
        yard.click(name);
        yard.step(2);
        read_pages(yard);
        const std::string_view wanted = way != ways.end() ? way->screen : screen;
        const bool arrived = yard.on(wanted);
        if (!arrived)
            std::fprintf(stderr, "control %s\n", std::string(name).c_str());
        OA_CHECK(arrived);
        if (way != ways.end() && !way->told.empty()) {
            yard.step(32);
            OA_CHECK(yard.told() == way->told);
        }
        if (yard.screens.current() != screen)
            back(name);
        read_pages(yard);
    }
    OA_CHECK(yard.on(screen));
}

// The controls of each screen, as its .gui file names them.
constexpr std::string_view kMetaControls[] = {
    "Back",      "WarRoom",   "News",     "Help",           "House",     "HelpText",  "AdBanner",
    "LargeMap0", "MiniMap0",  "Details",  "MetaWarConsole", "Overview",  "LargeMap2", "LargeMap3",
    "MiniMap2",  "MiniMap3",  "MiniMap1", "MapBorder",      "LargeMap1", "Static0",   "TName",
    "static1",   "static2",   "static3",  "static4",        "static5",   "ThumbT",    "PChat",
    "GForm",     "GProgress", "MapN",     "MapT",           "TimeC",     "Movie",
};
constexpr std::string_view kLeaveControls[] = {"Message", "Ok", "Cancel", "HelpText", "DontShow"};
constexpr std::string_view kWarControls[] = {
    "ChatResults", "slider",        "incbutton", "decbutton", "sbutton",  "Back",       "News",
    "Metagame",    "Help",          "Quickplay", "GroupBox0", "People",   "Gatherings", "Battles",
    "Locator",     "GatheringName", "ListBox",   "HelpText",  "AdBanner", "ChatEntry",
};
constexpr std::string_view kPeopleControls[] = {
    "PeopleList", "slider", "incbutton", "sbutton", "decbutton", "PageAction"
};
constexpr std::string_view kGatheringControls[] = {
    "ChatRoomList", "slider", "incbutton", "sbutton", "decbutton", "GatherAction"
};
constexpr std::string_view kFinderControls[] = {
    "List", "slider", "incbutton", "sbutton", "decbutton", "ActionButton"
};
constexpr std::string_view kBattlesControls[] = {
    "BattleList", "slider", "incbutton", "sbutton", "decbutton", "BattleAction"
};

/// The controls of a screen but one, which the caller clicks last.
template <std::size_t Count>
[[nodiscard]] std::vector<std::string_view>
all_but(const std::string_view (&controls)[Count], std::string_view last) {
    std::vector<std::string_view> kept;
    for (const std::string_view name : controls)
        if (name != last)
            kept.push_back(name);
    return kept;
}

/// Enters the Crusades from the War Room console.
void enter(Yard& yard) {
    OA_CHECK(yard.on("bywarconsole"));
    yard.click("Metagame");
    yard.step(8);
}

/// The map: the small map moves its window, and a press on a contested
/// territory chooses it. What a contested territory is, is told once. The
/// territories are those whose borders hold the places pressed in the
/// installed map.
void check_map(Yard& yard) {
    yard.click(Point{530, 163});
    const Widget* frame = yard.find("MapBorder");
    OA_CHECK(frame != nullptr && frame->x == 507 && frame->y == 147);
    yard.click(Point{234, 245});
    yard.step(5);
    const Widget* growing = panel_with(yard, "DismissHelp");
    OA_CHECK(growing != nullptr && growing->width > 0 && growing->width < 275);
    yard.step(27);
    const Widget* hint = panel_with(yard, "DismissHelp");
    OA_CHECK(hint != nullptr && hint->x == 264 && hint->y == 195);
    OA_CHECK(hint != nullptr && hint->width == 275 && hint->height == 131);
    OA_CHECK(yard.on("rc1line") && yard.told() == kContestedHelp);
    OA_CHECK(yard.kept("BYHelp_MetaConsole") == "1");
    yard.key(13);
    yard.key(27);
    yard.click(Point{340, 100}, true);
    OA_CHECK(yard.on("rc1line") && yard.told() == kContestedHelp);
    // The press that closes the panel does not open Overview.
    yard.press(Point{343, 417});
    yard.step();
    OA_CHECK(yard.on("rc1line"));
    yard.release(Point{343, 417});
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName") == "Altus");
    yard.click(Point{150, 200});
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName") == "Varro");
    yard.step(4);
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=status"}, {"command=terr_info_req", "type=status"}}
    ));
}

/// A visit: the welcome, the requests, every control, and the way out.
void check_visits(Yard& yard, bool returning) {
    // The page that waited on arrival is read and closed.
    OA_CHECK(yard.on("bypagemessagedialogue"));
    yard.click("Ok");
    OA_CHECK(yard.on("bywarconsole"));
    (void)yard.sent();

    // The map asks for the opening territory's numbers, enters, asks for the
    // overview and, once the owners are known, the contested land's numbers.
    enter(yard);
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=status"},
         {"command=enter_metagame"},
         {"command=terr_info_req", "terr_id=", "type=overview"},
         {"command=terr_info_req", "terr_id=", "type=status"}}
    ));
    // The war has begun anew only for a player who remembers another one.
    if (returning) {
        yard.step(32);
        OA_CHECK(yard.on("rc1line") && yard.told() == kBegunAnew);
        // The press that closes the hint does not open Darien History.
        yard.click(Point{389, 417});
    }
    OA_CHECK(yard.on("bymetaconsole"));
    OA_CHECK(yard.kept("BYLastDarien") == "second");
    OA_CHECK(!yard.text("TName").empty());

    // Overview and Details open a page and ask for its news.
    const auto close_page = [&](std::string_view title) {
        OA_CHECK(yard.on("byviewprofiledialogue") && yard.text("PlayerName") == title);
        click_on(yard, "HTML_Left", "Okay");
        OA_CHECK(yard.on("bymetaconsole"));
    };
    click_on(yard, "TName", "Overview");
    OA_CHECK(sent_in_order(yard.sent(), {{"command=terr_info_req", "type=overview"}}));
    close_page("Overview");
    click_on(yard, "TName", "Details");
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=history"},
         {"command=terr_info_req", "type=status"},
         {"command=terr_info_req", "type=mapinfo"},
         {"command=terr_info_req", "type=recon"}}
    ));
    yard.step(8);
    close_page("Territory Details");
    (void)yard.sent();
    check_map(yard);

    // Every control of the meta console.
    const Way meta_ways[] = {
        {"WarRoom", "bymetaleave"},
        {"MetaWarConsole", "bymetawarconsole"},
        {"News", "bynniconsole"},
        {"Help", "byhelpconsole"},
        {"Movie", "bymovieviewerdialogue"},
        {"Overview", "byviewprofiledialogue"},
        {"Details", "byviewprofiledialogue"},
        // The first of the labels pressed tells what they say.
        {"TName", "rc1line", kStandingHelp},
    };
    walk(
        yard,
        "bymetaconsole",
        all_but(kMetaControls, "Back"),
        meta_ways,
        [&](std::string_view name) {
            if (name == "WarRoom")
                click_on(yard, "DontShow", "Cancel");
            else if (name == "TName")
                yard.click(Point{185, 335});
            else if (name == "MetaWarConsole")
                click_on(yard, "GatheringName", "Metagame");
            else if (name == "News" || name == "Help")
                click_on(yard, "HTML_LEFT", "Metagame");
            else if (yard.screens.current() == "byviewprofiledialogue")
                yard.click("Okay");
            else {
                if (name == "Movie") {
                    // The service completed with a readable, empty file.
                    OA_CHECK(yard.text("Message") == kNoReplay);
                    OA_CHECK(yard.at("Ok").state == 2 && yard.at("MovieSlider").state == 0);
                    OA_CHECK(yard.session.movies().scroll().last == 0);
                }
                yard.click("Ok");
            }
            yard.step(2);
        }
    );
    // The ways back from the news and the help, a press on the map, Details,
    // the way back from the war room, Overview, and four more presses on the
    // map, then the map opened again by Ok on the film: the replay answers each in turn.
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"type=status"},
         {"type=status"},
         {"type=status"},
         {"type=history"},
         {"type=status"},
         {"type=mapinfo"},
         {"type=recon"},
         {"type=status"},
         {"type=overview"},
         {"type=overview"},
         {"type=status"},
         {"type=status"},
         {"type=status"},
         {"type=status"},
         {"type=status"},
         {"type=overview"}}
    ));

    // Every control of the leave box. Cancel stays; the tick only ticks.
    click_on(yard, "TName", "WarRoom");
    OA_CHECK(yard.on("bymetaleave") && yard.text("Message") == kLeaveText);
    OA_CHECK(yard.text("DontShowCaption") == "Don't show me this again.");
    const Way leave_ways[] = {{"Ok", "bywarconsole"}, {"Cancel", "bymetaconsole"}};
    walk(yard, "bymetaleave", kLeaveControls, leave_ways, [&](std::string_view name) {
        if (name == "Ok") {
            // Leaving sends the request; the next entry asks again.
            OA_CHECK(sent_in_order(yard.sent(), {{"command=leave_metagame"}}));
            OA_CHECK(yard.on("bywarconsole"));
            // The War Room lists the battles of the gathering it enters.
            enter(yard);
            OA_CHECK(sent_in_order(
                yard.sent(),
                {{"command=enter_battles", "area_id=b"},
                 {"command=terr_info_req", "type=status"},
                 {"command=enter_metagame"},
                 {"command=terr_info_req", "type=overview"}}
            ));
            // The war entered is the one remembered: nothing begun anew.
            OA_CHECK(yard.on("bymetaconsole"));
        }
        click_on(yard, "TName", "WarRoom");
    });
    OA_CHECK(yard.kept("MetaConsoleDontShowAgain").empty());
    // The tick is remembered when the box is left by Ok.
    OA_CHECK(yard.on("bymetaleave"));
    if (const Widget* box = panel_with(yard, "DontShow"))
        for (const Widget& w : box->children)
            if (w.name.text == "DontShow" && w.state != 4)
                click_on(yard, "DontShow", "DontShow");
    click_on(yard, "DontShow", "Ok");
    OA_CHECK(yard.on("bywarconsole"));
    OA_CHECK(yard.kept("MetaConsoleDontShowAgain") == "1");
    OA_CHECK(sent_in_order(yard.sent(), {{"command=leave_metagame"}}));

    // The territory last selected is remembered for the next visit.
    OA_CHECK(!yard.kept("BYMetaConsole_LastTerr").empty());

    // Entering again, the Crusades' war room opens with its own welcome.
    enter(yard);
    (void)yard.sent();
    OA_CHECK(yard.on("bymetaconsole"));
    click_on(yard, "TName", "MetaWarConsole");
    yard.step(4);
    read_pages(yard);
    OA_CHECK(yard.on("bymetawarconsole"));
    OA_CHECK(yard.chat().starts_with(kDarienWelcome));
    OA_CHECK(yard.find("PeopleList") != nullptr);

    // Its houses button is on for an administrator, and the way back has help of its own.
    const auto button = [&](std::string_view name) {
        const Widget* w = yard.find(name);
        OA_CHECK(w != nullptr);
        return w != nullptr ? *w : Widget{};
    };
    OA_CHECK(button("Metagame").help.text.text == "Map of Darien");
    OA_CHECK(button("Quickplay").help.text.text != "Houses (Coming Soon)");
    OA_CHECK(button("Quickplay").state != 0);

    // Every control of its war room and of its people, gathering and battles windows.
    const Way war_ways[] = {
        {"Metagame", "bymetaconsole"},
        {"News", "bynniconsole"},
        {"Help", "byhelpconsole"},
    };
    const auto war_back = [&](std::string_view name) {
        if (name == "Metagame")
            click_on(yard, "TName", "MetaWarConsole");
        else if (name == "News" || name == "Help")
            click_on(yard, "HTML_LEFT", "WarRoom");
        else
            yard.key(kEscape);
        yard.step(2);
    };

    struct Window {
        const char* tab;
        std::span<const std::string_view> controls;
        Way action;
    };

    const Window windows[] = {
        {"People", kPeopleControls, {"PageAction", "bywarplayerpagedialogue"}},
        {"Gatherings", kGatheringControls, {"GatherAction", "bymetawarconsole"}},
        {"Locator", kFinderControls, {"ActionButton", "bylocatordialogue"}},
        {"Battles", kBattlesControls, {"BattleAction", "bymetabattlehostdialogue"}},
    };
    for (const Window& window : windows) {
        click_on(yard, "GatheringName", window.tab);
        OA_CHECK(yard.on("bymetawarconsole") && yard.find(window.controls.front()) != nullptr);
        // No gathering is made in the Crusades.
        if (window.tab == std::string_view("Gatherings"))
            OA_CHECK(button("GatherAction").state == 0);
        const Way ways[] = {window.action};
        walk(yard, "bymetawarconsole", window.controls, ways, war_back);
    }
    click_on(yard, "GatheringName", "People");
    // Escape stays in the war room.
    yard.key(kEscape);
    yard.step(2);
    OA_CHECK(yard.on("bymetawarconsole"));
    // Back is walked last: it leaves the Boneyards from its war room.
    walk(yard, "bymetawarconsole", all_but(kWarControls, "Back"), war_ways, war_back);
    click_on(yard, "GatheringName", "Back");
    yard.step(2);
    OA_CHECK(yard.on("selectgame") && !yard.screens.in_war_room());
    // Leaving the War Room leaves the Crusades; the request goes out with
    // the next frame. The walk looked at the map once, which asked for the
    // territory's numbers and the overview.
    yard.session.leave();
    yard.step(1);
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=status"},
         {"command=terr_info_req", "type=overview"},
         {"command=leave_metagame"}}
    ));
}

/// The records asked of a territory, without their other fields.
[[nodiscard]] Rows asked(const Rows& records, int32_t territory) {
    Rows kinds;
    for (const auto& record : records) {
        const auto at = record.find("type=");
        char id[32];
        // A record's numbers are in hexadecimal.
        std::snprintf(id, sizeof id, "terr_id=%x", static_cast<unsigned>(territory));
        const bool about = holds(record, {"command=terr_info_req", id});
        if (!about)
            std::fprintf(stderr, "sent: %s\n", record.c_str());
        OA_CHECK(about);
        if (at != std::string::npos)
            kinds.push_back(record.substr(at + 5, record.find('>', at) - at - 5));
    }
    return kinds;
}

/// Tells whether two lists of rows are the same, and prints the first when not.
[[nodiscard]] bool same_rows(const Rows& got, const Rows& wanted) {
    if (got != wanted)
        for (const auto& row : got)
            std::fprintf(stderr, "row: %s\n", row.c_str());
    return got == wanted;
}

/// A row of the people: its picture's list, that list's sequence and the
/// picture's number, then the number of the connection's picture.
struct PersonRow {
    std::string name{}, file{}, sequence{};
    int32_t rank{}, latency{};
    bool operator==(const PersonRow&) const = default;
};

/// Tells whether the people list shows these rows, and prints it when not.
[[nodiscard]] bool
same_people(const std::vector<PersonRow>& got, const std::vector<PersonRow>& wanted) {
    if (got != wanted)
        for (const auto& row : got)
            std::fprintf(
                stderr,
                "person: %s %s %s %d %d\n",
                row.name.c_str(),
                row.file.c_str(),
                row.sequence.c_str(),
                row.rank,
                row.latency
            );
    return got == wanted;
}

[[nodiscard]] std::vector<PersonRow> people(const Yard& yard) {
    constexpr std::size_t rank = 2, name = 3, latency = 4, cells = 6;
    std::vector<PersonRow> found;
    const auto& all = yard.at("PeopleList").children;
    // The battles' line stands over the people.
    for (std::size_t row = cells; row + cells <= all.size(); row += cells) {
        const Widget& picture = all[row + rank];
        const Widget& speed = all[row + latency];
        OA_CHECK(picture.frames.size() == 1 && speed.frames.size() == 1);
        if (picture.frames.empty() || speed.frames.empty())
            return found;
        const auto& shown = picture.frames.front();
        found.push_back(
            {all[row + name].texts.front().text.text,
             shown.gaf.text,
             shown.sequence.text,
             shown.frame,
             speed.frames.front().frame}
        );
    }
    return found;
}

/// A territory's menus, and its war room: the area joined, the people with
/// the Crusades' ranks, and the battles.
void check_war_room(Yard& yard) {
    constexpr int32_t altus = 8483;
    const char* const crusades_file = "bymetaplayer\\BYMetaPlayer.tsf";
    const char* const crusades_ranks = "BYPlayerMetaRankIcons";
    const Point fire{234, 245}, other{150, 200};
    OA_CHECK(yard.on("bypagemessagedialogue"));
    yard.click("Ok");
    enter(yard);
    OA_CHECK(yard.on("bymetaconsole"));
    yard.click(Point{530, 163});
    (void)yard.sent();

    // Go to Battles on a territory that is not selected: its area's gathering is
    // entered, the console opens on its battles, and nothing else is asked.
    yard.click(fire, true);
    OA_CHECK(yard.on("rc3line"));
    yard.click("3");
    yard.step(6);
    OA_CHECK(yard.on("bymetawarconsole") && yard.at("Battles").state == 1);
    OA_CHECK(same_rows(yard.rows("BattleList"), {"Siege of Altus"}));
    OA_CHECK(yard.text("GatheringName") == "War Room: the pillars");
    Rows records = yard.sent();
    std::erase_if(records, [](const auto& r) { return r.find("[Crusades") == std::string::npos; });
    OA_CHECK(same_rows(records, {}));
    OA_CHECK(yard.kept("BYMetaConsole_LastTerr") == std::to_string(altus));

    // Only the Crusades' areas are listed.
    yard.click("Gatherings");
    const auto rooms = yard.rows("ChatRoomList");
    OA_CHECK(same_rows(rooms, {"CorePrime (Alpha)", "Crusade Halls", "Altus", "The Pillars", "5"}));

    // The rank's picture is one of the Crusades' for each side; a player
    // without a rank has the War Room's second.
    yard.click("People");
    yard.step(2);
    const PersonRow abel{"Abel", crusades_file, crusades_ranks, 12, 0};
    const PersonRow bruna{"Bruna", crusades_file, crusades_ranks, 19, 1};
    const PersonRow elsin{"elsin", "png ranks\\BYPlayerRankIcons.tsf", "BYPlayerRankIcons", 1, 1};
    const PersonRow kirenna{"Kirenna", crusades_file, crusades_ranks, 6, 2};
    const PersonRow player{"oa_check", crusades_file, crusades_ranks, 15, 0};
    OA_CHECK(same_people(people(yard), {abel, bruna, elsin, kirenna, player}));
    // By rank, each side's pictures count from its first.
    yard.say("+sortpeoplebyrank");
    yard.step(1);
    OA_CHECK(same_people(people(yard), {bruna, kirenna, player, abel, elsin}));
    // Nobody speaks as staff in the Crusades.
    const auto& lines = yard.at("ChatResults").children;
    const auto spoken = std::ranges::find_if(lines, [](const Widget& line) {
        return !line.texts.empty() && line.texts.front().text.text == "elsin: The pillars hold.";
    });
    OA_CHECK(spoken != lines.end() && spoken->text_colour.kind == 0);

    // The map comes back with Altus selected, and its menu has two lines.
    click_on(yard, "GatheringName", "Metagame");
    yard.step(2);
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName") == "Altus");
    yard.click(Point{530, 163});
    yard.click(fire, true);
    OA_CHECK(yard.on("rc2line"));
    yard.click("1");
    yard.step(1);
    // The map asked for Altus' numbers and overview when it came back.
    const Rows details{"status", "overview", "history", "status", "mapinfo", "recon"};
    const auto close_page = [&] {
        OA_CHECK(yard.on("byviewprofiledialogue"));
        yard.click("Okay");
        OA_CHECK(yard.on("bymetaconsole"));
    };
    OA_CHECK(asked(yard.sent(), altus) == details);
    close_page();

    // A territory that a side holds has its details alone.
    yard.click(Point{328, 331}, true);
    OA_CHECK(yard.on("rc1line"));
    yard.click("1");
    yard.step(1);
    OA_CHECK(asked(yard.sent(), 8424) == (Rows{"history", "status", "mapinfo"}));
    close_page();

    // Two presses on a territory select it and then ask for its details.
    yard.step(20);
    yard.click(fire);
    yard.step(32);
    OA_CHECK(yard.on("rc1line") && yard.told() == kContestedHelp);
    yard.click(Point{340, 100});
    yard.step(20);
    (void)yard.sent();
    yard.click(fire);
    yard.click(fire);
    yard.step(1);
    OA_CHECK(
        asked(yard.sent(), altus) == (Rows{"status", "history", "status", "mapinfo", "recon"})
    );
    close_page();

    // Entering another by its menu selects it. Its area has no gathering.
    yard.click(other, true);
    OA_CHECK(yard.on("rc3line"));
    yard.click("1");
    OA_CHECK(yard.text("TName") == "Varro");
    click_on(yard, "TName", "MetaWarConsole");
    yard.step(4);
    OA_CHECK(yard.on("bymetawarconsole") && yard.at("People").state == 1);
    OA_CHECK(yard.rows("PeopleList") == Rows{"No Battles"});
    OA_CHECK(yard.kept("BYMetaConsole_LastTerr") == std::to_string(altus));

    // S keeps the territory lit for the next visits.
    click_on(yard, "GatheringName", "Metagame");
    yard.step(2);
    yard.key('s');
    OA_CHECK(yard.kept("BYMetaConsole_Purpleize") == "1");
    yard.key('S');
    OA_CHECK(yard.kept("BYMetaConsole_Purpleize") == "0");
}

/// The colours of Geola's Inlet where the tests look at it.
constexpr uint16_t kGeolaUnlit = 0xb8a5, kGeolaLit = 0xb8eb;
constexpr Point kInGeola{232, 239};

/// Shows the map one tick of its clock after another.
///
/// @param start the tick counted from
/// @param tick how many ticks later it is
void show_tick(Yard& yard, uint32_t start, int tick) {
    yard.clock = ((start + tick) * 1000 + 29) / 30;
    yard.feed(yard.clock);
    (void)yard.screens.update();
}

/// Returns the colour of the map window there; nothing without a map.
[[nodiscard]] std::optional<uint16_t> geola_colour(const Yard& yard) {
    const auto* dialogue = yard.live_dialogue();
    if (dialogue == nullptr)
        return std::nullopt;
    const auto pictures = dialogue->pictures();
    constexpr std::size_t pixel = (kInGeola.y - 114) * 412 + (kInGeola.x - 28);
    if (pictures.empty() || pictures.front().samples.size() <= pixel)
        return std::nullopt;
    return pictures.front().samples[pixel];
}

/// A new player's map opens on the first land fought over, Geola's Inlet, with
/// its numbers, though the service is slow to tell who holds what and slower
/// with the numbers. No other land is shown before it.
void check_slow_news(Yard& yard, int first_dark, int stays_dark) {
    OA_CHECK(yard.on("bypagemessagedialogue"));
    yard.click("Ok");
    (void)yard.sent();
    enter(yard);
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName").empty());
    OA_CHECK(yard.text("PChat").empty());
    for (int i = 0; i < 12 && yard.text("TName").empty(); ++i)
        yard.step(1);
    OA_CHECK(yard.text("TName") == "Geola's Inlet" && yard.text("PChat") == "0");
    // Follow a pixel of Geola's Inlet from the first painted frame. The tint
    // goes out for one tick between the two lit intervals.
    const auto start = yard.clock * 30 / 1000;
    for (int tick = 0; tick <= 90; ++tick) {
        if (tick != 0)
            show_tick(yard, start, tick);
        const auto colour = geola_colour(yard);
        const auto expected = tick == first_dark || tick >= stays_dark ? kGeolaUnlit : kGeolaLit;
        if (colour != expected)
            std::fprintf(stderr, "Geola's Inlet tick %d: %04x\n", tick, colour.value_or(0));
        OA_CHECK(colour == expected);
    }
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=status"},
         {"command=enter_metagame"},
         {"command=terr_info_req", "type=overview"},
         {"command=terr_info_req", "terr_id=2003", "type=status"}}
    ));
    const std::pair<const char*, const char*> labels[] = {
        {"TName", "Geola's Inlet"},
        {"PChat", "3"},
        {"GForm", "1"},
        {"GProgress", "0"},
        {"MapN", "Geola"},
        {"MapT", "Coastal"},
        {"TimeC", "1d 1h 1m Contested"},
    };
    for (const auto& [label, words] : labels)
        OA_CHECK(yard.text(label) == words);

    OA_CHECK(yard.at("House").state == 0);
    yard.click("House");
    yard.step(2);
    OA_CHECK(yard.on("bymetaconsole"));
    (void)yard.screens.hover(yard.centre("House").x, yard.centre("House").y);
    OA_CHECK(yard.text("HelpText") == "Houses (Coming Soon)");
}

/// The first press on a contested land opens a box over the map and flashes the
/// land. The flash runs on under the box, so the land is unlit when it closes.
void check_flash_under_help(Yard& yard) {
    yard.click(kInGeola);
    OA_CHECK(yard.on("rc1line") && yard.screens.front_box() == nullptr);
    auto start = yard.clock * 30 / 1000;
    bool flashed = false;
    for (int tick = 1; tick <= 150; ++tick) {
        show_tick(yard, start, tick);
        flashed = flashed || geola_colour(yard) == kGeolaLit;
    }
    OA_CHECK(flashed);
    OA_CHECK(yard.on("rc1line") && yard.told() == kContestedHelp);
    yard.click(kInGeola);
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName") == "Geola's Inlet");
    start = yard.clock * 30 / 1000;
    for (int tick = 0; tick <= 60; ++tick) {
        if (tick != 0)
            show_tick(yard, start, tick);
        OA_CHECK(geola_colour(yard) == kGeolaUnlit);
    }
}

/// Plays a war in two files through the viewer's own buttons and slider.
void check_history(Yard& yard) {
    yard.click("Ok");
    enter(yard);
    yard.step(32);
    yard.click("Movie");
    OA_CHECK(yard.on("bymovieviewerdialogue"));
    if (yard.screens.current() != "bymovieviewerdialogue")
        return;
    OA_CHECK(yard.text("Message") == "Downloading Darien0...");
    const auto& movies = yard.session.movies();
    const auto position = [&] { return movies.scroll().position; };
    OA_CHECK(yard.at("Ok").state == 2);
    for (const char* button :
         {"Play", "Pause", "Stop", "MovieSlider", "incbutton", "decbutton", "sbutton"})
        OA_CHECK(yard.at(button).state == 0);
    OA_CHECK(yard.at("Cancel").width == 0);
    OA_CHECK(yard.at("MovieSlider").width == 160 && !yard.at("sbutton").frames.empty());
    OA_CHECK(yard.at("Message").font.name.text == "B_Times New Roman (100).gaf");
    OA_CHECK(yard.at("Message").height == 22);
    OA_CHECK(yard.at("sbutton").x == 328 && yard.at("sbutton").y == 374);
    yard.click("incbutton");
    yard.click(Point{404, 384});
    OA_CHECK(position() == 0 && yard.at("MovieSlider").value == 0);
    yard.step(15);
    OA_CHECK(yard.text("Message") == "Downloading Darien1...");
    OA_CHECK(position() > 0);
    for (const char* button : {"Ok", "Pause", "Stop", "MovieSlider"})
        OA_CHECK(yard.at(button).state == 2);
    OA_CHECK(yard.at("Play").state == 0);
    const int playing = position();
    yard.click("incbutton");
    OA_CHECK(position() == playing + 1);
    yard.step(4);
    OA_CHECK(position() > playing + 1);
    yard.step(12);
    OA_CHECK(yard.text("Message").empty());
    OA_CHECK(movies.pictures().size() == 4);
    OA_CHECK(movies.scroll().last == 80 && yard.at("MovieSlider").maximum == 80);
    yard.click("Stop");
    OA_CHECK(position() == 0);
    OA_CHECK(yard.at("Play").state == 2 && yard.at("Pause").state == 0);
    OA_CHECK(yard.at("Stop").state == 0);
    yard.click("Play");
    OA_CHECK(yard.at("Play").state == 0 && yard.at("Pause").state == 2);
    OA_CHECK(yard.at("Stop").state == 2);
    yard.step(12);
    yard.click("Pause");
    OA_CHECK(yard.at("Play").state == 2 && yard.at("Pause").state == 0);
    OA_CHECK(yard.at("Stop").state == 2);
    const int paused = position();
    yard.step(8);
    OA_CHECK(paused > 0 && position() == paused);
    yard.click("incbutton");
    yard.step(4);
    OA_CHECK(position() == paused + 1);
    yard.click("decbutton");
    OA_CHECK(position() == paused);
    yard.click(Point{404, 384});
    const int paged = position();
    OA_CHECK(paged == paused + 3);
    yard.press(yard.centre("sbutton"));
    (void)yard.screens.hover(404, 384);
    yard.release({404, 384});
    OA_CHECK(position() > paged && position() < 80);
    yard.click("Play");
    yard.step(160);
    OA_CHECK(position() == 80);

    // Territory 8200 is brown for Terror until the final change to Honor's green.
    const auto& data = yard.session.territories();
    const auto& land = data.map.territories.at(7);
    OA_CHECK(land.terr_id == 8200);
    const int x = land.fire_x * 367 / data.pictures.borders.width;
    const int y = land.fire_y * 240 / data.pictures.borders.height;
    const auto land_colour = [&] {
        const auto pieces = movies.pictures();
        const auto index = static_cast<std::size_t>((y / 128) * 2 + x / 256);
        if (index >= pieces.size()) {
            OA_CHECK(false);
            return 0;
        }
        const auto& piece = pieces[index];
        const auto at = static_cast<std::size_t>((y % 128) * piece.width + x % 256);
        const auto pixel = piece.samples[at];
        return ((pixel >> 5) & 31) - ((pixel >> 10) & 31);
    };
    OA_CHECK(land_colour() > 0);
    yard.click("Pause");
    yard.click("decbutton");
    OA_CHECK(position() == 79 && land_colour() < 0);
    yard.click("incbutton");
    OA_CHECK(position() == 80 && land_colour() > 0);
    yard.click("Ok");
    OA_CHECK(yard.on("bymetaconsole"));
    OA_CHECK(yard.text("TName") == "Geola's Inlet");
    OA_CHECK(yard.at("House").state == 0);
    OA_CHECK((yard.sent(ReplayRequest::fetch) == Rows{"second0.frd", "second1.frd"}));
}

/// Shows the interface's own words in one language, from the shipped catalogue.
class ShownLanguage {
  public:

    explicit ShownLanguage(std::string_view tag) {
        std::ifstream file(OA_META_CATALOGUE, std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file), {}};
        OA_CHECK(catalogue_.add(bytes));
        const auto* language = oa::data::languages::find_by_tag(tag);
        OA_CHECK(language != nullptr);
        if (language != nullptr)
            oa::data::languages::set_interface_language(&catalogue_, *language);
    }

    ~ShownLanguage() {
        oa::data::languages::set_interface_language(nullptr, oa::data::languages::english());
    }

    ShownLanguage(const ShownLanguage&) = delete;
    ShownLanguage& operator=(const ShownLanguage&) = delete;

  private:

    oa::data::languages::InterfaceText catalogue_{};
};

/// Checks the installed viewer after a war offers no playable history.
void check_no_replay(Yard& yard, std::string_view tag, std::string_view line, bool has_address) {
    yard.click("Ok");
    enter(yard);
    yard.step(32);
    if (!has_address) {
        // The next war has no address. The previous war's must not be reused.
        OA_CHECK(yard.session.territories().map.darien_id == "second");
        click_on(yard, "TName", "WarRoom");
        click_on(yard, "DontShow", "Ok");
        yard.step(4);
        read_pages(yard);
        enter(yard);
        OA_CHECK(yard.session.territories().map.entered);
        OA_CHECK(yard.session.territories().map.darien_id.empty());
    }
    const ShownLanguage language(tag);
    yard.click("Movie");
    yard.step(20);
    OA_CHECK(yard.on("bymovieviewerdialogue"));
    OA_CHECK(yard.text("Message") == line);
    OA_CHECK(yard.at("Ok").state == 2);
    for (const char* button : {"Play", "Pause", "Stop", "MovieSlider"})
        OA_CHECK(yard.at(button).state == 0);
    yard.click("Ok");
    yard.step(16);
    OA_CHECK(yard.on("bymetaconsole"));
    OA_CHECK(yard.sent(ReplayRequest::fetch) == (has_address ? Rows{"second0.frd"} : Rows{}));
}

/// Leaves at once or lets a slow first file expire. Its late arrival must
/// never start playback or ask for the second file.
void check_slow_replay(Yard& yard, bool leave) {
    yard.click("Ok");
    enter(yard);
    yard.step(32);
    yard.click("Movie");
    OA_CHECK(yard.on("bymovieviewerdialogue"));
    OA_CHECK(yard.text("Message") == "Downloading Darien0...");
    if (leave) {
        yard.click("Ok");
        OA_CHECK(yard.on("bymetaconsole"));
    }
    yard.clock += 15000;
    yard.step(20);
    if (!leave) {
        OA_CHECK(yard.on("bymovieviewerdialogue"));
        OA_CHECK(yard.text("Message") == kNoReplay);
        OA_CHECK(yard.at("Play").state == 0 && yard.at("Pause").state == 0);
        yard.click("Ok");
    }
    OA_CHECK(yard.on("bymetaconsole"));
    OA_CHECK(yard.sent(ReplayRequest::fetch) == Rows{"second0.frd"});
}

/// Answers a delayed request before the recorded file arrives.
void check_history_failure(Yard& yard, bool later) {
    yard.click("Ok");
    enter(yard);
    yard.step(32);
    yard.click("Movie");
    auto& movies = yard.session.movies();
    if (later) {
        yard.step(16);
        OA_CHECK(yard.text("Message") == "Downloading Darien1...");
        movies.on_file_arrived("second1.frd", kSlowReplay, oa::boneyards::kFetchFailed);
    } else {
        const auto missing = yard.home / "missing.frd";
        movies.on_file_arrived("second0.frd", oa::platform::path_to_utf8(missing).c_str(), 0);
    }
    yard.step(2);
    OA_CHECK(yard.on("ok"));
    OA_CHECK(yard.told() == (later ? "HTTP Error: Please try again later" : kNoReplay));
    (void)yard.sent();
    yard.click("Ok");
    yard.step(16);
    if (!later) {
        read_pages(yard);
        OA_CHECK(yard.on("bywarconsole"));
        OA_CHECK(movies.screen().empty());
        const auto requests = yard.sent();
        OA_CHECK(std::ranges::count_if(requests, [](const auto& line) {
                     return line.find("command=leave_metagame") != std::string::npos;
                 }) == 1);
        return;
    }
    OA_CHECK(yard.on("bymovieviewerdialogue"));
    OA_CHECK(movies.scroll().last == 40 && movies.scroll().position > 0);
    yard.click("Stop");
    OA_CHECK(movies.scroll().position == 0);
    yard.click("Play");
    yard.step(8);
    OA_CHECK(movies.scroll().position > 0 && movies.pictures().size() == 4);
    yard.click("Ok");
    OA_CHECK(yard.on("bymetaconsole") && yard.text("TName") == "Geola's Inlet");
    // The map opens again on its land and asks for the land's numbers.
    yard.step(1);
    OA_CHECK(sent_in_order(yard.sent(), {{"type=status"}, {"type=overview"}}));
}

/// A player who was never told of the Crusades is told once, by the first
/// console, and never again.
void check_first_visit(Yard& yard) {
    yard.step(32);
    const Widget* hint = panel_with(yard, "DismissHelp");
    OA_CHECK(hint && hint->x == 170 && hint->y == 380 && hint->width == 200);
    OA_CHECK(yard.on("rc1line") && yard.told() == kNowReady);
    OA_CHECK(yard.screens.front_box() == nullptr);
    OA_CHECK(yard.kept("BYGoPlayTheMetaGame") == "1");
    yard.click(Point{141, 432});
    read_pages(yard);
    enter(yard);
    click_on(yard, "TName", "MetaWarConsole");
    yard.step(4);
    OA_CHECK(yard.on("bymetawarconsole"));
}

/// Back on the meta console itself leaves the Boneyards, and Escape does not: it
/// closes the box that asks, and pressed again does nothing.
void check_back(Yard& yard) {
    OA_CHECK(yard.on("bypagemessagedialogue"));
    yard.click("Ok");
    enter(yard);
    OA_CHECK(yard.on("bymetaconsole"));
    (void)yard.sent();
    click_on(yard, "TName", "WarRoom");
    OA_CHECK(yard.on("bymetaleave"));
    for (int press = 0; press < 3; ++press) {
        yard.key(kEscape);
        yard.step(2);
        OA_CHECK(yard.on("bymetaconsole"));
    }
    OA_CHECK(yard.sent().empty());
    click_on(yard, "TName", "Back");
    yard.step(2);
    OA_CHECK(yard.on("selectgame") && !yard.screens.in_war_room());
    // Leaving the War Room leaves the Crusades too.
    yard.session.leave();
    yard.step(1);
    OA_CHECK(sent_in_order(yard.sent(), {{"command=leave_metagame"}}));
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Crusades meta console");
    const std::string install = oa::platform::path_to_utf8(folder);
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    {
        Yard refused(store, kRefusedReplay, 16, install.c_str());
        OA_CHECK(refused.on("bypagemessagedialogue"));
        refused.click("Ok");
        enter(refused);
        OA_CHECK(refused.on("bymetaconsole"));
        // A refused entry says why, and a later answer does not clear it;
        // the war is not remembered.
        OA_CHECK(
            refused.text("Static0") ==
            "Could not login to the Darien Crusades. Please try back later"
        );
        OA_CHECK(refused.kept("BYLastDarien").empty());
    }
    {
        Yard slow(store, kSlowReplay, 16, install.c_str());
        check_slow_news(slow, 32, 54);
        check_flash_under_help(slow);
    }
    {
        // The remembered land remains contested. Its flash began before the map was made.
        Yard same(store, kSlowReplay, 16, install.c_str(), "", "1", "8195");
        check_slow_news(same, 52, 74);
    }
    {
        // The land seen last has fallen to a side since: the map goes on to the next.
        Yard fallen(store, kSlowReplay, 16, install.c_str(), "", "1", "8194");
        check_slow_news(fallen, 32, 54);
    }
    {
        // Each film file starts with one letter for each of Darien's 313 territories.
        const auto scratch = oa::test::make_scratch_directory("oa-darien-history");
        const auto replay = scratch / "history.replay";
        std::filesystem::copy_file(kSlowReplay, replay);
        std::ofstream(replay, std::ios::app)
            << "\ndelay 14\nhttp second0.frd first.frd\nhttp second1.frd last.frd\n";
        std::ofstream(scratch / "first.frd")
            << "1 " << std::string(313, 'H') << "\n28 8200 Terror 1\n";
        std::ofstream(scratch / "last.frd")
            << "29 " << std::string(313, 'H') << "\n50 8200 Honor 2\n0\n";
        {
            Yard history(store, replay.string().c_str(), 16, install.c_str());
            check_history(history);
        }
        for (const bool later : {false, true}) {
            Yard failure(store, replay.string().c_str(), 16, install.c_str());
            check_history_failure(failure, later);
        }
        for (const bool leave : {false, true}) {
            Yard slow(store, replay.string().c_str(), 16, install.c_str());
            check_slow_replay(slow, leave);
        }
        // A refused connection leaves the empty destination untouched.
        {
            Yard refused(store, kSlowReplay, 16, install.c_str());
            check_no_replay(refused, "en", kNoReplay, true);
        }
        // A 404 completes with an empty file, even when a later file exists.
        std::ofstream(scratch / "first.frd").close();
        {
            Yard missing(store, replay.string().c_str(), 16, install.c_str());
            check_no_replay(missing, "de", "Keine Aufzeichnung dieses Krieges.", true);
        }
        // A starting map without changes must not ask for another file.
        std::ofstream(scratch / "first.frd") << "1 " << std::string(313, 'H') << "\n";
        {
            Yard empty(store, replay.string().c_str(), 16, install.c_str());
            check_no_replay(empty, "fr", "Aucun film pour cette guerre.", true);
        }
        std::ofstream(scratch / "first.frd") << "0\n";
        {
            Yard empty(store, replay.string().c_str(), 16, install.c_str());
            check_no_replay(empty, "it", "Nessun filmato per questa guerra.", true);
        }
        std::ofstream(replay, std::ios::app)
            << "\ndelay 1\ncrusades_reply {[Rover<S:command=metagame_leave_conf><I:result=0>]}\n"
               "crusades_reply {[Rover<S:command=terr_status>]}\n"
               "crusades_reply {[Rover<S:command=metagame_enter_conf><I:result=0>]}\n"
               "crusades_reply {[Rover<S:command=metagame_overview>]}\n";
        {
            Yard unnamed(store, replay.string().c_str(), 16, install.c_str());
            check_no_replay(unnamed, "es", "No hay video de esta guerra.", false);
        }
        std::filesystem::remove_all(scratch);
    }
    {
        Yard newcomer(store, kReplay, 16, install.c_str());
        check_visits(newcomer, false);
    }
    {
        Yard returning(store, kReplay, 16, install.c_str(), "first");
        check_visits(returning, true);
    }
    {
        Yard leaving(store, kReplay, 16, install.c_str());
        check_back(leaving);
    }
    {
        Yard fighting(store, kReplay, 16, install.c_str());
        check_war_room(fighting);
    }
    {
        Yard stranger(store, kReplay, 16, install.c_str(), "", "0");
        check_first_visit(stranger);
    }
    return oa::test::check_exit_status();
}
