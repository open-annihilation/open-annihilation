// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Multiplayer screen controls and installed dialogs.
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "../src/battle_panels.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include <cstdlib>
#include <optional>
#if defined(__linux__)
#include <unistd.h>
#endif
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <tuple>
#include <utility>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <iostream>
#include <string>

namespace {
using namespace oa::kingdoms;
namespace mp = ui::screens_multiplayer;
using namespace std::literals;

// Reference cases, generated: set hsysxzmhsp, 8 cases. Do not edit by hand.
enum UiCancelWatchBuffer : int8_t {
    ui_cancel_watch_panel,
    ui_cancel_watch_click,
    ui_cancel_watch_button,
    ui_cancel_watch_text,
    ui_cancel_watch_game,
    ui_cancel_watch_player
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiCancelWatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiCancelWatchCase {
    const char* name{};
    UiCancelWatchRef panel_arg{};
    UiCancelWatchRef click_arg{};
    uint8_t panel_close{};
    uint8_t panel_watch{};
    uint32_t click_kind{};
    UiCancelWatchRef click_source{};
    UiCancelWatchRef button_caption{};
    uint8_t game_seat{};
    UiCancelWatchRef game_info{};
    uint8_t player_flags{};
    UiCancelWatchRef game_ref{};
    /// Index into ui_cancel_watch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ui_cancel_watch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UiCancelWatchCase ui_cancel_watch_cases[] = {
    {"Watching 1",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     0u,
     1u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     18u,
     {ui_cancel_watch_game, 0},
     0,
     1,
     0,
     0},
    {"Watching 1",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     3u,
     1u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     19u,
     {ui_cancel_watch_game, 0},
     1,
     1,
     0,
     0},
    {"Cancel 1",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     1u,
     1u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     19u,
     {ui_cancel_watch_game, 0},
     2,
     1,
     0,
     0},
    {"BootPlayer 1",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     1u,
     1u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     20u,
     {ui_cancel_watch_game, 0},
     3,
     0,
     0,
     0},
    {"Ok 201",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     0u,
     201u,
     {-1, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     211u,
     {ui_cancel_watch_game, 0},
     3,
     3,
     0,
     1},
    {"Ok 200",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     0u,
     200u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     211u,
     {ui_cancel_watch_game, 0},
     6,
     1,
     1,
     3},
    {"Ok 1",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     3u,
     1u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     128u,
     {ui_cancel_watch_game, 0},
     7,
     1,
     4,
     3},
    {"Ok 202",
     {ui_cancel_watch_panel, 0},
     {ui_cancel_watch_click, 0},
     0u,
     2u,
     202u,
     {ui_cancel_watch_button, 0},
     {ui_cancel_watch_text, 0},
     1u,
     {ui_cancel_watch_player, 0},
     192u,
     {ui_cancel_watch_game, 0},
     8,
     0,
     7,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiCancelWatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiCancelWatchChange ui_cancel_watch_changes[] = {
    {ui_cancel_watch_panel, 161, 0x01},
    {ui_cancel_watch_panel, 161, 0x02},
    {ui_cancel_watch_panel, 23, 0x01},
    {ui_cancel_watch_panel, 23, 0x01},
    {ui_cancel_watch_click, 5, 0x12},
    {ui_cancel_watch_click, 7, 0x38},
    {ui_cancel_watch_player, 154, 0xd2},
    {ui_cancel_watch_player, 154, 0x81},
};

enum UiCancelWatchCalled : uint8_t {
    ui_cancel_watch_calls_find_ok,
    ui_cancel_watch_calls_send_setup,
    ui_cancel_watch_calls_check_seats,
    ui_cancel_watch_calls_reject_next
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UiCancelWatchCall {
    UiCancelWatchCalled called{};
    uint8_t argument_count{};
    UiCancelWatchRef arguments[3]{};
    UiCancelWatchRef result{};
};

inline constexpr UiCancelWatchCall ui_cancel_watch_calls[] = {
    {ui_cancel_watch_calls_find_ok,
     3,
     {{ui_cancel_watch_panel, 0}, {-3, 0}, {-3, 0}},
     {ui_cancel_watch_button, 0}},
    {ui_cancel_watch_calls_send_setup, 0, {}, {-1, 0}},
    {ui_cancel_watch_calls_check_seats, 1, {{ui_cancel_watch_panel, 0}}, {-1, 0}},
    {ui_cancel_watch_calls_reject_next, 0, {}, {-1, 0}},
    {ui_cancel_watch_calls_send_setup, 0, {}, {-1, 0}},
    {ui_cancel_watch_calls_check_seats, 1, {{ui_cancel_watch_panel, 0}}, {-1, 0}},
    {ui_cancel_watch_calls_reject_next, 0, {}, {-1, 0}},
    {ui_cancel_watch_calls_send_setup, 0, {}, {-1, 0}},
    {ui_cancel_watch_calls_check_seats, 1, {{ui_cancel_watch_panel, 0}}, {-1, 0}},
    {ui_cancel_watch_calls_reject_next, 0, {}, {-1, 0}},
};
// End of reference cases hsysxzmhsp.

namespace menus = ui::ingame_menus;
namespace front = ui::frontend;
namespace gui = ui::gui;
std::vector<UiCancelWatchCalled> observed;

/// The actual control list drives the name search and the empty boot queue.
struct Visit {
    gui::ToolkitHooks toolkit{};
    gui::WidgetHooks widgets{};
    front::screens::ScreenHooks screens{};
    front::screens::ScreenMenuState menu{};
    front::DialogHooks dialogs{};
    menus::ActionHooks hooks{this, widgets, screens, menu, dialogs};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    menus::ControlDialog panel{};
    menus::BootQueue queue{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo players[11]{};
    KingdomsPlayerInfo& info{players[1]};
    std::array<uint8_t, 256> packet{};
    netgame::records::Session match{*game, network, world, players, packet};
    KingdomsWindow button{};
    KingdomsWindow group{}, watch{}, boot{}, cancel{};
    front::KingdomsMesgBox prompt{};
    std::string watch_name{"Watching"}, boot_name{"BootPlayer"}, cancel_name{"Cancel"};
    oa_ref32 third{10}, fourth{11}, row_child{12};
    mp::ControlQuestion confirmation{};
    inline static Visit* answering{};
    int32_t choice{};
    uint32_t dropped{};
    int rejects{};

    /// Populate the watch and boot checkboxes as well as the two buttons.
    void connect() {
        name = "Ok";
        panel.dialog.help.window.children_end = 17;
        watch.name = 14;
        cancel.name = 15;
        boot.name = 16;
        group.children_begin = 17;
        group.children_end = 21;
        players[0].host = 0;
        std::memcpy(game->players[0].name, "Bea", 4);
        widgets.store.allocate = [](void*, uint32_t n) -> oa_ref32 {
            OA_CHECK(n == sizeof(front::KingdomsMesgBox));
            return 18;
        };
        dialogs.context = this;
        dialogs.lookup = [](void*, const char* key) {
            OA_CHECK(key == "REJECT_PLAYER"sv);
            return "Reject %s?";
        };
        dialogs.prepare_box = [](void*, front::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        dialogs.fill_box = [](void* p,
                              front::KingdomsMesgBox* box,
                              const char* text,
                              int32_t,
                              void (*answer)(int32_t)) {
            auto& v = self(p);
            OA_CHECK(box == &v.prompt && answer == v.hooks.reject_answer);
            v.confirmation = {text, answer};
            answering = &v;
        };
        hooks.reject_answer = [](int32_t choice) {
            auto& v = *std::exchange(answering, nullptr);
            v.choice = choice;
            menus::ui_open_control_or_reject(v.queue, *v.game, v.hooks);
        };
        dialogs.find_window = [](void* p, const char* name, const char* kind) {
            OA_CHECK(name == "MultiPlayerControl"sv && kind == "Dialog"sv);
            return &self(p).panel.dialog.help.window;
        };
        toolkit.context = this;
        toolkit.notify = [](void* p, oa_ref32 window, const gui::WindowNotify* note) {
            auto& v = self(p);
            OA_CHECK(window == 19 && note->code == 201 && !note->source);
            menus::Click click{static_cast<uint32_t>(note->code), note->source};
            mp::ui_cancel_watch(v.panel, click, v.match, v.queue, v.hooks);
        };
        match.hooks.broadcast = [](void* p,
                                   uint32_t,
                                   std::span<const uint8_t> bytes,
                                   netgame::records::Delivery) -> uint32_t {
            OA_CHECK(bytes.size() == 6);
            if (bytes.size() == 6)
                OA_CHECK(bytes[0] == 25 && bytes[1] == 75 && bytes[5] == 6);
            ++self(p).rejects;
            return 1;
        };
        match.hooks.drop = [](void* p, uint32_t id) { self(p).dropped = id; };
    }

    std::string number{"0"};
    oa_ref32 second{6};
    std::string name;
    oa_ref32 child{2};

    static Visit& self(void* p) { return *static_cast<Visit*>(p); }

    Visit() {
        widgets.toolkit = &toolkit;
        widgets.store.context = this;
        widgets.store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            if (ptr == &self(p).panel.dialog.help.window)
                return 19;
            if (ptr == &self(p).group)
                return 6;
            if (ptr == &self(p).watch)
                return 10;
            if (ptr == &self(p).cancel)
                return 11;
            if (ptr == &self(p).boot)
                return 12;
            OA_CHECK(ptr == &self(p).button);
            return 2;
        };
        widgets.store.bytes = [](void* p, oa_ref32 slot) -> uint8_t* {
            auto& s = self(p);
            if (slot == 1)
                return reinterpret_cast<uint8_t*>(&s.child);
            if (slot == 2)
                return reinterpret_cast<uint8_t*>(&s.button);
            if (slot == 5)
                return reinterpret_cast<uint8_t*>(&s.second);
            if (slot == 6)
                return reinterpret_cast<uint8_t*>(&s.group);
            if (slot == 8)
                return reinterpret_cast<uint8_t*>(&s.players[0]);
            if (slot == 9)
                return reinterpret_cast<uint8_t*>(&s.third);
            if (slot == 10)
                return reinterpret_cast<uint8_t*>(&s.watch);
            if (slot == 11)
                return reinterpret_cast<uint8_t*>(&s.cancel);
            if (slot == 12)
                return reinterpret_cast<uint8_t*>(&s.boot);
            if (slot == 13)
                return reinterpret_cast<uint8_t*>(&s.fourth);
            if (slot == 17)
                return reinterpret_cast<uint8_t*>(&s.row_child);
            if (slot == 19)
                return reinterpret_cast<uint8_t*>(&s.panel);
            if (slot == 18)
                return reinterpret_cast<uint8_t*>(&s.prompt);
            OA_CHECK(slot == 3);
            return reinterpret_cast<uint8_t*>(&s.info);
        };
        widgets.store.name_text = [](void* p, oa_ref32 slot) {
            if (slot == 7)
                return self(p).number.data();
            if (slot == 14)
                return self(p).watch_name.data();
            if (slot == 15)
                return self(p).cancel_name.data();
            if (slot == 16)
                return self(p).boot_name.data();
            OA_CHECK(slot == 4);
            return self(p).name.data();
        };
        toolkit.is_class = [](void*, oa_ref32 ref, const char* kind) {
            if (ref == 6) {
                OA_CHECK(kind == "GroupBox"sv);
                if (observed.empty() || observed.back() != ui_cancel_watch_calls_check_seats)
                    observed.push_back(ui_cancel_watch_calls_check_seats);
                return true;
            }
            if (ref == 12 || ref == 10)
                return kind == "CheckBox"sv;
            OA_CHECK(ref == 2);
            OA_CHECK(kind == "Button"sv);
            observed.push_back(ui_cancel_watch_calls_find_ok);
            return true;
        };
        game->local_seat = 1;
        game->send_enable = 1;
        for (int seat : {0, 1}) {
            auto& player = game->players[seat];
            player.status = seat == 1 ? 1 : 3;
            player.index = static_cast<uint8_t>(seat);
            player.group = 1;
            player.occupied = 1;
            player.directplay_id = 75 + seat;
            player.player_info = seat == 1 ? 3 : 8;
            players[seat].host = 1;
        }
        match.hooks.context = this;
        match.hooks.direct = [](void* context,
                                uint32_t from,
                                uint32_t to,
                                std::span<const uint8_t> data,
                                netgame::records::Delivery mode) -> uint32_t {
            OA_CHECK(from == 76 && to == 75);
            OA_CHECK(mode == netgame::records::Delivery::normal);
            OA_CHECK(data.size() == 1 + sizeof(KingdomsPlayerInfo));
            if (data.size() == 1 + sizeof(KingdomsPlayerInfo)) {
                OA_CHECK(data[0] == 0x1e);
                OA_CHECK(
                    std::memcmp(&self(context).info, data.data() + 1, sizeof(KingdomsPlayerInfo)) ==
                    0
                );
            }
            observed.push_back(ui_cancel_watch_calls_send_setup);
            return 1;
        };
        screens.text_lock = [](void*) -> oa_ref32 { return 1; };
        screens.text_acquire = [](void*, oa_ref32 lock) { OA_CHECK(lock == 1); };
        screens.text_release = screens.text_acquire;
        dialogs.find_window = [](void*, const char* n, const char* kind) -> KingdomsWindow* {
            OA_CHECK(n == "MultiPlayerControl"sv);
            OA_CHECK(kind == "Dialog"sv);
            observed.push_back(ui_cancel_watch_calls_reject_next);
            return nullptr;
        };
        button.name = 4;
        auto& w = panel.dialog.help.window;
        w.children_begin = 1;
        group.name = 7;
        w.children_end = 9;
    }
};

void watching() {
    for (const auto& c : ui_cancel_watch_cases) {
        Visit v;
        v.name = c.name;
        v.name.resize(v.name.find(' '));
        v.panel.watcher[0] = c.panel_watch;
        v.panel.dialog.help.window.close = c.panel_close;
        v.game->local_seat = c.game_seat;
        v.game->players[c.game_seat].player_info = 3;
        v.info.flags = c.player_flags;
        menus::Click click{c.click_kind, c.click_source.buffer == ui_cancel_watch_button ? 2u : 0u};
        auto expected = v.panel;
        auto info = v.info;
        auto event = click;
        for (auto i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& delta = ui_cancel_watch_changes[i];
            if (delta.buffer == ui_cancel_watch_click) {
                event.source = 2;
                continue;
            }
            OA_CHECK(
                delta.buffer == ui_cancel_watch_panel || delta.buffer == ui_cancel_watch_player
            );
            auto* bytes = delta.buffer == ui_cancel_watch_panel
                              ? reinterpret_cast<uint8_t*>(&expected)
                              : reinterpret_cast<uint8_t*>(&info);
            bytes[delta.offset] = delta.value;
        }
        observed.clear();
        mp::ui_cancel_watch(v.panel, click, v.match, v.queue, v.hooks);
        OA_CHECK(std::memcmp(&v.panel, &expected, sizeof expected) == 0);
        OA_CHECK(std::memcmp(&v.info, &info, sizeof info) == 0);
        OA_CHECK(std::memcmp(&event, &click, sizeof event) == 0);
        std::vector<UiCancelWatchCalled> calls;
        for (auto i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = ui_cancel_watch_calls[i];
            calls.push_back(call.called);
        }
        OA_CHECK(calls == observed);
        OA_CHECK(v.queue.seats[0] == 0);
    }
}

using mp::Action;
using mp::Screens;

/// Names and counts of all the installed screens.
struct ScreenCase {
    const char* name{};
    std::size_t count{};
};

constexpr ScreenCase pages[] = {
    {"battlemenumulti", 110},
    {"entergamepassword", 5},
    {"entertcpipaddress", 6},
    {"gameinformation", 6},
    {"hostgame", 11},
    {"leaderboard", 68},
    {"multiplayercontrol", 35},
    {"reject", 3},
    {"searchmessage", 1},
    {"selectgame", 41}
};

std::size_t index_of(const Screens& screens, std::string_view name) {
    for (std::size_t i = 0; i < screens.controls().size(); ++i)
        if (screens.controls()[i].name.text == name)
            return i;
    std::fprintf(stderr, "Missing control %.*s\n", int(name.size()), name.data());
    OA_CHECK(false);
    return screens.controls().size();
}

Action click(Screens& screens, std::string_view name, bool twice = false) {
    return screens.activate(index_of(screens, name), twice);
}

Action tap(Screens& screens, int x, int y) {
    OA_CHECK(screens.pointer(x, y, true) == Action::none);
    return screens.pointer(x, y, false);
}

void type(Screens& screens, std::string_view line) {
    for (char c : line)
        OA_CHECK(screens.key(c) == Action::none);
}

constexpr uint16_t password_word = 0x5747;

void protect(front::messages::ListedGame& entry) {
    entry.description.flags_hi = 4;
    std::memcpy(entry.description.block_after_stored_text, &password_word, sizeof password_word);
}

mp::Session settings() {
    mp::Session result;
    result.launch = {1, "Ari", "Isles", "Cloud"};
    result.expansion = true;
    result.connected = [](void*) { return true; };
    result.late_player = 75;
    result.join = [](void*, const front::messages::ListedGame& entry, const char* player) {
        OA_CHECK(player == "Ari"sv);
        return entry.instance.words[0] != 0;
    };
    result.password_code = [](const char* s) -> uint32_t {
        return s == "Cloud"sv ? password_word : 71;
    };
    return result;
}

/// An online session's dialogue that shows what the test names.
struct NamedDialogue : mp::WarRoomDialogue {
    std::string_view name{};
    std::string given{}; ///< the panel's own text; empty for an installed panel
    mp::DialoguePicture picture{};
    mp::DialogueNotice notice{};
    std::vector<std::string> pressed{};
    int agreed{};
    mp::DialogueList list{};
    mp::DialogueWindow over{};
    int32_t chosen = -1;
    std::string_view next{}; ///< the dialogue a chosen row opens
    int32_t scrolled = -1;
    std::vector<std::pair<std::string, int32_t>> slides{}; ///< each slid call, in order
    mp::DialogueScroll page{};
    bool fresh{}; ///< the next refresh changes something
    bool leaving{};

    std::string_view screen() const override { return name; }

    std::string_view layout() const override { return given; }

    void opened(oa::formats::gui::Widget&, const oa::AssetStore&) override {}

    bool refresh(oa::formats::gui::Widget&, const oa::AssetStore&) override {
        return std::exchange(fresh, false);
    }

    void press(oa::formats::gui::Widget&, std::string_view control) override {
        pressed.emplace_back(control);
    }

    void dismiss() override { name = {}; }

    mp::DialogueNotice take_notice() override { return std::exchange(notice, {}); }

    void agree() override { ++agreed; }

    std::size_t text_limit(std::string_view) const override { return 3; }

    bool masked(std::string_view control) const override { return control == "ChangePassword"; }

    std::span<const mp::DialoguePicture> pictures() const override { return {&picture, 1}; }

    mp::DialogueScroll scroll() const override { return page; }

    void scroll_to(int32_t position) override { scrolled = position; }

    void slid(oa::formats::gui::Widget& panel, std::string_view slider, int32_t value) override {
        const auto* track = oa::kingdoms::ui::gui::panel::find(panel, slider);
        OA_CHECK(track != nullptr && track->value == value);
        slides.emplace_back(slider, value);
    }

    std::span<const mp::DialogueList> lists() const override {
        return {&list, list.control.empty() ? 0U : 1U};
    }

    void choose(oa::formats::gui::Widget&, std::string_view control, int32_t row) override {
        OA_CHECK(control == list.control);
        chosen = row;
        if (!next.empty())
            name = std::exchange(next, {});
    }

    mp::DialogueWindow window() const override { return over; }

    bool leaves() override { return std::exchange(leaving, false); }

    mp::DialogueIcon behind{};
    bool hides{};

    mp::DialogueIcon backdrop() const override { return behind; }

    bool pointer_hidden() const override { return hides; }
};

/// The screens show whatever dialogue the session has over the War Room.
void war_room_dialogues(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(store, session);
    // Outside the War Room nothing of it shows.
    dialogue.name = "byeditregistrationdialogue";
    static_cast<void>(screens.update());
    OA_CHECK(screens.current() == "selectgame" && !screens.in_war_room());
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    OA_CHECK(screens.update() && screens.current() == "byeditregistrationdialogue");

    // Typing stops at the dialogue's limit, and a masked entry shows asterisks.
    type(screens, "pass");
    const auto& entry = screens.controls()[index_of(screens, "ChangePassword")];
    OA_CHECK(entry.edit_text.text == "pas" && screens.shown_text(entry) == "***");
    OA_CHECK(screens.key(13) == Action::none && screens.key(27) == Action::none);
    OA_CHECK(dialogue.pressed == (std::vector<std::string>{"Okay", "Cancel"}));

    // Only Ok on a question agrees to it.
    const auto answer = [&](bool asks, int key) {
        dialogue.notice = {"The gates are shut.", asks};
        OA_CHECK(screens.update() && screens.current() == (asks ? "okcancel" : "ok"));
        OA_CHECK(screens.notice() == "The gates are shut.");
        OA_CHECK(screens.key(key) == Action::none);
        OA_CHECK(screens.current() == "byeditregistrationdialogue");
        return std::exchange(dialogue.agreed, 0);
    };
    OA_CHECK(answer(true, 13) == 1 && answer(true, 27) == 0);
    OA_CHECK(answer(false, 13) == 0 && answer(false, 27) == 0);

    // A picture lies at its control, cut at the frame's edges, its clear samples left out.
    uint16_t samples[12];
    for (uint16_t i = 0; i < 12; ++i)
        samples[i] = i == 5 ? mp::dialogue_clear_sample : uint16_t(i + 1);
    dialogue.picture = {"Page", 4, 3, samples};
    for (const auto& [left, top] : {std::pair{-1, -2}, {0, 0}, {-2, 5}, {5, -1}, {638, 478}}) {
        oa::formats::gui::Widget panel, page;
        page.name.text = "Page";
        page.x = left;
        page.y = top;
        panel.children.push_back(page);
        present::surface::Frame frame(640, 480);
        screens.draw_pictures(panel, frame);
        bool same = true;
        for (int y = 0; y < 480; ++y)
            for (int x = 0; x < 640; ++x) {
                const int column = x - left, row = y - top;
                const bool covered = column >= 0 && column < 4 && row >= 0 && row < 3;
                const int at = covered ? row * 4 + column : 5;
                same = same && frame.pixels()[y * 640 + x] == (at == 5 ? 0 : at + 1);
            }
        OA_CHECK(same);
    }

    // A picture under the controls is drawn only in the pass before them,
    // from the panel's corner and its own offset, each sample mixed with the
    // frame by its opacity; nothing else is drawn in that pass.
    {
        const uint16_t mixed[2] = {uint16_t(31 << 10), uint16_t(31)};
        const uint8_t opacity[2] = {255, 51};
        dialogue.picture = {"", 2, 1, mixed, 3, 4, opacity, true};
        const auto& top = screens.panels().back();
        const int left = top.x + 3, row = top.y + 4;
        present::surface::Frame over_pass(640, 480);
        screens.draw_pictures(top, over_pass);
        OA_CHECK(over_pass.pixels()[row * 640 + left] == 0);
        present::surface::Frame under_pass(640, 480);
        under_pass.pixels()[row * 640 + left + 1] = uint16_t(31 << 5);
        screens.draw_pictures(top, under_pass, true);
        OA_CHECK(under_pass.pixels()[row * 640 + left] == (31 << 10));
        OA_CHECK(
            under_pass.pixels()[row * 640 + left + 1] == ((31 * 51 / 255) | (31 * 204 / 255) << 5)
        );
        OA_CHECK(
            std::count(under_pass.pixels(), under_pass.pixels() + 640 * 480, uint16_t{0}) ==
            640 * 480 - 2
        );
    }

    // Escape does nothing on a whole screen, however often. Only a press on its way out leaves.
    dialogue.picture = {};
    for (const char* whole :
         {"bywarconsole",
          "bymetawarconsole",
          "bymetaconsole",
          "bynniconsole",
          "byhelpconsole",
          "byhouseconsole_honor",
          "byhouseconsole_terror"}) {
        dialogue.name = whole;
        OA_CHECK(screens.update() && screens.current() == whole);
        dialogue.pressed.clear();
        for (int press = 0; press < 3; ++press)
            OA_CHECK(screens.key(27) == Action::none);
        OA_CHECK(dialogue.pressed.empty() && dialogue.name == whole && screens.current() == whole);
        static_cast<void>(click(screens, "Back"));
        OA_CHECK(dialogue.pressed == std::vector<std::string>{"Back"});
    }

    // It closes with the session's dialogue; one that is not installed is told of and dropped.
    dialogue.dismiss();
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
    dialogue.name = "nosuchdialogue";
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
    OA_CHECK(dialogue.name.empty() && screens.notice() == "Could not open nosuchdialogue");
    OA_CHECK(!screens.update());
}

/// Every box of the War Room stands in the middle of the screen. A row's menu and a
/// console's window stay where their files or the dialogue place them.
void war_room_boxes_in_the_middle(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    const auto in_the_middle = [&] {
        const auto& box = screens.panels().back();
        const bool there =
            box.x == (640 - box.width) / 2 && box.y == (480 - box.height) / 2 && box.width > 0;
        if (!there)
            std::fprintf(stderr, "%s stands at %d,%d\n", screens.current().data(), box.x, box.y);
        return there;
    };
    OA_CHECK(screens.current() == "byupdateconsole" && in_the_middle());
    OA_CHECK(std::ranges::any_of(screens.panels().front().children, [](const auto& control) {
        return control.name.text == "Gatherings";
    }));
    for (const char* box :
         {"byloginconsole",
          "byregisterconsole",
          "byviewprofiledialogue",
          "byprofileeditdialogue",
          "byeditregistrationdialogue",
          "byeditaffiliationdialogue",
          "bywarplayerpagedialogue",
          "bypagemessagedialogue",
          "bygatheringcreatedialogue",
          "byviewgatheringdialogue",
          "oa_by_gathering_password",
          "bylocatordialogue",
          "bymovieviewerdialogue",
          "bybattlehostdialogue",
          "bymetabattlehostdialogue",
          "bybattleformingdialogue",
          "oa_by_battle_password",
          "bybattleinprogressdialogue",
          "oa_by_quickplay",
          "bymetaleave",
          "byladdersearchdialogue",
          "byhousenonmember",
          "byacceptorrejectalldialogue",
          "byhcrestdialogue",
          "byhcreate1dialogue",
          "byhcreate2dialogue"}) {
        dialogue.name = box;
        OA_CHECK(screens.update() && screens.current() == box && in_the_middle());
        // The controls stand in the box they came with.
        const auto& root = screens.panels().back();
        for (const auto& control : screens.controls())
            OA_CHECK(
                control.width == 0 ||
                (control.x >= root.x && control.y >= root.y && control.x < root.x + root.width &&
                 control.y < root.y + root.height)
            );
    }
    for (const char* menu : {"rc1line", "rc2line", "rc3line", "rc4line", "bymetawarpeoplewindow"}) {
        const auto bytes = store.read("guis/" + std::string(menu) + ".gui").bytes;
        const auto file =
            oa::formats::gui::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        dialogue.name = menu;
        OA_CHECK(screens.update() && screens.current() == menu && file.ok());
        if (file.ok())
            OA_CHECK(
                screens.panels().back().x == file.value->roots.front().x &&
                screens.panels().back().y == file.value->roots.front().y
            );
    }
}

/// The help line of a console empties when a box opens over it, and stays so when the box
/// closes, until the pointer moves. The Name entry has its caret again after the War Room.
void war_room_closes_its_boxes(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(store, session);
    const auto name_has_caret = [&] {
        return screens.caret_in(screens.controls()[index_of(screens, "Name")]).has_value();
    };
    OA_CHECK(name_has_caret());
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    dialogue.name = "bymetawarconsole";
    OA_CHECK(screens.update() && screens.current() == "bymetawarconsole");
    const auto help = [&] {
        const auto& line = screens.controls()[index_of(screens, "HelpText")];
        const auto state = static_cast<std::size_t>(line.state);
        return state < line.texts.size() ? line.texts[state].text.text : std::string{};
    };
    const auto shown = screens.controls();
    const auto button = std::ranges::find_if(shown, [](const auto& control) {
        return control.kind == oa::formats::gui::Kind::button && control.width > 0 &&
               !control.help.text.text.empty();
    });
    OA_CHECK(button != shown.end());
    if (button == shown.end())
        return;
    const int x = button->x + button->width / 2, y = button->y + button->height / 2;
    screens.hover(x, y);
    OA_CHECK(!help().empty());
    dialogue.name = "bymetabattlehostdialogue";
    OA_CHECK(screens.update() && screens.current() == "bymetabattlehostdialogue");
    dialogue.name = "bymetawarconsole";
    OA_CHECK(screens.update() && screens.current() == "bymetawarconsole" && help().empty());
    screens.hover(x, y);
    OA_CHECK(!help().empty());

    dialogue.leaving = true;
    OA_CHECK(screens.update() && screens.current() == "selectgame" && name_has_caret());
    const auto typed = [&] {
        return screens.controls()[index_of(screens, "Name")].edit_text.text.size();
    };
    const auto before = typed();
    OA_CHECK(screens.key('Z') == Action::none && typed() == before + 1);
}

/// A dialogue's window adds its controls, its list shows what the dialogue
/// gives it, a press chooses a row, and the dialogue can end the visit.
void war_room_lists(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    app::fixture::bind_chat_font(session, store);
    session.picture_frames = [](const mp::DialogueIcon&) { return 4; };
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    std::vector<mp::DialogueRow> rows{
        {"Server"}, {"Halls"}, {"Athri Hall", "2", true}, {"Locked Keep", "11"}
    };
    rows[0].heading = true;
    rows[1].before = {"BYIconsNonPlayer.Gaf", "Icon_Arrow_Down", 0};
    dialogue.name = "bywarconsole";
    dialogue.over = {"bywarconsole", "bywargatheringwindow"};
    dialogue.list = {"ChatRoomList", mp::DialogueRows::counted, rows, 1};
    OA_CHECK(screens.update() && screens.current() == "bywarconsole");
    const auto cells = [&] {
        std::vector<std::string> texts;
        for (const auto& cell : screens.controls()[index_of(screens, "ChatRoomList")].children)
            if (!cell.texts.empty() && !cell.texts.front().text.text.empty())
                texts.push_back(cell.texts.front().text.text);
        return texts;
    };
    OA_CHECK(
        cells() ==
        (std::vector<std::string>{"Server", "Halls", "Athri Hall", "2", "Locked Keep", "11"})
    );
    // The five cells of a row: two shades, a picture, the words and the number. The words of a
    // line over the rows stand at the edge, and after a picture nearer than without one.
    const auto counted = [&]() -> const auto& {
        return screens.controls()[index_of(screens, "ChatRoomList")];
    };
    OA_CHECK(counted().children.size() == 4 * 5);
    if (counted().children.size() != 4 * 5)
        return;
    for (const auto& [row, inset] : {std::pair{0, 3}, {1, 14}, {2, 17}, {3, 17}})
        OA_CHECK(
            counted().children[static_cast<std::size_t>(row) * 5 + 3].x == counted().x + inset
        );
    OA_CHECK(!counted().children[5 + 2].frames.empty() && counted().children[2].frames.empty());
    const auto second = counted().children[5 + 3];
    OA_CHECK(screens.pointer(second.x + 2, second.y + 2, true) == Action::none);
    OA_CHECK(screens.pointer(second.x + 2, second.y + 2, false) == Action::none);
    // The row has no shade but its own.
    OA_CHECK(dialogue.chosen == 1 && counted().selection == -1);
    // The rows change with the revision.
    rows = {{"Athri Hall", "2", true}};
    dialogue.list.rows = rows;
    dialogue.list.revision = 2;
    OA_CHECK(screens.update() && cells() == (std::vector<std::string>{"Athri Hall", "2"}));

    // A key chooses another row, and none at the list's end. The list's bar moves
    // its own rows, not the dialogue's page.
    dialogue.name = "oa_by_quickplay";
    dialogue.over = {};
    rows = {{"For Fun"}, {"Duel"}, {"Winner Takes All"}, {"Clash of Nations"}};
    dialogue.list = {"GameType", mp::DialogueRows::lines, rows, 3};
    OA_CHECK(screens.update() && screens.current() == "oa_by_quickplay");
    const auto types = [&]() -> const auto& {
        return screens.controls()[index_of(screens, "GameType")];
    };
    const auto& first = types().children.front();
    OA_CHECK(screens.pointer(first.x + 2, first.y + 2, true) == Action::none);
    OA_CHECK(screens.pointer(first.x + 2, first.y + 2, false) == Action::none);
    for (const auto& [key, row] : {std::pair{0x40000052, -1}, {0x40000051, 1}}) {
        dialogue.chosen = -1;
        OA_CHECK(screens.key(key) == Action::none && dialogue.chosen == row);
    }
    // A chosen row's own dialogue shows at once, by the pointer and by a key.
    for (const bool pressed : {true, false}) {
        dialogue.next = "byviewgatheringdialogue";
        if (pressed) {
            const auto line = types().children.front();
            OA_CHECK(screens.pointer(line.x + 2, line.y + 2, true) == Action::none);
            OA_CHECK(screens.pointer(line.x + 2, line.y + 2, false) == Action::none);
        } else
            OA_CHECK(screens.key(0x40000051) == Action::none);
        OA_CHECK(screens.current() == "byviewgatheringdialogue");
        dialogue.name = "oa_by_quickplay";
        OA_CHECK(screens.update() && screens.current() == "oa_by_quickplay");
        const auto line = types().children.front();
        OA_CHECK(screens.pointer(line.x + 2, line.y + 2, true) == Action::none);
        OA_CHECK(screens.pointer(line.x + 2, line.y + 2, false) == Action::none);
    }
    const auto& down = screens.controls()[index_of(screens, "decbutton")];
    OA_CHECK(screens.pointer(down.x + 2, down.y + 2, true) == Action::none);
    OA_CHECK(screens.pointer(down.x + 2, down.y + 2, false) == Action::none);
    OA_CHECK(types().first_row == 1 && dialogue.scrolled == -1);

    // Lines can start with a picture. They are chosen like the others.
    rows = {{"Pistols At Dawn"}, {"Night War"}};
    for (auto& row : rows)
        row.before = {"BYMetaGameForming.Gaf", "BYMetaGameForming", 0};
    dialogue.list = {"GameType", mp::DialogueRows::pictured, rows, 4};
    OA_CHECK(screens.update() && types().children.size() == 4);
    const auto& words = types().children[2];
    const auto& picture = types().children[3];
    OA_CHECK(words.texts.front().text.text == "Night War");
    OA_CHECK(words.x + words.width == types().x + types().width - 17);
    OA_CHECK(picture.texts.empty() && picture.x + 14 == words.x && picture.y == words.y + 2);
    OA_CHECK(!picture.frames.empty() && !picture.frames.front().gaf.text.empty());
    dialogue.chosen = -1;
    OA_CHECK(screens.key(0x40000051) == Action::none && dialogue.chosen == 1);

    // In a list of people the keys move from the row the dialogue has chosen.
    rows = {{"Alice"}, {"Bob"}, {"Carol"}, {"Dave"}};
    dialogue.name = "byhouseconsole_honor";
    dialogue.list = {"List", mp::DialogueRows::people, rows, 5, 1};
    OA_CHECK(screens.update() && screens.current() == "byhouseconsole_honor");
    const auto people = [&]() -> const auto& {
        return screens.controls()[index_of(screens, "List")];
    };
    OA_CHECK(screens.pointer(people().x + 40, people().y + 25, true) == Action::none);
    OA_CHECK(screens.pointer(people().x + 40, people().y + 25, false) == Action::none);
    for (const auto& [key, row] : {std::pair{0x40000051, 2}, {0x40000052, 0}}) {
        dialogue.chosen = -1;
        OA_CHECK(screens.key(key) == Action::none && dialogue.chosen == row);
    }

    // The page's bar keeps its dialogue until it is let go.
    dialogue.page = {"HTMLSlider", 5, 0};
    dialogue.name = "byviewgatheringdialogue";
    OA_CHECK(screens.update() && screens.current() == "byviewgatheringdialogue");
    const auto more = screens.controls()[index_of(screens, "decbutton")];
    OA_CHECK(screens.pointer(more.x + 2, more.y + 2, true) == Action::none);
    OA_CHECK(dialogue.scrolled == 1 && dialogue.slides.empty());
    dialogue.dismiss();
    OA_CHECK(screens.update() && screens.current() == "byviewgatheringdialogue");
    OA_CHECK(screens.pointer(more.x + 2, more.y + 2, false) == Action::none);
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");

    // A page that fits hides its slider, which comes back with a longer page,
    // also after another dialogue has lain over it.
    dialogue.page = {"HTMLSlider", 0, 0};
    dialogue.name = "byviewgatheringdialogue";
    OA_CHECK(screens.update() && screens.current() == "byviewgatheringdialogue");
    const auto page_width = [&] {
        return screens.controls()[index_of(screens, "HTMLSlider")].width;
    };
    OA_CHECK(page_width() == 0);
    dialogue.name = "bylocatordialogue";
    OA_CHECK(screens.update() && screens.current() == "bylocatordialogue");
    dialogue.name = "byviewgatheringdialogue";
    dialogue.page.last = 5;
    dialogue.fresh = true;
    OA_CHECK(screens.update() && screens.current() == "byviewgatheringdialogue");
    OA_CHECK(page_width() > 0);
    dialogue.dismiss();
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");

    // A slider that is not the page's tells its own name and value, and the
    // page stays. The crest's first slider starts in the middle of its range.
    dialogue.scrolled = -1;
    dialogue.name = "byhcrestdialogue";
    dialogue.page = {};
    OA_CHECK(screens.update() && screens.current() == "byhcrestdialogue");
    const auto& track = screens.controls()[index_of(screens, "IconSlider")];
    OA_CHECK(track.value == 50 && track.maximum == 100);
    const auto up = (&track)[3];
    OA_CHECK(up.name.text == "incbutton");
    OA_CHECK(screens.pointer(up.x + 2, up.y + 2, true) == Action::none);
    OA_CHECK(screens.pointer(up.x + 2, up.y + 2, false) == Action::none);
    OA_CHECK(dialogue.slides == (std::vector<std::pair<std::string, int32_t>>{{"IconSlider", 51}}));
    OA_CHECK(dialogue.scrolled == -1);
    dialogue.dismiss();
    OA_CHECK(screens.update() && screens.current() == "byupdateconsole");

    dialogue.leaving = true;
    OA_CHECK(screens.update() && screens.current() == "selectgame" && !screens.in_war_room());
}

/// A dialogue that notes the pointer, the presses beside its controls and the keys.
struct MapDialogue final : NamedDialogue {
    std::vector<std::string> seen{};
    int32_t kept_key{}; ///< the one key it takes

    void note(std::string_view what, int32_t x, int32_t y) {
        seen.push_back(std::string(what) + " " + std::to_string(x) + " " + std::to_string(y));
    }

    void pressed_away(oa::formats::gui::Widget&, int32_t x, int32_t y, bool secondary) override {
        note(secondary ? "second" : "press", x, y);
    }

    void pressed_twice(oa::formats::gui::Widget&, int32_t x, int32_t y) override {
        note("twice", x, y);
    }

    void moved(oa::formats::gui::Widget&, int32_t x, int32_t y) override { note("at", x, y); }

    bool key(oa::formats::gui::Widget&, int32_t code) override {
        seen.push_back("key " + std::to_string(code));
        return code == kept_key;
    }
};

/// A dialogue with a map gets the pointer's place, the double presses beside
/// its controls, and the keys before its entries do.
void war_room_map_input(oa::AssetStore& store) {
    MapDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<MapDialogue*>(context);
    };
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    dialogue.name = "byeditregistrationdialogue";
    OA_CHECK(screens.update() && screens.current() == dialogue.name);
    using Seen = std::vector<std::string>;
    const auto taken = [&] { return std::exchange(dialogue.seen, {}); };
    screens.hover(3, 471);
    OA_CHECK(taken() == Seen{"at 3 471"});

    const auto press = [&](int x, int y, bool secondary = false) {
        OA_CHECK(screens.pointer(x, y, true, secondary) == Action::none);
        OA_CHECK(screens.pointer(x, y, false, secondary) == Action::none);
        std::erase_if(dialogue.seen, [](const auto& line) { return line.starts_with("at "); });
        return dialogue.seen.empty() ? std::string{} : taken().front();
    };
    // Two presses in one place are a double click, and the third begins another.
    OA_CHECK(press(5, 5) == "press 5 5" && press(6, 5) == "twice 6 5");
    OA_CHECK(press(6, 5) == "press 6 5" && press(6, 5) == "twice 6 5");
    // Not in two places, nor with the other button or a control between them, nor late.
    OA_CHECK(press(5, 5) == "press 5 5" && press(5, 9) == "press 5 9");
    OA_CHECK(press(5, 9, true) == "second 5 9" && press(5, 9, true) == "second 5 9");
    OA_CHECK(press(5, 9) == "press 5 9");
    const auto& entry = screens.controls()[index_of(screens, "ChangePassword")];
    OA_CHECK(press(entry.x + 2, entry.y + 2).empty());
    OA_CHECK(press(5, 9) == "press 5 9");
    std::this_thread::sleep_for(600ms);
    OA_CHECK(press(5, 9) == "press 5 9");

    // The dialogue has each key first; one it takes is not typed.
    dialogue.kept_key = 's';
    type(screens, "as");
    constexpr int32_t left_arrow = 0x40000050;
    OA_CHECK(screens.key(left_arrow) == Action::none);
    const int32_t left = oa::kingdoms::ui::gui::toolkit_rules::keys().left;
    OA_CHECK(taken() == (Seen{"key 97", "key 115", "key " + std::to_string(left)}));
    OA_CHECK(screens.controls()[index_of(screens, "ChangePassword")].edit_text.text == "a");

    // Each menu of the Crusades' map opens as its installed panel.
    for (const std::string_view menu : {"rc1line", "rc2line", "rc3line"}) {
        dialogue.name = menu;
        OA_CHECK(screens.update() && screens.current() == menu);
        OA_CHECK(screens.controls().size() == static_cast<std::size_t>(menu[2] - '0'));
    }
}

/// Words wider than their list take more rows, none of them lost, and none can be chosen.
void war_room_wrapped_list(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    app::fixture::bind_chat_font(session, store);
    app::fixture::bind_measures(session, store);
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    std::string words = "Wanderer";
    for (int i = 0; i < 30; ++i)
        words += " of the War Room";
    const std::vector<mp::DialogueRow> rows{{words}};
    dialogue.name = "bywarconsole";
    dialogue.over = {"bywarconsole", "bywarfinderwindow"};
    dialogue.list = {"List", mp::DialogueRows::wrapped, rows, 1};
    OA_CHECK(screens.update() && screens.current() == "bywarconsole");
    const auto& cells = screens.controls()[index_of(screens, "List")].children;
    OA_CHECK(cells.size() > 1);
    std::string shown;
    for (const auto& cell : cells)
        shown += cell.texts.front().text.text;
    const auto letters = [](std::string text) {
        std::erase(text, ' ');
        return text;
    };
    OA_CHECK(letters(shown) == letters(words));
    // Further rows can begin with something. They keep every word and stay inside the list.
    dialogue.list.hanging = "  ";
    ++dialogue.list.revision;
    OA_CHECK(screens.update());
    const auto& box = screens.controls()[index_of(screens, "List")];
    shown.clear();
    for (const auto& cell : box.children) {
        const std::string& row = cell.texts.front().text.text;
        OA_CHECK(row.starts_with("  ") == (&cell != &box.children.front()));
        OA_CHECK(session.text_width(cell.font.name.text.c_str(), row) <= box.width - 17 - 7);
        shown += row;
    }
    OA_CHECK(letters(shown) == letters(words));
    const int x = cells.front().x + 2, y = cells.front().y + 2;
    OA_CHECK(screens.pointer(x, y, true) == Action::none);
    OA_CHECK(screens.pointer(x, y, false) == Action::none && dialogue.chosen == -1);
}

/// A dialogue that notes the rows the secondary button was pressed on.
struct MenuDialogue final : NamedDialogue {
    std::vector<int32_t> menus{};

    void press_row(
        oa::formats::gui::Widget& panel, std::string_view control, const mp::DialogueRowPress& press
    ) override {
        if (press.secondary)
            menus.push_back(press.row);
        else
            NamedDialogue::press_row(panel, control, press);
    }
};

/// Wrapped words take the secondary button only where their dialogue has menus,
/// and every line of a row is that row. The primary button and the keys choose nothing.
void war_room_wrapped_menus(oa::AssetStore& store) {
    MenuDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<MenuDialogue*>(context);
    };
    app::fixture::bind_chat_font(session, store);
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    const std::vector<mp::DialogueRow> rows{
        {"Vera"},
        {"This person is chatting with the others in the hall of the War Room."},
        {"Orric"}
    };
    dialogue.name = "bywarconsole";
    dialogue.over = {"bywarconsole", "bywarfinderwindow"};
    dialogue.list = {"List", mp::DialogueRows::wrapped, rows, 1};
    OA_CHECK(screens.update() && screens.current() == "bywarconsole");
    const auto box = [&]() -> const auto& { return screens.controls()[index_of(screens, "List")]; };
    const auto lines = box().children.size();
    OA_CHECK(lines > rows.size());
    const auto press_all = [&](bool secondary) {
        for (std::size_t i = 0; i < lines; ++i) {
            const int x = box().children[i].x + 2, y = box().children[i].y + 2;
            OA_CHECK(screens.pointer(x, y, true, secondary) == Action::none);
            OA_CHECK(screens.pointer(x, y, false, secondary) == Action::none);
        }
    };
    press_all(true);
    OA_CHECK(dialogue.menus.empty());
    dialogue.list.menus = true;
    press_all(false);
    OA_CHECK(screens.key(0x40000051) == Action::none);
    OA_CHECK(dialogue.menus.empty() && dialogue.chosen == -1 && box().selection == -1);
    press_all(true);
    std::vector<int32_t> wanted(lines, 1);
    wanted.front() = 0;
    wanted.back() = 2;
    OA_CHECK(dialogue.menus == wanted && dialogue.chosen == -1 && box().selection == -1);
}

/// A list of lines keeps every one of them, past the rows a list keeps by itself.
void war_room_long_list(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    std::vector<mp::DialogueRow> rows;
    for (int i = 0; i < 520; ++i)
        rows.push_back({"Isle " + std::to_string(i)});
    dialogue.name = "oa_by_quickplay_map";
    dialogue.list = {"MapList", mp::DialogueRows::lines, rows, 1};
    OA_CHECK(screens.update() && screens.current() == "oa_by_quickplay_map");
    const auto& box = screens.controls()[index_of(screens, "MapList")];
    OA_CHECK(box.item_count == 520 && box.selection == 0);
    OA_CHECK(box.children.front().texts.front().text.text == "Isle 0");
}

/// A panel's help names its buttons for Enter and Escape. One it does not have
/// leaves the usual button, and a file that holds no single panel does not open.
void war_room_panel_files(oa::AssetStore& installed) {
    namespace fs = std::filesystem;
    namespace layout = oa::formats::gui;
    const auto root = oa::test::make_scratch_directory("kingdoms-war-room-panels");
    fs::create_directory(root / "guis");
    for (const char* name :
         {"guis/selectgame.gui", "guis/bywarconsole.gui", "guis/byupdateconsole.gui"}) {
        const auto host = installed.read(name).bytes;
        std::ofstream(root / name, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(host.data()),
                static_cast<std::streamsize>(host.size())
            );
    }
    const auto bytes = installed.read("guis/byeditregistrationdialogue.gui").bytes;
    auto doc = layout::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    OA_CHECK(doc.ok());
    if (!doc.ok())
        return;
    const auto write = [&](const char* name, std::string_view keys) {
        doc.value->roots.front().help.text = {static_cast<int32_t>(keys.size()), std::string(keys)};
        std::ofstream output(root / "guis" / name, std::ios::binary);
        for (const auto& token : layout::tokens(*doc.value))
            output << token << ' ';
    };
    write("byeditregistrationdialogue.gui", "#Enter#Cancel#Esc#Okay");
    write("byviewgatheringdialogue.gui", "#Enter#Nobody#Esc#Nothing");
    doc.value->roots.push_back(doc.value->roots.front());
    write("bygatheringcreatedialogue.gui", "#Esc#Cancel");
    std::ofstream(root / "guis/bylocatordialogue.gui", std::ios::binary) << "broken";

    oa::AssetStore assets(root);
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(assets, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    using Presses = std::vector<std::string>;
    for (const auto& [name, wanted] :
         {std::pair{"byeditregistrationdialogue", Presses{"Cancel", "Okay"}},
          {"byviewgatheringdialogue", Presses{"Okay", "Cancel"}}}) {
        dialogue.name = name;
        dialogue.pressed.clear();
        OA_CHECK(screens.update() && screens.current() == name);
        OA_CHECK(screens.key(13) == Action::none && screens.key(27) == Action::none);
        OA_CHECK(dialogue.pressed == wanted);
        dialogue.dismiss();
        OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
    }
    for (const std::string name : {"bygatheringcreatedialogue", "bylocatordialogue"}) {
        dialogue.name = name;
        OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
        OA_CHECK(screens.notice() == "Could not open " + name && dialogue.name.empty());
    }

    // Without the War Room background the update box still opens and closes on its own.
    fs::remove(root / "guis/bywarconsole.gui");
    oa::AssetStore incomplete(root);
    Screens boxes(incomplete, session);
    OA_CHECK(click(boxes, "Boneyards") == Action::online);
    OA_CHECK(boxes.current() == "byupdateconsole" && boxes.panels().size() == 1);
    dialogue.leaving = true;
    OA_CHECK(boxes.update() && boxes.current() == "selectgame" && !boxes.in_war_room());
    fs::remove_all(root);
}

/// A panel the dialogue gives opens in place of an installed one of its name,
/// with its captions in the player's language, and a text that is no panel
/// does not open.
void war_room_given_panels(oa::AssetStore& store) {
    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    Screens screens(store, session);
    OA_CHECK(click(screens, "Boneyards") == Action::online);
    const auto bytes = store.read("guis/byeditregistrationdialogue.gui").bytes;
    const std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    for (const char* name : {"oa_by_register", "oa_by_register_deck", "byregisterconsole"}) {
        dialogue.name = name;
        dialogue.given = text;
        OA_CHECK(screens.update() && screens.current() == name);
        OA_CHECK(index_of(screens, "ChangePassword") < screens.controls().size());
        dialogue.dismiss();
        while (screens.update()) {
        }
        OA_CHECK(screens.current() == "byupdateconsole");
        dialogue.name = name;
        dialogue.given = "no panel";
        OA_CHECK(screens.update() && screens.current() == "byupdateconsole");
        OA_CHECK(screens.notice() == "Could not open " + std::string(name));
        OA_CHECK(dialogue.name.empty());
    }
}

/// Every entry stops taking characters at its own length.
void entry_lengths(oa::AssetStore& store) {
    const auto typed = [&](const char* screen, std::string_view name) {
        Screens screens(store, settings());
        OA_CHECK(screens.open(screen));
        const auto entry = index_of(screens, name);
        OA_CHECK(screens.activate(entry) == Action::none);
        for (int i = 0; i < 300; ++i)
            OA_CHECK(screens.key('1') == Action::none);
        return screens.controls()[entry].edit_text.text.size();
    };
    OA_CHECK(typed("entertcpipaddress", "TCPIPAddress") == 253);
    OA_CHECK(typed("entergamepassword", "Password") == 15);
    OA_CHECK(typed("battlemenumulti", "Chat") == 253);
}

void navigation(oa::AssetStore& store) {
    Screens screens(store, settings());
    std::size_t visited = 0;
    for (auto [page, count] : pages) {
        const std::string_view id = page;
        if (!screens.open(page)) {
            std::fprintf(stderr, "Missing %s\n", page);
            OA_CHECK(false);
            continue;
        }
        OA_CHECK(screens.controls().size() == count);
        if (id == "entertcpipaddress") {
            const auto& dialog = screens.panels().back();
            OA_CHECK(dialog.x == 188 && dialog.y == 150);
            const auto& ok = screens.controls()[index_of(screens, "Ok")];
            OA_CHECK(ok.x == 381 && ok.y == 266);
        }
        for (std::size_t i = 0; i < count && i < screens.controls().size(); ++i) {
            const auto w = screens.controls()[i];
            const std::string& name = w.name.text;
            auto destination = id;
            auto action = Action::none;
            if (id == "selectgame") {
                if (name == "HostGame")
                    destination = "hostgame";
                if (name == "EnterTCPIPAddress")
                    destination = "entertcpipaddress";
                if (name == "Recordings") {
                    OA_CHECK(w.x == 514 && w.y == 33 && w.width == 57 && w.height == 54);
                    OA_CHECK(w.frames.empty() && w.help.text.text == "Watch a Recording");
                }
                if (name == "Update") {
                    destination = "searchmessage";
                    action = Action::search;
                }
                if (name == "MainMenu")
                    action = Action::main_menu;
                if (name == "Boneyards") {
                    action = Action::online;
                    destination = "byupdateconsole";
                }
                OA_CHECK(name != "Mplayer");
            }
            if (id == "battlemenumulti") {
                if (name == "Previous")
                    destination = "selectgame";
                if (name == "Play")
                    action = Action::play;
                if (name == "Options") {
                    action = Action::options;
                    destination = "options";
                }
                if (name == "ViewMap") {
                    action = Action::view_map;
                    destination = "viewmap";
                }
                if (name == "Map") {
                    action = Action::choose_map;
                    destination = "choosemap";
                }
            }
            if (id == "gameinformation") {
                if (name == "Briefing") {
                    action = Action::briefing;
                    destination = "gameinfobriefing";
                }
                if (name == "GameSettings") {
                    action = Action::settings;
                    destination = "gamesettings";
                }
                if (name == "Ok")
                    action = Action::dismiss;
            }
            if (id == "multiplayercontrol" && (name == "Ok" || name == "Cancel"))
                action = Action::dismiss;
            if (id == "reject" && name == "Reject")
                action = Action::reject;
            if (id == "hostgame" || id == "entergamepassword" || id == "entertcpipaddress") {
                if (name == "Cancel")
                    destination = "selectgame";
                if (name == "Ok" && id == "entergamepassword")
                    destination = "ok";
                if (name == "Ok" && id == "hostgame") {
                    destination = "battlemenumulti";
                    action = Action::host;
                }
                if (name == "Ok" && id == "entertcpipaddress") {
                    destination = "searchmessage";
                    action = Action::search;
                }
            }
            const auto result = screens.activate(i);
            if (result != action || screens.current() != destination)
                std::fprintf(
                    stderr,
                    "%s.%s gave %d on %.*s\n",
                    page,
                    name.c_str(),
                    int(result),
                    int(screens.current().size()),
                    screens.current().data()
                );
            OA_CHECK(result == action);
            OA_CHECK(screens.current() == destination);
            ++visited;
            if (result == Action::host) {
                OA_CHECK(screens.hosted().player == "Ari");
                OA_CHECK(screens.hosted().title == "Isles");
                OA_CHECK(screens.hosted().password == "Cloud");
            }
            if (screens.current() != id)
                OA_CHECK(screens.open(id));
            else if (
                id == "battlemenumulti" && w.kind == oa::formats::gui::Kind::check_box &&
                name != "PlayerReady"
            )
                OA_CHECK(screens.controls()[i].state == w.state);
            else if (w.kind == oa::formats::gui::Kind::check_box && w.state != 0)
                OA_CHECK(screens.controls()[i].state == (w.state == 3 ? 4 : 3));
        }
    }
    OA_CHECK(visited == 286);
    OA_CHECK(!screens.open("missing"));
    auto guest = settings();
    guest.map_name = "Not Installed";
    Screens missing(store, guest);
    OA_CHECK(missing.open("battlemenumulti"));
    OA_CHECK(missing.controls()[index_of(missing, "ViewMap")].state == 0);
    OA_CHECK(click(missing, "ViewMap") == Action::none);
    OA_CHECK(missing.current() == "battlemenumulti");
    auto session = settings();
    session.scores = [](void*) -> std::span<const mp::Score> {
        static const mp::Score board[] = {{"Ari", 12, 5, 39}, {"Bea", 8, 4, 22}};
        return board;
    };
    Screens scores(store, session);
    OA_CHECK(scores.open("battlemenumulti"));
    OA_CHECK(scores.open("leaderboard"));
    OA_CHECK(scores.panels().size() == 2);
    OA_CHECK(scores.update());
    std::vector<std::string> cells;
    for (const auto& w : scores.controls()) {
        if (w.name.text != "Player" && w.name.text != "Kills" && w.name.text != "Losses" &&
            w.name.text != "Score")
            continue;
        if (w.state >= 0 && static_cast<std::size_t>(w.state) < w.texts.size() &&
            !w.texts[w.state].text.text.empty()) {
            OA_CHECK(!w.font.name.text.empty());
            OA_CHECK(w.width > 0 && w.height > 0 && w.x >= 0 && w.x < 640 && w.y >= 0 && w.y < 480);
            cells.push_back(w.texts[w.state].text.text);
        }
    }
    const std::vector<std::string> expected{"Ari", "12", "5", "39", "Bea", "8", "4", "22"};
    OA_CHECK(cells == expected);
    OA_CHECK(scores.key(27) == Action::dismiss);
    OA_CHECK(scores.current() == "battlemenumulti");
}

void read_notice(Screens& s, std::string_view key) {
    OA_CHECK(s.current() == "ok");
    OA_CHECK(!s.notice().empty() && s.notice() != key);
    const auto& label = s.controls()[index_of(s, "Message")];
    OA_CHECK(label.texts.at(label.state).text.text == s.notice());
    OA_CHECK(s.key(13) == Action::none);
    OA_CHECK(s.notice().empty());
}

void search_and_join(oa::AssetStore& store) {
    auto offline = settings();
    offline.connected = [](void*) { return false; };
    ui::language::bind_word("french");
    Screens consent(store, offline);
    ui::language::bind_word(nullptr);
    data::languages::TranslationTable translations{};
    OA_CHECK(data::languages::load_translation_table(&translations, store, "french"));
    OA_CHECK(tap(consent, 450, 43) == Action::none);
    OA_CHECK(consent.current() == "yesno");
    OA_CHECK(consent.notice() != "NOT_CONNECTED_TO_INTERNET");
    OA_CHECK(
        consent.notice() == data::languages::translate(&translations, "NOT_CONNECTED_TO_INTERNET")
    );
    OA_CHECK(click(consent, "No") == Action::none);
    OA_CHECK(consent.current() == "selectgame" && consent.notice().empty());
    OA_CHECK(tap(consent, 450, 43) == Action::none);
    const auto* yes = data::languages::translate(&translations, "MESG_BOX_YES");
    OA_CHECK(consent.key(*yes) == Action::online && consent.current() == "byupdateconsole");
    data::languages::translation_table_free(&translations);
    for (auto target : {"", "127.0.0.1", "localhost", "1.2.3", "999.1.2.3"}) {
        Screens s(store, settings());
        OA_CHECK(tap(s, 128, 420) == Action::none);
        OA_CHECK(s.current() == "entertcpipaddress");
        type(s, target);
        if (target == "1.2.3"sv || target == "999.1.2.3"sv) {
            OA_CHECK(s.key(13) == Action::none);
            read_notice(s, "TCPIP_ADDRESS_MALFORMED");
            OA_CHECK(s.current() == "entertcpipaddress");
            OA_CHECK(s.key(27) == Action::none);
        } else {
            if (target == "localhost"sv) {
                OA_CHECK(s.key(13) == Action::none);
                const auto end = std::chrono::steady_clock::now() + 5s;
                while (s.current() == "entertcpipaddress" &&
                       std::chrono::steady_clock::now() < end) {
                    static_cast<void>(s.update());
                    std::this_thread::sleep_for(1ms);
                }
                OA_CHECK(s.value() == "127.0.0.1");
            } else {
                OA_CHECK(s.key(13) == Action::search);
                OA_CHECK(s.value() == target);
            }
            OA_CHECK(s.current() == "searchmessage");
            s.discovered({});
            OA_CHECK(s.current() == "selectgame");
            OA_CHECK(s.controls()[index_of(s, "Join")].state == 0);
            const auto name = index_of(s, "Name");
            OA_CHECK(!s.caret_in(s.controls()[name]));
            OA_CHECK(s.key('Z') == Action::none);
            OA_CHECK(s.controls()[name].edit_text.text == "Ari");
        }
    }
    {
        // Keep the name service waiting until the player has cancelled. A
        // successful answer must not start a search in a later dialog.
        static std::atomic<bool> entered{}, release{}, finished{};
        auto slow = settings();
        slow.resolve_host = [](const char*, uint8_t ip[4]) {
            entered = true;
            const auto end = std::chrono::steady_clock::now() + 5s;
            while (!release && std::chrono::steady_clock::now() < end)
                std::this_thread::sleep_for(1ms);
            ip[0] = 127;
            ip[3] = 1;
            finished = true;
            return true;
        };
        Screens s(store, slow);
        OA_CHECK(tap(s, 128, 420) == Action::none);
        type(s, "localhost");
        OA_CHECK(s.key(13) == Action::none);
        const auto end = std::chrono::steady_clock::now() + 5s;
        while (!entered && std::chrono::steady_clock::now() < end)
            std::this_thread::sleep_for(1ms);
        OA_CHECK(entered && !finished);
        OA_CHECK(s.current() == "entertcpipaddress");
        static_cast<void>(s.update());
        OA_CHECK(s.key(27) == Action::none);
        OA_CHECK(s.current() == "selectgame" && !finished);
        release = true;
        while (!finished && std::chrono::steady_clock::now() < end)
            std::this_thread::sleep_for(1ms);
        OA_CHECK(finished);
        for (int i = 0; i < 10; ++i) {
            std::this_thread::sleep_for(1ms);
            static_cast<void>(s.update());
            OA_CHECK(s.current() == "selectgame");
        }
        OA_CHECK(tap(s, 128, 420) == Action::none);
        static_cast<void>(s.update());
        OA_CHECK(s.current() == "entertcpipaddress");
        OA_CHECK(s.value().empty());
        std::cout << "Escape during lookup and late answer checked\n";
    }
    front::messages::ListedGame games[3]{};
    games[0].description.version = 16;
    for (auto i : {1, 2}) {
        games[i].description.version = 17;
        games[i].description.stored_mark = 21;
        games[i].instance.words[0] = i;
    }
    protect(games[2]);
    std::memcpy(games[2].game, "Night", 6);
    std::memcpy(games[2].host, "Bea", 4);
    std::strcpy(games[2].map, "abnar's terrace");
    std::string recorded;
    auto naming = settings();
    naming.context = &recorded;
    naming.record = [](void* context, std::string_view name) {
        *static_cast<std::string*>(context) = name;
    };
    Screens s(store, naming);
    s.discovered(games);
    OA_CHECK(s.controls()[index_of(s, "Game")].texts.at(1).text.text == "");
    const auto& list = s.controls()[index_of(s, "GameList")];
    OA_CHECK(list.children.size() == 4);
    if (list.children.size() == 4) {
        OA_CHECK(list.children[2].texts.at(1).text.text == "Night");
        OA_CHECK(list.children[3].texts.at(1).text.text == "Bea");
        OA_CHECK(list.children[2].y == 148);
    }
    OA_CHECK(s.key(0x40000051) == Action::none);
    OA_CHECK(s.controls()[index_of(s, "Game")].texts.at(1).text.text == "Night");
    OA_CHECK(s.key(0x40000052) == Action::none);
    OA_CHECK(s.controls()[index_of(s, "Game")].texts.at(1).text.text == "");
    OA_CHECK(tap(s, 100, 151) == Action::none);
    OA_CHECK(s.controls()[index_of(s, "Game")].texts.at(1).text.text == "Night");
    // Every value starts at the left of its place, beside its heading, and the
    // map is titled as the room titles it.
    for (const char* value :
         {"Game",
          "Host",
          "MapName",
          "MonarchDeath",
          "LOS",
          "Mapping",
          "NumPlayers",
          "GameStatus",
          "ScriptedStatus",
          "CreonAllowed"})
        OA_CHECK(s.controls()[index_of(s, value)].texts.at(1).alignment == 1);
    OA_CHECK(s.controls()[index_of(s, "MapName")].texts.at(1).text.text == "Abnar's Terrace");
    // The chosen row's olive shade, in red, green, blue and opacity.
    constexpr int32_t olive[]{190, 175, 90, 100};
    const auto& shade = s.controls()[index_of(s, "GameList")].selected_colour;
    OA_CHECK(shade.kind == 3 && std::ranges::equal(shade.component, olive));
    OA_CHECK(click(s, "GameList", true) == Action::none);
    OA_CHECK(s.current() == "entergamepassword");
    OA_CHECK(s.key(13) == Action::none);
    read_notice(s, "PASSWORD_DOES_NOT_MATCH");
    // Home and End move the caret, and Delete takes the letter after it.
    type(s, "xlou");
    OA_CHECK(s.key(0x4000004a) == Action::none && s.key(0x7f) == Action::none);
    type(s, "C");
    OA_CHECK(s.key(0x4000004d) == Action::none);
    type(s, "d");
    OA_CHECK(s.key(13) == Action::join);
    OA_CHECK(s.current() == "battlemenumulti");
    OA_CHECK(s.key(13) == Action::none);
    type(s, "   ");
    OA_CHECK(s.key(13) == Action::none);
    OA_CHECK(s.controls()[index_of(s, "Chat")].edit_text.text.empty());
    type(s, ".record Sunday");
    OA_CHECK(s.key(13) == Action::none);
    OA_CHECK(s.value() == "Sunday");
    OA_CHECK(recorded == "Sunday");
    OA_CHECK(
        s.controls()[index_of(s, "HelpText")].texts.at(1).text.text ==
        "The recording will be named Sunday."
    );
    type(s, ".recording");
    OA_CHECK(s.key(13) == Action::chat);
    OA_CHECK(s.value() == ".recording");
    OA_CHECK(click(s, "Play") == Action::play);
    OA_CHECK(s.value() == "Sunday");
    OA_CHECK(s.key(27) == Action::none);
    OA_CHECK(s.current() == "selectgame");
    s.discovered(games);
    OA_CHECK(click(s, "Join") == Action::join);
    OA_CHECK(s.current() == "battlemenumulti");
}

bool displays(const oa::formats::gui::Widget& w, std::string_view text) {
    if (w.state >= 0 && static_cast<std::size_t>(w.state) < w.texts.size() &&
        w.texts[w.state].text.text == text)
        return true;
    return std::ranges::any_of(w.children, [&](auto& child) { return displays(child, text); });
}

/// A full desktop must keep the last byte distinct from the local player's reference.
void panel_storage(oa::AssetStore& assets) {
    auto live = std::make_unique<Visit>();
    auto session = settings();
    session.match = &live->match;
    live->game->players[1].player_info = 65536;
    data::languages::TranslationTable language{};
    mp::BattlePanels panels(assets, session, *live->game, language);
    const auto& store = panels.menus.desktop.store;
    // Two seven-character captions and their terminators occupy the final 16 bytes.
    const auto first = store.allocate(store.context, 65520);
    session.briefing_text = "Defend!";
    const auto& hooks = panels.menus.hooks;
    const auto briefing = hooks.briefing(hooks.context, 0);
    const auto& screen = panels.menus.screen;
    KingdomsStringObject help{};
    OA_CHECK(screen.reserve_text(screen.context, help, 7, 1));
    OA_CHECK(help.capacity == 8);
    std::memcpy(screen.text_of(screen.context, help), "Resume!", 8);
    OA_CHECK(store.name_text(store.context, briefing) == "Defend!"sv);
    OA_CHECK(screen.text_of(screen.context, help) == "Resume!"sv);
    auto* last = store.bytes(store.context, help.characters + 7);
    OA_CHECK(*last == 0);
    OA_CHECK(last == store.bytes(store.context, first) + 65535);
    OA_CHECK(store.bytes(store.context, 65536) == reinterpret_cast<uint8_t*>(&live->info));
    OA_CHECK(last != reinterpret_cast<uint8_t*>(&live->info));
}

/// The native list remains addressable by its installed name after the rows are added.
void panel_rows(oa::AssetStore& assets) {
    auto live = std::make_unique<Visit>();
    auto session = settings();
    session.map_name = "Isle";
    data::languages::TranslationTable language{};
    mp::BattlePanels panels(assets, session, *live->game, language);
    auto& menu = panels.menus;

    struct Observer {
        gui::ListSelectHooks original;
        KingdomsListBox* list{};
    } observer{menu.selection};

    menu.selection.context = &observer;
    menu.selection.layout_slider = [](void* context, KingdomsListBox& list) {
        auto& saved = static_cast<Observer*>(context)->original;
        saved.layout_slider(saved.context, list);
    };
    menu.selection.notice_selection = [](void* context, KingdomsListBox& list) {
        auto& o = *static_cast<Observer*>(context);
        o.list = &list;
        o.original.notice_selection(o.original.context, list);
    };
    oa::formats::gui::Widget parent;
    OA_CHECK(panels.information(parent));
    OA_CHECK(observer.list);
    if (observer.list) {
        const auto& list = *observer.list;
        const auto& store = menu.desktop.store;
        OA_CHECK(store.name_text(store.context, list.window.name) == "SettingsListbox"sv);
        OA_CHECK(list.selection == 0 && list.item_count > 0 && list.hide_selection == 1);
        OA_CHECK(displays(panels.page(), "Isle"));
    }
}

/// A button of the game list sounds as it goes down, and once.
void list_sounds(oa::AssetStore& store) {
    auto session = settings();
    std::vector<std::string> heard;
    session.context = &heard;
    session.sound = [](void* context, std::string_view name) {
        if (name != "Default") // the installed screens' word for no sound
            static_cast<std::vector<std::string>*>(context)->emplace_back(name);
    };
    Screens s(store, session);
    const auto one = [&](std::string_view name) {
        OA_CHECK(heard == std::vector<std::string>{std::string(name)});
        heard.clear();
    };
    const auto press = [&](std::string_view name) {
        const auto& w = s.controls()[index_of(s, name)];
        const int x = w.x + w.width / 2, y = w.y + w.height / 2;
        OA_CHECK(s.pointer(x, y, true) == Action::none);
        return std::pair{x, y};
    };
    auto [x, y] = press("Boneyards");
    one("menubutton.wav");
    // Letting go beside the button does nothing.
    OA_CHECK(s.pointer(1, 1, false) == Action::none && heard.empty());
    std::tie(x, y) = press("Recordings");
    one("menubutton.wav");
    s.pointer(x, y, false);
    OA_CHECK(heard.empty());
    std::tie(x, y) = press("HostGame");
    one("menubutton.wav");
    s.pointer(x, y, false);
    OA_CHECK(s.current() == "hostgame" && heard.empty());
    s.key(27);
    OA_CHECK(s.current() == "selectgame");
    one("cancel.wav");
    std::tie(x, y) = press("MainMenu");
    one("cancel.wav");
    s.pointer(x, y, false);
    OA_CHECK(heard.empty());
    Screens keyed(store, session);
    keyed.key(27);
    one("cancel.wav");
    // The plain game list was already heard when it hands its Join to this one.
    Screens handed(store, session);
    handed.activate(index_of(handed, "HostGame"));
    OA_CHECK(handed.current() == "hostgame" && heard.empty());
}

/// A custom layout can give a slider's button a sound; the installed ones are silent.
void slider_button_sound(oa::AssetStore& installed) {
    namespace fs = std::filesystem;
    namespace layout = oa::formats::gui;
    const auto root = oa::test::make_scratch_directory("kingdoms-slider-sound");
    fs::create_directory(root / "guis");
    const auto bytes = installed.read("guis/selectgame.gui").bytes;
    auto doc = layout::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    OA_CHECK(doc.ok());
    if (!doc.ok())
        return;
    const auto change = [&](auto& visit, layout::Widget& w) -> void {
        if (w.name.text == "decbutton") {
            w.sounds.assign(3, {});
            w.sounds[1].name = {8, "step.wav"};
        }
        for (auto& child : w.children)
            visit(visit, child);
    };
    change(change, doc.value->roots.front());
    {
        std::ofstream output(root / "guis/selectgame.gui", std::ios::binary);
        for (const auto& token : layout::tokens(*doc.value))
            output << token << ' ';
    }
    oa::AssetStore assets(root);
    auto session = settings();
    std::vector<std::string> sounds;
    session.context = &sounds;
    session.sound = [](void* context, std::string_view name) {
        static_cast<std::vector<std::string>*>(context)->emplace_back(name);
    };
    Screens s(assets, session);
    std::vector<front::messages::ListedGame> games(24);
    for (auto& game : games) {
        game.description.version = 17;
        game.description.stored_mark = 21;
        std::memcpy(game.game, "Cloud", 6);
    }
    s.discovered(games);
    const auto& box = s.controls()[index_of(s, "GameList")];
    const auto& arrow = s.controls()[index_of(s, "decbutton")];
    OA_CHECK(tap(s, arrow.x + 1, arrow.y + 1) == Action::none);
    OA_CHECK(box.first_row == 1);
    OA_CHECK(sounds == std::vector<std::string>{"step.wav"});
    fs::remove_all(root);
}

/// A custom layout can omit the host column or a slider button, or leave a
/// caption to be filled by the page. Files stay fixed for one F2 visit.
void loose_layouts(oa::AssetStore& installed) {
    namespace fs = std::filesystem;
    namespace layout = oa::formats::gui;
    const auto root = oa::test::make_scratch_directory("kingdoms-room-layouts");
    fs::create_directory(root / "guis");
    for (auto id :
         {"selectgame",
          "battlemenumulti",
          "f2menumultiplayer",
          "gameinformation",
          "gameinfobriefing",
          "gamesettings",
          "multiplayercontrol"}) {
        const auto file = "guis/" + std::string(id) + ".gui";
        const auto bytes = installed.read(file).bytes;
        auto doc = layout::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        OA_CHECK(doc.ok());
        if (!doc.ok())
            continue;
        const auto change = [&](auto& visit, layout::Widget& w) -> void {
            auto& widget_name = w.name.text;
            if (id == "selectgame"sv) {
                if (widget_name == "HostName" || widget_name == "sbutton" ||
                    widget_name == "slider")
                    widget_name[0] = '_';
                if (widget_name == "HelpText") {
                    w.state = 64;
                    w.texts.clear();
                }
            }
            if (id == "gamesettings"sv && widget_name == "Setting") {
                w.state = 0;
                w.texts.clear();
            }
            for (auto& child : w.children)
                visit(visit, child);
        };
        change(change, doc.value->roots.front());
        std::ofstream output(root / file, std::ios::binary);
        for (const auto& token : layout::tokens(*doc.value))
            output << token << ' ';
        OA_CHECK(output.good());
    }
    oa::AssetStore assets(root);
    panel_rows(assets);
    auto live = std::make_unique<Visit>();
    live->connect();
    auto session = settings();
    session.match = &live->match;
    session.map_name = "Isle";
    Screens s(assets, session);
    front::messages::ListedGame game{};
    game.description.version = 17;
    game.description.stored_mark = 21;
    std::memcpy(game.game, "Cloud", 6);
    std::memcpy(game.host, "Ari", 4);
    s.discovered({&game, 1});
    const auto& box = s.controls()[index_of(s, "GameList")];
    OA_CHECK(click(s, "decbutton") == Action::none);
    OA_CHECK(box.first_row == 0 && box.last_row == 0);
    OA_CHECK(box.item_count == 1 && box.children.size() == 1);
    OA_CHECK(displays(box, "Cloud") && !displays(box, "Ari"));
    OA_CHECK(s.controls()[index_of(s, "HelpText")].texts.empty());
    OA_CHECK(s.open("battlemenumulti"));
    OA_CHECK(s.key(0x4000003b) == Action::none);
    OA_CHECK(click(s, "GameInfo") == Action::none);
    OA_CHECK(s.current() == "gameinformation" && displays(s.panels().back(), "Isle"));
    OA_CHECK(s.key(27) == Action::dismiss);
    // A second root is refused by a fresh loader but does not replace an open menu's page.
    const auto file = root / "guis/gameinformation.gui";
    const auto original = assets.read("guis/gameinformation.gui").bytes;
    std::ofstream(file, std::ios::binary | std::ios::app)
        .write(
            reinterpret_cast<const char*>(original.data()),
            static_cast<std::streamsize>(original.size())
        );
    data::languages::TranslationTable language{};
    mp::BattlePanels fresh(assets, session, *live->game, language);
    OA_CHECK(!fresh.prepare("gameinformation"));
    OA_CHECK(click(s, "Control") == Action::none);
    OA_CHECK(s.current() == "multiplayercontrol");
    OA_CHECK(click(s, "Cancel") == Action::dismiss);
    OA_CHECK(s.current() == "f2menumultiplayer");
    OA_CHECK(click(s, "GameInfo") == Action::none);
    OA_CHECK(s.current() == "gameinformation" && displays(s.panels().back(), "Isle"));
    fs::remove_all(root);
}

// Reference cases, generated: set zxyjsvqrtn, 3 cases. Do not edit by hand.
enum RoomKeyBuffer : int8_t {
    room_key_room,
    room_key_key,
    room_key_edit,
    room_key_match,
    room_key_packet
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomKeyCase {
    const char* name{};
    RoomKeyRef self{};
    RoomKeyRef event{};
    int32_t room_mode{};
    int32_t key_code{};
    RoomKeyRef match_out{};
    uint8_t match_seat{};
    uint32_t copy_fn{};
    RoomKeyRef game{};
    uint8_t result{};
    bool copy_fn_written{};
    uint32_t copy_fn_after{};
    /// Index into room_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomKeyCase room_key_cases[] = {
    {"empty",
     {room_key_room, 0},
     {room_key_key, 0},
     1,
     13,
     {room_key_packet, 0},
     1u,
     9962512u,
     {room_key_match, 0},
     1u,
     false,
     0,
     0,
     0,
     0,
     5},
    {"spaces",
     {room_key_room, 0},
     {room_key_key, 0},
     1,
     13,
     {room_key_packet, 0},
     1u,
     9962512u,
     {room_key_match, 0},
     1u,
     false,
     0,
     0,
     0,
     5,
     6},
    {"text",
     {room_key_room, 0},
     {room_key_key, 0},
     1,
     13,
     {room_key_packet, 0},
     1u,
     9962512u,
     {room_key_match, 0},
     1u,
     false,
     0,
     0,
     6,
     11,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomKeyChange room_key_changes[] = {
    {room_key_packet, 0, 0x05},
    {room_key_packet, 1, 0x68},
    {room_key_packet, 2, 0x65},
    {room_key_packet, 3, 0x6c},
    {room_key_packet, 4, 0x6c},
    {room_key_packet, 5, 0x6f},
};

enum RoomKeyCalled : uint8_t {
    room_key_calls_find,
    room_key_calls_set,
    room_key_calls_read,
    room_key_calls_copy,
    room_key_calls_clear,
    room_key_calls_peer,
    room_key_calls_send,
    room_key_calls_echo
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomKeyCall {
    RoomKeyCalled called{};
    uint8_t argument_count{};
    RoomKeyRef arguments[4]{};
    RoomKeyRef result{};
};

inline constexpr RoomKeyCall room_key_calls[] = {
    {room_key_calls_find, 3, {{room_key_room, 0}, {-3, 0}, {-3, 0}}, {room_key_edit, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_key_calls_read, 4, {{-2, 0}, {room_key_edit, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {room_key_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_key_calls_find, 3, {{room_key_room, 0}, {-3, 0}, {-3, 0}}, {room_key_edit, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_key_calls_read, 4, {{-2, 0}, {room_key_edit, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {room_key_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_key_calls_clear, 1, {{room_key_edit, 0}}, {-1, 0}},
    {room_key_calls_find, 3, {{room_key_room, 0}, {-3, 0}, {-3, 0}}, {room_key_edit, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_key_calls_read, 4, {{-2, 0}, {room_key_edit, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {room_key_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_key_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_key_calls_clear, 1, {{room_key_edit, 0}}, {-1, 0}},
    {room_key_calls_copy, 3, {{room_key_packet, 1}, {-2, 0}, {-1, 257}}, {-1, 0}},
    {room_key_calls_peer, 1, {{room_key_match, 0}}, {-1, 0}},
    {room_key_calls_send,
     4,
     {{room_key_match, 0}, {-1, 0}, {room_key_packet, 0}, {-1, 299}},
     {-1, 0}},
    {room_key_calls_echo, 3, {{room_key_room, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases zxyjsvqrtn.

// Reference cases, generated: set xtrggjkmzv, 8 cases. Do not edit by hand.
enum RoomCommandBuffer : int8_t {
    room_command_room,
    room_command_key,
    room_command_edit,
    room_command_match,
    room_command_packet
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RoomCommandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RoomCommandCase {
    const char* name{};
    RoomCommandRef self{};
    RoomCommandRef event{};
    int32_t room_mode{};
    int32_t key_code{};
    RoomCommandRef match_out{};
    uint8_t match_seat{};
    uint32_t copy_fn{};
    RoomCommandRef game{};
    uint8_t result{};
    bool copy_fn_written{};
    uint32_t copy_fn_after{};
    /// Index into room_command_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into room_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RoomCommandCase room_command_cases[] = {
    {"+whisper bea private",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     0,
     7},
    {"  +WhIsPeR bea private",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     7,
     7},
    {"+page bea hi",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     14,
     7},
    {"  +PaGe bea hi",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     21,
     7},
    {"+p bea hi",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     28,
     7},
    {"+page",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     35,
     7},
    {"+P",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     0,
     42,
     7},
    {"/whisper bea hi",
     {room_command_room, 0},
     {room_command_key, 0},
     1,
     13,
     {room_command_packet, 0},
     1u,
     9962512u,
     {room_command_match, 0},
     1u,
     false,
     0,
     0,
     16,
     49,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RoomCommandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RoomCommandChange room_command_changes[] = {
    {room_command_packet, 0, 0x05},
    {room_command_packet, 1, 0x2f},
    {room_command_packet, 2, 0x77},
    {room_command_packet, 3, 0x68},
    {room_command_packet, 4, 0x69},
    {room_command_packet, 5, 0x73},
    {room_command_packet, 6, 0x70},
    {room_command_packet, 7, 0x65},
    {room_command_packet, 8, 0x72},
    {room_command_packet, 9, 0x20},
    {room_command_packet, 10, 0x62},
    {room_command_packet, 11, 0x65},
    {room_command_packet, 12, 0x61},
    {room_command_packet, 13, 0x20},
    {room_command_packet, 14, 0x68},
    {room_command_packet, 15, 0x69},
};

enum RoomCommandCalled : uint8_t {
    room_command_calls_find,
    room_command_calls_set,
    room_command_calls_read,
    room_command_calls_copy,
    room_command_calls_clear,
    room_command_calls_peer,
    room_command_calls_send,
    room_command_calls_echo,
    room_command_calls_notice,
    room_command_calls_command
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RoomCommandCall {
    RoomCommandCalled called{};
    uint8_t argument_count{};
    RoomCommandRef arguments[4]{};
    RoomCommandRef result{};
};

inline constexpr RoomCommandCall room_command_calls[] = {
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_notice, 3, {{room_command_room, 0}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_notice, 3, {{room_command_room, 0}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_command, 1, {{-2, 0}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_command, 1, {{-2, 0}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_command, 1, {{-2, 0}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_command, 1, {{-2, 0}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_command, 1, {{-2, 0}}, {-1, 0}},
    {room_command_calls_find,
     3,
     {{room_command_room, 0}, {-3, 0}, {-3, 0}},
     {room_command_edit, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {room_command_calls_read,
     4,
     {{-2, 0}, {room_command_edit, 121}, {-1, 0}, {-1, 4294967295}},
     {-1, 0}},
    {room_command_calls_copy, 3, {{-2, 0}, {-3, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_set, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {room_command_calls_clear, 1, {{room_command_edit, 0}}, {-1, 0}},
    {room_command_calls_copy, 3, {{room_command_packet, 1}, {-2, 0}, {-1, 257}}, {-1, 0}},
    {room_command_calls_peer, 1, {{room_command_match, 0}}, {-1, 0}},
    {room_command_calls_send,
     4,
     {{room_command_match, 0}, {-1, 0}, {room_command_packet, 0}, {-1, 299}},
     {-1, 0}},
    {room_command_calls_echo, 3, {{room_command_room, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases xtrggjkmzv.

constexpr auto disabled_whisper =
    "<Whisper disabled while not in gathering. Click the button at the end of the chat "
    "line to re-enter the gathering>"sv;

/// A host can type on arrival. Only an ordinary line reaches other players.
void room_chat(oa::AssetStore& assets) {
    auto live = std::make_unique<Visit>();
    live->connect();
    std::memcpy(live->game->players[1].name, "Ada", 4);
    auto session = settings();
    session.match = &live->match;

    app::fixture::bind_chat_font(session, assets);

    struct Room {
        Screens* screens{};
        std::vector<std::string> pages{};
        Visit* visit{};
        std::vector<uint8_t> delivered{};
        std::vector<std::string> sent{};
        std::string incoming{};
        uint32_t seat{};
    } room;

    std::array<uint8_t, 299> packet{};
    room.visit = live.get();
    live->match.packet = packet;
    live->match.hooks.context = &room;
    live->match.hooks.direct = [](void* context,
                                  uint32_t from,
                                  uint32_t to,
                                  std::span<const uint8_t> data,
                                  netgame::records::Delivery mode) -> uint32_t {
        OA_CHECK(from == 76 && to == 75);
        OA_CHECK(mode == netgame::records::Delivery::normal);
        static_cast<Room*>(context)->delivered.assign(data.begin(), data.end());
        return 1;
    };
    session.context = &room;
    session.page = [](void* p, std::string_view command) {
        static_cast<Room*>(p)->pages.emplace_back(command);
    };
    session.chat = [](void* p, std::string_view text) {
        auto& r = *static_cast<Room*>(p);
        const auto& s = *r.screens;
        OA_CHECK(s.controls()[index_of(s, "Chat")].edit_text.text.empty());
        OA_CHECK(
            s.controls()[index_of(s, "UserChat")].item_count == static_cast<int>(r.sent.size())
        );
        netgame::records::net_send_chat(r.visit->match, r.visit->game->players[0], text);
        r.sent.emplace_back(text);
    };
    session.receive_chat = [](void* p, uint32_t& seat, std::string& text) {
        auto& r = *static_cast<Room*>(p);
        seat = r.seat;
        text = std::exchange(r.incoming, {});
        return !text.empty();
    };
    Screens s(assets, session);
    room.screens = &s;
    OA_CHECK(tap(s, 488, 418) == Action::none);
    OA_CHECK(s.key(13) == Action::host);
    OA_CHECK(s.current() == "battlemenumulti");
    const auto chat = [&]() -> const auto& { return s.controls()[index_of(s, "UserChat")]; };
    for (const auto& item : room_key_cases) {
        const auto test = std::string_view(item.name);
        const auto input = test == "empty" ? ""sv : test == "spaces" ? "   "sv : "hello"sv;
        type(s, input);
        const auto reply = s.key(item.key_code);
        const auto calls = std::span(room_key_calls).subspan(item.first_call, item.call_count);
        const bool sent = calls.back().called == room_key_calls_echo;
        const auto changes =
            std::span(room_key_changes).subspan(item.first_change, item.change_count);
        std::vector<uint8_t> expected(sent ? 299 : 0);
        for (const auto& change : changes) {
            OA_CHECK(change.buffer == room_key_packet);
            expected.at(change.offset) = change.value;
        }
        OA_CHECK(room.delivered == expected);
        OA_CHECK(reply == (sent ? Action::chat : Action::none));
        OA_CHECK(s.controls()[index_of(s, "Chat")].edit_text.text.empty());
        OA_CHECK(s.current() == "battlemenumulti");
        if (!sent) {
            OA_CHECK(room.sent.empty() && chat().children.empty());
            continue;
        }
        OA_CHECK(room.sent.size() == 1 && room.sent.front() == "hello");
        OA_CHECK(chat().item_count == 1 && chat().selection == 0);
        OA_CHECK(displays(chat().children.at(0), "Ada:"));
        OA_CHECK(displays(chat().children.at(1), "hello"));
        OA_CHECK(
            chat().children.at(0).x + chat().children.at(0).width + 6 == chat().children.at(1).x
        );
        OA_CHECK(chat().children.at(1).x + chat().children.at(1).width == 548);
        OA_CHECK(chat().children.at(0).y == 341);
    }
    OA_CHECK(tap(s, 489, 428) == Action::options);
    OA_CHECK(s.key(27) == Action::dismiss);
    type(s, ".record friday");
    OA_CHECK(s.key(13) == Action::none);
    OA_CHECK(room.sent.size() == 1 && chat().item_count == 1);
    type(s, "again");
    OA_CHECK(s.key(13) == Action::chat);
    OA_CHECK(room.sent.size() == 2 && room.sent.back() == "again");
    OA_CHECK(displays(chat().children.at(3), "again"));
    room.incoming = "first\nsecond\nthird";
    OA_CHECK(s.update());
    OA_CHECK(chat().item_count == 5 && chat().children.size() == 10);
    OA_CHECK(chat().selection == 4 && chat().first_row == 1 && chat().last_row == 4);
    OA_CHECK(displays(chat().children.at(4), "Bea:") && displays(chat().children.at(5), "first"));
    OA_CHECK(displays(chat().children.at(6), "") && displays(chat().children.at(7), "second"));
    OA_CHECK(displays(chat().children.at(9), "third") && chat().children.at(9).y == 341);
    OA_CHECK(tap(s, 567, 283) == Action::none);
    OA_CHECK(chat().first_row == 0 && chat().last_row == 3 && chat().selection == 4);
    room.seat = 10;
    room.incoming = "joined";
    OA_CHECK(s.update());
    OA_CHECK(displays(chat().children.at(10), ">>") && displays(chat().children.at(11), "joined"));
    OA_CHECK(chat().selection == 5 && chat().first_row == 2 && chat().last_row == 5);
    OA_CHECK(!s.update());
    OA_CHECK(room.sent.size() == 2);

    room.seat = 0;
    const std::string wide(90, 'W');
    room.incoming = wide + " end";
    OA_CHECK(s.update());
    OA_CHECK(chat().item_count == 7 && displays(chat().children.at(13), wide + " end"));
    const std::string word(25, 'W');
    room.incoming = word + " " + word;
    OA_CHECK(s.update());
    OA_CHECK(chat().item_count == 9);
    OA_CHECK(displays(chat().children.at(14), "Bea:"));
    OA_CHECK(displays(chat().children.at(15), word));
    OA_CHECK(displays(chat().children.at(16), ""));
    OA_CHECK(displays(chat().children.at(17), word));
    OA_CHECK(tap(s, 553, 430) == Action::play && s.value() == "friday");
    for (const auto& item : room_command_cases) {
        Screens screen(assets, session);
        room.screens = &screen;
        room.delivered.clear();
        room.sent.clear();
        room.pages.clear();
        OA_CHECK(screen.open("battlemenumulti"));
        type(screen, item.name);
        const auto result = screen.key(item.key_code);
        const auto calls = std::span(room_command_calls).subspan(item.first_call, item.call_count);
        const auto& last = calls.back();
        const auto& history = screen.controls()[index_of(screen, "UserChat")];
        OA_CHECK(screen.current() == "battlemenumulti");
        OA_CHECK(screen.controls()[index_of(screen, "Chat")].edit_text.text.empty());
        const bool ordinary = last.called == room_command_calls_echo;
        OA_CHECK(result == (ordinary ? Action::chat : Action::none));
        OA_CHECK(room.sent.size() == (ordinary ? 1u : 0u));
        OA_CHECK(history.item_count == (ordinary ? 1 : 0));
        std::vector<uint8_t> sent(ordinary ? 299 : 0);
        for (const auto& change :
             std::span(room_command_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == room_command_packet);
            sent.at(change.offset) = change.value;
        }
        OA_CHECK(room.delivered == sent);
        if (ordinary) {
            OA_CHECK(room.sent.at(0) == item.name);
            OA_CHECK(displays(history.children.at(1), item.name));
        }
        if (last.called == room_command_calls_notice) {
            OA_CHECK(screen.notice() == disabled_whisper);
            OA_CHECK(displays(screen.controls()[index_of(screen, "HelpText")], disabled_whisper));
        } else
            OA_CHECK(screen.notice().empty());
        if (last.called == room_command_calls_command) {
            const std::string_view input(item.name);
            OA_CHECK(room.pages.size() == 1);
            OA_CHECK(room.pages.at(0) == input.substr(input.find('+') + 1));
        } else
            OA_CHECK(room.pages.empty());
    }
}

/// The sender's name beside a room line: the match's names first, then the
/// room's name service, then the hosted name for the player's own line only.
void room_chat_names(oa::AssetStore& assets) {
    auto live = std::make_unique<Visit>();
    live->connect();
    std::memcpy(live->game->players[0].name, "Bea", 4);
    std::memcpy(live->game->players[1].name, "Guest", 6);
    {
        auto session = settings();
        session.match = &live->match;
        app::fixture::bind_chat_font(session, assets);

        struct Room {
            std::string incoming{"hello"};
            uint32_t seat{1};
        } room;

        session.context = &room;
        session.player_name = [](void*, uint32_t) -> std::string { return "Wrong"; };
        session.receive_chat = [](void* p, uint32_t& seat, std::string& text) {
            auto& r = *static_cast<Room*>(p);
            seat = r.seat;
            text = std::exchange(r.incoming, {});
            return !text.empty();
        };
        session.chat = [](void*, std::string_view) {};
        Screens screen(assets, session);
        OA_CHECK(screen.open("battlemenumulti"));
        OA_CHECK(screen.update());
        const auto& list = screen.controls()[index_of(screen, "UserChat")];
        OA_CHECK(list.item_count == 1 && list.children.size() == 2);
        if (list.children.size() == 2) {
            OA_CHECK(displays(list.children[0], "Guest:"));
            OA_CHECK(!displays(list.children[0], "Wrong:"));
            OA_CHECK(displays(list.children[1], "hello"));
        }
    }
    {
        mp::Session session{};
        app::fixture::bind_chat_font(session, assets);

        struct Room {
            std::string incoming{"ping"};
            uint32_t seat{1};
            std::vector<std::string> sent{};
        } room;

        session.context = &room;
        session.receive_chat = [](void* p, uint32_t& seat, std::string& text) {
            auto& r = *static_cast<Room*>(p);
            seat = r.seat;
            text = std::exchange(r.incoming, {});
            return !text.empty();
        };
        session.chat = [](void* p, std::string_view text) {
            static_cast<Room*>(p)->sent.emplace_back(text);
        };
        Screens screen(assets, session);
        OA_CHECK(tap(screen, 488, 418) == Action::none);
        OA_CHECK(screen.current() == "hostgame");
        type(screen, "\t\tLocal"); // past Password to Player Name
        OA_CHECK(screen.key(13) == Action::none);
        type(screen, "Game");
        if (screen.key(13) != Action::host) {
            type(screen, "May");
            OA_CHECK(screen.key(13) == Action::host);
        }
        OA_CHECK(screen.current() == "battlemenumulti");
        OA_CHECK(screen.hosted().player == "Local");
        OA_CHECK(screen.update());
        type(screen, "pong");
        OA_CHECK(screen.key(13) == Action::chat);
        OA_CHECK(room.sent.size() == 1 && room.sent.front() == "pong");
        const auto& list = screen.controls()[index_of(screen, "UserChat")];
        OA_CHECK(list.item_count == 2 && list.children.size() == 4);
        if (list.children.size() == 4) {
            OA_CHECK(displays(list.children[0], ":"));
            OA_CHECK(!displays(list.children[0], "Local:"));
            OA_CHECK(displays(list.children[1], "ping"));
            OA_CHECK(displays(list.children[2], "Local:"));
            OA_CHECK(displays(list.children[3], "pong"));
        }
    }
}

// Reference cases, generated: set zntxjrnstn, 10 cases. Do not edit by hand.
enum HostChoiceBuffer : int8_t {
    host_choice_rules,
    host_choice_event,
    host_choice_room,
    host_choice_holder,
    host_choice_game,
    host_choice_settings,
    host_choice_control,
    host_choice_info,
    host_choice_cheats,
    host_choice_table,
    host_choice_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostChoiceCase {
    const char* name{};
    HostChoiceRef self{};
    HostChoiceRef menu{};
    HostChoiceRef click{};
    uint8_t rules_visitor{};
    int32_t settings_limit{};
    int32_t settings_monarch{};
    uint8_t settings_los{};
    uint8_t settings_random{};
    uint8_t settings_mapping{};
    uint8_t settings_power{};
    uint8_t settings_disabled{};
    uint8_t settings_slow{};
    uint8_t settings_crusades{};
    int32_t control_state{};
    uint8_t info_upper{};
    uint32_t mission_script{};
    HostChoiceRef preferences{};
    uint32_t locked{};
    HostChoiceRef owner{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into host_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HostChoiceCase host_choice_cases[] = {
    {"MonarchDeath",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     0,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     3,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     0,
     1},
    {"MonarchDeath",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     1,
     1},
    {"StartLocations",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     3,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     2,
     1},
    {"StartLocations",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     3,
     1},
    {"Mapping",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     0u,
     0u,
     1u,
     0u,
     0u,
     3,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     4,
     1},
    {"Mapping",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     5,
     1},
    {"LineOfSight",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     3,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     6,
     1},
    {"LineOfSight",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     7,
     1},
    {"LineOfSight",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     1u,
     150,
     1,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     0u,
     {host_choice_game, 0},
     false,
     0,
     8,
     0},
    {"LineOfSight",
     {host_choice_rules, 0},
     {host_choice_room, 0},
     {host_choice_event, 0},
     0u,
     150,
     1,
     0u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     {host_choice_holder, 0},
     1u,
     {host_choice_game, 0},
     false,
     0,
     8,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HostChoiceChange host_choice_changes[] = {
    {host_choice_settings, 8, 0x01},
    {host_choice_settings, 8, 0x00},
    {host_choice_settings, 20, 0x00},
    {host_choice_settings, 20, 0x01},
    {host_choice_settings, 22, 0x01},
    {host_choice_settings, 22, 0x00},
    {host_choice_settings, 21, 0x00},
    {host_choice_settings, 21, 0x01},
};
// End of reference cases zntxjrnstn.

/// Exercise both directions of the host's switches and the two read-only cases.
void room_choices(oa::AssetStore& store) {
    auto live = std::make_unique<Visit>();
    live->connect();
    for (const auto& c : host_choice_cases) {
        auto session = settings();
        session.match = &live->match;
        session.restrict_control = c.locked != 0;
        live->info.host = !c.rules_visitor;
        live->info.flags_hi = c.info_upper;
        KingdomsMatchSettings rules{};
        rules.monarch_death = c.settings_monarch;
        rules.unit_modulus = c.settings_limit;
        rules.random_start_locations = c.settings_random;
        rules.los_on = c.settings_los;
        rules.mapping_on = c.settings_mapping;
        rules.disable_map_script = c.settings_disabled;
        live->world.settings = &rules;
        auto expected = rules;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (const auto& change :
             std::span(host_choice_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == host_choice_settings);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        Screens s(store, session);
        OA_CHECK(s.open("battlemenumulti"));
        const auto& w = s.controls()[index_of(s, c.name)];
        const auto initial = w.state;
        OA_CHECK(initial != c.control_state);
        OA_CHECK(tap(s, w.x + 4, w.y + 5) == Action::none);
        OA_CHECK(w.state == (c.change_count ? c.control_state : initial));
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
        OA_CHECK(live->info.flags_hi == c.info_upper);
        if (!c.change_count) {
            OA_CHECK(s.controls()[index_of(s, "MaxUnits")].state == 0);
            OA_CHECK(tap(s, 537, 224) == Action::none);
            OA_CHECK(tap(s, 562, 201) == Action::none);
            OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
            OA_CHECK(live->info.flags_hi == c.info_upper);
        }
    }
}

// Reference cases, generated: set sskvkrqyjp, 4 cases. Do not edit by hand.
enum CheatChoiceBuffer : int8_t {
    cheat_choice_rules,
    cheat_choice_event,
    cheat_choice_room,
    cheat_choice_holder,
    cheat_choice_game,
    cheat_choice_settings,
    cheat_choice_control,
    cheat_choice_info,
    cheat_choice_cheats,
    cheat_choice_table,
    cheat_choice_mission
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheatChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheatChoiceCase {
    const char* name{};
    CheatChoiceRef self{};
    CheatChoiceRef menu{};
    CheatChoiceRef click{};
    uint8_t rules_visitor{};
    int32_t settings_limit{};
    int32_t settings_monarch{};
    uint8_t settings_los{};
    uint8_t settings_random{};
    uint8_t settings_mapping{};
    uint8_t settings_power{};
    uint8_t settings_disabled{};
    uint8_t settings_slow{};
    uint8_t settings_crusades{};
    int32_t control_state{};
    uint8_t info_upper{};
    uint32_t mission_script{};
    uint32_t mission_kind{};
    CheatChoiceRef preferences{};
    uint32_t locked{};
    CheatChoiceRef owner{};
    bool locked_written{};
    uint32_t locked_after{};
    /// Index into cheat_choice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cheat_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheatChoiceCase cheat_choice_cases[] = {
    {"active",
     {cheat_choice_rules, 0},
     {cheat_choice_room, 0},
     {cheat_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     3u,
     {cheat_choice_holder, 0},
     0u,
     {cheat_choice_game, 0},
     false,
     0,
     0,
     1,
     0,
     1},
    {"off",
     {cheat_choice_rules, 0},
     {cheat_choice_room, 0},
     {cheat_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     1u,
     1u,
     0u,
     0u,
     3,
     3u,
     0u,
     3u,
     {cheat_choice_holder, 0},
     0u,
     {cheat_choice_game, 0},
     false,
     0,
     1,
     1,
     1,
     1},
    {"campaign",
     {cheat_choice_rules, 0},
     {cheat_choice_room, 0},
     {cheat_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     1u,
     {cheat_choice_holder, 0},
     0u,
     {cheat_choice_game, 0},
     false,
     0,
     2,
     1,
     2,
     1},
    {"absent",
     {cheat_choice_rules, 0},
     {cheat_choice_room, 0},
     {cheat_choice_event, 0},
     0u,
     150,
     1,
     1u,
     1u,
     1u,
     0u,
     1u,
     0u,
     0u,
     4,
     3u,
     0u,
     0u,
     {cheat_choice_holder, 0},
     0u,
     {cheat_choice_game, 0},
     false,
     0,
     3,
     1,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheatChoiceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheatChoiceChange cheat_choice_changes[] = {
    {cheat_choice_settings, 24, 0x01},
    {cheat_choice_settings, 24, 0x00},
    {cheat_choice_settings, 24, 0x01},
    {cheat_choice_settings, 24, 0x01},
};

enum CheatChoiceCalled : uint8_t {
    cheat_choice_calls_online,
    cheat_choice_calls_clear,
    cheat_choice_calls_refresh,
    cheat_choice_calls_slider,
    cheat_choice_calls_mark,
    cheat_choice_calls_enable
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheatChoiceCall {
    CheatChoiceCalled called{};
    uint8_t argument_count{};
    CheatChoiceRef arguments[3]{};
    CheatChoiceRef result{};
};

inline constexpr CheatChoiceCall cheat_choice_calls[] = {
    {cheat_choice_calls_enable, 3, {{cheat_choice_cheats, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {cheat_choice_calls_clear, 1, {{cheat_choice_cheats, 0}}, {-1, 0}},
    {cheat_choice_calls_clear, 1, {{cheat_choice_cheats, 0}}, {-1, 0}},
    {cheat_choice_calls_clear, 1, {{cheat_choice_cheats, 0}}, {-1, 0}},
};
// End of reference cases sskvkrqyjp.

/// Changing the switch stores the choice even when the mission disallows it.
void cheat_choices(oa::AssetStore& store) {
    for (const auto& item : cheat_choice_cases) {
        auto live = std::make_unique<Visit>();
        live->connect();
        live->info.flags_hi = item.info_upper;
        sim::core::units::MissionHeader mission{static_cast<int32_t>(item.mission_kind)};
        live->game->mission = item.mission_kind ? 1 : 0;
        live->world.mission = &mission;
        auto session = settings();
        session.match = &live->match;
        KingdomsMatchSettings rules{};
        rules.allow_cheating = item.settings_power;
        rules.unit_modulus = item.settings_limit;
        live->world.settings = &rules;

        struct Services {
            KingdomsMatchSettings& rules;
            std::vector<CheatChoiceCalled> calls{};
            int32_t first{-1}, second{-1};
            uint8_t value{};
        } services{rules};

        session.context = &services;
        session.apply_cheats = [](void* p, int32_t first, int32_t second) {
            auto& o = *static_cast<Services*>(p);
            o.value = o.rules.allow_cheating;
            o.calls.push_back(cheat_choice_calls_enable);
            o.first = first;
            o.second = second;
        };
        session.clear_cheats = [](void* p) {
            auto& o = *static_cast<Services*>(p);
            o.value = o.rules.allow_cheating;
            o.calls.push_back(cheat_choice_calls_clear);
        };
        Screens screen(store, session);
        OA_CHECK(screen.open("battlemenumulti"));
        const auto& mark = screen.controls()[index_of(screen, "CheatCodes")];
        OA_CHECK(mark.state != item.control_state);
        auto expected = rules;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (const auto& change :
             std::span(cheat_choice_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == cheat_choice_settings);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        OA_CHECK(tap(screen, 562, 179) == Action::none);
        OA_CHECK(std::memcmp(&rules, &expected, sizeof rules) == 0);
        OA_CHECK(services.value == expected.allow_cheating);
        OA_CHECK(services.calls.size() == item.call_count);
        const auto& call = cheat_choice_calls[item.first_call];
        OA_CHECK(services.calls.at(0) == call.called);
        const bool enabled = call.called == cheat_choice_calls_enable;
        OA_CHECK(mark.state == (enabled ? 4 : 3));
        if (enabled) {
            OA_CHECK(services.first == call.arguments[1].offset);
            OA_CHECK(services.second == call.arguments[2].offset);
        }
    }
}

/// F2 reads the same settings the host chooses before starting.
void room_settings(oa::AssetStore& store) {
    auto live = std::make_unique<Visit>();
    live->connect();
    auto session = settings();
    session.match = &live->match;
    KingdomsMatchSettings rules{};
    rules.unit_modulus = 150;
    rules.disable_map_script = 1;
    live->world.settings = &rules;
    live->info.flags_hi = 3;
    Screens s(store, session);
    OA_CHECK(tap(s, 488, 418) == Action::none);
    OA_CHECK(s.key(13) == Action::host);
    const auto check_info = [&](std::string_view sight, std::string_view units) {
        OA_CHECK(s.key(0x4000003b) == Action::none);
        OA_CHECK(tap(s, 175, 130) == Action::none);
        OA_CHECK(s.current() == "gameinformation");
        const auto& page = s.panels().back();
        const auto list = std::ranges::find_if(page.children, [](const auto& w) {
            return w.name.text == "SettingsListbox";
        });
        OA_CHECK(list != page.children.end());
        if (list != page.children.end()) {
            OA_CHECK(list->children.size() == 12);
            OA_CHECK(displays(list->children.at(1), sight));
            OA_CHECK(displays(list->children.at(11), units));
        }
        OA_CHECK(s.key(27) == Action::dismiss);
        OA_CHECK(s.key(27) == Action::dismiss);
        OA_CHECK(s.current() == "battlemenumulti");
    };
    OA_CHECK(tap(s, 562, 92) == Action::none);
    OA_CHECK(rules.los_on == 1);
    check_info("On", "150");
    OA_CHECK(tap(s, 562, 92) == Action::none);
    OA_CHECK(rules.los_on == 0);
    const auto track = index_of(s, "MaxUnits");
    const auto& bar = s.controls()[track];
    const auto& thumb = s.controls()[track + 2];
    OA_CHECK(bar.maximum == 480 && bar.value == 130 && thumb.x == 479);
    OA_CHECK(tap(s, 537, 224) == Action::none);
    OA_CHECK(bar.value == 131 && thumb.x == 480 && rules.unit_modulus == 151);
    OA_CHECK(displays(s.controls()[index_of(s, "NumberOfUnits")], "151"));
    check_info("Off", "151");
    OA_CHECK(tap(s, 458, 224) == Action::none);
    OA_CHECK(rules.unit_modulus == 150);
    for (int key : {0x40000052, 0x4000004f}) {
        OA_CHECK(s.key(key) == Action::none);
        OA_CHECK(rules.unit_modulus == 151);
        OA_CHECK(s.key(key == 0x40000052 ? 0x40000051 : 0x40000050) == Action::none);
        OA_CHECK(rules.unit_modulus == 150);
    }
    OA_CHECK(tap(s, 562, 201) == Action::none);
    OA_CHECK(rules.crusades_balance == 1 && live->info.flags_hi == 19);
    OA_CHECK(tap(s, 562, 201) == Action::none);
    OA_CHECK(rules.crusades_balance == 0 && live->info.flags_hi == 3);
    OA_CHECK(tap(s, 562, 69) == Action::none);
    OA_CHECK(rules.disable_map_script == 1);
    OA_CHECK(s.controls()[index_of(s, "MapScript")].state == 3);

    session.map_script_available = true;
    rules.unit_modulus = 500;
    Screens scripted(store, session);
    OA_CHECK(scripted.open("battlemenumulti"));
    OA_CHECK(tap(scripted, 562, 69) == Action::none);
    OA_CHECK(rules.disable_map_script == 0);
    for (auto name : {"MonarchDeath", "Mapping", "LineOfSight", "StartLocations"}) {
        OA_CHECK(scripted.controls()[index_of(scripted, name)].state == 0);
        OA_CHECK(click(scripted, name) == Action::none);
    }
    OA_CHECK(rules.monarch_death == 0 && rules.mapping_on == 0 && rules.los_on == 0);
    OA_CHECK(rules.random_start_locations == 0);
    OA_CHECK(tap(scripted, 562, 69) == Action::none);
    OA_CHECK(rules.disable_map_script == 1);
    OA_CHECK(scripted.controls()[index_of(scripted, "MonarchDeath")].state == 4);
    OA_CHECK(scripted.controls()[index_of(scripted, "LineOfSight")].state == 3);
    OA_CHECK(tap(scripted, 562, 224) == Action::none);
    OA_CHECK(rules.option_high == 1 && rules.unit_modulus == 500);

    // A slider held while its room closes is let go with it.
    Screens leaving(store, session);
    OA_CHECK(leaving.open("battlemenumulti"));
    OA_CHECK(leaving.pointer(458, 224, true) == Action::none && leaving.update());
    static_cast<void>(leaving.key(27));
    OA_CHECK(leaving.current() == "selectgame" && !leaving.update());
    rules.unit_modulus = 500;

    OA_CHECK(scripted.controls()[index_of(scripted, "MaxUnits")].maximum == 780);
    OA_CHECK(tap(scripted, 537, 224) == Action::none);
    OA_CHECK(rules.unit_modulus == 500);
    OA_CHECK(scripted.controls()[index_of(scripted, "MaxUnits")].value == 480);
    OA_CHECK(tap(scripted, 562, 224) == Action::none);
    OA_CHECK(rules.option_high == 0 && rules.unit_modulus == 200);
    OA_CHECK(displays(scripted.controls()[index_of(scripted, "NumberOfUnits")], "200"));
    for (auto [input, expected] :
         {std::pair{0, 150},
          {1, 20},
          {19, 20},
          {20, 20},
          {149, 149},
          {150, 150},
          {499, 499},
          {500, 500},
          {501, 500}}) {
        rules.unit_modulus = input;
        OA_CHECK(scripted.open("battlemenumulti"));
        OA_CHECK(rules.unit_modulus == expected);
        OA_CHECK(displays(
            scripted.controls()[index_of(scripted, "NumberOfUnits")], std::to_string(expected)
        ));
    }
}

/// The room offers what Settings allows, whether or not Slow Game is on, and holds the
/// match's limit to it.
void room_unit_ceiling(oa::AssetStore& store) {
    auto live = std::make_unique<Visit>();
    live->connect();
    auto session = settings();
    session.match = &live->match;
    KingdomsMatchSettings rules{};
    live->world.settings = &rules;
    for (const int32_t ceiling : {200, 500, 800, 1500})
        for (const int32_t slow : {0, 1}) {
            session.unit_ceiling = ceiling;
            rules.option_high = static_cast<uint8_t>(slow);
            rules.unit_modulus = 1500;
            Screens s(store, session);
            OA_CHECK(s.open("battlemenumulti"));
            const auto& bar = s.controls()[index_of(s, "MaxUnits")];
            OA_CHECK(rules.unit_modulus == ceiling);
            OA_CHECK(bar.maximum == ceiling - 20 && bar.value == ceiling - 20);
            OA_CHECK(displays(s.controls()[index_of(s, "NumberOfUnits")], std::to_string(ceiling)));
            // The arrow at the far end moves no further, and the other one moves back.
            OA_CHECK(tap(s, 537, 224) == Action::none);
            OA_CHECK(rules.unit_modulus == ceiling);
            OA_CHECK(tap(s, 458, 224) == Action::none);
            OA_CHECK(rules.unit_modulus == ceiling - 1 && bar.value == ceiling - 21);
        }
}

void battle_controls(oa::AssetStore& store) {
    auto live = std::make_unique<Visit>();
    live->connect();
    auto session = settings();
    session.match = &live->match;
    session.control = &live->panel;
    // A preview can show the watching choice without a live boot queue.
    {
        Screens preview(store, session);
        OA_CHECK(preview.open("multiplayercontrol"));
        OA_CHECK(click(preview, "Cancel") == Action::dismiss);
        OA_CHECK(live->panel.dialog.help.window.close == 0);
    }
    session.actions = &live->hooks;
    session.queue = &live->queue;
    session.map_name = "Cay";
    session.settings.unit_modulus = 350;
    live->info.flags = 1;
    for (int i = 0; i < 4; ++i) {
        live->info.host = i != 0;
        live->players[0].host = i == 0;
        session.restrict_control = i == 1;
        session.briefing_text = i == 3 ? "Escort the monarch" : "";
        Screens s(store, session);
        OA_CHECK(s.open("battlemenumulti"));
        OA_CHECK(displays(s.controls()[index_of(s, "MapName")], "Cay"));
        OA_CHECK(displays(s.controls()[index_of(s, "NumberOfUnits")], "350"));
        for (auto key : {"Message", "ChatPlayerName"})
            OA_CHECK(displays(s.controls()[index_of(s, key)], ""));
        OA_CHECK(s.key(0x4000003b) == Action::none);
        OA_CHECK(s.current() == "f2menumultiplayer");
        OA_CHECK(s.controls()[index_of(s, "Control")].state == (i < 2 ? 0 : 2));
        OA_CHECK(tap(s, 430, 134) == Action::none);
        if (i < 2) {
            OA_CHECK(s.current() == "f2menumultiplayer");
            continue;
        }
        OA_CHECK(s.current() == "multiplayercontrol");
        const auto& row = s.controls()[index_of(s, "PlayerName")];
        OA_CHECK(displays(row, "Bea") && !row.font.name.text.empty());
        const auto& box = s.controls()[index_of(s, "BootPlayer")];
        OA_CHECK(box.state == 3 && row.y < box.y + box.height && box.y < row.y + row.height);
        OA_CHECK(s.controls()[index_of(s, "Watching")].state == 4);
        OA_CHECK(tap(s, 288, 306) == Action::dismiss);
        OA_CHECK(live->panel.dialog.help.window.close == 1 && live->info.flags == 1);
        OA_CHECK(s.current() == "f2menumultiplayer");
        OA_CHECK(tap(s, 175, 130) == Action::none);
        OA_CHECK(s.current() == "gameinformation");
        OA_CHECK(s.controls()[index_of(s, "Briefing")].state == (i == 3 ? 1 : 0));
        OA_CHECK((live->game->pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0);
        const auto& page = s.panels().back();
        OA_CHECK(page.x == 138 && page.y == 172);
        if (i == 3) {
            const auto line = std::ranges::find_if(page.children, [](const auto& w) {
                return w.name.text == "Briefing";
            });
            OA_CHECK(line != page.children.end());
            if (line != page.children.end()) {
                OA_CHECK(line->item_count == 1 && line->children.size() == 1);
                OA_CHECK(displays(*line, "Escort the monarch"));
                if (!line->children.empty()) {
                    const auto& item = line->children.front();
                    OA_CHECK(item.texts.at(item.state).alignment == 1);
                }
            }
            OA_CHECK(tap(s, 324, 108) == Action::settings);
        }
        OA_CHECK(displays(s.panels().back(), "Cay") && displays(s.panels().back(), "350"));
        // The reusable templates are not additional rows on the page.
        const auto panels = s.panels();
        const auto& children = panels.back().children;
        for (auto key : {"SettingTemplate", "Setting", "Attribute", "BriefingText"})
            OA_CHECK(std::ranges::none_of(children, [&](const auto& w) {
                return w.name.text == key;
            }));
        const auto rows = std::ranges::find_if(children, [](const auto& w) {
            return w.name.text == "SettingsListbox";
        });
        OA_CHECK(rows != children.end());
        if (rows != children.end()) {
            OA_CHECK(
                rows->item_count > 0 &&
                rows->children.size() == 2 * static_cast<std::size_t>(rows->item_count)
            );
            OA_CHECK(rows->first_row == 0 && rows->last_row == rows->item_count - 1);
        }
        OA_CHECK(s.controls()[index_of(s, "GameSettings")].state == 1);
        OA_CHECK(s.controls()[index_of(s, "Briefing")].state == 0);
        OA_CHECK(tap(s, 464, 350) == Action::dismiss);
        OA_CHECK((live->game->pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0);
        OA_CHECK(s.current() == "f2menumultiplayer" && s.panels().size() == 2);
        // Leaving the application with the dialog open releases its pause.
        OA_CHECK(tap(s, 175, 130) == Action::none);
        OA_CHECK((live->game->pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0);
    }
    OA_CHECK((live->game->pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0);
}

void hosting(oa::AssetStore& store) {
    auto named = settings();
    named.command.player_set = true;
    std::memcpy(named.command.player, "Ada", 4);
    Screens bound(store, named);
    OA_CHECK(bound.controls()[index_of(bound, "Name")].edit_text.text == "Ada");

    // The longest name a launch gives stands whole in the boxes of both forms.
    auto longest = settings();
    longest.command.player_set = true;
    std::memcpy(longest.command.player, "Sixteen--letters", 17);
    Screens whole(store, longest);
    OA_CHECK(whole.controls()[index_of(whole, "Name")].edit_text.text == "Sixteen--letters");
    OA_CHECK(click(whole, "HostGame") == Action::none);
    OA_CHECK(whole.controls()[index_of(whole, "PlayerName")].edit_text.text == "Sixteen--letters");

    auto mixed = settings();
    mixed.command.game_set = true;
    std::memcpy(mixed.command.game, "Isle", 5);
    mixed.saved_player = "Saved";
    mixed.saved_game = "Other";
    mixed.saved_password = "secret";
    Screens filled(store, mixed);
    OA_CHECK(click(filled, "HostGame") == Action::none);
    const auto filled_field = [&](std::string_view name) {
        return filled.controls()[index_of(filled, name)].edit_text.text;
    };
    OA_CHECK(filled_field("PlayerName") == "Saved");
    OA_CHECK(filled_field("GameName") == "Isle");
    OA_CHECK(filled_field("GamePassword") == "secret");

    // Three adjacent launch strings fill separate fields and survive editing just the last.
    auto launch = settings();
    launch.launch = {1, "Ari", "Island", "Drizzle"};
    Screens supplied(store, launch);
    OA_CHECK(click(supplied, "HostGame") == Action::none);
    const auto field = [&](std::string_view name) {
        return supplied.controls()[index_of(supplied, name)].edit_text.text;
    };
    OA_CHECK(field("PlayerName") == "Ari");
    OA_CHECK(field("GameName") == "Island");
    OA_CHECK(field("GamePassword") == "Drizzle");
    OA_CHECK(click(supplied, "GamePassword") == Action::none);
    OA_CHECK(supplied.key(8) == Action::none);
    OA_CHECK(supplied.key(13) == Action::host);
    OA_CHECK(supplied.hosted().player == "Ari" && supplied.hosted().title == "Island");
    OA_CHECK(supplied.hosted().password == "Drizzl");

    Screens s(store);
    OA_CHECK(tap(s, 488, 418) == Action::none);
    OA_CHECK(s.current() == "hostgame");
    // One entry has the caret from the moment the box opens: the one the installed box
    // marks as active, which is where the keys go.
    const auto caret_of = [&](std::string_view name) {
        return s.caret_in(s.controls()[index_of(s, name)]);
    };
    for (const auto& control : s.controls())
        OA_CHECK(s.caret_in(control).has_value() == (control.active != 0));
    OA_CHECK(caret_of("GameName") == 0u);
    OA_CHECK(!caret_of("PlayerName") && !caret_of("GamePassword"));
    OA_CHECK(s.key(13) == Action::none);
    read_notice(s, "YOU_MUST_ENTER_A_NAME");
    type(s, "Alex");
    OA_CHECK(caret_of("PlayerName") == 4u && !caret_of("GameName"));
    OA_CHECK(s.key(13) == Action::none);
    read_notice(s, "YOU_MUST_ENTER_A_GAME_NAME");
    type(s, "Rainy");
    OA_CHECK(s.key(8) == Action::none);
    // Tab goes Player Name, Game Name, Password, and round again.
    OA_CHECK(s.key(9) == Action::none && caret_of("GamePassword") == 0u);
    OA_CHECK(s.key(9) == Action::none);
    OA_CHECK(caret_of("PlayerName") == 4u && !caret_of("GameName"));
    OA_CHECK(s.key(9) == Action::none);
    OA_CHECK(caret_of("GameName") == 4u && !caret_of("GamePassword"));
    OA_CHECK(s.key(9) == Action::none);
    type(s, "May");
    OA_CHECK(s.key(13) == Action::host);
    OA_CHECK(s.hosted().player == "Alex");
    OA_CHECK(s.hosted().title == "Rain");
    OA_CHECK(s.hosted().password == "May");
    OA_CHECK(!s.hosted().allow_creon);
    OA_CHECK(s.current() == "battlemenumulti");
}

/// A box's help line has words over the box's controls alone. Bare ground in the box, the list
/// beside it and a point on neither clear them, as a hand's moves do in the original game.
void help_beside_a_box(oa::AssetStore& store) {
    Screens s(store);
    OA_CHECK(s.open("hostgame"));
    const auto help = [&](int x, int y) {
        s.hover(x, y);
        return s.controls()[index_of(s, "HelpText")].texts.at(1).text.text;
    };
    const auto& box = s.panels().back();
    OA_CHECK(help(320, 290) == "Password");
    OA_CHECK(help(75, 432).empty());
    OA_CHECK(help(320, 290) == "Password");
    OA_CHECK(help(box.x + 1, box.y + 1).empty());
    OA_CHECK(help(320, 290) == "Password");
    OA_CHECK(help(-1, 460).empty());
}

/// The list of games says again what it said before a search, wherever the pointer went during
/// it, and follows the pointer from its next move. After a form it says what is under a pointer
/// that has left the form, and nothing under one that is still on it.
void help_after_a_box(oa::AssetStore& store) {
    Screens s(store, settings());
    const auto help = [&] { return s.controls()[index_of(s, "HelpText")].texts.at(1).text.text; };
    const auto& update = s.controls()[index_of(s, "Update")];
    s.hover(update.x + update.width / 2, update.y + update.height / 2);
    OA_CHECK(help() == "Update List");
    OA_CHECK(click(s, "Update") == Action::search && s.current() == "searchmessage");
    s.hover(310, 150);
    s.discovered({});
    OA_CHECK(s.current() == "selectgame" && help() == "Update List");
    s.hover(312, 150);
    OA_CHECK(help().empty());
    for (const char* form : {"hostgame", "entertcpipaddress"}) {
        OA_CHECK(s.open(form));
        const auto& box = s.panels().back();
        s.hover(box.x + 1, box.y + 1);
        OA_CHECK(s.key(27) == Action::none && help().empty());
        OA_CHECK(s.open(form));
        s.hover(75, 432);
        OA_CHECK(s.key(27) == Action::none && s.current() == "selectgame");
        OA_CHECK(help() == "Previous Screen");
        s.hover(312, 150);
    }
}

/// The Recordings button draws its film, says what it is for, clicks, and asks
/// the session for the recordings. The connection screen stays under them.
void recordings(oa::AssetStore& store) {
    auto session = settings();
    int opened = 0;
    session.context = &opened;
    session.open_recordings = [](void* context) { ++*static_cast<int*>(context); };
    Screens s(store, session);
    OA_CHECK(!s.controls().empty());
    present::surface::Frame normal(640, 480), over(640, 480), pressed(640, 480);
    s.draw(normal);
    s.hover(513, 33);
    OA_CHECK(s.controls()[index_of(s, "HelpText")].texts.at(1).text.text.empty());
    s.hover(514, 32);
    OA_CHECK(s.controls()[index_of(s, "HelpText")].texts.at(1).text.text.empty());
    s.hover(514, 33);
    s.draw(over);
    OA_CHECK(s.controls()[index_of(s, "HelpText")].texts.at(1).text.text == "Watch a Recording");
    const auto& badge = s.controls()[index_of(s, "Recordings")];
    OA_CHECK(badge.state_count == 3 && badge.sounds.at(1).name.text == "menubutton.wav");
    OA_CHECK(s.pointer(514, 33, true) == Action::none);
    s.draw(pressed);
    // The eye on the scroll has matching left and right tips.
    for (const auto* icon : {&normal, &over, &pressed}) {
        const auto* row = icon->pixels() + 60 * icon->stride();
        OA_CHECK(row[532] == row[552]);
        OA_CHECK(row[552] != row[553]);
    }
    // Both ends of the scroll use the button's current gold.
    for (int y : {47, 71}) {
        OA_CHECK(normal.pixels()[y * 640 + 535] == 0xeaa8);
        OA_CHECK(over.pixels()[y * 640 + 535] == 0xff6e);
        OA_CHECK(pressed.pixels()[y * 640 + 535] == 0xc9c5);
    }
    OA_CHECK(s.pointer(571, 33, false) == Action::none);
    OA_CHECK(s.current() == "selectgame");
    OA_CHECK(opened == 0);
    OA_CHECK(tap(s, 570, 86) == Action::none);
    OA_CHECK(opened == 1);
    OA_CHECK(s.current() == "selectgame" && s.notice().empty());
    OA_CHECK(tap(s, 514, 33) == Action::none);
    OA_CHECK(opened == 2);

    // Without a session that opens them the button does nothing.
    Screens alone(store, settings());
    OA_CHECK(tap(alone, 570, 86) == Action::none);
    OA_CHECK(alone.current() == "selectgame" && opened == 2);
}

/// The front box controls dimming, and the Recordings button stays under all boxes.
void boxes_over_the_connection_screen(oa::AssetStore& store) {
    Screens s(store);
    const auto button = [&] {
        present::surface::Frame frame(640, 480);
        s.draw(frame);
        return std::vector(frame.pixels(), frame.pixels() + frame.pixel_count());
    };
    OA_CHECK(s.front_box() == nullptr);
    const auto shown = button();
    OA_CHECK(std::ranges::any_of(shown, [](uint16_t pixel) { return pixel != 0; }));
    for (const char* box :
         {"hostgame", "entertcpipaddress", "entergamepassword", "searchmessage"}) {
        OA_CHECK(s.open(box));
        OA_CHECK(s.front_box() == &s.panels().back() && s.panels().size() == 2);
        OA_CHECK(button() == shown);
    }
    // A message over the box for hosting a game is in front of both.
    OA_CHECK(s.open("hostgame") && s.key(13) == Action::none);
    OA_CHECK(s.current() == "ok" && s.panels().size() == 3);
    OA_CHECK(s.front_box() == &s.panels().back());
    OA_CHECK(button() == shown);
    OA_CHECK(s.key(13) == Action::none && s.key(27) == Action::none);
    OA_CHECK(s.current() == "selectgame" && s.front_box() == nullptr);

    NamedDialogue dialogue;
    auto session = settings();
    session.context = &dialogue;
    session.war_room_dialogue = [](void* context) -> mp::WarRoomDialogue* {
        return static_cast<NamedDialogue*>(context);
    };
    session.resolve_host = [](const char*, uint8_t[4]) { return false; };
    Screens war_room(store, session);
    OA_CHECK(click(war_room, "Boneyards") == Action::online);
    dialogue.name = "byeditregistrationdialogue";
    OA_CHECK(war_room.update() && war_room.current() == dialogue.name);
    OA_CHECK(war_room.front_box() == &war_room.panels().back());
    dialogue.notice = {"The gates are shut.", false};
    OA_CHECK(war_room.update() && war_room.current() == "ok");
    OA_CHECK(war_room.front_box() == &war_room.panels().back());
    // A dialogue's own picture is behind its panel, not behind the message over it, and the
    // message brings a hidden pointer back.
    OA_CHECK(!war_room.backdrop(war_room.panels()[war_room.panels().size() - 2]));
    dialogue.behind = {"BYFakeMetaMapBG.GAF", "BYFakeMetaMapBG", 0};
    dialogue.hides = true;
    OA_CHECK(!war_room.backdrop(war_room.panels().back()) && !war_room.pointer_hidden());
    OA_CHECK(war_room.backdrop(war_room.panels()[war_room.panels().size() - 2]).has_value());
    OA_CHECK(war_room.key(13) == Action::none && war_room.pointer_hidden());
    const auto behind = war_room.backdrop(war_room.panels().back());
    OA_CHECK(behind && behind->frames.at(0).gaf.text == dialogue.behind.file);
    OA_CHECK(!war_room.backdrop(war_room.panels().front()));
    dialogue.behind = {};
    dialogue.hides = false;

    // Only the refusal leaves the console bright. A later lookup fails on the same screens.
    dialogue.name = "bywarconsole";
    dialogue.notice = {.text = "Battle refused.", .keep_bright = true};
    OA_CHECK(war_room.update() && war_room.current() == "ok");
    OA_CHECK(war_room.front_box() == nullptr);
    OA_CHECK(war_room.key(13) == Action::none && war_room.current() == dialogue.name);
    dialogue.leaving = true;
    OA_CHECK(war_room.update() && war_room.current() == "selectgame");
    OA_CHECK(tap(war_room, 128, 420) == Action::none);
    type(war_room, "missing.invalid");
    OA_CHECK(war_room.key(13) == Action::none && war_room.current() == "entertcpipaddress");
    const auto end = std::chrono::steady_clock::now() + 5s;
    while (war_room.current() == "entertcpipaddress" && std::chrono::steady_clock::now() < end) {
        static_cast<void>(war_room.update());
        std::this_thread::sleep_for(1ms);
    }
    OA_CHECK(war_room.current() == "ok");
    OA_CHECK(war_room.front_box() == &war_room.panels().back());
    read_notice(war_room, "TCPIP_ADDRESS_MALFORMED");
}

/// The hint goes at the first press or key, which then does its own work.
/// Escape only closes it.
void connection_hint(oa::AssetStore& store) {
    const mp::Hint words{"Prove it.", 454, 57, 175};
    Screens s(store, settings());
    OA_CHECK(s.hint() == nullptr);
    const auto name = [&] { return s.controls()[index_of(s, "Name")].edit_text.text; };
    const auto before = name();
    s.show_hint(words);
    OA_CHECK(s.hint() != nullptr && s.hint()->text == words.text && s.hint()->x == words.x);
    s.hover(300, 200);
    OA_CHECK(s.hint() != nullptr);
    OA_CHECK(s.key('x') == Action::none);
    OA_CHECK(s.hint() == nullptr && name() == before + "x");

    s.show_hint(words);
    OA_CHECK(s.key(27) == Action::none);
    OA_CHECK(s.hint() == nullptr && s.current() == "selectgame");
    OA_CHECK(s.key(27) == Action::main_menu);

    s.show_hint(words);
    OA_CHECK(tap(s, 488, 418) == Action::none);
    OA_CHECK(s.hint() == nullptr && s.current() == "hostgame");
}

/// Plays a sequence of input frames through the same driver as a headless game.
struct Journey {
    std::vector<std::string> frames;
    std::string address, recorded, sent, incoming;
    std::vector<std::string> pages;
    std::vector<std::string> sounds;
    std::vector<front::messages::ListedGame> games;
    mp::HostedGame hosted;
    mp::Overlay pending{};
    std::array<mp::Score, 2> scores{{{"Ari", 12, 5, 39}, {"Bea", 8, 4, 22}}};
    int shown{};
    bool online{true};
    int connections{}, searches{}, plays{}, sends{}, recordings_opened{};

    static Journey& self(void* p) { return *static_cast<Journey*>(p); }

    void tap(int x, int y) {
        frames.push_back(
            R"({"kind":"button_down","x":)" + std::to_string(x) + R"(,"y":)" + std::to_string(y) +
            R"(},{"kind":"button_up"})"
        );
    }

    void key(int code) {
        frames.push_back(
            R"({"kind":"key_down","scancode":4,"keycode":)" + std::to_string(code) +
            R"(},{"kind":"key_up","scancode":4,"keycode":)" + std::to_string(code) + "}"
        );
    }

    void type(std::string_view line) {
        std::string events;
        for (char c : line) {
            key(c);
            if (!events.empty())
                events += ",";
            events += frames.back();
            frames.pop_back();
        }
        frames.push_back(events);
    }

    void wait() { frames.emplace_back(); }

    std::string
    run(mp::Session session,
        const std::filesystem::path& path,
        const std::filesystem::path& snapshot = {}) {
        session.context = this;
        session.connect = [](void* p, int32_t mode) {
            OA_CHECK(mode == 0);
            ++self(p).connections;
        };
        session.connected = [](void* p) { return self(p).online; };
        session.host = [](void* p, const mp::HostedGame& room) { self(p).hosted = room; };
        session.play = [](void* p, std::string_view title) {
            ++self(p).plays;
            self(p).recorded = title;
            self(p).pending = mp::Overlay::leaderboard;
        };
        session.page = [](void* p, std::string_view command) {
            self(p).pages.emplace_back(command);
        };
        session.receive_chat = [](void* p, uint32_t& seat, std::string& line) {
            seat = 10;
            line = std::exchange(self(p).incoming, {});
            return !line.empty();
        };
        session.chat = [](void* p, std::string_view line) {
            ++self(p).sends;
            self(p).sent += line;
        };
        session.open_recordings = [](void* p) { ++self(p).recordings_opened; };
        session.sound = [](void* p, std::string_view sound) { self(p).sounds.emplace_back(sound); };
        session.discover =
            [](void* p, std::string_view target) -> std::span<const front::messages::ListedGame> {
            ++self(p).searches;
            self(p).address = target;
            return self(p).games;
        };
        session.poll = [](void* p, uint32_t& id) {
            auto& j = self(p);
            id = 75;
            return std::exchange(j.pending, mp::Overlay::none);
        };
        session.scores = [](void* p) -> std::span<const mp::Score> {
            auto& j = self(p);
            ++j.shown;
            j.pending = mp::Overlay::reject;
            return j.scores;
        };
        return start(&session, path, snapshot);
    }

    std::string start(
        mp::Session* services,
        const std::filesystem::path& path,
        const std::filesystem::path& snapshot = {}
    ) const {
        app::Launch launch;
        launch.headless = true;
        launch.mute = true;
        launch.skip_intro = true;
        launch.multiplayer = services;
        launch.mod_id = "isles";
        launch.user_folder = path;
        launch.folder = oa::test::require_kingdoms_game_directory("multiplayer journey");
        launch.snapshot = snapshot;
        launch.input_events = path / "events.json";
        launch.frame_limit = frames.size();
        std::ofstream script(launch.input_events);
        script << R"({"steps":[)";
        bool comma = false;
        for (std::size_t i = 0; i < frames.size(); ++i) {
            if (frames[i].empty())
                continue;
            if (comma)
                script << ',';
            script << R"({"frame":)" << i + 1 << R"(,"events":[)" << frames[i] << "]}";
            comma = true;
        }
        script << "]}";
        script.close();
        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        const int status = app::run(launch);
        std::cout.rdbuf(previous);
        OA_CHECK(status == 0);
        return report.str();
    }
};

void route(std::string_view output, std::initializer_list<std::string_view> screens) {
    for (auto screen : screens) {
        const auto pos = output.find(screen);
        if (pos == std::string_view::npos) {
            std::cerr << "Missing " << screen << " after " << output.substr(0, 700) << '\n';
            OA_CHECK(false);
            return;
        }
        output.remove_prefix(pos + screen.size());
    }
}

/// A scroll button changes the visible rows. A page key also selects a game.
void game_list(oa::AssetStore& store) {
    constexpr int home = 0x4000004a, page_up = 0x4000004b, end = 0x4000004d, page_down = 0x4000004e;
    Journey visitor;
    visitor.games.resize(24);
    for (int i = 1; i <= 24; ++i) {
        auto& room = visitor.games[i - 1];
        room.description.version = 17;
        room.description.stored_mark = 21;
        room.instance = {{static_cast<uint32_t>(i), 0xfedcba98u, 0x76543210u, 0x89abcdefu}};
        std::snprintf(room.game, sizeof(room.game), "Room%d", i);
        std::snprintf(room.host, sizeof(room.host), "Host%d", i);
        std::snprintf(room.map, sizeof(room.map), "Map%d", i);
    }
    auto session = settings();
    session.join = [](void*, const front::messages::ListedGame& room, const char* player) {
        OA_CHECK(player == "Ari"sv);
        OA_CHECK(room.game == "Room12"sv);
        OA_CHECK(room.instance.words[0] == 12);
        OA_CHECK(room.instance.words[1] == 0xfedcba98u);
        OA_CHECK(room.instance.words[2] == 0x76543210u);
        OA_CHECK(room.instance.words[3] == 0x89abcdefu);
        return room.instance.words[0] == 12;
    };
    Screens s(store, session);
    for (auto key : {"GameName", "HostName"})
        OA_CHECK(displays(s.controls()[index_of(s, key)], ""));
    s.discovered(std::span(visitor.games).first(1));
    OA_CHECK(s.controls()[index_of(s, "sbutton")].y == 324);
    OA_CHECK(s.controls()[index_of(s, "slider")].state == 0);
    s.discovered(visitor.games);
    const auto& box = s.controls()[index_of(s, "GameList")];
    const auto& slider = s.controls()[index_of(s, "slider")];
    const auto& thumb = s.controls()[index_of(s, "sbutton")];
    const auto check = [&](int first, int selected) {
        OA_CHECK(box.item_count == 24 && box.children.size() == 48);
        OA_CHECK(box.first_row == first - 1 && box.last_row == first + 9);
        OA_CHECK(box.selection == selected - 1);
        OA_CHECK(slider.maximum == 13 && slider.value == 14 - first && slider.step == 1);
        OA_CHECK(slider.state == 2);
        int visible = 0;
        for (const auto& cell : box.children) {
            if (cell.y < box.y || cell.y + cell.height > box.y + box.height)
                continue;
            OA_CHECK(cell.y == 126 + 22 * (visible / 2));
            const auto name =
                (visible % 2 == 0 ? "Room" : "Host") + std::to_string(first + visible / 2);
            OA_CHECK(cell.texts.at(cell.state).text.text == name);
            ++visible;
        }
        OA_CHECK(visible == 22);
        const auto caption = [&](std::string_view name) {
            const auto& label = s.controls()[index_of(s, name)];
            return label.texts.at(label.state).text.text;
        };
        OA_CHECK(caption("Game") == "Room" + std::to_string(selected));
        OA_CHECK(caption("Host") == "Host" + std::to_string(selected));
        OA_CHECK(caption("MapName") == "Map" + std::to_string(selected));
    };
    check(1, 1);
    OA_CHECK(click(s, "decbutton") == Action::none);
    check(2, 1);
    OA_CHECK(click(s, "incbutton") == Action::none);
    check(1, 1);
    const int top = thumb.y;
    OA_CHECK(s.pointer(367, 158, true) == Action::none);
    OA_CHECK(thumb.state == 1);
    s.hover(100, 171);
    check(1, 1);
    s.hover(100, 172);
    check(2, 1);
    s.hover(100, 247);
    check(7, 1);
    OA_CHECK(thumb.y == 228);
    s.hover(100, 335);
    check(14, 1);
    OA_CHECK(thumb.y == 324);
    s.hover(100, 422);
    check(14, 1);
    s.hover(100, 90);
    check(1, 1);
    OA_CHECK(s.pointer(100, 90, false) == Action::none);
    OA_CHECK(thumb.state == 2);
    s.hover(100, 335);
    check(1, 1);
    OA_CHECK(s.pointer(367, 356, true) == Action::none);
    check(2, 1);
    for (int i = 0; i < 30; ++i)
        (void)s.update();
    check(2, 1);
    (void)s.update();
    check(3, 1);
    s.hover(100, 356);
    (void)s.update();
    check(3, 1);
    OA_CHECK(s.pointer(100, 356, false) == Action::none);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    check(2, 1);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    check(1, 1);
    OA_CHECK(tap(s, 367, 356) == Action::none);
    OA_CHECK(thumb.y > top);
    check(2, 1);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    OA_CHECK(thumb.y == top);
    check(1, 1);
    OA_CHECK(thumb.y == 147);
    OA_CHECK(s.pointer(367, 280, true) == Action::none);
    OA_CHECK(slider.state == 1 && slider.value == 12 && thumb.y == 160);
    for (int i = 0; i < 31; ++i)
        (void)s.update();
    OA_CHECK(slider.value == 12);
    s.hover(100, 280);
    (void)s.update();
    check(2, 1);
    s.hover(367, 280);
    (void)s.update();
    OA_CHECK(slider.value == 11 && thumb.y == 174);
    OA_CHECK(s.pointer(100, 280, false) == Action::none);
    check(3, 1);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    check(1, 1);
    OA_CHECK(tap(s, 367, 169) == Action::none);
    check(1, 1);
    OA_CHECK(tap(s, 367, 280) == Action::none);
    OA_CHECK(thumb.y == 160);
    check(2, 1);
    OA_CHECK(tap(s, 100, 367) == Action::none);
    check(2, 12);
    OA_CHECK(tap(s, 100, 368) == Action::none);
    check(2, 12);
    OA_CHECK(tap(s, 367, 149) == Action::none);
    OA_CHECK(thumb.y == 147);
    check(1, 12);
    OA_CHECK(tap(s, 100, 135) == Action::none);
    check(1, 1);
    OA_CHECK(s.key(page_down) == Action::none);
    check(12, 12);
    OA_CHECK(s.key(page_down) == Action::none);
    check(14, 23);
    OA_CHECK(s.key(end) == Action::none);
    check(14, 24);
    OA_CHECK(tap(s, 367, 356) == Action::none);
    check(14, 24);
    OA_CHECK(s.key(page_up) == Action::none);
    check(13, 13);
    OA_CHECK(s.key(home) == Action::none);
    check(1, 1);
    OA_CHECK(s.key(page_down) == Action::none);
    check(12, 12);
    OA_CHECK(s.key(13) == Action::join);
    OA_CHECK(s.current() == "battlemenumulti");

    const auto path = oa::test::make_scratch_directory("kingdoms-game-list");
    visitor.tap(121, 298);
    visitor.tap(73, 432);
    visitor.tap(518, 300);
    visitor.tap(128, 420);
    visitor.type("127.0.0.12");
    visitor.key(8);
    visitor.key(13);
    visitor.wait();
    visitor.tap(367, 356);
    visitor.tap(367, 135);
    visitor.tap(100, 135);
    visitor.key(page_down);

    // Compare the same page against a list of empty captions, with the
    // selection one row lower. Only whole rows can draw inside the list.
    const auto snapshot = [&](Journey& visit) {
        const auto file = path / "game-list.ppm";
        visit.run(session, path, file);
        std::ifstream input(file, std::ios::binary);
        std::string header;
        std::getline(input, header);
        OA_CHECK(header == "P6");
        std::getline(input, header);
        OA_CHECK(header == "640 480");
        std::getline(input, header);
        OA_CHECK(header == "255");
        std::string pixels(640 * 480 * 3, 0);
        input.read(pixels.data(), static_cast<std::streamsize>(pixels.size()));
        OA_CHECK(input.good());
        return pixels;
    };
    // Cross the edge of the Recordings button without pressing it. The two
    // scroll ends change colour, well away from the pointer.
    Journey hover;
    hover.tap(518, 300);
    hover.frames.emplace_back(R"({"kind":"pointer_move","x":513,"y":33})");
    const auto away = snapshot(hover);
    hover.frames.emplace_back(R"({"kind":"pointer_move","x":514,"y":33})");
    const auto over = snapshot(hover);
    for (int y : {47, 71}) {
        const auto offset = (y * 640 + 535) * 3;
        OA_CHECK(away.compare(offset, 3, over, offset, 3) != 0);
    }
    Journey blank = visitor;
    for (auto& room : blank.games)
        room.game[0] = room.host[0] = '\0';
    blank.key(0x40000051);
    const auto shown = snapshot(visitor);
    const auto empty = snapshot(blank);
    const auto differs = [&](int x, int width, int y) {
        for (int line = y; line < y + 22; ++line) {
            const auto offset = (line * 640 + x) * 3;
            if (shown.compare(offset, width * 3, empty, offset, width * 3) != 0)
                return true;
        }
        return false;
    };
    OA_CHECK(differs(64, 6, 126) && differs(64, 6, 148));
    OA_CHECK(!differs(64, 6, 170));
    OA_CHECK(differs(71, 145, 170) && differs(222, 130, 170));
    OA_CHECK(differs(71, 145, 346) && differs(222, 130, 346));
    OA_CHECK(!differs(71, 281, 104) && !differs(71, 281, 368));

    visitor.key(page_up);
    OA_CHECK(snapshot(visitor) != shown);
    visitor.key(page_down);
    visitor.tap(555, 422);
    visitor.tap(73, 432);
    visitor.tap(73, 432);
    const auto output = visitor.run(session, path);
    route(
        output,
        {"OA screen battlemenusingle", "OA screen mainmenu1", "Multiplayer screen selectgame"}
    );
    route(
        output,
        {"screen selectgame",
         "entertcpipaddress",
         "searchmessage",
         "screen selectgame",
         "battlemenumulti",
         "screen selectgame",
         "Multiplayer closed."}
    );
    OA_CHECK(visitor.address == "127.0.0.1");
    std::filesystem::remove_all(path);

    OA_CHECK(s.key(27) == Action::none);
    visitor.games.resize(front::messages::GameDescriptions{}.size(), visitor.games.front());
    auto& first = visitor.games.front();
    std::memset(first.host, 'x', sizeof(first.host));
    s.discovered(visitor.games);
    const auto& full = s.controls()[index_of(s, "GameList")];
    OA_CHECK(full.item_count == 256);
    OA_CHECK(full.children.at(1).texts.at(1).text.text == std::string(sizeof(first.host) - 1, 'x'));
    OA_CHECK(s.key(end) == Action::none);
    OA_CHECK(full.first_row == 245 && full.selection == 255);
    s.discovered({});
    OA_CHECK(tap(s, 367, 356) == Action::none);
    OA_CHECK(tap(s, 367, 135) == Action::none);
    OA_CHECK(full.first_row == 0 && full.last_row == -1);
    OA_CHECK(full.children.empty() && full.item_count == 0);
    OA_CHECK(s.controls()[index_of(s, "slider")].state == 0);
    OA_CHECK(s.controls()[index_of(s, "Game")].texts.at(1).text.text.empty());
}

/// Regression journey through connection, room, guest, match controls and recordings.
void multiplayer_journey() {
    namespace fs = std::filesystem;
    const auto path = oa::test::make_scratch_directory("kingdoms-multiplayer-journey");
    Journey host;
    host.tap(518, 300);
    host.tap(520, 45);
    host.tap(450, 43);
    host.key(27);
    host.tap(488, 418);
    host.key(13);
    host.type("  +WhIsPeR bea private\r+page bea hi\r  +P bea hi\r   \r.record friday\r");
    host.frames.emplace_back(R"({"kind":"key_down","scancode":225,"keycode":1073742049})");
    host.key('=');
    host.frames.emplace_back(R"({"kind":"key_up","scancode":225,"keycode":1073742049})");
    host.type("whisper bea private\r");
    host.type("hello");
    host.key(13);
    host.tap(489, 428);
    host.key(27);
    host.tap(134, 420);
    host.key(27);
    host.tap(73, 432);
    host.tap(73, 432);
    auto output = host.run(settings(), path);
    route(
        output,
        {"Multiplayer screen selectgame",
         "byupdateconsole",
         "screen selectgame",
         "hostgame",
         "battlemenumulti",
         "screen options",
         "battlemenumulti",
         "choosemap",
         "battlemenumulti",
         "screen selectgame",
         "Multiplayer closed."}
    );
    OA_CHECK(output.find(disabled_whisper) != std::string::npos);
    OA_CHECK(output.find("bea private") == std::string::npos);
    OA_CHECK(host.pages.size() == 2);
    OA_CHECK(host.pages.at(0) == "page bea hi" && host.pages.at(1) == "P bea hi");
    OA_CHECK(host.recordings_opened == 1);
    OA_CHECK(host.sent == "hello" && host.sends == 1 && host.plays == 0);
    OA_CHECK(
        host.hosted.player == "Ari" && host.hosted.title == "Isles" &&
        host.hosted.password == "Cloud"
    );
    OA_CHECK(output.find("Cloud") == std::string::npos);
    OA_CHECK(std::ranges::find(host.sounds, "menubutton.wav") != host.sounds.end());
    OA_CHECK(std::ranges::find(host.sounds, "cancel.wav") != host.sounds.end());
    // A received line alone must repaint the list on the next frame.
    Journey listener;
    listener.tap(518, 300);
    listener.tap(488, 418);
    listener.key(13);
    listener.wait();
    const auto picture = [&] {
        const auto file = path / "incoming.ppm";
        listener.run(settings(), path, file);
        std::ifstream input(file, std::ios::binary);
        std::string header;
        for (int i = 0; i < 3; ++i)
            std::getline(input, header);
        OA_CHECK(header == "255");
        input.seekg(640 * 341 * 3, std::ios::cur);
        std::string row(640 * 21 * 3, 0);
        input.read(row.data(), static_cast<std::streamsize>(row.size()));
        OA_CHECK(input.good());
        return row;
    };
    const auto quiet = picture();
    listener.incoming = "A visitor joined";
    OA_CHECK(picture() != quiet);
    OA_CHECK(listener.incoming.empty());
    Journey guest;
    guest.online = false;
    guest.games.resize(2);
    for (auto& g : guest.games) {
        g.description.version = 17;
        g.description.stored_mark = 21;
    }
    auto& game = guest.games[1];
    game.instance.words[0] = 42;
    game.instance.words[1] = 43;
    game.instance.words[2] = 44;
    game.instance.words[3] = 45;
    protect(game);
    std::memcpy(game.game, "Night", 6);
    auto session = settings();
    session.password_code = [](const char* text) -> uint32_t {
        return text == "cloud"sv ? password_word : 71;
    };
    session.join = [](void*, const front::messages::ListedGame& g, const char* player) {
        return player == "Ari"sv && g.instance.words[0] == 42 && g.instance.words[1] == 43 &&
               g.instance.words[2] == 44 && g.instance.words[3] == 45;
    };
    auto live = std::make_unique<Visit>();
    live->connect();
    session.match = &live->match;
    session.queue = &live->queue;
    session.actions = &live->hooks;
    session.control = &live->panel;
    session.confirmation = &live->confirmation;
    live->info.flags = 1;
    guest.tap(518, 300);
    guest.tap(450, 43);
    guest.key(27);
    guest.tap(128, 420);
    guest.type("localhost");
    guest.key(13);
    guest.wait();
    guest.tap(100, 151);
    guest.tap(555, 422);
    guest.type("cloud");
    guest.key(13);
    guest.tap(133, 425);
    guest.key(27);
    guest.type(".record friday");
    guest.key(13);
    guest.type("hello");
    guest.key(13);
    guest.key(0x4000003b);
    guest.tap(175, 130);
    guest.tap(244, 109);
    guest.tap(324, 108);
    guest.tap(464, 350);
    guest.tap(175, 130);
    guest.tap(324, 108);
    guest.tap(244, 109);
    guest.tap(464, 350);
    guest.tap(430, 134);
    guest.tap(134, 244);
    guest.tap(280, 71);
    guest.tap(288, 306);
    guest.key(27);
    guest.tap(451, 200);
    guest.tap(553, 430);
    guest.wait();
    guest.key(27);
    guest.wait();
    guest.tap(491, 190);
    guest.tap(73, 432);
    guest.tap(73, 432);
    output = guest.run(session, path);
    route(output, {"screen selectgame", "screen yesno",       "screen selectgame",
                   "entertcpipaddress", "searchmessage",      "screen selectgame",
                   "entergamepassword", "battlemenumulti",    "viewmap",
                   "battlemenumulti",   "f2menumultiplayer",  "gameinformation",
                   "gameinfobriefing",  "gamesettings",       "f2menumultiplayer",
                   "gameinformation",   "gamesettings",       "gameinfobriefing",
                   "f2menumultiplayer", "multiplayercontrol", "yesno",
                   "f2menumultiplayer", "battlemenumulti",    "leaderboard",
                   "battlemenumulti",   "screen reject",      "battlemenumulti",
                   "screen selectgame", "Multiplayer closed."});
    OA_CHECK(guest.address == "127.0.0.1");
    OA_CHECK(guest.plays == 1 && guest.sends == 1);
    OA_CHECK(guest.recorded == "friday" && guest.sent == "hello");
    OA_CHECK(host.connections == 1 && guest.connections == 0);
    OA_CHECK(output.find("NOT_CONNECTED_TO_INTERNET") == std::string::npos);
    OA_CHECK(live->choice == 8 && live->panel.dialog.help.window.close == 1);
    OA_CHECK(live->info.flags == 0 && live->game->players[0].setup_checksums[1] != 0);
    OA_CHECK(live->confirmation.text == "Reject Bea?");
    OA_CHECK(live->queue.seats[0] == 'R' && live->queue.selected == 0);
    OA_CHECK(guest.shown > 0);
    OA_CHECK(live->rejects == 1 && live->dropped == 75);

    Journey refused;
    refused.online = false;
    refused.games.resize(1);
    refused.games.front().description.version = 17;
    refused.games.front().description.stored_mark = 21;
    refused.tap(518, 300);
    refused.tap(450, 43);
    refused.key(13);
    refused.key(27);
    refused.tap(128, 420);
    refused.type("127.0.0.1");
    refused.key(13);
    refused.wait();
    refused.tap(555, 422);
    refused.key(13);
    refused.wait();
    output = refused.run(settings(), path);
    route(
        output,
        {"screen yesno",
         "byupdateconsole",
         "screen selectgame",
         "searchmessage",
         "screen selectgame",
         "screen ok",
         "searchmessage",
         "screen selectgame"}
    );
    OA_CHECK(refused.connections == 1 && refused.searches == 2);
    OA_CHECK(refused.address == "127.0.0.1");
    OA_CHECK(output.find("ERROR_JOINING_GAME") == std::string::npos);

    Journey nonhost;
    live->info.host = 0;
    live->players[0].host = 1;
    nonhost.games = guest.games;
    nonhost.tap(518, 300);
    nonhost.tap(128, 420);
    nonhost.key(13);
    nonhost.wait();
    nonhost.tap(100, 151);
    nonhost.tap(555, 422);
    nonhost.type("cloud");
    nonhost.key(13);
    nonhost.key(0x4000003b);
    nonhost.tap(430, 134);
    nonhost.tap(451, 200);
    output = nonhost.run(session, path);
    route(output, {"battlemenumulti", "f2menumultiplayer", "battlemenumulti"});
    OA_CHECK(output.find("multiplayercontrol") == std::string::npos);
    fs::remove_all(path);
}

#if defined(__linux__)
/// A Linux loopback address per process keeps simultaneous rooms independent.
void interactive_lan() {
    const auto path = oa::test::make_scratch_directory("kingdoms-lan");
    constexpr auto binding = "OA_KINGDOMS_BIND_ADDRESS";
    constexpr auto target = "OA_KINGDOMS_JOIN_ADDRESS";
    const auto save = [](const char* key) -> std::optional<std::string> {
        if (const auto* text = std::getenv(key))
            return text;
        return {};
    };
    const auto saved_bind = save(binding);
    const auto saved_target = save(target);
    const auto suffix =
        std::to_string((::getpid() >> 8) & 255) + "." + std::to_string(::getpid() & 255);
    const auto host_address = "127.62." + suffix;
    OA_CHECK(::setenv(target, host_address.c_str(), 1) == 0);
    Journey browser;
    browser.tap(518, 300);
    browser.type("guest");
    browser.tap(210, 380);
    browser.wait();
    OA_CHECK(::setenv(binding, "0.0.0.0", 1) == 0);
    const auto error = browser.start(nullptr, path);
    route(
        error,
        {"screen searchmessage",
         "Could not resolve the local or host address.",
         "screen selectgame"}
    );

    OA_CHECK(::setenv(binding, host_address.c_str(), 1) == 0);
    Journey owner;
    owner.tap(518, 300);
    owner.tap(488, 418);
    owner.type("\t\thost\troom\r");
    owner.wait();
    owner.tap(73, 432);
    owner.tap(73, 432);
    const auto waiting = owner.start(nullptr, path);
    route(
        waiting,
        {"Kingdoms host listening",
         "screen battlemenumulti",
         "screen selectgame",
         "Multiplayer closed."}
    );

    // The room must be released before this second host can advertise.
    app::fixture::with_host(host_address, [&] {
        browser.tap(100, 135);
        browser.tap(555, 422);
        const auto joined = browser.start(nullptr, path);
        route(
            joined,
            {"screen searchmessage",
             "Kingdoms game ",
             "screen selectgame",
             "screen battlemenumulti"}
        );
        OA_CHECK(joined.find("Could not") == std::string::npos);
        OA_CHECK(joined.find("Kingdoms game ") == joined.rfind("Kingdoms game "));
    });
    const auto restore = [](const char* name, const auto& value) {
        if (value)
            OA_CHECK(::setenv(name, value->c_str(), 1) == 0);
        else
            OA_CHECK(::unsetenv(name) == 0);
    };
    restore(binding, saved_bind);
    restore(target, saved_target);
    std::filesystem::remove_all(path);
}
#endif

void from_main_menu() {
    const auto path = oa::test::make_scratch_directory("kingdoms-connection");
    Journey menu;
    menu.tap(518, 300);
    Journey host = menu;
    host.tap(488, 418);
    // The Recordings button opens the Library over the connection screen, and
    // Escape closes the Library alone.
    menu.tap(520, 45);
    menu.key(27);
    menu.tap(488, 418);
    host.type("\t\ta\tb\r");
    host.tap(74, 430);
    host.tap(128, 420);
    host.key(13);
    host.wait();
    host.tap(73, 432);
    const auto output = host.run({}, path);
    OA_CHECK(host.hosted.player == "a" && host.hosted.title == "b");
    route(
        output,
        {"Multiplayer screen selectgame",
         "Multiplayer screen hostgame",
         "Multiplayer screen battlemenumulti",
         "Multiplayer screen entertcpipaddress",
         "Multiplayer screen searchmessage",
         "Multiplayer closed."}
    );

    // Hosting with a password opens the locked battle room and advertises it.
    menu.type("\t\ta\tb\tc\r");
#if defined(__linux__)
    std::optional<std::string> saved_bind;
    if (const auto* text = std::getenv("OA_KINGDOMS_BIND_ADDRESS"))
        saved_bind = text;
    const auto bind_ip = "127.63." + std::to_string((::getpid() >> 8) & 255) + "." +
                         std::to_string(::getpid() & 255);
    OA_CHECK(::setenv("OA_KINGDOMS_BIND_ADDRESS", bind_ip.c_str(), 1) == 0);
#endif
    const auto local = menu.start(nullptr, path);
#if defined(__linux__)
    if (saved_bind)
        OA_CHECK(::setenv("OA_KINGDOMS_BIND_ADDRESS", saved_bind->c_str(), 1) == 0);
    else
        OA_CHECK(::unsetenv("OA_KINGDOMS_BIND_ADDRESS") == 0);
#endif
    route(
        local,
        {"Multiplayer screen selectgame",
         "OA screen oa_library",
         "Multiplayer screen hostgame",
         "Kingdoms host listening",
         "Multiplayer screen battlemenumulti"}
    );
    OA_CHECK(local.find("cannot require a password") == std::string::npos);
    std::filesystem::remove_all(path);
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        oa::AssetStore store(oa::test::require_kingdoms_game_directory("multiplayer screens"));
        store.discover(oa::kingdoms_discovery_plan());
        navigation(store);
        war_room_dialogues(store);
        war_room_boxes_in_the_middle(store);
        war_room_closes_its_boxes(store);
        war_room_lists(store);
        war_room_map_input(store);
        war_room_wrapped_menus(store);
        war_room_long_list(store);
        war_room_wrapped_list(store);
        war_room_panel_files(store);
        war_room_given_panels(store);
        entry_lengths(store);
        search_and_join(store);
        game_list(store);
        panel_storage(store);
        panel_rows(store);
        loose_layouts(store);
        list_sounds(store);
        slider_button_sound(store);
        room_choices(store);
        cheat_choices(store);
        room_settings(store);
        room_unit_ceiling(store);
        room_chat(store);
        room_chat_names(store);
        battle_controls(store);
        hosting(store);
        recordings(store);
        help_beside_a_box(store);
        help_after_a_box(store);
        boxes_over_the_connection_screen(store);
        connection_hint(store);
        from_main_menu();
#if defined(__linux__)
        interactive_lan();
#endif
        multiplayer_journey();
    } else
        watching();
    return oa::test::check_exit_status();
}
