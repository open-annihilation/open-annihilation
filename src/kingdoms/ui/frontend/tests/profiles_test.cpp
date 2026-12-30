// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Profile dialogs, book navigation, map controls and menu presentation.
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::frontend::profiles;
using std::string;
using std::string_view;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/frontend/tests/cases/profiles_test.txt"
};

enum ForwardPageBuffer : int8_t {
    forward_page_cursor,
    forward_page_head,
    forward_page_first,
    forward_page_last
};

struct ForwardPageCase {
    oa::test::Ref self{};
    oa::test::Ref cursor_sentinel{};
    uint32_t cursor_count{};
    oa::test::Ref cursor_current{};
    oa::test::Ref head_next{};
    oa::test::Ref head_previous{};
    oa::test::Ref first_next{};
    oa::test::Ref first_previous{};
    oa::test::Ref last_next{};
    oa::test::Ref last_previous{};
    uint8_t result{};
    /// Index into forward_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& forward_page_cases = reference_file.cases<ForwardPageCase, 4>("forward_page");
inline const auto& forward_page_changes = reference_file.changes<2>("forward_page");

enum BackPageBuffer : int8_t { back_page_cursor, back_page_head, back_page_first, back_page_last };

struct BackPageCase {
    oa::test::Ref self{};
    oa::test::Ref cursor_sentinel{};
    uint32_t cursor_count{};
    oa::test::Ref cursor_current{};
    oa::test::Ref head_next{};
    oa::test::Ref head_previous{};
    oa::test::Ref first_next{};
    oa::test::Ref first_previous{};
    oa::test::Ref last_next{};
    oa::test::Ref last_previous{};
    uint8_t result{};
    /// Index into back_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& back_page_cases = reference_file.cases<BackPageCase, 4>("back_page");
inline const auto& back_page_changes = reference_file.changes<2>("back_page");

void page_edges() {
    auto run = [](const auto& cases, const auto& changes, auto move) {
        for (const auto& item : cases) {
            auto slot = [](auto ref) -> oa_ref32 { return ref.buffer < 0 ? 0 : ref.buffer; };
            const MissionNode pages[4] = {
                {},
                {{slot(item.head_next), slot(item.head_previous)}, {}},
                {{slot(item.first_next), slot(item.first_previous)}, {}},
                {{slot(item.last_next), slot(item.last_previous)}, {}},
            };
            PageCursor cursor{};
            cursor.sentinel = slot(item.cursor_sentinel);
            cursor.current = slot(item.cursor_current);
            cursor.count = item.cursor_count;
            auto expected = cursor;
            // Each page occupies one 256-byte slot, beginning at slot 16 in the case.
            for (const auto& change :
                 std::span{changes}.subspan(item.first_change, item.change_count)) {
                OA_CHECK(change.buffer == item.self.buffer && change.offset == 29);
                expected.current = change.value - 16;
            }
            OA_CHECK(static_cast<int>(move(cursor, std::span{pages})) == item.result);
            OA_CHECK(std::memcmp(&cursor, &expected, sizeof cursor) == 0);
        }
    };
    run(forward_page_cases, forward_page_changes, ui_next_campaign_page);
    run(back_page_cases, back_page_changes, ui_previous_campaign_page);
}

enum RectangleBuffer : int8_t { rectangle_widget };

struct RectangleCase {
    oa::test::Ref target{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    int32_t widget_width{};
    int32_t widget_height{};
    /// Index into rectangle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RectangleCalled : uint8_t { rectangle_calls_move };

inline const auto& rectangle_cases = reference_file.cases<RectangleCase, 3>("rectangle");
inline const auto& rectangle_calls = reference_file.calls<RectangleCalled, 3, 3>("rectangle");

enum ViewportBuffer : int8_t { viewport_widget, viewport_screen };

struct ViewportCase {
    oa::test::Ref target{};
    int32_t widget_width{};
    int32_t widget_height{};
    int32_t screen_width{};
    int32_t screen_height{};
    /// Index into viewport_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ViewportCalled : uint8_t { viewport_calls_move };

inline const auto& viewport_cases = reference_file.cases<ViewportCase, 2>("viewport");
inline const auto& viewport_calls = reference_file.calls<ViewportCalled, 3, 2>("viewport");

enum PlayAreaBuffer : int8_t { play_area_widget, play_area_screen, play_area_host };

struct PlayAreaCase {
    oa::test::Ref target{};
    int32_t widget_width{};
    int32_t widget_height{};
    int32_t screen_width{};
    int32_t screen_height{};
    oa::test::Ref host_display{};
    /// Index into play_area_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayAreaCalled : uint8_t { play_area_calls_move };

inline const auto& play_area_cases = reference_file.cases<PlayAreaCase, 2>("play_area");
inline const auto& play_area_calls = reference_file.calls<PlayAreaCalled, 3, 2>("play_area");

void placement() {
    auto run = [](const auto& cases, const auto& calls, auto place) {
        for (const auto& item : cases) {
            KingdomsWindow widget{};
            widget.width = item.widget_width;
            widget.height = item.widget_height;
            struct Position {
                KingdomsWindow* target;
                int moved;
                int32_t x, y;
            } position{&widget, 0, 0, 0};
            WindowHooks h{};
            h.context = &position;
            h.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
                auto& result = *static_cast<Position*>(p);
                OA_CHECK(&w == result.target);
                ++result.moved;
                result.x = x;
                result.y = y;
            };
            place(widget, item, h);
            const auto& call = calls[item.first_call];
            OA_CHECK(position.moved == int(item.call_count));
            OA_CHECK(call.arguments[0].buffer == item.target.buffer);
            OA_CHECK(uint32_t(position.x) == call.arguments[1].offset);
            OA_CHECK(uint32_t(position.y) == call.arguments[2].offset);
        }
    };
    run(rectangle_cases, rectangle_calls, [](auto& w, const auto& r, const auto& h) {
        ui_center_widget(w, r.left, r.top, r.right, r.bottom, h);
    });
    run(viewport_cases, viewport_calls, [](auto& w, const auto& r, const auto& h) {
        ui_center_in_view(w, {r.screen_width, r.screen_height}, h);
    });
    run(play_area_cases, play_area_calls, [](auto& w, const auto& r, const auto& h) {
        ui_center_in_play_area(w, {r.screen_width, r.screen_height}, h);
    });
}

struct Scene {
    KingdomsGame game{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    KingdomsWindow dialog{}, panel{}, button{}, player_row{}, campaign_row{}, player_label{},
        campaign_label{};
    KingdomsSingleEdit edit{};
    KingdomsListBox players{}, campaigns{};
    MapChooser chooser{};
    MapStorage storage{};
    KingdomsWindow view{}, line{};
    PlayerProfile profile{};
    BookNode books[3]{};
    MissionNode missions[4]{};
    char account[4]{"Ada"};
    PlayerCampaign choice{11, 12};
    reader::BookWindow book{};
    reader::CampaignBook campaign{"Realm", 0};
    reader::MissionPlace place{};
    reader::SessionMarker* session{};
    std::string log{};
    std::string_view sender{};
    std::string_view missing{};
    std::string_view wrong_type{};
    bool missing_edit{};
    string prompt{};
    const char* format{"Delete %s?"};
    int32_t saved_cursor{};
    bool combined{}, absent{}, shift{};
    uint8_t accepted{1}, drawing{};
    int depth{};

    Scene() {
        players.item_count = campaigns.item_count = 1;
        players.selection = campaigns.selection = 5;
        player_label.text_begin = 312;
        campaign_label.text_begin = 313;
        button.state_count = 3;
        profile.current = 2;
        profile.sentinel = 1;
        profile.count = 1;
        profile.name.characters = 11;
        profile.name.length = profile.name.capacity = 3;
        books[1].links = {2, 2};
        books[2].links = {1, 1};
        auto& cursor = books[2].book;
        cursor.sentinel = 1;
        cursor.count = 2;
        cursor.current = 2;
        cursor.name.characters = 12;
        missions[1].links = {2, 3};
        missions[2].links = {3, 1};
        missions[3].links = {1, 2};
        missions[2].name.characters = 13;
        missions[3].name.characters = 14;
        storage.selected_slot = 11;
        storage.initial_map_slot = 12;
    }

    void expect(string_view expected) {
        if (log != expected)
            std::fprintf(
                stderr,
                "expected [%.*s], got [%s]\n",
                int(expected.size()),
                expected.data(),
                log.c_str()
            );
        OA_CHECK(log == expected);
        OA_CHECK(depth == 0);
        log.clear();
    }
};

Scene& scene(void* context) {
    return *static_cast<Scene*>(context);
}

WindowHooks window_hooks(Scene& s) {
    WindowHooks h{};
    h.context = &s;
    h.window = [](void* p, oa_ref32 slot) -> KingdomsWindow& {
        auto& f = scene(p);
        OA_CHECK(slot == 17);
        return f.sender == "PlayerList" ? f.players.window : f.button;
    };
    h.named = [](void* p, const KingdomsWindow& w, const char* name) {
        auto& f = scene(p);
        OA_CHECK(&w == (f.sender == "PlayerList" ? &f.players.window : &f.button));
        return f.sender == name;
    };
    h.find =
        [](void* p, KingdomsWindow& parent, const char* name, const char* kind) -> KingdomsWindow* {
        auto& f = scene(p);
        const string_view id = name;
        f.log += string(name) + " ";
        if (id == f.missing || (id == "PlayerEditName" && f.missing_edit))
            return nullptr;
        if (kind) {
            OA_CHECK(&parent == &f.chooser.dialog);
            if (id == "MapView") {
                OA_CHECK(string_view(kind) == "Static");
                return &f.view;
            }
            if (id == "MapInfo") {
                OA_CHECK(string_view(kind) == "ListBox");
                return &f.players.window;
            }
            OA_CHECK(id == "LineTemplate" && string_view(kind) == "GroupBox");
            return &f.line;
        }
        if (id == "PlayerName") {
            OA_CHECK(&parent == &f.player_row);
            return &f.player_label;
        }
        if (id == "CampaignName") {
            OA_CHECK(&parent == &f.campaign_row);
            return &f.campaign_label;
        }
        OA_CHECK(&parent == &f.dialog);
        if (id == "PlayerEditName")
            return &f.edit.window;
        if (id == "PlayerList")
            return &f.players.window;
        if (id == "CampaignList")
            return &f.campaigns.window;
        OA_CHECK(id == "OK");
        return &f.button;
    };
    h.is_type = [](void* p, const KingdomsWindow& w, int32_t type) {
        auto& f = scene(p);
        if (&w == &f.edit.window) {
            OA_CHECK(type == 21);
            return f.wrong_type != "PlayerEditName";
        }
        if (&w == &f.view) {
            OA_CHECK(type == 19);
            return f.wrong_type != "MapView";
        }
        if (&w == &f.button) {
            OA_CHECK(type == 4);
            return f.wrong_type != "OK";
        }
        OA_CHECK(type == 15 && (&w == &f.players.window || &w == &f.campaigns.window));
        return f.wrong_type != (&w == &f.players.window ? "PlayerList" : "CampaignList");
    };
    h.characters = [](void* p, oa_ref32 slot) -> const char* {
        if (slot == 11)
            return scene(p).account;
        if (slot == 12)
            return "Realm";
        if (slot == 13)
            return "TAKX25_DH";
        OA_CHECK(slot == 14);
        return "other";
    };
    h.panel = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
        auto& f = scene(p);
        OA_CHECK(string_view(name) == "BOD" && !kind);
        f.log += "BOD ";
        return f.absent ? nullptr : &f.panel;
    };
    h.main_menu = [](void* p, const char* file, int32_t show) {
        OA_CHECK(string_view(file) == "MainMenu1.gui" && show == 1);
        OA_CHECK(scene(p).dialog.close == 1);
        scene(p).log += "menu ";
    };
    return h;
}

InterfaceHooks interface_hooks(Scene& s) {
    return {
        &s,
        [](void* p) -> KingdomsUi& {
            auto& f = scene(p);
            f.log += "lock ";
            ++f.depth;
            return f.ui;
        },
        [](void* p) {
            auto& f = scene(p);
            f.log += "unlock ";
            OA_CHECK(f.depth > 0);
            --f.depth;
        }
    };
}

PlayerHooks player_hooks(Scene& s) {
    PlayerHooks h{};
    h.context = &s;
    h.windows = window_hooks(s);
    h.interface = interface_hooks(s);
    h.item = [](void* p, KingdomsListBox& box, int32_t index) -> KingdomsWindow* {
        auto& f = scene(p);
        OA_CHECK(index == 5);
        const bool player = &box == &f.players;
        OA_CHECK(player || &box == &f.campaigns);
        f.log += player ? "player " : "campaign ";
        if (f.missing == (player ? "player" : "campaign"))
            return nullptr;
        return player ? &f.player_row : &f.campaign_row;
    };
    h.label = [](void* p, KingdomsUi& ui, oa_ref32 slot, int32_t state) {
        auto& f = scene(p);
        OA_CHECK(&ui == &f.ui && state == 1 && f.depth > 0);
        OA_CHECK(slot == 312 || slot == 313);
        f.log += slot == 312 ? "Ada " : "Realm ";
        return string(slot == 312 ? "Ada" : "Realm");
    };
    h.set_text = [](void* p, KingdomsSingleEdit& e, const char* name) {
        auto& f = scene(p);
        OA_CHECK(&e == &f.edit && string_view(name) == "Ada");
        e.text.characters = 11;
        e.text.length = 3;
        e.text_length = e.caret = e.visible_end = 3;
        e.selection_start = e.selection_end = e.visible_start = 0;
        f.log += "edit ";
    };
    h.set_state = [](void* p, KingdomsButton& button, int32_t state) {
        auto& f = scene(p);
        OA_CHECK(&button == &f.button);
        if (state >= 0 && state < button.state_count)
            button.state_index = state;
        f.log += "state ";
    };
    h.notify = [](void* p, KingdomsWindow& panel, KingdomsWindow& sender, const char* name) {
        auto& f = scene(p);
        OA_CHECK(&panel == &f.panel && &sender == &f.dialog && string_view(name) == "Ada");
        OA_CHECK(!sender.close);
        f.log += "notify ";
    };
    h.submit = [](void* p, KingdomsWindow& d, const char* name, const char* campaign) {
        auto& f = scene(p);
        OA_CHECK(&d == &f.dialog && !d.close);
        OA_CHECK(string_view(name) == "Ada" && string_view(campaign) == "Realm");
        f.log += "submit ";
        return f.accepted;
    };
    h.detach = [](void* p, KingdomsWindow& panel) {
        OA_CHECK(&panel == &scene(p).panel);
        scene(p).log += "detach ";
    };
    h.destroy = [](void* p, KingdomsWindow& panel, int32_t release) {
        OA_CHECK(&panel == &scene(p).panel && release == 1);
        scene(p).log += "destroy ";
    };
    h.message = [](void* p, const char* key) {
        OA_CHECK(string_view(key) == "DELETE_CONFIRMATION");
        scene(p).log += "message ";
        return scene(p).format;
    };
    h.confirm = [](void* p, const char* prompt, int32_t kind, DeleteAction action) {
        auto& f = scene(p);
        f.prompt = prompt;
        OA_CHECK(
            kind == 4 &&
            action == (f.combined ? DeleteAction::player_campaign : DeleteAction::player)
        );
        f.log += "confirm ";
    };
    return h;
}

enum OkButtonBuffer : int8_t {
    ok_button_dialog,
    ok_button_edit,
    ok_button_button,
    ok_button_players,
    ok_button_ada
};

struct OkButtonCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t edit_length{};
    int32_t button_state{};
    int32_t button_states{};
    int32_t players_count{};
    /// Index into ok_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ok_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OkButtonCalled : uint8_t { ok_button_calls_find, ok_button_calls_cast };

inline const auto& ok_button_cases = reference_file.cases<OkButtonCase, 7>("ok_button");
inline const auto& ok_button_changes = reference_file.changes<3>("ok_button");
inline const auto& ok_button_calls = reference_file.calls<OkButtonCalled, 5, 42>("ok_button");

void ok_state() {
    Scene s;
    auto h = player_hooks(s);
    auto update = [&](int state, string_view log) {
        ui_rename_player(s.dialog, h);
        OA_CHECK(s.button.state_index == state);
        s.expect(log);
    };
    for (const auto& item : ok_button_cases) {
        s.edit.text.characters = item.edit_length ? 11 : 0;
        s.edit.text.length = item.edit_length;
        s.missing = {};
        s.button.state_count = item.button_states;
        s.button.state_index = item.button_state;
        s.players.item_count = item.players_count;
        auto expected = s.button;
        for (const auto& change :
             std::span{ok_button_changes}.subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == ok_button_button && change.offset == 60);
            expected.state_index = change.value;
        }
        string log;
        for (const auto& call :
             std::span{ok_button_calls}.subspan(item.first_call, item.call_count)) {
            if (call.called == ok_button_calls_cast) {
                OA_CHECK(call.arguments[0].buffer == call.result.buffer);
                continue;
            }
            OA_CHECK(call.arguments[0].buffer == item.self.buffer);
            if (call.result.buffer == -1) {
                const string_view absent = item.name;
                s.missing = absent == "edit"     ? "PlayerEditName"
                            : absent == "button" ? "OK"
                                                 : "PlayerList";
                log += string(s.missing) + " ";
            } else if (call.result.buffer == ok_button_edit)
                log += "PlayerEditName ";
            else if (call.result.buffer == ok_button_button)
                log += "OK ";
            else {
                OA_CHECK(call.result.buffer == ok_button_players);
                log += "PlayerList ";
            }
        }
        if (item.change_count)
            log += "state ";
        update(expected.state_index, log);
        OA_CHECK(std::memcmp(&s.button, &expected, sizeof expected) == 0);
    }
    for (auto name : {"PlayerList", "OK", "PlayerEditName"}) {
        s.button.state_index = 0;
        s.missing = name;
        update(0, "PlayerEditName OK PlayerList ");
        s.missing = "";
        s.wrong_type = name;
        update(0, "PlayerEditName OK PlayerList ");
        s.wrong_type = "";
    }
}

enum PlayerChoiceBuffer : int8_t {
    player_choice_dialog,
    player_choice_name_text,
    player_choice_panel,
    player_choice_methods
};

struct PlayerChoiceCase {
    oa::test::Ref self{};
    oa::test::Ref player{};
    oa::test::Ref panel_methods{};
    /// Index into player_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayerChoiceCalled : uint8_t { player_choice_calls_find, player_choice_calls_notify };

inline const auto& player_choice_cases = reference_file.cases<PlayerChoiceCase, 2>("player_choice");
inline const auto& player_choice_calls =
    reference_file.calls<PlayerChoiceCalled, 2, 3>("player_choice");

void player_choice_delivery() {
    for (const auto& item : player_choice_cases) {
        Scene s;
        string log;
        for (const auto& call :
             std::span{player_choice_calls}.subspan(item.first_call, item.call_count)) {
            if (call.called == player_choice_calls_find) {
                s.absent = call.result.buffer == -1;
                OA_CHECK(call.arguments[1].offset == 0);
                log += "BOD ";
            } else {
                OA_CHECK(call.arguments[0].buffer == player_choice_panel);
                log += "notify ";
            }
        }
        ui_notify_player_choice(s.dialog, "Ada", player_hooks(s));
        s.expect(log);
    }
}

enum PlayerOnlyBuffer : int8_t {
    player_only_dialog,
    player_only_event,
    player_only_label,
    player_only_button,
    player_only_players,
    player_only_campaigns,
    player_only_edit,
    player_only_player_row,
    player_only_campaign_row,
    player_only_player_label,
    player_only_campaign_label,
    player_only_player_text,
    player_only_campaign_text,
    player_only_manager,
    player_only_ui,
    player_only_ada,
    player_only_realm,
    player_only_pattern,
    player_only_panel,
    player_only_table,
    player_only_popup
};

struct PlayerOnlyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    int32_t event_kind{};
    int32_t players_count{};
    int32_t players_selection{};
    int32_t campaigns_count{};
    int32_t campaigns_selection{};
    uint32_t edit_length{};
    /// Index into player_only_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into player_only_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayerOnlyCalled : uint8_t {
    player_only_calls_child,
    player_only_calls_cast,
    player_only_calls_row,
    player_only_calls_manager,
    player_only_calls_lock,
    player_only_calls_unlock,
    player_only_calls_text,
    player_only_calls_notify,
    player_only_calls_submit,
    player_only_calls_free,
    player_only_calls_lookup,
    player_only_calls_allocate,
    player_only_calls_prompt,
    player_only_calls_panel,
    player_only_calls_detach,
    player_only_calls_destroy,
    player_only_calls_make,
    player_only_calls_menu,
    player_only_calls_assign,
    player_only_calls_edit
};

inline const auto& player_only_cases = reference_file.cases<PlayerOnlyCase, 53>("player_only");
inline const auto& player_only_changes = reference_file.changes<21>("player_only");
inline const auto& player_only_calls =
    reference_file.calls<PlayerOnlyCalled, 5, 469>("player_only");

enum WithCampaignBuffer : int8_t {
    with_campaign_dialog,
    with_campaign_event,
    with_campaign_label,
    with_campaign_button,
    with_campaign_players,
    with_campaign_campaigns,
    with_campaign_edit,
    with_campaign_player_row,
    with_campaign_campaign_row,
    with_campaign_player_label,
    with_campaign_campaign_label,
    with_campaign_player_text,
    with_campaign_campaign_text,
    with_campaign_manager,
    with_campaign_ui,
    with_campaign_ada,
    with_campaign_realm,
    with_campaign_pattern,
    with_campaign_panel,
    with_campaign_table,
    with_campaign_popup
};

struct WithCampaignCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    int32_t event_kind{};
    int32_t players_count{};
    int32_t players_selection{};
    int32_t campaigns_count{};
    int32_t campaigns_selection{};
    uint32_t edit_length{};
    /// Index into with_campaign_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into with_campaign_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WithCampaignCalled : uint8_t {
    with_campaign_calls_child,
    with_campaign_calls_cast,
    with_campaign_calls_row,
    with_campaign_calls_manager,
    with_campaign_calls_lock,
    with_campaign_calls_unlock,
    with_campaign_calls_text,
    with_campaign_calls_notify,
    with_campaign_calls_submit,
    with_campaign_calls_free,
    with_campaign_calls_lookup,
    with_campaign_calls_allocate,
    with_campaign_calls_prompt,
    with_campaign_calls_panel,
    with_campaign_calls_detach,
    with_campaign_calls_destroy,
    with_campaign_calls_make,
    with_campaign_calls_menu,
    with_campaign_calls_assign,
    with_campaign_calls_edit
};

inline const auto& with_campaign_cases =
    reference_file.cases<WithCampaignCase, 64>("with_campaign");
inline const auto& with_campaign_changes = reference_file.changes<16>("with_campaign");
inline const auto& with_campaign_calls =
    reference_file.calls<WithCampaignCalled, 5, 754>("with_campaign");

/// Question text captured at the confirmation box, including the percent escapes.
string_view question(string_view pattern) {
    if (pattern == "Delete %s?")
        return "Delete Ada?";
    if (pattern == "Delete %s? 100%%")
        return "Delete Ada? 100%";
    if (pattern == "%.2s?")
        return "Ad?";
    if (pattern == "Realm")
        return "Realm";
    if (pattern == "[%6.2s]")
        return "[    Ad]";
    if (pattern == "%%s / %s / %%s")
        return "%s / Ada / %s";
    if (pattern == "%.0s?")
        return "?";
    if (pattern == "%-5s!")
        return "Ada  !";
    if (pattern == "%255s")
        return "                                                                                   "
               "                                                                                   "
               "                                                                                   "
               "   Ada";
    OA_CHECK(false);
    return {};
}

/// Both dialog tables use the same order for the controls and actions.
string_view control_name(int buffer) {
    switch (buffer) {
    case player_only_players:
        return "PlayerList";
    case player_only_campaigns:
        return "CampaignList";
    case player_only_player_label:
        return "PlayerName";
    case player_only_campaign_label:
        return "CampaignName";
    case player_only_edit:
        return "PlayerEditName";
    default:
        OA_CHECK(false);
        return {};
    }
}

void dialog_cases(bool combined, const auto& cases, const auto& calls, const auto& changes) {
    for (const auto& item : cases) {
        Scene s;
        s.combined = combined;
        const string_view title = item.name;
        s.sender = title.substr(0, title.find_first_of("/:"));
        if (title.ends_with("/guest"))
            s.profile.name.length = 0;
        if (s.sender == "Delete")
            s.format = item.name + title.find(':') + 1;
        s.edit.text.length = item.edit_length;
        s.edit.text.characters = item.edit_length ? 11 : 0;
        s.players.item_count = item.players_count;
        s.players.selection = item.players_selection;
        s.campaigns.item_count = item.campaigns_count;
        s.campaigns.selection = item.campaigns_selection;
        string log;
        string_view expected_prompt;
        int caret = 0;
        for (const auto& call : std::span{calls}.subspan(item.first_call, item.call_count)) {
            const auto& args = call.arguments;
            switch (static_cast<PlayerOnlyCalled>(call.called)) {
            case player_only_calls_child: {
                int id = call.result.buffer;
                if (id == -1) {
                    if (args[0].buffer == player_only_player_row)
                        id = player_only_player_label;
                    else if (args[0].buffer == player_only_campaign_row)
                        id = player_only_campaign_label;
                    else if (
                        s.sender == "Delete" ||
                        (title.ends_with("/players") && log.find("PlayerEditName ") != string::npos)
                    )
                        id = player_only_players;
                    else if (
                        title.ends_with("/campaigns") && log.find("PlayerEditName ") != string::npos
                    )
                        id = player_only_campaigns;
                    else
                        id = player_only_edit;
                    if (id == player_only_edit)
                        s.missing_edit = true;
                    else
                        s.missing = control_name(id);
                }
                log += string(control_name(id)) + " ";
                break;
            }
            case player_only_calls_row: {
                const bool player = args[0].buffer == player_only_players;
                OA_CHECK(
                    args[1].offset == (player ? item.players_selection : item.campaigns_selection)
                );
                if (call.result.buffer == -1)
                    s.missing = player ? "player" : "campaign";
                log += player ? "player " : "campaign ";
                break;
            }
            case player_only_calls_lock:
                log += "lock ";
                break;
            case player_only_calls_unlock:
                log += "unlock ";
                break;
            case player_only_calls_text:
                OA_CHECK(args[0].buffer == player_only_ui);
                OA_CHECK(args[1].offset == (call.result.buffer == player_only_ada ? 312 : 313));
                log += call.result.buffer == player_only_ada ? "Ada " : "Realm ";
                break;
            case player_only_calls_notify:
                OA_CHECK(args[0].buffer == item.self.buffer && args[1].buffer == player_only_ada);
                log += "BOD notify ";
                break;
            case player_only_calls_submit:
                OA_CHECK(
                    args[0].buffer == item.self.buffer && args[1].buffer == player_only_ada &&
                    args[2].buffer == player_only_realm
                );
                s.accepted = static_cast<uint8_t>(call.result.offset);
                log += "submit ";
                break;
            case player_only_calls_lookup:
                log += "message ";
                break;
            case player_only_calls_prompt:
                OA_CHECK(args[2].offset == 4);
                expected_prompt = question(s.format);
                log += "confirm ";
                break;
            case player_only_calls_panel:
                s.absent = call.result.buffer == -1;
                log += "BOD ";
                break;
            case player_only_calls_detach:
                log += "detach ";
                break;
            case player_only_calls_destroy:
                OA_CHECK(args[1].offset == 1);
                log += "destroy ";
                break;
            case player_only_calls_make:
                OA_CHECK(args[2].offset == 1);
                break;
            case player_only_calls_menu:
                log += "menu ";
                break;
            case player_only_calls_edit:
                OA_CHECK(args[0].buffer == player_only_edit && args[2].buffer == player_only_ada);
                caret = static_cast<int>(args[3].offset);
                log += "edit ";
                break;
            case player_only_calls_cast:
                OA_CHECK(args[0].buffer == call.result.buffer);
                break;
            case player_only_calls_assign:
            case player_only_calls_allocate:
            case player_only_calls_free:
            case player_only_calls_manager:
                break;
            }
        }
        auto expected = s.dialog;
        for (const auto& change :
             std::span{changes}.subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == item.self.buffer && change.offset == 23);
            expected.close = change.value;
        }
        auto handler = combined ? ui_handle_player_profile_clicks : ui_confirm_delete_profile;
        handler(s.dialog, {{uint32_t(item.event_kind), 17}, 0}, s.profile, player_hooks(s));
        OA_CHECK(std::memcmp(&s.dialog, &expected, sizeof expected) == 0);
        OA_CHECK(s.prompt == expected_prompt && s.edit.caret == caret);
        s.expect(log);
    }
}

void player_dialogs() {
    dialog_cases(false, player_only_cases, player_only_calls, player_only_changes);
    dialog_cases(true, with_campaign_cases, with_campaign_calls, with_campaign_changes);
    for (auto handler : {ui_confirm_delete_profile, ui_handle_player_profile_clicks}) {
        Scene s;
        s.combined = handler == ui_handle_player_profile_clicks;
        s.sender = "PlayerList";
        s.wrong_type = s.sender;
        handler(s.dialog, {{2, 17}, 0}, s.profile, player_hooks(s));
        s.expect("");
        OA_CHECK(!s.dialog.close);
        // Keep room for the terminator even in an oversized translation.
        s.wrong_type = {};
        s.sender = "Delete";
        for (const char* pattern : {"%256s", "%s %s", "Bad %q"}) {
            s.format = pattern;
            handler(s.dialog, {{2, 17}, 0}, s.profile, player_hooks(s));
            if (string_view(pattern) == "%256s")
                OA_CHECK(s.prompt == string(253, ' ') + "Ad");
            else
                OA_CHECK(s.prompt == pattern);
        }
    }
}

enum ChooseMapBuffer : int8_t {
    choose_map_chooser,
    choose_map_game,
    choose_map_mission,
    choose_map_text,
    choose_map_selected,
    choose_map_original,
    choose_map_info,
    choose_map_line,
    choose_map_view,
    choose_map_image
};

struct ChooseMapCase {
    oa::test::Ref self{};
    uint32_t mode{};
    oa::test::Ref game_mission{};
    oa::test::Ref result{};
    /// Index into choose_map_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_map_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChooseMapCalled : uint8_t {
    choose_map_calls_dialog,
    choose_map_calls_stream,
    choose_map_calls_construct,
    choose_map_calls_buffer,
    choose_map_calls_begin,
    choose_map_calls_load,
    choose_map_calls_current,
    choose_map_calls_allocate,
    choose_map_calls_child,
    choose_map_calls_cast,
    choose_map_calls_write,
    choose_map_calls_clear,
    choose_map_calls_fill,
    choose_map_calls_wrap
};

inline const auto& choose_map_cases = reference_file.cases<ChooseMapCase, 4>("choose_map");
inline const auto& choose_map_changes = reference_file.changes<32>("choose_map");
inline const auto& choose_map_calls = reference_file.calls<ChooseMapCalled, 5, 80>("choose_map");

/// A required map control must be identified before the screen stops.
void missing_map_control(Scene& s, const MapHooks& hooks, const char* name) {
    oa::test::expect_abort(string("missing map control: ") + name + "\n", [&] {
        s.missing = name;
        ui_open_map_chooser(s.chooser, s.storage, "Ada", 0, window_hooks(s), hooks);
    });
}

void map_controls() {
    Scene s;
    MapHooks h{};
    h.context = &s;
    h.construct = [](void* p, MapChooser& c, uint8_t a, uint8_t b, uint8_t d) {
        OA_CHECK(&c == &scene(p).chooser && a == 1 && b == 1 && d == 1);
        scene(p).log += "dialog ";
    };
    h.load = [](void* p, MapChooser& c, const char* file) {
        auto& f = scene(p);
        OA_CHECK(&c == &f.chooser && f.storage.lines.str().empty());
        f.log += string(file) + " ";
    };
    h.wrap = [](void* p, KingdomsWindow& view) {
        OA_CHECK(&view == &scene(p).view);
        scene(p).log += "wrap ";
    };
    h.write_template = [](void* p, std::ostream& out, KingdomsGroupBox& line) {
        auto& f = scene(p);
        OA_CHECK(&line == &f.line && line.close == 0 && f.players.hide_selection == 1);
        out << "row";
        f.log += "write ";
    };
    h.clear = [](void* p, KingdomsListBox& box) {
        auto& f = scene(p);
        OA_CHECK(&box == &f.players && f.line.close == 1);
        box.item_count = box.first_visible = box.selection = box.last_visible = 0;
        f.log += "clear ";
    };
    h.fill = [](void* p, MapChooser& c, MapStorage& storage) {
        auto& f = scene(p);
        OA_CHECK(&c == &f.chooser && &storage == &f.storage);
        OA_CHECK(f.players.item_count == 0 && storage.lines.str() == "row");
        f.log += "fill ";
    };
    missing_map_control(s, h, "MapInfo");
    missing_map_control(s, h, "LineTemplate");
    auto open = [&](uint32_t mode, int view, int lead, string_view log) {
        auto& c = s.chooser;
        c.names = c.files = {0xee, {0xee, 0xee, 0xee}, 7, 8, 9};
        s.line.close = 0;
        s.players.hide_selection = 0;
        s.storage.lines << "old";
        OA_CHECK(&ui_open_map_chooser(c, s.storage, "Ada", mode, window_hooks(s), h) == &c);
        OA_CHECK(c.view_only == view && c.selected == 11 && c.original == 12);
        for (auto items : {c.names, c.files}) {
            OA_CHECK(items.lead == lead && items.padding[0] == 0xee && items.padding[2] == 0xee);
            OA_CHECK(items.begin == 0 && items.end == 0 && items.capacity == 0);
        }
        OA_CHECK(s.storage.selected == "Ada" && s.storage.original == "Ada");
        OA_CHECK(s.line.close == 1 && s.players.hide_selection == 1);
        s.expect(log);
    };
    for (const auto& item : choose_map_cases) {
        s.missing = {};
        const bool viewer = item.mode == 0x34000002;
        OA_CHECK(viewer || item.mode == 0x23000100);
        OA_CHECK(item.result.buffer == item.self.buffer);
        // The stream and strings live in MapStorage. Only the screen services reach the hooks.
        string log;
        for (const auto& call :
             std::span{choose_map_calls}.subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case choose_map_calls_dialog:
                OA_CHECK(
                    call.arguments[1].offset == 1 && call.arguments[2].offset == 1 &&
                    call.arguments[3].offset == 1
                );
                log += "dialog ";
                break;
            case choose_map_calls_load:
                log += viewer ? "ViewMap.gui " : "ChooseMap.gui ";
                break;
            case choose_map_calls_current:
                OA_CHECK(call.arguments[0].buffer == item.game_mission.buffer);
                OA_CHECK(call.result.buffer == choose_map_text);
                break;
            case choose_map_calls_wrap:
                OA_CHECK(call.arguments[1].buffer == choose_map_view);
                log += "wrap ";
                break;
            case choose_map_calls_child:
                if (call.result.buffer == choose_map_info)
                    log += "MapInfo ";
                else if (call.result.buffer == choose_map_line)
                    log += "LineTemplate ";
                else {
                    OA_CHECK(call.result.buffer == -1 || call.result.buffer == choose_map_view);
                    if (call.result.buffer == -1)
                        s.missing = "MapView";
                    log += "MapView ";
                }
                break;
            case choose_map_calls_write:
                log += "write ";
                break;
            case choose_map_calls_clear:
                log += "clear ";
                break;
            case choose_map_calls_fill:
                log += "fill ";
                break;
            default:
                break;
            }
        }
        open(item.mode, viewer ? 2 : 0, viewer ? 52 : 35, log);
        for (const auto& change :
             std::span{choose_map_changes}.subspan(item.first_change, item.change_count)) {
            if (change.buffer == choose_map_info)
                OA_CHECK(s.players.hide_selection == change.value);
            else if (change.buffer == choose_map_line)
                OA_CHECK(s.line.close == change.value);
            else {
                OA_CHECK(
                    change.buffer == choose_map_original || change.buffer == choose_map_selected
                );
                const auto& name =
                    change.buffer == choose_map_original ? s.storage.original : s.storage.selected;
                OA_CHECK(change.offset < name.size() && name[change.offset] == change.value);
            }
        }
        s.storage.selected.clear();
        OA_CHECK(s.storage.original == "Ada");
    }
}

enum BookActionBuffer : int8_t {
    book_action_dialog,
    book_action_event,
    book_action_button,
    book_action_label,
    book_action_table,
    book_action_ada,
    book_action_realm,
    book_action_mission,
    book_action_other,
    book_action_pair,
    book_action_popup,
    book_action_shelf,
    book_action_head,
    book_action_first,
    book_action_last,
    book_action_game
};

struct BookActionCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    int32_t event_kind{};
    oa::test::Ref event_choice{};
    oa::test::Ref pair_player{};
    oa::test::Ref pair_campaign{};
    uint32_t shelf_count{};
    oa::test::Ref shelf_current{};
    oa::test::Ref first_name{};
    int32_t game_phase{};
    bool length_written{};
    uint32_t length_after{};
    /// Index into book_action_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into book_action_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BookActionCalled : uint8_t {
    book_action_calls_chapter,
    book_action_calls_refresh,
    book_action_calls_load,
    book_action_calls_multiple,
    book_action_calls_allocate,
    book_action_calls_choose,
    book_action_calls_make,
    book_action_calls_menu,
    book_action_calls_saved,
    book_action_calls_single,
    book_action_calls_key,
    book_action_calls_display,
    book_action_calls_prepare,
    book_action_calls_arm,
    book_action_calls_campaign,
    book_action_calls_map,
    book_action_calls_setup,
    book_action_calls_start,
    book_action_calls_phase,
    book_action_calls_release
};

inline const auto& book_action_cases = reference_file.cases<BookActionCase, 19>("book_action");
inline const auto& book_action_changes = reference_file.changes<10>("book_action");
inline const auto& book_action_calls = reference_file.calls<BookActionCalled, 3, 77>("book_action");

BookHooks book_hooks(Scene& s) {
    BookHooks h{};
    h.context = &s;
    h.windows = window_hooks(s);
    h.choice = [](void* p, oa_ref32 slot) {
        OA_CHECK(slot == 19);
        return scene(p).choice;
    };
    h.multiple = [](void* p, const PlayerProfile& profile) {
        OA_CHECK(&profile == &scene(p).profile);
        scene(p).log += "multiple ";
        return scene(p).combined;
    };
    h.choose_player = [](void* p) { scene(p).log += "player "; };
    h.choose_campaign = [](void* p, const char* player, const char* campaign) {
        OA_CHECK(string_view(player) == "Ada" && string_view(campaign) == "Realm");
        scene(p).log += "both ";
    };
    h.saved_games = [](void* p, int32_t mode) {
        OA_CHECK(mode == 1);
        scene(p).log += "saved ";
    };
    h.writable_characters = [](void* p, KingdomsStringObject& name) {
        auto& f = scene(p);
        OA_CHECK(&name == &f.profile.name && name.characters == 11 && name.length == 3);
        return f.account;
    };
    h.key_down = [](void* p, int32_t key) {
        OA_CHECK(key == 408);
        scene(p).log += "key ";
        return scene(p).shift;
    };
    h.restore_display = [](void* p) { scene(p).log += "switch "; };
    h.set_campaign = [](void* p, reader::SessionMarker* session, const char* name) {
        OA_CHECK(session == scene(p).session);
        scene(p).log += string(name) + " ";
    };
    h.set_mission = [](void* p, reader::SessionMarker* session, const char* name) {
        OA_CHECK(session == scene(p).session);
        scene(p).log += "map " + string(name) + " ";
    };
    h.setup = [](void* p, reader::SessionMarker* session, int32_t option) {
        OA_CHECK(session == scene(p).session && option == 0);
        scene(p).log += "setup ";
    };
    h.start = [](void* p, reader::SessionMarker* session) {
        OA_CHECK(session == scene(p).session);
        scene(p).log += "start ";
        return scene(p).accepted;
    };
    h.phase = [](void* p, int32_t phase) {
        OA_CHECK(phase == 1 && scene(p).dialog.close == 0);
        scene(p).log += "phase ";
    };
    auto& l = h.load;
    l.context = &s;
    l.make_directories = [](void* p, const char* path) {
        OA_CHECK(string_view(path) == "SavedGames\\Ada");
        scene(p).log += "directory ";
    };
    l.prepare_session = [](void* p, reader::SessionMarker* session) {
        OA_CHECK(!scene(p).session);
        scene(p).session = session;
        scene(p).log += "prepare ";
    };
    l.arm_session = [](void* p, reader::SessionMarker* session, int32_t mode) {
        OA_CHECK(session == scene(p).session && mode == 1);
        scene(p).log += "arm ";
    };
    l.load_book_files = [](void* p, const char* file, const char* detail) {
        OA_CHECK(string_view(file) == "Ada");
        if (detail)
            OA_CHECK(string_view(detail) == "Realm");
        scene(p).log += detail ? "both " : "single ";
    };
    l.refresh_window = [](void* p, reader::BookWindow* window) {
        OA_CHECK(window == &scene(p).book);
        scene(p).log += "refresh ";
    };
    l.find_static = [](void*, reader::BookWindow*, const char*, const char*) -> void* {
        return nullptr;
    };
    l.current_book = [](void* p) -> const reader::CampaignBook* { return &scene(p).campaign; };
    l.current_mission = [](void* p) -> const reader::MissionPlace* { return &scene(p).place; };
    l.loose_file_size = [](void*, const char* path) -> int32_t {
        OA_CHECK(string_view(path) == "SavedGames\\Ada\\highwaterEXPRealm.tak");
        return 0;
    };
    l.show_chapter = [](void* p, reader::BookWindow* window) {
        OA_CHECK(window == &scene(p).book);
        scene(p).log += "chapter ";
    };
    l.release_session = [](void* p, reader::SessionMarker* session) {
        OA_CHECK(session == scene(p).session);
        scene(p).session = nullptr;
        scene(p).log += "release ";
    };
    return h;
}

oa_ref32 choice_slot(oa::test::Ref ref) {
    switch (ref.buffer) {
    case -1:
        return 0;
    case book_action_ada:
        return 11;
    case book_action_realm:
        return 12;
    case book_action_mission:
        return 13;
    case book_action_other:
        return 14;
    case book_action_pair:
        return 19;
    default:
        OA_CHECK(false);
        return 0;
    }
}

void book_controls() {
    for (const auto& item : book_action_cases) {
        Scene s;
        auto& current = s.books[2].book;
        current.count = item.shelf_count;
        current.current = item.shelf_current.buffer == book_action_first ? 2 : 3;
        s.missions[2].name.characters = choice_slot(item.first_name);
        s.game.match_phase = item.game_phase;
        s.choice = {choice_slot(item.pair_player), choice_slot(item.pair_campaign)};
        s.sender = item.name;
        auto expected = current;
        auto expected_profile = s.profile;
        auto expected_dialog = s.dialog;
        char expected_name[] = "Ada";
        if (item.length_written)
            expected_profile.name.length = item.length_after;
        for (const auto& change :
             std::span{book_action_changes}.subspan(item.first_change, item.change_count)) {
            if (change.buffer == book_action_dialog) {
                OA_CHECK(change.offset == 23);
                expected_dialog.close = change.value;
            } else if (change.buffer == book_action_shelf) {
                // The two mission slots in this case occupy pages 31 and 32.
                OA_CHECK(change.offset == 37 && (change.value == 31 || change.value == 32));
                expected.current = change.value == 31 ? 2 : 3;
            } else {
                OA_CHECK(change.buffer == book_action_ada && change.offset == 0);
                expected_name[0] = static_cast<char>(change.value);
            }
        }
        string log;
        for (const auto& call :
             std::span{book_action_calls}.subspan(item.first_call, item.call_count)) {
            const auto& args = call.arguments;
            switch (call.called) {
            case book_action_calls_chapter:
                log += "chapter ";
                break;
            case book_action_calls_refresh:
                log += "refresh ";
                break;
            case book_action_calls_load:
                OA_CHECK(args[0].buffer == item.self.buffer && args[1].buffer == book_action_ada);
                OA_CHECK(args[2].buffer == book_action_realm || args[2].buffer == -1);
                log += "directory prepare arm ";
                log += args[2].buffer == -1 ? "single " : "both ";
                log += "refresh chapter release ";
                break;
            case book_action_calls_multiple:
                s.combined = static_cast<uint8_t>(call.result.offset) != 0;
                log += "multiple ";
                break;
            case book_action_calls_allocate:
                break;
            case book_action_calls_choose:
                OA_CHECK(args[1].buffer == book_action_ada && args[2].buffer == book_action_realm);
                log += "both ";
                break;
            case book_action_calls_make:
                OA_CHECK(args[2].offset == 1);
                break;
            case book_action_calls_menu:
                log += "menu ";
                break;
            case book_action_calls_saved:
                OA_CHECK(args[0].offset == 1);
                log += "saved ";
                break;
            case book_action_calls_single:
                log += "player ";
                break;
            case book_action_calls_key:
                OA_CHECK(args[0].offset == 408);
                s.shift = call.result.offset != 0;
                log += "key ";
                break;
            case book_action_calls_display:
                log += "switch ";
                break;
            case book_action_calls_prepare:
                log += "prepare ";
                break;
            case book_action_calls_arm:
                OA_CHECK(args[1].offset == 1);
                log += "arm ";
                break;
            case book_action_calls_campaign:
                OA_CHECK(args[1].buffer == book_action_realm || args[1].buffer == -3);
                log += args[1].buffer == -3 ? "IPalt.tdf " : "Realm ";
                break;
            case book_action_calls_map:
                if (args[1].buffer == book_action_mission)
                    log += "map TAKX25_DH ";
                else if (args[1].buffer == book_action_other)
                    log += "map other ";
                else {
                    OA_CHECK(args[1].buffer == -3);
                    log += "map takx26_dh ";
                }
                break;
            case book_action_calls_setup:
                OA_CHECK(args[1].offset == 0);
                log += "setup ";
                break;
            case book_action_calls_start:
                s.accepted = static_cast<uint8_t>(call.result.offset);
                log += "start ";
                break;
            case book_action_calls_phase:
                OA_CHECK(args[0].offset == 1);
                log += "phase ";
                break;
            case book_action_calls_release:
                log += "release ";
                break;
            }
        }
        ui_handle_campaign_book_clicks(
            s.dialog,
            s.book,
            s.profile,
            s.game,
            {{uint32_t(item.event_kind), 17}, choice_slot(item.event_choice)},
            {s.books, s.missions},
            book_hooks(s)
        );
        OA_CHECK(!s.session);
        OA_CHECK(std::memcmp(&expected_dialog, &s.dialog, sizeof expected_dialog) == 0);
        OA_CHECK(std::memcmp(&expected_profile, &s.profile, sizeof expected_profile) == 0);
        OA_CHECK(std::memcmp(&expected, &current, sizeof expected) == 0);
        OA_CHECK(std::memcmp(expected_name, s.account, sizeof expected_name) == 0);
        s.expect(log);
    }
}

enum MenuSoundBuffer : int8_t {
    menu_sound_cursor,
    menu_sound_game,
    menu_sound_control,
    menu_sound_ui,
    menu_sound_host,
    menu_sound_draw,
    menu_sound_table
};

struct MenuSoundCase {
    oa::test::Ref self{};
    uint32_t index{};
    uint32_t game_sound{};
    oa::test::Ref draw_table{};
    oa::test::Ref result{};
    /// Index into menu_sound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into menu_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MenuSoundCalled : uint8_t {
    menu_sound_calls_interface_manager,
    menu_sound_calls_lock,
    menu_sound_calls_drawing_manager,
    menu_sound_calls_get,
    menu_sound_calls_active,
    menu_sound_calls_cursor,
    menu_sound_calls_sound,
    menu_sound_calls_drop,
    menu_sound_calls_unlock,
    menu_sound_calls_begin,
    menu_sound_calls_push,
    menu_sound_calls_mode,
    menu_sound_calls_pop,
    menu_sound_calls_end,
    menu_sound_calls_snapshot,
    menu_sound_calls_paint
};

inline const auto& menu_sound_cases = reference_file.cases<MenuSoundCase, 2>("menu_sound");
inline const auto& menu_sound_changes = reference_file.changes<8>("menu_sound");
inline const auto& menu_sound_calls = reference_file.calls<MenuSoundCalled, 2, 29>("menu_sound");

void sound_calls() {
    Scene s;
    CursorHooks h{};
    h.context = &s;
    h.interface = interface_hooks(s);
    h.acquire = [](void* p) -> KingdomsDrawPrefix& {
        auto& f = scene(p);
        OA_CHECK(f.depth == 1);
        f.log += "get ";
        return f.draw;
    };
    h.drawing = [](void* p, KingdomsDrawPrefix& draw) {
        OA_CHECK(&draw == &scene(p).draw);
        scene(p).log += "drawing ";
        return scene(p).drawing;
    };
    h.begin = [](void* p, KingdomsDrawPrefix& draw) {
        OA_CHECK(&draw == &scene(p).draw);
        scene(p).log += "begin ";
    };
    h.push = [](void* p, KingdomsDrawPrefix& draw) {
        OA_CHECK(&draw == &scene(p).draw);
        scene(p).log += "push ";
    };
    h.mode = [](void* p, KingdomsDrawPrefix& draw, int32_t mode) {
        OA_CHECK(&draw == &scene(p).draw && mode == 4);
        scene(p).log += "mode ";
    };
    h.cursor = [](void* p, KingdomsUi& ui) -> int32_t {
        OA_CHECK(&ui == &scene(p).ui);
        scene(p).log += "cursor ";
        return 0x12345678;
    };
    h.select = [](void* p, oa_ref32 cursor) {
        OA_CHECK(scene(p).saved_cursor == 0x12345678 && cursor == 79);
        scene(p).log += "play ";
    };
    h.snapshot = [](void* p) { scene(p).log += "snapshot "; };
    h.paint = [](void* p, KingdomsUi& ui) {
        OA_CHECK(&ui == &scene(p).ui);
        scene(p).log += "paint ";
    };
    h.pop = [](void* p, KingdomsDrawPrefix& draw) {
        OA_CHECK(&draw == &scene(p).draw);
        scene(p).log += "pop ";
    };
    h.end = [](void* p, KingdomsDrawPrefix& draw) {
        OA_CHECK(&draw == &scene(p).draw);
        scene(p).log += "end ";
    };
    h.release = [](void* p) {
        OA_CHECK(scene(p).depth == 1);
        scene(p).log += "release ";
    };
    const oa_ref32 sounds[] = {0, 1, 2, 79, 5};
    for (const auto& item : menu_sound_cases) {
        string log;
        for (const auto& call :
             std::span{menu_sound_calls}.subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case menu_sound_calls_lock:
                log += "lock ";
                break;
            case menu_sound_calls_get:
                log += "get ";
                break;
            case menu_sound_calls_active:
                s.drawing = static_cast<uint8_t>(call.result.offset);
                log += "drawing ";
                break;
            case menu_sound_calls_begin:
                log += "begin ";
                break;
            case menu_sound_calls_push:
                log += "push ";
                break;
            case menu_sound_calls_mode:
                OA_CHECK(call.arguments[1].offset == 4);
                log += "mode ";
                break;
            case menu_sound_calls_snapshot:
                log += "snapshot ";
                break;
            case menu_sound_calls_paint:
                log += "paint ";
                break;
            case menu_sound_calls_pop:
                log += "pop ";
                break;
            case menu_sound_calls_end:
                log += "end ";
                break;
            case menu_sound_calls_cursor:
                OA_CHECK(call.result.offset == 0x12345678);
                log += "cursor ";
                break;
            case menu_sound_calls_sound:
                OA_CHECK(
                    call.arguments[0].offset == item.game_sound &&
                    sounds[item.index] == item.game_sound
                );
                log += "play ";
                break;
            case menu_sound_calls_drop:
                log += "release ";
                break;
            case menu_sound_calls_unlock:
                log += "unlock ";
                break;
            case menu_sound_calls_drawing_manager:
            case menu_sound_calls_interface_manager:
                break;
            }
        }
        s.saved_cursor = 0;
        OA_CHECK(item.result.buffer == item.self.buffer);
        OA_CHECK(&ui_hold_cursor(s.saved_cursor, sounds, item.index, h) == &s.saved_cursor);
        s.expect(log);
        uint32_t expected = 0;
        for (const auto& change :
             std::span{menu_sound_changes}.subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == item.self.buffer);
            expected |= uint32_t(change.value) << (8 * change.offset);
        }
        OA_CHECK(uint32_t(s.saved_cursor) == expected);
    }
}

} // namespace

void check_profiles() {
    page_edges();
    placement();
    ok_state();
    player_choice_delivery();
    player_dialogs();
    map_controls();
    book_controls();
    sound_calls();
}
