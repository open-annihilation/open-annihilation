// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks battle actions on a desktop with an owner-managed window tree.
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace menus = oa::kingdoms::ui::ingame_menus;
namespace gui = oa::kingdoms::ui::gui;
namespace front = oa::kingdoms::ui::frontend;
namespace screens = front::screens;
using namespace std::string_view_literals;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/ingame-menus/tests/cases/menu_actions_test.txt"
};

enum TailBuffer : int8_t { tail_text };

struct TailCase {
    oa::test::Ref path{};
    uint8_t text_path[20]{};
    oa::test::Ref result{};
};

inline const auto& tail_cases = reference_file.cases<TailCase, 10>("tail");

enum FilenameBuffer : int8_t { filename_text };

struct FilenameCase {
    const char* name{};
    oa::test::Ref path{};
    oa::test::Ref copy_text{};
    uint32_t result{};
    /// Index into filename_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FilenameCalled : uint8_t { filename_calls_copy };

inline const auto& filename_cases = reference_file.cases<FilenameCase, 117>("filename");
inline const auto& filename_calls = reference_file.calls<FilenameCalled, 3, 117>("filename");

enum DiplomacyBuffer : int8_t { diplomacy_menu };

struct DiplomacyCase {
    oa::test::Ref self{};
    uint32_t menu_hold{};
    /// Index into diplomacy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diplomacy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DiplomacyCalled : uint8_t {
    diplomacy_calls_restore,
    diplomacy_calls_free,
    diplomacy_calls_close
};

inline const auto& diplomacy_cases = reference_file.cases<DiplomacyCase, 2>("diplomacy");
inline const auto& diplomacy_changes = reference_file.changes<6>("diplomacy");
inline const auto& diplomacy_calls = reference_file.calls<DiplomacyCalled, 1, 4>("diplomacy");

enum ExitMenuBuffer : int8_t { exit_menu_menu };

struct ExitMenuCase {
    oa::test::Ref self{};
    uint32_t menu_hold{};
    /// Index into exit_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into exit_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExitMenuCalled : uint8_t {
    exit_menu_calls_restore,
    exit_menu_calls_free,
    exit_menu_calls_close
};

inline const auto& exit_menu_cases = reference_file.cases<ExitMenuCase, 2>("exit_menu");
inline const auto& exit_menu_changes = reference_file.changes<6>("exit_menu");
inline const auto& exit_menu_calls = reference_file.calls<ExitMenuCalled, 1, 4>("exit_menu");

struct DialogsCase {
    uint32_t unused{};
    /// Index into dialogs_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogsCalled : uint8_t {
    dialogs_calls_lock,
    dialogs_calls_acquire,
    dialogs_calls_release,
    dialogs_calls_lookup,
    dialogs_calls_cast_window,
    dialogs_calls_open_menu
};

inline const auto& dialogs_cases = reference_file.cases<DialogsCase, 5>("dialogs");
inline const auto& dialogs_calls = reference_file.calls<DialogsCalled, 5, 61>("dialogs");

enum BootsBuffer : int8_t {
    boots_panel,
    boots_game,
    boots_info,
    boots_groups,
    boots_box,
    boots_off
};

struct BootsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    oa::test::Ref game_info10{};
    oa::test::Ref game_console{};
    uint32_t box_state{};
    uint32_t box_total{};
    uint32_t off_state{};
    oa::test::Ref match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    /// Index into boots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BootsCalled : uint8_t { boots_calls_find };

inline const auto& boots_cases = reference_file.cases<BootsCase, 5>("boots");
inline const auto& boots_calls = reference_file.calls<BootsCalled, 3, 52>("boots");

enum ButtonsBuffer : int8_t {
    buttons_panel,
    buttons_click,
    buttons_source,
    buttons_text,
    buttons_game,
    buttons_info,
    buttons_groups,
    buttons_box,
    buttons_off,
    buttons_console,
    buttons_boxes
};

struct ButtonsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref note{};
    uint8_t panel_team{};
    oa::test::Ref click_source{};
    oa::test::Ref source_text{};
    oa::test::Ref source_parent{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    oa::test::Ref game_info10{};
    oa::test::Ref game_console{};
    uint32_t box_state{};
    uint32_t box_total{};
    uint32_t off_state{};
    oa::test::Ref match_ref{};
    /// Index into buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonsCalled : uint8_t {
    buttons_calls_find,
    buttons_calls_cast_window,
    buttons_calls_units,
    buttons_calls_map
};

inline const auto& buttons_cases = reference_file.cases<ButtonsCase, 9>("buttons");
inline const auto& buttons_changes = reference_file.changes<46>("buttons");
inline const auto& buttons_calls = reference_file.calls<ButtonsCalled, 5, 95>("buttons");

enum WatchBuffer : int8_t { watch_game, watch_owner, watch_settings, watch_info };

struct WatchCase {
    uint32_t choice{};
    uint8_t game_seat{};
    oa::test::Ref game_info3{};
    oa::test::Ref owner_settings{};
    uint8_t settings_modes[2]{};
    uint8_t info_flags{};
    oa::test::Ref match_ref{};
    oa::test::Ref owner_ref{};
    /// Index into watch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into watch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WatchCalled : uint8_t { watch_calls_refill, watch_calls_defeat, watch_calls_send };

inline const auto& watch_cases = reference_file.cases<WatchCase, 9>("watch");
inline const auto& watch_changes = reference_file.changes<5>("watch");
inline const auto& watch_calls = reference_file.calls<WatchCalled, 1, 5>("watch");

enum ControlBuffer : int8_t {
    control_panel,
    control_table,
    control_game,
    control_line,
    control_box
};

struct ControlCase {
    const char* name{};
    oa::test::Ref panel_table{};
    oa::test::Ref match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    uint32_t selected{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    bool selected_written{};
    uint32_t selected_after{};
    /// Index into control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ControlCalled : uint8_t {
    control_calls_lock,
    control_calls_acquire,
    control_calls_release,
    control_calls_lookup,
    control_calls_notify,
    control_calls_label,
    control_calls_allocate,
    control_calls_prompt
};

inline const auto& control_cases = reference_file.cases<ControlCase, 7>("control");
inline const auto& control_calls = reference_file.calls<ControlCalled, 4, 25>("control");

enum SaveEditBuffer : int8_t {
    save_edit_dialog,
    save_edit_event,
    save_edit_button,
    save_edit_caption,
    save_edit_edit,
    save_edit_text
};

struct SaveEditCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    oa::test::Ref dialog_edit{};
    uint32_t event_kind{};
    oa::test::Ref event_source{};
    oa::test::Ref button_caption{};
    oa::test::Ref edit_text{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    oa::test::Ref copy_text{};
    /// Index into save_edit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_edit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveEditCalled : uint8_t {
    save_edit_calls_folder,
    save_edit_calls_copy,
    save_edit_calls_allocate,
    save_edit_calls_profile,
    save_edit_calls_path,
    save_edit_calls_write
};

inline const auto& save_edit_cases = reference_file.cases<SaveEditCase, 5>("save_edit");
inline const auto& save_edit_changes = reference_file.changes<3>("save_edit");
inline const auto& save_edit_calls = reference_file.calls<SaveEditCalled, 5, 26>("save_edit");

enum WatchersBuffer : int8_t {
    watchers_panel,
    watchers_game,
    watchers_info,
    watchers_groups,
    watchers_icons,
    watchers_names,
    watchers_methods,
    watchers_watching
};

struct WatchersCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    oa::test::Ref names_calls0{};
    oa::test::Ref names_calls1{};
    oa::test::Ref names_calls2{};
    oa::test::Ref names_calls3{};
    oa::test::Ref names_calls4{};
    oa::test::Ref names_calls5{};
    oa::test::Ref names_calls6{};
    oa::test::Ref names_calls7{};
    uint32_t methods_caption{};
    oa::test::Ref match_ref{};
    uint32_t queue0{};
    uint32_t queue1{};
    uint32_t queue2{};
    bool queue0_written{};
    uint32_t queue0_after{};
    bool queue1_written{};
    uint32_t queue1_after{};
    bool queue2_written{};
    uint32_t queue2_after{};
    /// Index into watchers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into watchers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WatchersCalled : uint8_t {
    watchers_calls_find,
    watchers_calls_state,
    watchers_calls_lock,
    watchers_calls_acquire,
    watchers_calls_release,
    watchers_calls_frame,
    watchers_calls_image,
    watchers_calls_caption
};

inline const auto& watchers_cases = reference_file.cases<WatchersCase, 5>("watchers");
inline const auto& watchers_changes = reference_file.changes<37>("watchers");
inline const auto& watchers_calls = reference_file.calls<WatchersCalled, 4, 174>("watchers");

enum ControlResetBuffer : int8_t {
    control_reset_panel,
    control_reset_game,
    control_reset_info,
    control_reset_notice
};

struct ControlResetCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t panel_listed{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    oa::test::Ref match_ref{};
    /// Index into control_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ControlResetCalled : uint8_t {
    control_reset_calls_rows,
    control_reset_calls_allocate,
    control_reset_calls_message
};

inline const auto& control_reset_cases = reference_file.cases<ControlResetCase, 6>("control_reset");
inline const auto& control_reset_calls =
    reference_file.calls<ControlResetCalled, 4, 14>("control_reset");

enum DiplomacyResetBuffer : int8_t {
    diplomacy_reset_panel,
    diplomacy_reset_game,
    diplomacy_reset_info,
    diplomacy_reset_notice
};

struct DiplomacyResetCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t panel_listed{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    oa::test::Ref match_ref{};
    /// Index into diplomacy_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DiplomacyResetCalled : uint8_t {
    diplomacy_reset_calls_rows,
    diplomacy_reset_calls_allocate,
    diplomacy_reset_calls_message
};

inline const auto& diplomacy_reset_cases =
    reference_file.cases<DiplomacyResetCase, 6>("diplomacy_reset");
inline const auto& diplomacy_reset_calls =
    reference_file.calls<DiplomacyResetCalled, 4, 14>("diplomacy_reset");

template <class Case, class Changes, class T>
T changed(const Case& c, const Changes& changes, int buffer, T before) {
    auto* data = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& diff = changes[c.first_change + i];
        if (diff.buffer == buffer) {
            OA_CHECK(diff.offset < sizeof(T));
            if (diff.offset < sizeof(T))
                data[diff.offset] = diff.value;
        }
    }
    return before;
}

template <class Case, class Calls>
auto calls_for(const Case& c, const Calls& calls) {
    return std::span(calls).subspan(c.first_call, c.call_count);
}

struct Event {
    int kind{};
    int64_t value{};
    int64_t extra{};
    bool operator==(const Event&) const = default;
};

using Events = std::vector<Event>;

std::string filename_input(std::string_view label) {
    std::string input(label);
    if (label == "empty")
        input.clear();
    if (label == "high")
        input = "\x80";
    if (label == "after limit")
        input = std::string(515, 'x') + "?";
    if (label == "at limit")
        input = std::string(514, 'x') + "?";
    if (label == "space at limit")
        input = std::string(514, 'x') + " x";
    if (label == "long edit")
        input = std::string(520, 'A');
    return input;
}

void check_paths() {
    for (const auto& c : tail_cases) {
        char path[20]{};
        std::memcpy(path, c.text_path, 20);
        OA_CHECK(menus::ui_find_last_backslash(path) == c.result.offset - c.path.offset);
    }
    const menus::MenuHooks hooks{};
    for (const auto& c : filename_cases) {
        const std::string_view label = c.name;
        const auto input = filename_input(label);
        const auto storage = std::string(20, '?') + input;
        const auto* path = storage.c_str() + 20;
        const auto& copy = filename_calls[c.first_call];
        OA_CHECK(menus::ui_find_last_backslash(path) == copy.arguments[1].offset - c.path.offset);
        OA_CHECK(menus::ui_accept_filename_chars(path) == (c.result != 0));
        OA_CHECK(hooks.valid_name(hooks.context, path) == c.result);
    }
}

struct Fixture {
    gui::ToolkitHooks toolkit{};
    gui::WidgetHooks widgets{};
    screens::ScreenHooks screens{};
    screens::ScreenMenuState state{};
    front::DialogHooks dialogs{};
    menus::ActionHooks hooks{this, widgets, screens, state, dialogs};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsPlayerInfo, 11> info{};
    ui::console::ConsoleDialog console{};
    std::map<oa_ref32, uint8_t*> addresses;
    std::map<const void*, oa_ref32> refs;
    std::map<oa_ref32, std::string> names;
    std::map<oa_ref32, std::string> kinds;
    std::map<KingdomsWindow*, std::array<oa_ref32, 12>> lists;
    std::vector<std::string> matched;
    std::vector<std::string> files;
    std::vector<std::string> opened;
    std::vector<std::string> types;
    std::vector<uint32_t> allocations;
    std::array<KingdomsWindow, 9> groups{};
    std::array<std::array<KingdomsWindow, 4>, 9> boxes{};
    KingdomsWindow control{};
    screens::HelpDialog temp{};
    front::KingdomsMesgBox prompt{};
    Events events;
    bool create{};
    bool dialog_found{};
    int dialog_index{-1};
    int depth{};
    oa_ref32 next = 100;
    oa_ref32 restored{};
    KingdomsWindow* closing{};
    std::string rejection;
    std::string question;

    static Fixture& get(void* p) { return *static_cast<Fixture*>(p); }

    oa_ref32 bind(void* p) {
        const auto ref = next;
        next += 128;
        addresses[ref] = static_cast<uint8_t*>(p);
        refs[p] = ref;
        return ref;
    }

    void child(KingdomsWindow& root, KingdomsWindow& w, std::string name, std::string kind) {
        const auto ref = bind(&w);
        names[ref] = name;
        kinds[ref] = kind;
        w.name = ref;
        w.parent = refs.at(&root);
        auto& list = lists[&root];
        if (!root.children_begin) {
            root.children_begin = bind(list.data());
            for (uint32_t i = 1; i < 12; ++i)
                addresses[root.children_begin + 4 * i] = reinterpret_cast<uint8_t*>(&list[i]);
            root.children_end = root.children_begin;
        }
        list.at((root.children_end - root.children_begin) / 4) = ref;
        root.children_end += 4;
    }

    void seats(bool mixed) {
        game->local_seat = 3;
        for (int i = 0; i < 11; ++i) {
            auto& p = game->players[i];
            p.player_info = bind(&info[i]);
            p.occupied = 1;
            p.status = static_cast<uint8_t>(2 + i % 2);
            p.index = static_cast<uint8_t>(i % 10);
            std::fill_n(p.share_with, 10, uint8_t{7});
        }
        std::fill_n(console.chat_recipients, 10, uint8_t{7});
        if (mixed) {
            auto* p = game->players;
            p[0].occupied = 0;
            p[1].status = 1;
            p[2].status = 0;
            p[3].status = 4;
            p[4].index = 10;
            p[5].units_built = 1;
            info[6].flags_hi = 1;
            info[6].host = 1;
            p[7].units_built = 1;
            p[7].unit_limit = 1;
            info[8].flags_hi = 2;
        }
    }

    Fixture() {
        widgets.toolkit = &toolkit;
        widgets.context = this;
        toolkit.context = this;
        widgets.store.context = this;
        widgets.store.bytes = [](void* p, oa_ref32 ref) { return get(p).addresses.at(ref); };
        widgets.store.reference_of = [](void* p, const void* w) { return get(p).refs.at(w); };
        widgets.store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref).data(); };
        widgets.store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& f = get(p);
            f.allocations.push_back(size);
            if (!f.create)
                return 0;
            if (size == 161)
                return f.bind(&f.temp);
            if (size == 171)
                return f.bind(&f.prompt);
            if (size == 123 || size == 165)
                return size;
            return 0;
        };
        widgets.store.release = [](void* p, oa_ref32 ref) { get(p).events.push_back({1, ref}); };
        toolkit.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = get(p);
            f.types.emplace_back(kind);
            if (f.names.contains(ref))
                f.matched.push_back(f.names.at(ref));
            return f.kinds.at(ref) == kind;
        };
        dialogs.context = this;
        dialogs.find_window = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            auto& f = get(p);
            OA_CHECK(kind == "Dialog"sv);
            OA_CHECK(f.depth == 1);
            f.opened.emplace_back(name);
            if (name == "MultiPlayerControl"sv)
                f.events.push_back({control_calls_lookup});
            if (!f.dialog_found && static_cast<int>(f.opened.size()) != f.dialog_index)
                return nullptr;
            return &f.control;
        };
        hooks.open_menu = [](void* p) {
            OA_CHECK(get(p).depth == 1);
            get(p).events.push_back({dialogs_calls_open_menu});
        };
        hooks.restore = [](void* p, oa_ref32 ref) {
            auto& f = get(p);
            f.restored = f.closing->calls;
            f.events.push_back({0, ref});
        };
        hooks.share_units = [](void* p, uint8_t seat) {
            get(p).events.push_back({buttons_calls_units, seat});
        };
        hooks.share_map = [](void* p, uint8_t seat, bool v) {
            get(p).events.push_back({buttons_calls_map, seat, v});
        };
        screens.context = this;
        screens.text_lock = [](void*) -> oa_ref32 { return 32; };
        screens.text_acquire = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 32);
            ++get(p).depth;
        };
        screens.text_release = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 32);
            --get(p).depth;
        };
        screens.parent_enabled = [](void*, const KingdomsWindow& w) -> uint8_t {
            return w.enabled;
        };
        screens.release_brush = [](void*, oa_ref32 brush) { OA_CHECK(brush == 0); };
        screens.release_text = [](void*, KingdomsStringObject&) {};
        screens.release_dialog = [](void* p, KingdomsWindow& w) {
            OA_CHECK(get(p).closing == &w);
            get(p).events.push_back({2});
        };
        bind(&control);
    }
};

template <class Menu, class Cases, class Changes, class Calls>
void check_close(const Cases& cases, const Changes& changes, const Calls& calls) {
    for (const auto& c : cases) {
        Fixture f;
        Menu m{};
        m.held = c.menu_hold;
        f.closing = &m.dialog.help.window;
        const auto expected = changed(c, changes, 0, m);
        f.hooks.diplomacy_calls = 91;
        f.hooks.exit_calls = 92;
        const bool diplomacy = std::is_same_v<Menu, menus::Diplomacy>;
        const auto table = diplomacy ? 91u : 92u;
        OA_CHECK(expected.dialog.help.window.calls != 0);
        f.screens.dialog_calls = 88;
        m.destroy(f.hooks);
        Events log;
        for (const auto& call : calls_for(c, calls))
            log.push_back({call.called, call.arguments[0].offset});
        OA_CHECK(f.events == log);
        if (c.menu_hold)
            OA_CHECK(f.restored == table);
        OA_CHECK(m.dialog.help.window.calls == 88);
        OA_CHECK(
            std::memcmp(
                reinterpret_cast<const uint8_t*>(&m) + sizeof(oa_ref32),
                reinterpret_cast<const uint8_t*>(&expected) + sizeof(oa_ref32),
                sizeof m - sizeof(oa_ref32)
            ) == 0
        );
    }
}

void check_dialogs() {
    for (const auto& c : dialogs_cases) {
        Fixture f;
        Events expected;
        int index = 0;
        for (const auto& call : calls_for(c, dialogs_calls)) {
            if (call.called == dialogs_calls_lookup) {
                ++index;
                if (call.result.offset)
                    f.dialog_index = index;
            }
            if (call.called == dialogs_calls_open_menu)
                expected.push_back({call.called});
        }
        const char* type = f.dialog_index == 1   ? "GameInformation"
                           : f.dialog_index == 2 ? "Diplomacy"
                                                 : "SaveLoadGame";
        f.kinds[f.refs.at(&f.control)] = type;
        menus::ui_lookup_ingame_dialogs(f.hooks);
        OA_CHECK(
            (f.opened ==
             std::vector<std::string>{"GameInformation", "Diplomacy", "SaveGame", "LoadGame"})
        );
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.events == expected);
        if (f.dialog_index > 0)
            OA_CHECK(f.types == std::vector<std::string>{type});
    }
}

template <class Case>
void check_queue(const Case& c, const menus::BootQueue& queue) {
    uint32_t words[3]{};
    std::memcpy(words, queue.seats, 12);
    OA_CHECK(words[0] == (c.queue0_written ? c.queue0_after : c.queue0));
    OA_CHECK(words[1] == (c.queue1_written ? c.queue1_after : c.queue1));
    OA_CHECK(words[2] == (c.queue2_written ? c.queue2_after : c.queue2));
}

void check_boots() {
    for (const auto& c : boots_cases) {
        Fixture f;
        f.seats(c.name == "mixed"sv);
        menus::BootQueue queue{};
        KingdomsWindow root{};
        f.bind(&root);
        std::memcpy(queue.seats, &c.queue0, 4);
        const int count = c.name == "missing"sv || c.name == "resume"sv ? 1 : 9;
        for (int i = 0; i < count; ++i) {
            auto& row = f.groups[i];
            f.child(root, row, std::to_string(i), "GroupBox");
            auto& check = f.boxes[i][0];
            f.child(row, check, "BootPlayer", "CheckBox");
            check.state_index = static_cast<int32_t>(
                (c.name == "off"sv || (c.name == "mixed"sv && i == 1)) ? c.off_state : c.box_state
            );
        }
        std::vector<std::string> matches;
        for (const auto& call : calls_for(c, boots_calls)) {
            if (call.result.buffer == boots_groups)
                matches.push_back(std::to_string(call.result.offset / 128));
            if (call.result.buffer == boots_box || call.result.buffer == boots_off)
                matches.emplace_back("BootPlayer");
        }
        menus::ui_checked_boot_seats(root, *f.game, queue, f.hooks);
        OA_CHECK(f.matched == matches);
        check_queue(c, queue);
    }
}

/// One seat of a Control case. The rest of its record is the same in every case.
struct ControlSeat {
    uint8_t occupied{};
    uint8_t status{};
    uint8_t index{};
    uint32_t units_built{};
    uint16_t unit_limit{};
    uint8_t side{};
    uint8_t colour{};
    uint8_t host{};
    uint8_t flags{};
    uint8_t flags_hi{};
};

/// The seats and the number of rows each recorded case was given.
struct ControlInput {
    uint8_t local{};
    int rows{7};
    bool watching{true};
    std::vector<ControlSeat> seats;
};

ControlInput control_input(std::string_view name) {
    constexpr uint8_t here = 1, away = 2, guest = 3;
    if (name == "host")
        return {
            .seats = {
                {1, here, 0, 0, 40, 0, 0, 1, 1, 0},
                {1, guest, 1, 0, 40, 1, 4},
                {1, away, 2, 9, 40, 2, 7},
                {1, guest, 3, 0, 40, 4, 9, 0, 0, 1}
            }
        };
    if (name == "mixed")
        return {
            .local = 2,
            .seats = {
                {1, here, 0, 0, 40, 3, 2},
                {0, guest, 1, 0, 40},
                {1, guest, 2, 0, 40, 1, 1},
                {1, 4, 3, 0, 40},
                {1, guest, 10, 0, 40},
                {1, guest, 5, 5, 0},
                {1, guest, 6, 0, 40, 2, 6, 1},
                {1, guest, 7, 0, 0, 4, 5},
                {1, 0, 8, 0, 40},
                {1, away, 9, 0, 40, 3, 8}
            }
        };
    if (name == "alone")
        return {.seats = {{1, here, 0, 0, 40, 0, 0, 1}}};
    ControlInput all;
    const bool full = name == "full";
    all.local = full ? 4 : 1;
    all.rows = full ? 9 : 2;
    all.watching = !full;
    for (uint8_t i = 0; i < (full ? 10 : 5); ++i)
        all.seats.push_back({1, guest, i, 0, 40, static_cast<uint8_t>(full ? i % 5 : 1), i});
    return all;
}

void check_control_rows() {
    constexpr const char* sides[] = {"ara", "tar", "ver", "zon", "cre"};
    for (const auto& c : watchers_cases) {
        Fixture f;
        const auto input = control_input(c.name);
        f.game->local_seat = input.local;
        for (size_t i = 0; i < std::size(sides); ++i) {
            auto& side = f.game->sides[i];
            std::snprintf(side.nameprefix, sizeof side.nameprefix, "%s", sides[i]);
            // A side that players take has a monarch, so one who watches keeps the logo.
            std::snprintf(side.commander, sizeof side.commander, "%sKING", sides[i]);
        }
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            auto& p = f.game->players[i];
            p.player_info = f.bind(&f.info[i]);
            p.index = static_cast<uint8_t>(i);
            if (i >= input.seats.size())
                continue;
            const auto& given = input.seats[i];
            p.occupied = given.occupied;
            p.status = given.status;
            p.index = given.index;
            p.units_built = given.units_built;
            p.unit_limit = given.unit_limit;
            std::snprintf(p.name, sizeof p.name, "Player%zu", i);
            auto& info = f.info[i];
            info.side = given.side;
            info.colour = given.colour;
            info.host = given.host;
            info.flags = given.flags;
            info.flags_hi = given.flags_hi;
        }

        menus::ControlDialog dialog{};
        auto& root = dialog.dialog.help.window;
        f.bind(&root);
        KingdomsWindow watching{};
        if (input.watching) {
            f.child(root, watching, "Watching", "CheckBox");
            watching.state_count = 5;
        }
        std::array<std::array<int32_t, 2>, 9> faces{};
        for (int i = 0; i < input.rows; ++i) {
            auto& row = f.groups[static_cast<size_t>(i)];
            row.enabled = 5;
            f.child(root, row, std::to_string(i), "GroupBox");
            auto& icon = f.boxes[static_cast<size_t>(i)][0];
            f.child(row, icon, "PlayerIcon", "Static");
            auto& face = faces[static_cast<size_t>(i)];
            face = {-1, -1};
            icon.state_count = 2;
            icon.frame_begin = f.bind(face.data());
            f.addresses[icon.frame_begin + 4] = reinterpret_cast<uint8_t*>(&face[1]);
            f.child(row, f.boxes[static_cast<size_t>(i)][1], "PlayerName", "Static");
        }

        struct Shown {
            Fixture& f;
            std::vector<std::string> pictures{};
            std::vector<int64_t> captions{};
        } shown{f};

        menus::AllianceHooks hooks{};
        hooks.context = &shown;
        hooks.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *reinterpret_cast<KingdomsPlayerInfo*>(
                static_cast<Shown*>(p)->f.addresses.at(ref)
            );
        };
        hooks.frame_id =
            [](void* p, const char* file, const char* sequence, int32_t frame, int32_t flags) {
                OA_CHECK(file == "teamlogos.gaf"sv);
                auto& found = static_cast<Shown*>(p)->pictures;
                found.push_back(
                    std::string(sequence) + ' ' + std::to_string(frame) + ' ' +
                    std::to_string(flags)
                );
                return static_cast<int32_t>(699 + found.size());
            };
        f.toolkit.add_image = [](void*, int32_t) {};
        f.screens.context = &shown;
        f.screens.text_lock = [](void*) -> oa_ref32 { return 1; };
        f.screens.text_acquire = [](void* p, oa_ref32) { ++static_cast<Shown*>(p)->f.depth; };
        f.screens.text_release = [](void* p, oa_ref32) { --static_cast<Shown*>(p)->f.depth; };
        f.screens.set_caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            auto& at = *static_cast<Shown*>(p);
            at.captions.push_back(at.f.refs.at(&w));
            at.captions.push_back(text - reinterpret_cast<const char*>(at.f.game.get()));
            at.captions.push_back(style);
        };

        std::vector<std::string> pictures;
        std::vector<int64_t> captions;
        std::map<int64_t, int32_t> images;
        int32_t state = 0;
        for (const auto& call : calls_for(c, watchers_calls)) {
            const auto& args = call.arguments;
            if (call.called == watchers_calls_state)
                state = static_cast<int32_t>(args[1].offset);
            if (call.called == watchers_calls_frame)
                pictures.push_back(
                    ' ' + std::to_string(args[2].offset) + ' ' + std::to_string(args[3].offset)
                );
            if (call.called == watchers_calls_image) {
                OA_CHECK(args[1].offset == 1);
                images[args[0].offset / 128] = static_cast<int32_t>(args[2].offset);
            }
            if (call.called == watchers_calls_caption) {
                const auto row = static_cast<size_t>(args[0].offset / 128);
                captions.push_back(f.refs.at(&f.boxes[row][1]));
                captions.push_back(args[1].offset);
                captions.push_back(args[2].offset);
            }
        }

        menus::BootQueue queue{};
        const uint32_t before[] = {c.queue0, c.queue1, c.queue2};
        std::memcpy(queue.seats, before, sizeof before);
        const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
        menus::ui_bind_watcher_row(dialog, *f.game, queue, records, f.screens, hooks);

        OA_CHECK(f.depth == 0);
        OA_CHECK(watching.state_index == state);
        OA_CHECK(shown.captions == captions);
        OA_CHECK(shown.pictures.size() == pictures.size());
        for (size_t i = 0; i < std::min(shown.pictures.size(), pictures.size()); ++i) {
            // The picture's sequence is named after the side of the seat whose name the row shows.
            const auto seat =
                (static_cast<size_t>(captions[3 * i + 1]) - offsetof(KingdomsGame, players)) /
                sizeof(KingdomsPlayer);
            OA_CHECK(
                shown.pictures[i] ==
                sides[input.seats[seat].side] + std::string("team") + pictures[i]
            );
        }
        for (int64_t i = 0; i < input.rows; ++i)
            OA_CHECK(faces[static_cast<size_t>(i)][1] == (images.contains(i) ? images[i] : -1));
        std::array<uint8_t, 9> enabled{};
        enabled.fill(5);
        std::array<uint8_t, sizeof dialog.watcher> watcher{};
        for (const auto& change :
             std::span(watchers_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == watchers_groups)
                enabled.at(change.offset / 128) = change.value;
            else
                watcher.at(change.offset - offsetof(menus::ControlDialog, watcher)) = change.value;
        }
        for (int i = 0; i < input.rows; ++i)
            OA_CHECK(f.groups[static_cast<size_t>(i)].enabled == enabled[static_cast<size_t>(i)]);
        OA_CHECK(std::ranges::equal(dialog.watcher, watcher));
        check_queue(c, queue);
    }
}

void check_buttons() {
    for (const auto& c : buttons_cases) {
        Fixture f;
        const std::string_view name = c.name;
        f.seats(name == "Ok");
        menus::Diplomacy m{};
        m.team_victory = c.panel_team;
        m.group[1] = 'X';
        auto& root = m.dialog.help.window;
        f.bind(&root);
        const int count = name == "Short" ? 2 : name == "Missing" ? 1 : 8;
        const bool share = name == "Short" || name == "ShareUnits";
        constexpr const char* labels[] = {"Chat", "ShareUnits", "AutoShareMana", "ShareMapAndLOS"};
        for (int i = 0; i < count; ++i) {
            auto& row = f.groups[i];
            f.child(root, row, std::to_string(i), "GroupBox");
            for (int j = 0; j < 4; ++j) {
                auto& box = f.boxes[i][j];
                f.child(row, box, labels[j], "CheckBox");
                box.state_count = 5;
                box.state_index =
                    static_cast<int32_t>(share || (i + j) % 3 == 0 ? c.box_state : c.off_state);
            }
        }
        auto& source = f.control;
        const auto button_name = f.refs.at(&source);
        source.name = button_name;
        f.names[button_name] = share                                 ? "ShareUnits"
                               : name == "Full" || name == "Missing" ? "Ok"
                                                                     : c.name;
        source.parent = count > 1 ? f.refs.at(&f.groups[1]) : 0;
        const auto panel = changed(c, buttons_changes, buttons_panel, m);
        const auto game = changed(c, buttons_changes, buttons_game, *f.game);
        const auto console = changed(c, buttons_changes, buttons_console, f.console);
        std::array<uint8_t, 1024> checks{};
        for (int i = 0; i < 8; ++i) {
            checks[i * 128 + 60] = 4;
            checks[i * 128 + 64] = 5;
        }
        const auto boxes = changed(c, buttons_changes, buttons_boxes, checks);
        Events expected;
        for (const auto& call : calls_for(c, buttons_calls)) {
            if (call.called == buttons_calls_map || call.called == buttons_calls_units)
                expected.push_back(
                    {call.called, call.arguments[0].offset, call.arguments[1].offset}
                );
        }
        menus::ui_handle_diplomacy_buttons(m, {1, source.name}, *f.game, f.console, f.hooks);
        OA_CHECK(std::memcmp(&m, &panel, sizeof m) == 0);
        OA_CHECK(std::memcmp(&game, f.game.get(), sizeof game) == 0);
        OA_CHECK(std::memcmp(&console, &f.console, sizeof console) == 0);
        OA_CHECK(f.events == expected);
        if (share) {
            for (int i = 0; i < count; ++i)
                OA_CHECK(f.boxes[i][1].state_index == boxes[i * 128 + 60]);
        }
    }
}

/// The four seats of a case about a changed number of players: the local player and three guests.
std::array<ControlSeat, 4> reset_seats(std::string_view name) {
    constexpr uint8_t here = 1, guest = 3;
    std::array<ControlSeat, 4> seats{{
        {1, here, 0, 0, 40},
        {1, guest, 1, 0, 40},
        {1, guest, 2, 0, 40},
        {1, guest, 3, 0, 40},
    }};
    if (name == "one left" || name == "no room for the notice")
        seats[1] = {0, 0, 1, 0, 40};
    if (name == "one watches")
        seats[3].flags_hi = OA_KINGDOMS_INFO_HI_OPEN;
    if (name == "one beaten")
        seats[1] = {1, guest, 1, 5, 0};
    return seats;
}

/// Runs a box's check of the players over recorded cases: whether it fills the
/// rows, and the notice it opens after that.
template <class Case, class Calls, class Run>
void check_reset(std::span<const Case> cases, const Calls& calls, std::string_view word, Run run) {
    // The calls' numbers, the same in both sets of cases.
    static constexpr int64_t rows = 0, allocate = 1, message = 2;
    for (const auto& c : cases) {
        Fixture f;
        const auto seats = reset_seats(c.name);
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            auto& p = f.game->players[i];
            p.player_info = f.bind(&f.info[i]);
            if (i >= seats.size())
                continue;
            p.occupied = seats[i].occupied;
            p.status = seats[i].status;
            p.index = seats[i].index;
            p.units_built = seats[i].units_built;
            p.unit_limit = seats[i].unit_limit;
            f.info[i].flags_hi = seats[i].flags_hi;
        }
        Events expected;
        for (const auto& call : calls_for(c, calls)) {
            const auto& args = call.arguments;
            if (call.called == rows)
                expected.push_back({rows});
            else if (call.called == allocate) {
                f.create = call.result.offset == 0 && call.result.buffer >= 0;
                expected.push_back({allocate, args[0].offset});
            } else
                expected.push_back({message, args[2].offset, args[3].offset});
        }
        // Filling the rows takes the text lock once.
        f.screens.text_acquire = [](void* p, oa_ref32) {
            ++Fixture::get(p).depth;
            Fixture::get(p).events.push_back({rows});
        };
        f.widgets.store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& at = Fixture::get(p);
            OA_CHECK(at.depth == 0);
            at.events.push_back({allocate, size});
            return at.create ? at.bind(&at.prompt) : 0;
        };
        f.dialogs.prepare_box = [](void*, front::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        f.dialogs.fill_box = [](void* p,
                                front::KingdomsMesgBox* box,
                                const char* text,
                                int32_t kind,
                                void (*answer)(int32_t)) {
            auto& at = Fixture::get(p);
            OA_CHECK(box == &at.prompt);
            at.question = text;
            at.events.push_back({message, kind, answer != nullptr});
        };
        menus::AllianceHooks hooks{};
        hooks.context = &f;
        hooks.info = [](void* p, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *reinterpret_cast<KingdomsPlayerInfo*>(Fixture::get(p).addresses.at(ref));
        };
        run(f, c.panel_listed, hooks, !expected.empty());
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.events == expected);
        OA_CHECK(f.question == (f.create ? word : std::string_view{}));
    }
}

void check_resets() {
    check_reset(
        std::span<const ControlResetCase>(control_reset_cases),
        control_reset_calls,
        "CONTROL_RESET_AFTER_PLAYER_NUM_CHANGE",
        [](Fixture& f, int32_t listed, const menus::AllianceHooks& hooks, bool filled) {
            menus::ControlDialog dialog{};
            f.bind(&dialog.dialog.help.window);
            std::memcpy(dialog.watcher + 1, &listed, sizeof listed);
            menus::BootQueue queue{"R2"};
            const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
            menus::ui_reset_control_for_players(
                dialog, *f.game, queue, records, f.screens, hooks, f.dialogs
            );
            OA_CHECK(queue.seats == (filled ? ""sv : "R2"sv));
        }
    );
    check_reset(
        std::span<const DiplomacyResetCase>(diplomacy_reset_cases),
        diplomacy_reset_calls,
        "DIPLOMACY_RESET_AFTER_PLAYER_NUM_CHANGE",
        [](Fixture& f, int32_t listed, const menus::AllianceHooks& hooks, bool) {
            menus::Diplomacy dialog{};
            f.bind(&dialog.dialog.help.window);
            dialog.listed = listed;
            const gui::DesktopRecords records{f.widgets.store, f.toolkit, 0};
            menus::ui_reset_diplomacy_for_players(
                dialog, *f.game, f.console, records, f.screens, hooks, f.dialogs
            );
        }
    );
}

void check_control() {
    for (const auto& c : control_cases) {
        Fixture f;
        menus::BootQueue queue{};
        std::memcpy(queue.seats, &c.queue0, 4);
        queue.selected = static_cast<int32_t>(c.selected);
        for (int i = 0; i < 10; ++i)
            std::snprintf(f.game->players[i].name, sizeof f.game->players[i].name, "seat%d", i);
        Events expected;
        std::vector<uint32_t> allocations;
        for (auto& call : calls_for(c, control_calls)) {
            switch (call.called) {
            case control_calls_lookup:
                f.dialog_found = call.result.buffer == control_panel;
                expected.push_back({control_calls_lookup});
                break;
            case control_calls_allocate:
                f.create = call.result.buffer == control_box;
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            case control_calls_prompt:
                expected.push_back({call.called, call.arguments[2].offset});
                break;
            case control_calls_label:
            case control_calls_notify:
                expected.push_back({call.called});
                break;
            default:
                break;
            }
        }
        f.toolkit.notify = [](void* p, oa_ref32 slot, const gui::WindowNotify* note) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(slot == ctx.refs.at(&ctx.control));
            OA_CHECK(ctx.depth == 1);
            OA_CHECK(note->code == 201 && note->source == 0 && note->value == 0);
            ctx.events.push_back({control_calls_notify});
        };
        f.rejection = c.name == "long"sv ? std::string(506, 'x') + "%s" : "Reject %s?";
        f.dialogs.lookup = [](void* p, const char* key) {
            OA_CHECK(key == "REJECT_PLAYER"sv);
            Fixture::get(p).events.push_back({control_calls_label});
            return Fixture::get(p).rejection.c_str();
        };
        f.hooks.reject_answer = [](int32_t) {};
        f.dialogs.prepare_box = [](void*, front::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        f.dialogs.fill_box = [](void* p,
                                front::KingdomsMesgBox* box,
                                const char* text,
                                int32_t kind,
                                void (*answer)(int32_t)) {
            auto& ctx = Fixture::get(p);
            OA_CHECK(box == &ctx.prompt && answer == ctx.hooks.reject_answer);
            ctx.events.push_back({control_calls_prompt, kind});
            ctx.question = text;
        };
        menus::ui_open_control_or_reject(queue, *f.game, f.hooks);
        check_queue(c, queue);
        OA_CHECK(
            queue.selected ==
            static_cast<int32_t>(c.selected_written ? c.selected_after : c.selected)
        );
        if (!f.opened.empty()) {
            OA_CHECK(f.opened == std::vector<std::string>{"MultiPlayerControl"});
        }
        OA_CHECK(f.depth == 0);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(f.events == expected);
        if (c.name == "long"sv)
            OA_CHECK(f.question == std::string(506, 'x') + "seat3");
        else if (f.create)
            OA_CHECK(f.question == (c.name == "prompt"sv ? "Reject seat3?" : "Reject seat0?"));
    }
}

void check_watch() {
    for (const auto& c : watch_cases) {
        Fixture f;
        f.seats(false);
        f.game->local_seat = c.game_seat;
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_modes[0];
        settings.mapping_on = c.settings_modes[1];
        auto& info = f.info[c.game_seat];
        info.flags_hi = c.info_flags;
        const auto player = changed(c, watch_changes, watch_info, info);
        const auto options = changed(c, watch_changes, watch_settings, settings);
        f.hooks.refill_sight = [](void* p) {
            Fixture::get(p).events.push_back({watch_calls_refill});
        };
        f.hooks.close_defeat = [](void* p) {
            Fixture::get(p).events.push_back({watch_calls_defeat});
        };
        f.hooks.send_setup = [](void* p) { Fixture::get(p).events.push_back({watch_calls_send}); };
        menus::ui_apply_watch_game_result(
            static_cast<int32_t>(c.choice), *f.game, settings, f.hooks
        );
        OA_CHECK(std::memcmp(&settings, &options, sizeof options) == 0);
        OA_CHECK(std::memcmp(&player, &info, sizeof player) == 0);
        Events expected;
        for (auto& call : calls_for(c, watch_calls))
            expected.push_back({call.called});
        OA_CHECK(f.events == expected);
    }
}

// Exercise the save click with the menu owner's default name check.
void check_save_edit() {
    for (const auto& c : save_edit_cases) {
        Fixture f;
        menus::MenuHooks hooks{};
        hooks.context = &f;
        hooks.make_folder = [](void* p, const char*) {
            Fixture::get(p).events.push_back({save_edit_calls_folder});
        };
        hooks.save_path = [](void* p, char (&)[256], const char*, const char* name, const char*) {
            auto& ctx = Fixture::get(p);
            ctx.files.emplace_back(name);
            ctx.events.push_back({save_edit_calls_path});
        };
        hooks.write_summary = [](void* p, const char*, const char*, int32_t flag) {
            Fixture::get(p).events.push_back({save_edit_calls_write, flag});
        };
        gui::DesktopRecords records{f.widgets.store, f.toolkit, f.widgets.desktop};
        KingdomsMatchSettings settings{};
        menus::Menus owner{*f.game, settings, f.state, f.screens, f.dialogs, records, hooks};
        menus::SaveLoadGame dialog{};
        KingdomsSingleEdit edit{};
        auto input = filename_input(c.name);
        OA_CHECK(input.size() == c.edit_length);
        edit.text.characters = f.bind(input.data());
        edit.text.length = c.edit_length;
        edit.text.capacity = c.edit_capacity;
        dialog.edit = f.bind(&edit);
        const auto source = f.refs.at(&f.control);
        f.control.name = source;
        f.names[source] = "SaveGame";
        const auto expected = changed(c, save_edit_changes, save_edit_dialog, dialog);
        Events calls;
        std::vector<uint32_t> allocations;
        std::vector<std::string> files;
        for (const auto& call : calls_for(c, save_edit_calls)) {
            switch (call.called) {
            case save_edit_calls_folder:
                calls.push_back({call.called});
                break;
            case save_edit_calls_path:
                OA_CHECK(
                    call.arguments[3].buffer == c.edit_text.buffer &&
                    call.arguments[3].offset == c.edit_text.offset
                );
                files.push_back(input);
                calls.push_back({call.called});
                break;
            case save_edit_calls_write:
                calls.push_back({call.called, call.arguments[2].offset});
                break;
            case save_edit_calls_allocate:
                allocations.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                break;
            default:
                break;
            }
        }
        menus::ui_commit_save_name(dialog, {c.event_kind, source}, owner);
        OA_CHECK(f.events == calls);
        OA_CHECK(f.files == files);
        OA_CHECK(f.allocations == allocations);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
    }
}

} // namespace

int main() {
    check_paths();
    check_save_edit();
    check_close<menus::Diplomacy>(diplomacy_cases, diplomacy_changes, diplomacy_calls);
    check_close<menus::ChooseExitMenu>(exit_menu_cases, exit_menu_changes, exit_menu_calls);
    check_dialogs();
    check_boots();
    check_control_rows();
    check_resets();
    check_buttons();
    check_control();
    check_watch();
    return oa::test::check_exit_status();
}
