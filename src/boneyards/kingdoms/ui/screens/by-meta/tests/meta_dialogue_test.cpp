// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console and its leave box, driven directly with
// written-down actions: the labels and pictures, what each button asks its
// owner for, the leave box, and the map's clock, keys, presses and menus. The welcomes, the requests sent and the
// Crusades' war room are checked over a replay, on the game's screens, in
// meta_console_test.cpp.

#include "map_view.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using oa::boneyards::kingdoms_crusades::CrusadesData;
using oa::boneyards::kingdoms_crusades::Owner;
using oa::boneyards::kingdoms_crusades::Territory;
namespace by = oa::boneyards::kingdoms_ui_screens_by_meta;
using by::MapPlace;
using by::MetaActions;
using by::MetaConsole;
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
    int histories{};
    int read{};                ///< the help boxes read
    bool lit{};                ///< the settings keep the territory lit
    std::vector<bool> kept{};  ///< what was remembered of that
    std::vector<int> chosen{}; ///< the territories selected, in order

    /// A page asked for.
    struct Page {
        int territory{};
        by::TerritoryPage page{};
        std::size_t asked{}; ///< how much news was asked for before it
        bool operator==(const Page&) const = default;
    };

    std::vector<Page> pages{};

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
        a.select = [](void* user, int index) {
            auto* self = static_cast<FakeActions*>(user);
            self->chosen.push_back(index);
            self->selected = index;
            return ServiceResult::pending;
        };
        a.request = [](void* user, int32_t terr, const char* kind) {
            auto* self = static_cast<FakeActions*>(user);
            self->terr = terr;
            self->kinds.emplace_back(kind != nullptr ? kind : "");
            return ServiceResult::pending;
        };
        a.show_page = [](void* user, int index, by::TerritoryPage page) {
            auto* self = static_cast<FakeActions*>(user);
            self->pages.push_back({index, page, self->kinds.size()});
        };
        a.show_history = [](void* user) { ++static_cast<FakeActions*>(user)->histories; };
        a.selected = [](void* user) { return static_cast<FakeActions*>(user)->selected; };
        a.dont_show = [](void* user) { return static_cast<FakeActions*>(user)->dont_show; };
        a.remember_dont_show = [](void* user) { ++static_cast<FakeActions*>(user)->remembered; };
        a.first_help = [](void* user, by::MapHelp help) {
            auto* self = static_cast<FakeActions*>(user);
            const int bit = static_cast<int>(help);
            const bool first = (self->read & bit) == 0;
            self->read |= bit;
            return first;
        };
        a.stays_lit = [](void* user) { return static_cast<FakeActions*>(user)->lit; };
        a.remember_lit = [](void* user, bool lit) {
            static_cast<FakeActions*>(user)->kept.push_back(lit);
        };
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
    data.map.owners_known = true;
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
    // A language pack names the map by its file's name, in small letters.
    namespace languages = oa::kingdoms::data::languages;
    languages::set_catalogue_hooks(
        [](const char* id) noexcept -> const char* {
            return std::string_view(id) == "geola" ? "\u0413\u0435\u043e\u043b\u0430" : nullptr;
        },
        nullptr
    );
    OA_CHECK(meta.refresh(panel, files));
    OA_CHECK(caption_of(panel, "MapN") == "\u0413\u0435\u043e\u043b\u0430");
    languages::set_catalogue_hooks(nullptr, nullptr);
    OA_CHECK(meta.refresh(panel, files));
    OA_CHECK(caption_of(panel, "MapN") == "Geola");
    const auto pictures = meta.pictures();
    OA_CHECK(pictures.size() == 2 && pictures.front().width == 2 && pictures.front().height == 2);

    // Overview asks for the overview; Details for the history, status, map
    // and, while no side holds the territory, its reconnaissance. Each opens
    // its page first. Nothing opened with the console.
    using Pages = std::vector<FakeActions::Page>;
    OA_CHECK(actions.pages.empty());
    meta.press(panel, "Overview");
    OA_CHECK(actions.terr == 2007 && actions.kinds == std::vector<std::string>{"overview"});
    OA_CHECK((std::exchange(actions.pages, {}) == Pages{{0, by::TerritoryPage::overview, 0}}));
    actions.kinds.clear();
    meta.press(panel, "Details");
    const std::vector<std::string> contested{"history", "status", "mapinfo", "recon"};
    OA_CHECK(actions.kinds == contested);
    OA_CHECK((std::exchange(actions.pages, {}) == Pages{{0, by::TerritoryPage::contested, 0}}));

    // News and Help ask the owner for their consoles, once.
    using oa::boneyards::kingdoms_ui_screens_by_nni::ContentsKind;
    OA_CHECK(!meta.takes_contents());
    meta.press(panel, "News");
    OA_CHECK(meta.takes_contents() == ContentsKind::news && !meta.takes_contents());
    meta.press(panel, "Help");
    OA_CHECK(meta.takes_contents() == ContentsKind::help && !meta.takes_contents());
    OA_CHECK(meta.screen() == "bymetaconsole");

    // History opens from the map, while Houses stays unavailable.
    OA_CHECK(state_of(panel, "Movie") == 2);
    OA_CHECK(state_of(panel, "House") == 0);
    meta.press(panel, "House");
    OA_CHECK(actions.histories == 0);
    meta.press(panel, "Movie");
    OA_CHECK(actions.histories == 1 && meta.screen() == "bymetaconsole");
    for (const Widget& w : panel.children)
        if (w.name.text == "House")
            OA_CHECK(w.help.text.text == "Houses (Coming Soon)");

    // Crusades Room asks the owner for the war room of the territory selected, once.
    meta.press(panel, "MetaWarConsole");
    const auto asked = meta.war_console_wanted();
    OA_CHECK(asked && asked->territory == 0 && !asked->battles);
    OA_CHECK(!meta.war_console_wanted());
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
    // replaces that, and a warning is told in a box.
    {
        CrusadesData waiting = direct_data();
        waiting.map.entered = false;
        waiting.map.owners_known = false;
        MetaConsole meta;
        meta.open(waiting, acts);
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        OA_CHECK(caption_of(panel, "Static0") == "Checking Crusade Status...");
        // The map is not shown before the service tells who holds what.
        OA_CHECK(meta.pictures().empty());
        meta.set_notice("Could not login to the Darien Crusades. Please try back later", false);
        OA_CHECK(meta.take_notice().text.empty());
        (void)meta.refresh(panel, files);
        OA_CHECK(
            caption_of(panel, "Static0") ==
            "Could not login to the Darien Crusades. Please try back later"
        );
        meta.set_notice("Already logged in", false, true);
        OA_CHECK(meta.take_notice().text == "Already logged in");
        OA_CHECK(meta.take_notice().text.empty());
    }

    // A service may tell who holds what and never confirm the entry: the map
    // is shown all the same, and the status line goes on checking.
    {
        CrusadesData unconfirmed = direct_data();
        unconfirmed.map.entered = false;
        MetaConsole meta;
        meta.open(unconfirmed, acts);
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        OA_CHECK(!meta.pictures().empty());
        OA_CHECK(caption_of(panel, "TName") == "Veruna");
        OA_CHECK(caption_of(panel, "Static0") == "Checking Crusade Status...");
    }

    // Entered, but not told yet who holds what: no land is shown, by name or
    // on the map, until the owners come.
    {
        CrusadesData early = direct_data();
        early.map.owners_known = false;
        MetaConsole meta;
        meta.open(early, acts);
        Widget panel = meta_panel();
        (void)meta.refresh(panel, files);
        for (const char* label : {"TName", "PChat", "GForm", "GProgress", "MapN", "MapT", "TimeC"})
            OA_CHECK(caption_of(panel, label).empty());
        OA_CHECK(meta.pictures().empty());
        early.map.owners_known = true;
        OA_CHECK(meta.refresh(panel, files));
        OA_CHECK(caption_of(panel, "TName") == "Veruna" && caption_of(panel, "PChat") == "3");
        OA_CHECK(!meta.pictures().empty());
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

// The places of the map, the small map and the labels on the panel.
constexpr MapPlace kMapCorner{28, 114};
constexpr MapPlace kSmallCorner{452, 114};
constexpr MapPlace kInLabels{500, 300};
constexpr MapPlace kFrame{44, 31};
constexpr int32_t kColumns = 1672, kRows = 1083;
// The arrow keys' codes.
constexpr int32_t kRight = 0x195, kLeft = 0x193, kDown = 0x196, kUp = 0x194;

/// A map of the installed one's size: the left half is contested, the right
/// half held, and the lowest rows are contested by another territory.
CrusadesData wide_data() {
    CrusadesData data = direct_data();
    data.map.territories.clear();
    const auto add = [&](int32_t id, Owner owner, int32_t x, int32_t y) {
        Territory t;
        t.terr_id = id;
        t.name = std::to_string(id);
        t.owner = owner;
        t.fire_x = x;
        t.fire_y = y;
        data.map.territories.push_back(t);
    };
    add(8193, Owner::contested, 700, 500);
    add(8194, Owner::honor, 900, 500);
    add(8195, Owner::contested, 700, 700);
    auto& map = data.painted;
    map.width = kColumns;
    map.height = kRows;
    map.pixels.clear();
    for (int32_t y = 0; y < kRows; ++y)
        for (int32_t x = 0; x < kColumns; ++x)
            map.pixels.push_back(static_cast<uint16_t>(0x8000 | (x % 32) << 10 | (y % 32) << 5));
    map.territories.assign(static_cast<std::size_t>(kRows / 2 * kColumns / 2 + kColumns), 0);
    for (int32_t y = 0; y < kRows; y += 2)
        for (int32_t x = 0; x < kColumns; x += 2)
            map.territories[static_cast<std::size_t>(y / 2 * kColumns / 2 + x / 2)] = y >= 560 ? 2
                                                                                      : x >= 836
                                                                                          ? 1
                                                                                          : 0;
    return data;
}

/// A console on that map, whose clock the test turns.
struct MapStage {
    const oa::AssetStore& files;
    FakeActions actions{};
    CrusadesData data = wide_data();
    MetaConsole meta{};
    Widget panel = meta_panel();
    uint32_t ticks{};

    MapStage(const oa::AssetStore& installed, bool lit) : files(installed) {
        actions.lit = lit;
        const auto place = [&](const char* name, MapPlace at, MapPlace size) {
            Widget& w = add_control(panel, Kind::static_widget, name);
            w.x = at.x;
            w.y = at.y;
            w.width = size.x;
            w.height = size.y;
        };
        place("LargeMap0", kMapCorner, {by::kMapWindowWidth, by::kMapWindowHeight});
        place("MiniMap0", kSmallCorner, {by::kSmallMapWidth, by::kSmallMapHeight});
        place("MapBorder", kSmallCorner, kFrame);
        meta.open(data, actions.table());
        meta.opened(panel, files);
        meta.pump(1);
        frame();
    }

    void frame() { (void)meta.refresh(panel, files); }

    /// Runs the clock some ticks, showing the console after each.
    void run(int count) {
        for (int i = 0; i < count; ++i) {
            meta.pump(++ticks * 1000 / 30 + 1);
            frame();
        }
    }

    /// Runs the clock some ticks with something over the map, which is painted beneath.
    void run_under(int count) {
        for (int i = 0; i < count; ++i) {
            meta.pump(++ticks * 1000 / 30 + 1);
            (void)meta.refresh_under("bymetaconsole", panel);
        }
    }

    void point(MapPlace at) { meta.moved(panel, at.x, at.y); }

    void press(MapPlace at, bool secondary = false) {
        meta.pressed_away(panel, at.x, at.y, secondary);
    }

    /// The first picture shown: the map window.
    [[nodiscard]] std::span<const uint16_t> window() const {
        const auto shown = meta.pictures();
        OA_CHECK(!shown.empty() && shown.front().width == by::kMapWindowWidth);
        return shown.empty() ? std::span<const uint16_t>{} : shown.front().samples;
    }

    /// Tells whether the window shows the map from a place on. The tint
    /// changes green and blue, so only the columns and unlit rows count.
    [[nodiscard]] bool shows(MapPlace view) const {
        const auto seen = window();
        if (seen.empty())
            return false;
        bool same = true;
        for (const MapPlace at : {MapPlace{0, 0}, {411, 0}, {0, 261}, {200, 130}}) {
            const auto got = seen[static_cast<std::size_t>(at.y * by::kMapWindowWidth + at.x)];
            same = same && ((got >> 10) & 31) == (view.x + at.x) % 32;
        }
        return same;
    }

    /// Tells whether the pixel at the window's corner is tinted.
    [[nodiscard]] bool lit() const {
        const auto seen = window();
        return !seen.empty() && (seen.front() & 31) != 0;
    }

    /// The words of the menu in front.
    [[nodiscard]] std::vector<std::string> menu() {
        Widget box;
        for (const char* name : {"1", "2", "3"})
            add_control(box, Kind::button, name);
        meta.opened(box, files);
        std::vector<std::string> found;
        for (const Widget& w : box.children)
            if (!w.texts.empty() && !w.texts.front().text.text.empty())
                found.push_back(w.texts.front().text.text);
        return found;
    }

    [[nodiscard]] std::vector<std::string> asked() { return std::exchange(actions.kinds, {}); }

    /// Whether one page was opened, before any news was asked for.
    [[nodiscard]] bool opened_page(int territory, by::TerritoryPage page) {
        const std::vector<FakeActions::Page> wanted{{territory, page, 0}};
        return std::exchange(actions.pages, {}) == wanted;
    }
};

/// Where the window opens on a territory's fire.
[[nodiscard]] MapPlace centred(const MapStage& stage, std::size_t territory) {
    const Territory& t = stage.data.map.territories[territory];
    const auto& map = stage.data.painted;
    return by::aim_view(map, kFrame, by::on_small_map(map, {t.fire_x, t.fire_y})).value();
}

/// The window moves while the pointer rests at an edge of the screen, and
/// stands still while a menu or a box is in front.
void check_panning(const oa::AssetStore& files) {
    MapStage stage(files, true);
    MapPlace view = centred(stage, 0);
    OA_CHECK(stage.shows(view));
    stage.run(3);
    OA_CHECK(stage.shows(view));
    float speed = by::kFirstPanSpeed;
    const auto pan = [&](int ticks) {
        for (int i = 0; i < ticks; ++i)
            (void)by::pan_view(stage.data.painted, view, {0, 240}, speed);
    };
    stage.point({0, 240});
    stage.run(9);
    pan(9);
    OA_CHECK(view.x < centred(stage, 0).x - 8 && stage.shows(view));

    // A menu, then the leave box, holds the window. The time under them is not made up.
    stage.press({200, 200}, true);
    OA_CHECK(stage.meta.screen() == "rc2line");
    const auto hold = [&] {
        const std::vector<uint16_t> before(stage.window().begin(), stage.window().end());
        stage.run_under(9);
        stage.meta.dismiss();
        OA_CHECK(stage.meta.screen() == "bymetaconsole");
        stage.frame();
        OA_CHECK(std::ranges::equal(before, stage.window()));
    };
    hold();
    stage.run(1);
    pan(1);
    OA_CHECK(stage.shows(view));
    stage.meta.press(stage.panel, "WarRoom");
    hold();

    // A long wait is made up by five ticks at most.
    stage.ticks += 300;
    stage.meta.pump(stage.ticks * 1000 / 30 + 1);
    stage.frame();
    pan(5);
    OA_CHECK(stage.shows(view));
    // Away from the edges it stands.
    stage.point({300, 240});
    stage.run(5);
    OA_CHECK(stage.shows(view));
}

/// The selected territory flashes: on opening, by C and by a selection; S
/// keeps it lit or unlit, and the settings remember that.
void check_flash(const oa::AssetStore& files) {
    MapStage stage(files, false);
    by::MapFlash flash{false, true, by::kFlashChanges, by::kOpeningFlashWait};
    int changes = 0;
    const auto follow = [&](int ticks) {
        changes = 0;
        bool same = true;
        for (int i = 0; i < ticks; ++i) {
            changes += by::step_flash(flash) ? 1 : 0;
            stage.run(1);
            same = same && stage.lit() == flash.lit;
        }
        return same;
    };
    OA_CHECK(stage.lit());
    OA_CHECK(follow(120) && changes == by::kFlashChanges);

    // C brings the window back to the selected territory, which flashes again.
    const MapPlace home = centred(stage, 0);
    OA_CHECK(stage.meta.key(stage.panel, kRight) && stage.meta.key(stage.panel, kDown));
    stage.frame();
    OA_CHECK(stage.shows({home.x + 5, home.y + 5}) && !stage.shows(home));
    OA_CHECK(stage.meta.key(stage.panel, kLeft));
    stage.frame();
    OA_CHECK(stage.shows(home));
    OA_CHECK(stage.meta.key(stage.panel, kUp) && stage.meta.key(stage.panel, kRight));
    for (const int32_t key : {int32_t{'c'}, int32_t{'C'}}) {
        OA_CHECK(stage.meta.key(stage.panel, key));
        stage.frame();
        OA_CHECK(stage.shows(home));
        flash.left = by::kFlashChanges;
        flash.wait = by::kFlashWait;
        OA_CHECK(follow(80) && changes == by::kFlashChanges);
    }
    OA_CHECK(!stage.meta.key(stage.panel, 'x'));

    // S keeps the territory lit, and then unlit, with no flash.
    OA_CHECK(stage.meta.key(stage.panel, 's'));
    stage.frame();
    OA_CHECK(stage.lit());
    stage.run(80);
    OA_CHECK(stage.lit());
    OA_CHECK(stage.meta.key(stage.panel, 'S'));
    stage.frame();
    OA_CHECK(!stage.lit());
    OA_CHECK(stage.actions.kept == (std::vector<bool>{true, false}));

    // The settings' choice holds from the opening.
    MapStage steady(files, true);
    steady.run(120);
    OA_CHECK(steady.lit() && steady.actions.kept.empty());

    // The map comes back over the territory selected meanwhile, lit.
    stage.actions.selected = 2;
    stage.meta.show_again();
    stage.frame();
    OA_CHECK(stage.shows(centred(stage, 2)));
}

/// The change of hands is centred and clears after a hundred of the map's ticks,
/// however many pictures are drawn between them.
void check_top_honors(const oa::AssetStore& files) {
    MapStage stage(files, true);
    stage.data.map.event_line =
        "Right Land is now controlled by Terror. Sir Robin owns top honors in this land.";
    stage.meta.pump(34);
    OA_CHECK(stage.meta.screen() == "rc1line");
    Widget hint;
    stage.meta.opened(hint, files);
    OA_CHECK(hint.width == 300 && hint.x == 170 && hint.y + hint.height / 2 == 240);
    stage.ticks = 1;
    for (int picture = 0; picture < 200; ++picture)
        (void)stage.meta.refresh(hint, files);
    OA_CHECK(stage.meta.screen() == "rc1line");
    for (int tick = 0; tick < 99; ++tick)
        stage.meta.pump(++stage.ticks * 1000 / 30 + 1);
    OA_CHECK(stage.meta.screen() == "rc1line");
    stage.meta.pump(++stage.ticks * 1000 / 30 + 1);
    OA_CHECK(stage.meta.screen() == "bymetaconsole");
    stage.run(2);
    OA_CHECK(stage.meta.screen() == "bymetaconsole");
}

/// A hint grows by the map's clock, however many pictures are drawn between ticks.
void check_help_clock(const oa::AssetStore& files) {
    MapStage stage(files, true);
    stage.press({200, 200});
    OA_CHECK(stage.meta.screen() == "rc1line");
    Widget hint;
    stage.meta.opened(hint, files);
    for (int picture = 0; picture < 100; ++picture)
        (void)stage.meta.refresh(hint, files);
    OA_CHECK(hint.width == 0);
    for (int tick = 0; tick < 10; ++tick)
        stage.meta.pump(++stage.ticks * 1000 / 30 + 1);
    (void)stage.meta.refresh(hint, files);
    OA_CHECK(hint.width == 137);
}

/// The hint about a new war waits until the map is in front, then opens at the
/// place and size the original's has, and a press closes it for good.
void check_begun_anew(const oa::AssetStore& files) {
    MapStage stage(files, true);
    stage.meta.set_notice("", true);
    OA_CHECK(stage.meta.take_notice().text.empty());
    stage.run(1);
    OA_CHECK(stage.meta.screen() == "rc1line");
    Widget hint;
    stage.meta.opened(hint, files);
    for (int tick = 0; tick < 30; ++tick)
        stage.meta.pump(++stage.ticks * 1000 / 30 + 1);
    (void)stage.meta.refresh(hint, files);
    OA_CHECK(hint.x == 418 && hint.y == 367 && hint.width == 200 && hint.height == 77);
    stage.meta.press(hint, "DismissHelp");
    OA_CHECK(stage.meta.screen() == "bymetaconsole");
    stage.run(2);
    OA_CHECK(stage.meta.screen() == "bymetaconsole");

    // A warning's box, or the leave box, is answered first.
    stage.meta.set_notice("Already logged in", true, true);
    stage.run(1);
    OA_CHECK(stage.meta.take_notice().text == "Already logged in");
    stage.run_under(3);
    OA_CHECK(stage.meta.screen() == "bymetaconsole");
    stage.meta.press(stage.panel, "WarRoom");
    stage.run(3);
    OA_CHECK(stage.meta.screen() == "bymetaleave");
    stage.meta.press(stage.panel, "Cancel");
    stage.run(2);
    OA_CHECK(stage.meta.screen() == "rc1line");
}

/// The flash runs its length under a box, a page or a menu, so the territory
/// is unlit once the map is in front again.
void check_flash_under(const oa::AssetStore& files) {
    // A sentence box and a page leave the console as it is; the leave box and a
    // territory's menu are its own.
    for (const char* over : {"", "bymetaleave", "rc2line"}) {
        MapStage stage(files, false);
        by::MapFlash flash{false, true, by::kFlashChanges, by::kOpeningFlashWait};
        for (int tick = 0; tick < 3; ++tick) {
            stage.run(1);
            (void)by::step_flash(flash);
        }
        OA_CHECK(stage.lit());
        if (over == std::string_view("bymetaleave"))
            stage.meta.press(stage.panel, "WarRoom");
        else if (*over != '\0')
            stage.press({200, 200}, true);
        OA_CHECK(stage.meta.screen() == (*over != '\0' ? over : "bymetaconsole"));
        bool same = true;
        for (int tick = 0; tick < 120; ++tick) {
            stage.run_under(1);
            (void)by::step_flash(flash);
            same = same && stage.lit() == flash.lit;
        }
        OA_CHECK(same);
        if (*over != '\0')
            stage.meta.dismiss();
        OA_CHECK(stage.meta.screen() == "bymetaconsole");
        for (int tick = 0; tick <= 60; ++tick) {
            stage.frame();
            OA_CHECK(!stage.lit());
            stage.meta.pump(++stage.ticks * 1000 / 30 + 1);
        }
    }
}

/// The presses on the map and the menus they open, with what each asks for.
void check_presses(const oa::AssetStore& files) {
    MapStage stage(files, false);
    using Kinds = std::vector<std::string>;
    const Kinds held{"history", "status", "mapinfo"};
    const Kinds fought{"history", "status", "mapinfo", "recon"};
    const MapPlace view = centred(stage, 0);
    const auto on_map = [&](int32_t x, int32_t y) {
        return MapPlace{kMapCorner.x + x - view.x, kMapCorner.y + y - view.y};
    };
    const MapPlace own = on_map(700, 480), other = on_map(700, 580), side = on_map(850, 480);
    const auto told = [&] { return stage.meta.take_notice().text; };

    // The labels tell what they say, once, and only to the primary button.
    stage.press(kInLabels, true);
    OA_CHECK(told().empty());
    stage.press(kInLabels);
    OA_CHECK(told().empty() && stage.meta.screen() == "rc1line");
    OA_CHECK(stage.meta.holds("bymetaconsole"));
    stage.press(own, true);
    OA_CHECK(stage.meta.screen() == "rc1line");
    stage.press(own);
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.actions.chosen.empty());
    stage.press(kInLabels);
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.actions.read == 4);

    // A held territory's menu has its details alone; no help is told for a menu.
    stage.press(side, true);
    OA_CHECK(stage.meta.screen() == "rc1line" && stage.meta.holds("rc1line"));
    OA_CHECK(stage.menu() == Kinds{"Details"} && told().empty());
    stage.meta.press(stage.panel, "2");
    OA_CHECK(stage.meta.screen() == "rc1line");
    stage.meta.press(stage.panel, "1");
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && !stage.meta.holds("rc1line"));
    OA_CHECK(stage.asked() == held && stage.actions.terr == 8194);
    OA_CHECK(stage.opened_page(1, by::TerritoryPage::held));

    // The selected territory's menu. A press beside it closes it.
    stage.press(own, true);
    OA_CHECK(stage.meta.screen() == "rc2line");
    OA_CHECK(stage.menu() == (Kinds{"Details", "Go to Battles"}));
    stage.press({5, 5});
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.asked().empty());
    stage.press(own, true);
    stage.meta.press(stage.panel, "1");
    OA_CHECK(stage.asked() == fought && stage.actions.terr == 8193);
    OA_CHECK(stage.opened_page(0, by::TerritoryPage::contested));

    // Another contested territory can be entered, which selects it.
    stage.press(other, true);
    OA_CHECK(stage.meta.screen() == "rc3line");
    OA_CHECK(stage.menu() == (Kinds{"Enter Territory", "Details", "Go to Battles"}));
    stage.meta.press(stage.panel, "3");
    const auto battles = stage.meta.war_console_wanted();
    OA_CHECK(battles && battles->territory == 2 && battles->battles);
    OA_CHECK(stage.actions.chosen.empty() && stage.asked().empty());
    stage.press(other, true);
    stage.meta.press(stage.panel, "2");
    OA_CHECK(stage.asked() == fought && stage.actions.terr == 8195);
    OA_CHECK(stage.opened_page(2, by::TerritoryPage::contested));
    OA_CHECK(stage.actions.chosen.empty());
    stage.press(other, true);
    stage.meta.press(stage.panel, "1");
    OA_CHECK(stage.actions.chosen == std::vector<int>{2} && stage.asked().empty());
    OA_CHECK(!stage.meta.war_console_wanted());
    OA_CHECK(stage.actions.pages.empty());

    // A double press asks for the pressed territory's details. Whether the
    // reconnaissance is among them goes by the territory selected.
    stage.meta.pressed_twice(stage.panel, side.x, side.y);
    OA_CHECK(stage.asked() == fought && stage.actions.terr == 8194);
    OA_CHECK(stage.opened_page(1, by::TerritoryPage::held));
    stage.actions.selected = 1;
    stage.meta.pressed_twice(stage.panel, own.x, own.y);
    OA_CHECK(stage.asked() == held && stage.actions.terr == 8193);
    OA_CHECK(stage.opened_page(0, by::TerritoryPage::contested));
    OA_CHECK(stage.actions.chosen.size() == 1);
    stage.frame();
    OA_CHECK(stage.shows(view));

    // The first primary press on held land has its own help. The second
    // half of a double click only closes it, without opening the details.
    stage.press(side);
    OA_CHECK(stage.meta.screen() == "rc1line" && stage.actions.read == 6);
    stage.meta.pressed_twice(stage.panel, side.x, side.y);
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.asked().empty());
    stage.press(side);
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.actions.chosen.size() == 1);

    // The small map moves the window for every kind of press.
    const auto small = [&](MapPlace at) {
        return by::aim_view(stage.data.painted, kFrame, at).value();
    };
    const auto at = [](int32_t x, int32_t y) {
        return MapPlace{kSmallCorner.x - 2 + x, kSmallCorner.y - 2 + y};
    };
    stage.press(at(40, 60));
    stage.frame();
    OA_CHECK(stage.shows(small({40, 60})));
    stage.press(at(91, 60), true);
    stage.frame();
    OA_CHECK(stage.meta.screen() == "bymetaconsole" && stage.shows(small({91, 60})));
    stage.meta.pressed_twice(stage.panel, at(70, 40).x, at(70, 40).y);
    stage.frame();
    OA_CHECK(stage.shows(small({70, 40})));

    // The Details button also brings the window back, with the territory lit.
    stage.actions.selected = 0;
    stage.run(200);
    stage.meta.press(stage.panel, "Details");
    stage.frame();
    OA_CHECK(stage.asked() == fought && stage.shows(view) && stage.lit());

    // The Details button has one page, also for a territory a side holds.
    stage.actions.selected = 1;
    stage.actions.pages.clear();
    stage.meta.press(stage.panel, "Details");
    OA_CHECK(stage.asked() == held && stage.actions.terr == 8194);
    OA_CHECK(stage.opened_page(1, by::TerritoryPage::contested));
}

/// The capture scale burns from tick to tick beside a map that stands still,
/// also under a box.
void check_scale(const oa::AssetStore& files) {
    MapStage stage(files, true);
    stage.data.scale_mask.width = 156;
    stage.data.scale_mask.height = 13;
    stage.data.scale_mask.pixels.assign(std::size_t{156} * 13, 1);
    const auto scale = [&] {
        for (const auto& shown : stage.meta.pictures())
            if (shown.width == 156 && shown.height == 13)
                return std::vector<uint16_t>(shown.samples.begin(), shown.samples.end());
        return std::vector<uint16_t>{};
    };
    stage.run(8);
    const auto first = scale();
    stage.run(4);
    const auto second = scale();
    OA_CHECK(!first.empty() && first != second);
    stage.meta.press(stage.panel, "WarRoom");
    stage.run_under(4);
    OA_CHECK(second != scale());
}

} // namespace

int main() {
    const oa::AssetStore files{oa::test::make_scratch_directory("oa-meta-direct")};
    check_buttons(files);
    check_labels(files);
    check_panning(files);
    check_flash(files);
    check_flash_under(files);
    check_help_clock(files);
    check_top_honors(files);
    check_begun_anew(files);
    check_presses(files);
    check_scale(files);
    return oa::test::check_exit_status();
}
