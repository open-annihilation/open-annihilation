// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console on the game's multiplayer screens,
// driven by a Rover replay through the War Room session: a new and a
// returning player's welcome, the requests sent on entering, asking and
// leaving (read from the replay), the settings kept between visits, and
// every control of the screens shown. Everything is done with the pointer
// and the keys.

#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/war_room_stage.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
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
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards::war_room_stage;

constexpr const char* kReplay = OA_META_TEST_DATA "/kingdoms_meta_console.replay";
constexpr const char* kRefusedReplay = OA_META_TEST_DATA "/kingdoms_meta_refused.replay";

// The game's own words.
constexpr std::string_view kContestedHelp =
    "This is a contested territory. This is the only place where battles may be fought. Your "
    "victories and defeats will count for control of this land. Right click on the territory to "
    "battle here. The ~ key will cycle through additional information about the territories.";
constexpr std::string_view kBegunAnew = "The Darien Crusades has begun anew since your last visit. "
                                        "Click this button to see what you missed.";
constexpr std::string_view kDarienWelcome = "<Welcome to the Darien Crusades.>";
constexpr std::string_view kLeaveText =
    "You are about to exit the Darien Crusades.  Are you sure you want to do this?";

// Where the War Room keeps the Boneyards' settings in the player's folder.
constexpr const char* kSettingsFile = "warroom.conf";
constexpr std::string_view kSettingPrefix = "open-annihilation.kingdoms.boneyards.";

/// A stage on a replayed session.
struct Yard : public Replayed, public Stage {
    std::size_t heard{}; ///< the records of the replay already read

    /// @param last_darien the war the player's settings remember; empty for a new player
    Yard(
        oa::AssetStore& files,
        const char* replay,
        int frames,
        const char* install,
        std::string_view last_darien = {}
    )
        : Replayed(
              replay,
              install,
              [&](const std::filesystem::path& folder) {
                  if (!last_darien.empty())
                      oa::platform::preferences::save(
                          folder / kSettingsFile,
                          {{std::string(kSettingPrefix) + "BYLastDarien", std::string(last_darien)}}
                      );
              }
          ),
          Stage(
              files,
              session.dialogue(),
              [this](uint32_t now) { session.pump(now); },
              [this] { return &session.dialogue(); }
          ) {
        step(frames);
    }

    /// A setting the War Room kept in the player's folder; empty when none.
    [[nodiscard]] std::string kept(std::string_view name) const {
        const auto values = oa::platform::preferences::load(home / kSettingsFile);
        const auto found = values.find(std::string(kSettingPrefix) + std::string(name));
        return found == values.end() ? std::string{} : found->second;
    }

    /// The records sent to the online service since the last call.
    [[nodiscard]] Rows sent() {
        Rows found;
        oa::boneyards::ReplaySent request{};
        for (; oa::boneyards::rover_replay_sent(heard, &request); ++heard)
            if (request.request == oa::boneyards::ReplayRequest::record)
                found.emplace_back(request.text);
        return found;
    }

    /// The sentence shown on the notice in front.
    [[nodiscard]] std::string told() const {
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
        if (way != ways.end() && !way->told.empty())
            OA_CHECK(yard.told() == way->told);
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
    OA_CHECK(yard.on("ok") && yard.told() == kContestedHelp);
    OA_CHECK(yard.kept("BYHelp_MetaConsole") == "1");
    yard.click("Ok");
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

    // Entering asks the service and then the selected territory's overview.
    enter(yard);
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=enter_metagame"}, {"command=terr_info_req", "terr_id=", "type=overview"}}
    ));
    // The war has begun anew only for a player who remembers another one.
    if (returning) {
        OA_CHECK(yard.on("ok") && yard.told() == kBegunAnew);
        yard.click("Ok");
    }
    OA_CHECK(yard.on("bymetaconsole"));
    OA_CHECK(yard.kept("BYLastDarien") == "second");
    OA_CHECK(!yard.text("TName").empty());

    // Overview and Details ask for the territory's news.
    click_on(yard, "TName", "Overview");
    OA_CHECK(sent_in_order(yard.sent(), {{"command=terr_info_req", "type=overview"}}));
    click_on(yard, "TName", "Details");
    OA_CHECK(sent_in_order(
        yard.sent(),
        {{"command=terr_info_req", "type=history"},
         {"command=terr_info_req", "type=status"},
         {"command=terr_info_req", "type=mapinfo"},
         {"command=terr_info_req", "type=recon"}}
    ));
    yard.step(8);
    (void)yard.sent();
    check_map(yard);

    // Every control of the meta console.
    const Way meta_ways[] = {
        {"WarRoom", "bymetaleave"},
        {"MetaWarConsole", "bymetawarconsole"},
        {"News", "ok", "The news is not in this build."},
        {"Help", "ok", "The online help is not in this build."},
        {"House", "ok", "House information is not in this build."},
        {"Movie", "ok", "The Darien History download is not in this build."},
    };
    walk(
        yard,
        "bymetaconsole",
        all_but(kMetaControls, "Back"),
        meta_ways,
        [&](std::string_view name) {
            if (name == "WarRoom")
                click_on(yard, "DontShow", "Cancel");
            else if (name == "MetaWarConsole")
                click_on(yard, "GatheringName", "Metagame");
            else
                yard.click("Ok");
            yard.step(2);
        }
    );
    (void)yard.sent();

    // Every control of the leave box. Cancel stays; the tick only ticks.
    click_on(yard, "TName", "WarRoom");
    OA_CHECK(yard.on("bymetaleave") && yard.text("Message") == kLeaveText);
    const Way leave_ways[] = {{"Ok", "bywarconsole"}, {"Cancel", "bymetaconsole"}};
    walk(yard, "bymetaleave", kLeaveControls, leave_ways, [&](std::string_view name) {
        if (name == "Ok") {
            // Leaving sends the request; the next entry asks again.
            OA_CHECK(sent_in_order(yard.sent(), {{"command=leave_metagame"}}));
            OA_CHECK(yard.on("bywarconsole"));
            enter(yard);
            OA_CHECK(sent_in_order(
                yard.sent(),
                {{"command=enter_metagame"}, {"command=terr_info_req", "type=overview"}}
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

    // Its houses button is off, and two buttons have help of their own.
    const auto button = [&](std::string_view name) {
        const Widget* w = yard.find(name);
        OA_CHECK(w != nullptr);
        return w != nullptr ? *w : Widget{};
    };
    OA_CHECK(button("Metagame").help.text.text == "Map of Darien");
    OA_CHECK(button("Quickplay").help.text.text == "Houses (Coming Soon)");
    OA_CHECK(button("Quickplay").state == 0);

    // Every control of its war room and of its people, gathering and battles windows.
    const Way war_ways[] = {
        {"Metagame", "bymetaconsole"},
        {"News", "bypagemessagedialogue", "The news is not in this build."},
        {"Help", "bypagemessagedialogue", "The online help is not in this build."},
    };
    const auto war_back = [&](std::string_view name) {
        if (name == "Metagame")
            click_on(yard, "TName", "MetaWarConsole");
        else if (yard.screens.current() == "bypagemessagedialogue")
            yard.click("Cancel");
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
        {"Battles", kBattlesControls, {"BattleAction", "bybattlehostdialogue"}},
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
    // Back is walked last: it leaves the Boneyards from its war room.
    walk(yard, "bymetawarconsole", all_but(kWarControls, "Back"), war_ways, war_back);
    click_on(yard, "GatheringName", "Back");
    yard.step(2);
    OA_CHECK(yard.on("selectgame") && !yard.screens.in_war_room());
    // Leaving the War Room leaves the Crusades; the request goes out with
    // the next frame.
    yard.session.leave();
    yard.step(1);
    OA_CHECK(sent_in_order(yard.sent(), {{"command=leave_metagame"}}));
}

/// Back on the meta console itself leaves the Boneyards.
void check_back(Yard& yard) {
    OA_CHECK(yard.on("bypagemessagedialogue"));
    yard.click("Ok");
    enter(yard);
    OA_CHECK(yard.on("bymetaconsole"));
    (void)yard.sent();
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
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    {
        Yard refused(store, kRefusedReplay, 16, folder.c_str());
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
        Yard newcomer(store, kReplay, 16, folder.c_str());
        check_visits(newcomer, false);
    }
    {
        Yard returning(store, kReplay, 16, folder.c_str(), "first");
        check_visits(returning, true);
    }
    {
        Yard leaving(store, kReplay, 16, folder.c_str());
        check_back(leaving);
    }
    return oa::test::check_exit_status();
}
