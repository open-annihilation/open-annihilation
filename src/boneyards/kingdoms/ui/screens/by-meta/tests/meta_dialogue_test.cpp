// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console and its leave box, driven directly with
// written-down actions: the labels and picture, what each button asks its
// owner for, and the leave box. The welcomes, the requests sent and the
// Crusades' war room are checked over a replay, on the game's screens, in
// meta_console_test.cpp.

#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using oa::boneyards::kingdoms_crusades::CrusadesData;
using oa::boneyards::kingdoms_crusades::Owner;
using oa::boneyards::kingdoms_crusades::Territory;
using oa::boneyards::kingdoms_ui_screens_by_meta::MetaActions;
using oa::boneyards::kingdoms_ui_screens_by_meta::MetaConsole;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;

/// What the meta console asked its owner to do, written down.
struct FakeActions {
    int entered{};
    int left{};
    std::vector<std::string> kinds{}; ///< the territory news asked for, in order
    int32_t terr{};
    int remembered{};
    bool dont_show{};
    int selected{};
    bool offline{};

    [[nodiscard]] MetaActions table() {
        using oa::boneyards::ServiceResult;
        MetaActions a{};
        a.user = this;
        a.enter = [](void* user) {
            auto* self = static_cast<FakeActions*>(user);
            ++self->entered;
            return self->offline ? ServiceResult::not_connected : ServiceResult::pending;
        };
        a.leave = [](void* user) {
            ++static_cast<FakeActions*>(user)->left;
            return ServiceResult::pending;
        };
        a.select = [](void*, int) { return ServiceResult::pending; };
        a.request = [](void* user, int32_t terr, const char* kind) {
            auto* self = static_cast<FakeActions*>(user);
            self->terr = terr;
            self->kinds.emplace_back(kind != nullptr ? kind : "");
            return ServiceResult::pending;
        };
        a.selected = [](void* user) { return static_cast<FakeActions*>(user)->selected; };
        a.dont_show = [](void* user) { return static_cast<FakeActions*>(user)->dont_show; };
        a.remember_dont_show = [](void* user) { ++static_cast<FakeActions*>(user)->remembered; };
        return a;
    }
};

/// Adds an enabled control with no words to a panel.
Widget& add_control(Widget& panel, Kind kind, const char* name) {
    Widget control;
    control.kind = kind;
    control.name.text = name;
    control.state = 2;
    return panel.children.emplace_back(std::move(control));
}

/// The meta console's labels and buttons, as its screen file names them.
Widget meta_panel() {
    Widget panel;
    for (const char* name :
         {"TName", "PChat", "GForm", "GProgress", "MapN", "MapT", "TimeC", "Static0"})
        add_control(panel, Kind::static_widget, name);
    for (const char* name :
         {"Back",
          "WarRoom",
          "News",
          "Help",
          "House",
          "Details",
          "MetaWarConsole",
          "Overview",
          "Movie"})
        add_control(panel, Kind::button, name);
    return panel;
}

/// The leave box's controls, its tick ticked or not.
Widget leave_panel(bool ticked) {
    Widget leave;
    add_control(leave, Kind::static_widget, "Message");
    add_control(leave, Kind::button, "Ok");
    add_control(leave, Kind::button, "Cancel");
    add_control(leave, Kind::check_box, "DontShow").state = ticked ? 4 : 2;
    return leave;
}

[[nodiscard]] std::string caption_of(const Widget& panel, std::string_view name) {
    for (const Widget& w : panel.children)
        if (w.name.text == name) {
            const auto state = static_cast<std::size_t>(w.state);
            return state < w.texts.size() ? w.texts[state].text.text : std::string{};
        }
    return {};
}

[[nodiscard]] int32_t state_of(const Widget& panel, std::string_view name) {
    for (const Widget& w : panel.children)
        if (w.name.text == name)
            return w.state;
    return -1;
}

CrusadesData direct_data() {
    CrusadesData data;
    Territory t;
    t.terr_id = 2007;
    t.name = "Veruna";
    t.players_chatting = 3;
    t.games_forming = 1;
    t.battles_in_progress = 2;
    t.map_name = "Geola";
    t.map_type = "Coastal";
    t.contest_line = "1d Contested";
    data.map.territories.push_back(t);
    data.map.entered = true;
    data.painted.width = 2;
    data.painted.height = 2;
    data.painted.pixels = {1, 2, 3, 4};
    return data;
}

/// Opening, the labels, the requests and the ways out.
void check_buttons(const oa::AssetStore& files) {
    FakeActions actions;
    const auto acts = actions.table();
    const CrusadesData data = direct_data();

    MetaConsole meta;
    meta.open(data, acts);
    // Opening asks to enter and tells nothing until the entry is answered.
    OA_CHECK(actions.entered == 1);
    OA_CHECK(meta.take_notice().text.empty());
    OA_CHECK(meta.screen() == "bymetaconsole");
    OA_CHECK(meta.holds("bymetaconsole") && meta.holds("bymetaleave"));
    OA_CHECK(!meta.holds("bymetawarconsole"));
    // The first refresh turns the buttons on; the next writes the labels.
    Widget panel = meta_panel();
    for (Widget& w : panel.children)
        if (w.kind == Kind::button)
            w.state = 0;
    meta.opened(panel, files);
    OA_CHECK(state_of(panel, "Back") == 2 && caption_of(panel, "TName").empty());
    OA_CHECK(meta.refresh(panel, files));
    OA_CHECK(caption_of(panel, "TName") == "Veruna");
    OA_CHECK(caption_of(panel, "PChat") == "3");
    OA_CHECK(caption_of(panel, "GForm") == "1");
    OA_CHECK(caption_of(panel, "GProgress") == "2");
    OA_CHECK(caption_of(panel, "MapN") == "Geola");
    OA_CHECK(caption_of(panel, "MapT") == "Coastal");
    OA_CHECK(caption_of(panel, "TimeC") == "1d Contested");
    OA_CHECK(!meta.refresh(panel, files));
    const auto pictures = meta.pictures();
    OA_CHECK(pictures.size() == 1 && pictures.front().width == 2 && pictures.front().height == 2);

    // Overview asks for the overview; Details for the history, status, map
    // and, while no side holds the territory, its reconnaissance.
    meta.press(panel, "Overview");
    OA_CHECK(actions.terr == 2007 && actions.kinds == std::vector<std::string>{"overview"});
    actions.kinds.clear();
    meta.press(panel, "Details");
    const std::vector<std::string> contested{"history", "status", "mapinfo", "recon"};
    OA_CHECK(actions.kinds == contested);

    // News, Help, House and the Darien History say they are not here.
    const std::pair<const char*, const char*> absent[] = {
        {"News", "The news is not in this build."},
        {"Help", "The online help is not in this build."},
        {"House", "House information is not in this build."},
        {"Movie", "The Darien History download is not in this build."},
    };
    for (const auto& [button, told] : absent) {
        meta.press(panel, button);
        OA_CHECK(meta.take_notice().text == told);
    }

    // Crusades Room asks the owner for the Crusades' war room, once.
    meta.press(panel, "MetaWarConsole");
    OA_CHECK(meta.war_console_wanted() && !meta.war_console_wanted());
    OA_CHECK(meta.screen() == "bymetaconsole");

    // The public War Room asks first; dismissing the box or Cancel stays.
    meta.press(panel, "WarRoom");
    OA_CHECK(meta.screen() == "bymetaleave");
    Widget leave = leave_panel(false);
    for (const char* button : {"Ok", "Cancel"})
        for (Widget& w : leave.children)
            if (w.name.text == button)
                w.state = 0;
    OA_CHECK(meta.refresh(leave, files));
    OA_CHECK(state_of(leave, "Ok") == 2 && state_of(leave, "Cancel") == 2);
    meta.dismiss();
    OA_CHECK(meta.screen() == "bymetaconsole");
    meta.press(panel, "WarRoom");
    meta.press(leave, "Cancel");
    OA_CHECK(meta.screen() == "bymetaconsole" && actions.left == 0);

    // Ok without the tick leaves and remembers nothing.
    meta.press(panel, "WarRoom");
    meta.press(leave, "Ok");
    OA_CHECK(actions.left == 1 && actions.remembered == 0);
    OA_CHECK(meta.war_room_wanted() && !meta.war_room_wanted());

    // Ok with the tick remembers it.
    meta.press(panel, "WarRoom");
    Widget ticked = leave_panel(true);
    meta.press(ticked, "Ok");
    OA_CHECK(actions.left == 2 && actions.remembered == 1);
    OA_CHECK(meta.war_room_wanted());

    // Remembered away, the public War Room is reached at once.
    actions.dont_show = true;
    meta.press(panel, "WarRoom");
    OA_CHECK(meta.screen() == "bymetaconsole");
    OA_CHECK(actions.left == 3 && meta.war_room_wanted());
    actions.dont_show = false;

    // Back leaves the Boneyards, once.
    OA_CHECK(!meta.leaves());
    meta.press(panel, "Back");
    OA_CHECK(meta.leaves() && !meta.leaves());

    // Closing keeps nothing; dismissing the console closes it.
    meta.dismiss();
    OA_CHECK(!meta.is_open() && meta.screen().empty() && !meta.holds("bymetaconsole"));
    meta.open(data, acts);
    meta.close();
    OA_CHECK(!meta.is_open());
    OA_CHECK(!meta.refresh_under("bymetaconsole", panel));
}

/// What the status line says, the territory shown and the painted map.
void check_labels(const oa::AssetStore& files) {
    FakeActions actions;
    const auto acts = actions.table();

    // Not entered yet, the console says it is checking; an entry's notice
    // replaces that, and an entry answered anew is told in a box.
    {
        CrusadesData waiting = direct_data();
        waiting.map.entered = false;
        MetaConsole meta;
        meta.open(waiting, acts);
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        OA_CHECK(caption_of(panel, "Static0") == "Checking Crusade Status...");
        // The map is not shown before the entry is answered.
        OA_CHECK(meta.pictures().empty());
        meta.set_notice("Could not login to the Darien Crusades. Please try back later", false);
        OA_CHECK(meta.take_notice().text.empty());
        (void)meta.refresh(panel, files);
        OA_CHECK(
            caption_of(panel, "Static0") ==
            "Could not login to the Darien Crusades. Please try back later"
        );
        meta.set_notice("", true);
        OA_CHECK(
            meta.take_notice().text == "The Darien Crusades has begun anew since your last "
                                       "visit. Click this button to see what you missed."
        );
        OA_CHECK(meta.take_notice().text.empty());
    }

    // A service that is not there says so.
    {
        FakeActions offline_actions;
        offline_actions.offline = true;
        CrusadesData data = direct_data();
        data.map.entered = false;
        MetaConsole offline;
        offline.open(data, offline_actions.table());
        OA_CHECK(
            offline.take_notice().text == "The Crusades service is not available in this build."
        );
        // The console goes on saying so: it does not wait for an answer.
        Widget panel = meta_panel();
        (void)offline.refresh(panel, files);
        OA_CHECK(
            caption_of(panel, "Static0") == "The Crusades service is not available in this build."
        );
    }

    // The territory the owner selected is shown; one past the map's end
    // falls back to the first. Details of a held territory skip the
    // reconnaissance.
    {
        CrusadesData edge = direct_data();
        Territory second;
        second.terr_id = 2008;
        second.name = "Second";
        second.owner = Owner::honor;
        edge.map.territories.push_back(second);
        MetaConsole meta;
        meta.open(edge, acts);
        actions.selected = 1;
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        OA_CHECK(caption_of(panel, "TName") == "Second");
        actions.kinds.clear();
        meta.press(panel, "Details");
        const std::vector<std::string> held{"history", "status", "mapinfo"};
        OA_CHECK(actions.kinds == held && actions.terr == 2008);
        edge.map.territories.pop_back();
        (void)meta.refresh(panel, files);
        OA_CHECK(caption_of(panel, "TName") == "Veruna");
        // The leave box stands over it, and the console under it still writes.
        meta.press(panel, "WarRoom");
        Widget under;
        add_control(under, Kind::static_widget, "TName");
        OA_CHECK(!meta.refresh_under("bymetaleave", under));
        OA_CHECK(meta.refresh_under("bymetaconsole", under));
        OA_CHECK(caption_of(under, "TName") == "Veruna");
    }

    // A painted map with no width, or no pixels, shows no picture.
    {
        CrusadesData flat = direct_data();
        flat.painted.width = 0;
        MetaConsole meta;
        meta.open(flat, acts);
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        OA_CHECK(meta.pictures().empty());
        CrusadesData blank = direct_data();
        blank.painted.pixels.clear();
        MetaConsole meta2;
        meta2.open(blank, acts);
        (void)meta2.refresh(panel, files);
        OA_CHECK(meta2.pictures().empty());
    }
}

} // namespace

int main() {
    const oa::AssetStore files{oa::test::make_scratch_directory("oa-meta-direct")};
    check_buttons(files);
    check_labels(files);
    return oa::test::check_exit_status();
}
