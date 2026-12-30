// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle screen menus, command displays and order dispatch.
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::hud;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/commands_test.txt"
};

enum ButtonArtBuffer : int8_t { button_art_build };

struct ButtonArtCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into button_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonArtCalled : uint8_t { button_art_calls_load };

inline const auto& button_art_cases = reference_file.cases<ButtonArtCase, 1>("button_art");
inline const auto& button_art_changes = reference_file.changes<49>("button_art");
inline const auto& button_art_calls = reference_file.calls<ButtonArtCalled, 2, 1>("button_art");

enum HideBuildBuffer : int8_t {
    hide_build_build,
    hide_build_tree,
    hide_build_slots,
    hide_build_titles,
    hide_build_methods
};

struct HideBuildCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref parent{};
    /// Index into hide_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hide_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HideBuildCalled : uint8_t { hide_build_calls_place };

inline const auto& hide_build_cases = reference_file.cases<HideBuildCase, 3>("hide_build");
inline const auto& hide_build_changes = reference_file.changes<17>("hide_build");
inline const auto& hide_build_calls = reference_file.calls<HideBuildCalled, 2, 2>("hide_build");

enum HideCommandsBuffer : int8_t {
    hide_commands_tree,
    hide_commands_slots,
    hide_commands_titles,
    hide_commands_frames
};

struct HideCommandsCase {
    const char* name{};
    oa::test::Ref parent{};
    /// Index into hide_commands_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& hide_commands_cases = reference_file.cases<HideCommandsCase, 3>("hide_commands");
inline const auto& hide_commands_changes = reference_file.changes<65>("hide_commands");

enum PressCommandBuffer : int8_t { press_command_control, press_command_methods };

struct PressCommandCase {
    oa::test::Ref target{};
    int32_t control_left{};
    int32_t control_top{};
    /// Index into press_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PressCommandCalled : uint8_t { press_command_calls_down, press_command_calls_up };

inline const auto& press_command_cases = reference_file.cases<PressCommandCase, 2>("press_command");
inline const auto& press_command_calls =
    reference_file.calls<PressCommandCalled, 2, 2>("press_command");

enum ShortcutBuffer : int8_t {
    shortcut_tree,
    shortcut_slots,
    shortcut_titles,
    shortcut_frames,
    shortcut_word,
    shortcut_game,
    shortcut_summary
};

struct ShortcutCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref key{};
    int32_t tree_toggle{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into shortcut_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shortcut_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShortcutCalled : uint8_t {
    shortcut_calls_service,
    shortcut_calls_lock,
    shortcut_calls_find,
    shortcut_calls_cast,
    shortcut_calls_click,
    shortcut_calls_unlock
};

inline const auto& shortcut_cases = reference_file.cases<ShortcutCase, 21>("shortcut");
inline const auto& shortcut_changes = reference_file.changes<1>("shortcut");
inline const auto& shortcut_calls = reference_file.calls<ShortcutCalled, 5, 144>("shortcut");

enum ShowCommandsBuffer : int8_t {
    show_commands_tree,
    show_commands_slots,
    show_commands_titles,
    show_commands_frames,
    show_commands_summary,
    show_commands_text
};

struct ShowCommandsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref parent{};
    uint32_t summary_fire{};
    uint32_t summary_move{};
    uint32_t summary_stance{};
    uint32_t summary_active{};
    uint32_t summary_weapon{};
    uint32_t summary_mask{};
    uint32_t summary_cloak{};
    uint8_t summary_flags[9]{};
    /// Index into show_commands_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_commands_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShowCommandsCalled : uint8_t {
    show_commands_calls_retain,
    show_commands_calls_release,
    show_commands_calls_help,
    show_commands_calls_finish
};

inline const auto& show_commands_cases = reference_file.cases<ShowCommandsCase, 9>("show_commands");
inline const auto& show_commands_changes = reference_file.changes<443>("show_commands");
inline const auto& show_commands_calls =
    reference_file.calls<ShowCommandsCalled, 2, 41>("show_commands");

/// Checks every byte, including those that should stay unchanged.
template <class T, class Case, class Changes>
void compare_record(
    const T& actual, T expected, const Case& row, const Changes& changes, int buffer
) {
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T))
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
    }
    if (std::memcmp(&actual, &expected, sizeof(T)) != 0) {
        for (size_t i = 0; i < sizeof(T); ++i) {
            if (reinterpret_cast<const uint8_t*>(&actual)[i] !=
                reinterpret_cast<const uint8_t*>(&expected)[i]) {
                std::fprintf(
                    stderr,
                    "Buffer %d, case starting at change %u, byte %zu differs (%u, expected %u)\n",
                    buffer,
                    row.first_change,
                    i,
                    reinterpret_cast<const uint8_t*>(&actual)[i],
                    reinterpret_cast<const uint8_t*>(&expected)[i]
                );
                break;
            }
        }
    }
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

constexpr const char* command_names[] = {"UnitMenu",        "MOVE",
                                         "PATROL",          "ATTACK",
                                         "GUARD",           "STOP",
                                         "STOP_backing",    "LOAD",
                                         "UNLOAD",          "HEAL",
                                         "CLEAR",           "LOAD_backing",
                                         "UNLOAD_backing",  "MOVEORD",
                                         "MOVEORD_backing", "FIREORD",
                                         "FIREORD_backing", "Offensive",
                                         "Defensive",       "Passive",
                                         "ONOFF",           "Active",
                                         "Inactive",        "CLOAK",
                                         "Cloaked",         "Uncloaked",
                                         "PrimaryWeapon",   "SecondaryWeapon",
                                         "SpecialWeapon",   "ONOFFCLOAK_backing",
                                         "RECLAIM",         "REPAIR",
                                         "CAPTURE",         "CrystalBall",
                                         "HELPtext",        "PositiveM",
                                         "NegativeM"};

struct MenuTree {
    static constexpr oa_ref32 windows = 4352, slots = 10240, frames = 11000, text = 12000;
    std::array<KingdomsWindow, std::size(command_names) + 1> tree{};
    std::array<oa_ref32, std::size(command_names)> entries{};
    std::array<std::string, std::size(command_names)> names{};
    std::array<int32_t, 12> pictures{};
    char label[4]{"Ice"};
    CommandUi ui{};
    CommandSummary summary{};
    BuildMenu build{};
    std::string path{};
    std::vector<ShowCommandsCalled> actions{};
    std::vector<int32_t> handles{};
    std::vector<gui::WindowMessage> messages{};
    std::vector<oa_ref32> clicked{};
    std::vector<ShortcutCalled> route{};
    unsigned placements{};
    KingdomsUiBlock screen_record{};
    std::vector<std::pair<int32_t, int32_t>> sizes{};

    static MenuTree& get(void* p) { return *static_cast<MenuTree*>(p); }

    MenuTree() {
        ui.context = this;
        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            auto& t = get(p);
            if (ref == 42)
                return reinterpret_cast<uint8_t*>(&t.screen_record);
            if (ref == text)
                return reinterpret_cast<uint8_t*>(t.label);
            if (ref >= frames)
                return reinterpret_cast<uint8_t*>(t.pictures.data()) + (ref - frames);
            if (ref >= slots)
                return reinterpret_cast<uint8_t*>(t.entries.data()) + (ref - slots);
            return reinterpret_cast<uint8_t*>(t.tree.data()) + (ref - windows);
        };
        ui.store.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& t = get(p);
            return windows + static_cast<oa_ref32>(
                                 (static_cast<const KingdomsWindow*>(record) - t.tree.data()) * 121
                             );
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref - 1).data(); };
        ui.hooks.context = this;
        ui.hooks.add_image = [](void* p, int32_t image) {
            get(p).actions.push_back(show_commands_calls_retain);
            get(p).handles.push_back(image);
        };
        ui.hooks.release_image = [](void* p, int32_t image) {
            get(p).actions.push_back(show_commands_calls_release);
            get(p).handles.push_back(image);
        };
        ui.hooks.create_text = [](void* p, const char* value, int32_t style) {
            get(p).actions.push_back(show_commands_calls_help);
            OA_CHECK(std::string_view(value) == "Ice");
            OA_CHECK(style == 0);
            return 99;
        };
        ui.lock = [](void* p) -> oa_ref32 {
            get(p).route.push_back(shortcut_calls_service);
            get(p).route.push_back(shortcut_calls_lock);
            return 0;
        };
        ui.desktop = [](void* p) {
            get(p).route.push_back(shortcut_calls_find);
            get(p).route.push_back(shortcut_calls_cast);
            return &get(p).tree[0];
        };
        ui.unlock = [](void* p) {
            get(p).route.push_back(shortcut_calls_service);
            get(p).route.push_back(shortcut_calls_unlock);
        };
        ui.hooks.handle =
            [](void* p, oa_ref32 target, int32_t code, const gui::WindowMessage* message) {
                OA_CHECK(code == message->code);
                auto& t = get(p);
                if (code == 513)
                    t.route.push_back(shortcut_calls_click);
                t.clicked.push_back(target);
                t.messages.push_back(*message);
                return false;
            };
        tree[0].children_begin = slots;
        tree[0].children_end = slots + 4;
        for (size_t i = 0; i < names.size(); ++i) {
            entries[i] = windows + static_cast<oa_ref32>(121 * (i + 1));
            names[i] = command_names[i];
            auto& w = tree[i + 1];
            w.name = static_cast<oa_ref32>(i + 1);
            w.state_index = 6;
            w.state_count = 7;
            w.help_text = -1;
        }
        tree[1].children_begin = slots + 4;
        tree[1].children_end = slots + static_cast<oa_ref32>(4 * entries.size());
        pictures.fill(-1);
        for (uint32_t i = 0; i < 3; ++i)
            tree[27 + i].frame_begin = frames + 16 * i;
    }

    void build_menu(std::string_view name) {
        std::memset(static_cast<void*>(&build), 0xa5, sizeof(build));
        names[0] = name == "missing" ? "" : "BuildMenu";
        tree[1].width = 77;
        tree[1].height = 81;
        tree[1].enabled = 1;
        tree[1].children_end = slots + (name == "empty" ? 4 : 8);
    }
};

// clang-format off
enum PlaceButtonsBuffer : int8_t { place_buttons_build, place_buttons_tree, place_buttons_slots };

struct PlaceButtonsCase {
    const char* name{};
    oa::test::Ref menu{};
    oa::test::Ref parent{};
    int32_t build_size[7]{};
    uint8_t build_up{};
    int32_t tree_left{};
    int32_t tree_top{};
    oa::test::Ref tree_start{};
    oa::test::Ref tree_stop{};
    oa::test::Ref slots_buttons[5]{};
    /// Index into place_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into place_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlaceButtonsCalled : uint8_t { place_buttons_calls_find, place_buttons_calls_width, place_buttons_calls_height, place_buttons_calls_screen_x, place_buttons_calls_screen_y };

inline const auto& place_buttons_cases = reference_file.cases<PlaceButtonsCase, 6>("place_buttons");
inline const auto& place_buttons_changes = reference_file.changes<55>("place_buttons");
inline const auto& place_buttons_calls = reference_file.calls<PlaceButtonsCalled, 3, 27>("place_buttons");

enum OpenButtonsBuffer : int8_t { open_buttons_build, open_buttons_tree, open_buttons_slots };

struct OpenButtonsCase {
    const char* name{};
    oa::test::Ref menu{};
    oa::test::Ref parent{};
    int32_t build_size[7]{};
    uint8_t build_up{};
    int32_t tree_left{};
    int32_t tree_top{};
    oa::test::Ref tree_start{};
    oa::test::Ref tree_stop{};
    oa::test::Ref slots_buttons[5]{};
    /// Index into open_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenButtonsCalled : uint8_t { open_buttons_calls_find, open_buttons_calls_width, open_buttons_calls_height, open_buttons_calls_screen_x, open_buttons_calls_screen_y };

inline const auto& open_buttons_cases = reference_file.cases<OpenButtonsCase, 8>("open_buttons");
inline const auto& open_buttons_changes = reference_file.changes<30>("open_buttons");
inline const auto& open_buttons_calls = reference_file.calls<OpenButtonsCalled, 3, 22>("open_buttons");

// clang-format on

template <class Case, class Changes, class Calls>
void check_button_layout(
    const Case& row, const Changes& changes, const Calls& calls, int build_buffer, int tree_buffer
) {
    MenuTree t;
    constexpr oa_ref32 screen = 42;
    t.screen_record.leading[2] = 640;
    t.screen_record.leading[3] = 480;
    t.ui.hooks.refresh = [](void* p, oa_ref32 ref) {
        auto& owner = MenuTree::get(p);
        OA_CHECK(ref == MenuTree::windows + sizeof(KingdomsWindow));
        const int32_t width = owner.tree[1].width;
        const int32_t height = owner.tree[1].height;
        owner.sizes.emplace_back(width, height);
    };
    std::memcpy(static_cast<void*>(&t.build), row.build_size, sizeof(row.build_size));
    t.build.bottom_up = row.build_up;
    t.names[0] = std::string_view(row.name) == "missing" || std::string_view(row.name) == "no menu"
                     ? ""
                     : "BuildMenu";
    t.names[6] = row.tree_left ? "UnitMenu" : "";
    t.names[7] = row.tree_top ? "BottomBar" : "";
    t.tree[7].left = row.tree_left;
    t.tree[8].top = row.tree_top;
    t.tree[0].children_end = MenuTree::slots + 12;
    t.entries[1] = t.entries[6];
    t.entries[2] = t.entries[7];
    for (size_t i = 0; i < std::size(row.slots_buttons); ++i)
        t.entries[3 + i] = MenuTree::windows + static_cast<oa_ref32>(row.slots_buttons[i].offset);
    t.tree[1].children_begin = MenuTree::slots + 12;
    t.tree[1].children_end = MenuTree::slots + 12 + static_cast<oa_ref32>(row.tree_stop.offset);
    auto before = t.build;
    auto tree = t.tree;
    if constexpr (std::is_same_v<Case, PlaceButtonsCase>)
        ui_hud_place_unit_menu(
            t.build, row.parent.buffer == tree_buffer ? &t.tree[0] : nullptr, t.ui, screen
        );
    else
        ui_hud_open_build_menu(t.build, t.tree[0], t.ui);
    size_t refreshed = 0;
    for (const auto& call : std::span(calls).subspan(row.first_call, row.call_count)) {
        if (call.argument_count != 2)
            continue;
        OA_CHECK(call.arguments[0].offset == sizeof(KingdomsWindow));
        const auto value = static_cast<int32_t>(call.arguments[1].offset);
        if (refreshed == 0)
            tree[1].width = value;
        else
            tree[1].height = value;
        OA_CHECK(refreshed < t.sizes.size());
        if (refreshed < t.sizes.size()) {
            OA_CHECK(t.sizes[refreshed].first == tree[1].width);
            OA_CHECK(t.sizes[refreshed].second == tree[1].height);
        }
        ++refreshed;
    }
    OA_CHECK(t.sizes.size() == refreshed);
    compare_record(t.build, before, row, changes, build_buffer);
    compare_record(t.tree, tree, row, changes, tree_buffer);
}

// clang-format off
enum AppendBuildBuffer : int8_t { append_build_grid, append_build_desktop, append_build_definition, append_build_panel, append_build_button, append_build_methods };

struct AppendBuildCase {
    const char* name{};
    oa::test::Ref arg_grid{};
    oa::test::Ref arg_desktop{};
    oa::test::Ref arg_definition{};
    int32_t grid_cell[2]{};
    oa::test::Ref button_table{};
    /// Index into append_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AppendBuildCalled : uint8_t { append_build_calls_find, append_build_calls_allocate, append_build_calls_make, append_build_calls_create, append_build_calls_cursor, append_build_calls_font, append_build_calls_format, append_build_calls_size, append_build_calls_picture, append_build_calls_frame, append_build_calls_release, append_build_calls_open, append_build_calls_probe, append_build_calls_art, append_build_calls_layout };
using AppendBuildCall = oa::test::Call<AppendBuildCalled, 8>;

inline const auto& append_build_cases = reference_file.cases<AppendBuildCase, 7>("append_build");
inline const auto& append_build_changes = reference_file.changes<8>("append_build");
inline const auto& append_build_calls = reference_file.calls<AppendBuildCalled, 8, 55>("append_build");

// clang-format on

void test_append_build() {
    struct ButtonCase {
        MenuTree tree;
        KingdomsUnitDef type{};
        std::span<const AppendBuildCall> calls;
        std::vector<AppendBuildCalled> seen;
        int refreshes{};

        static ButtonCase& get(void* p) { return *static_cast<ButtonCase*>(p); }

        int32_t reply(AppendBuildCalled kind) {
            seen.push_back(kind);
            for (const auto& call : calls)
                if (call.called == kind)
                    return static_cast<int32_t>(call.result.offset);
            OA_CHECK(false);
            return 0;
        }
    };

    for (const auto& row : append_build_cases) {
        ButtonCase sample{};
        sample.calls = std::span(append_build_calls).subspan(row.first_call, row.call_count);
        auto& t = sample.tree;
        t.names[0] = std::string_view(row.name) == "missing" ? "" : "BuildMenu";
        t.tree[1].children_end = MenuTree::slots + 4;
        t.tree[1].cursor_id = 22;
        t.tree[2].frame_begin = MenuTree::frames;
        t.build.width = row.grid_cell[0];
        t.build.height = row.grid_cell[1];
        t.build.columns = 3;
        t.build.rows = 2;
        std::memcpy(sample.type.unitname, "Icon", sizeof "Icon");
        BuildButtonHooks hooks{};
        auto& info = hooks.info;
        auto& card = info.card;
        info.context = card.context = hooks.cursors.context = &sample;
        card.store = t.ui.store;
        card.toolkit = t.ui.hooks;
        card.toolkit.context = &sample;
        card.toolkit.refresh = [](void* p, oa_ref32) { ++ButtonCase::get(p).refreshes; };
        card.toolkit.add_image = [](void* p, int32_t image) {
            auto& s = ButtonCase::get(p);
            s.seen.push_back(append_build_calls_frame);
            s.tree.handles.push_back(image);
        };
        card.toolkit.release_image = [](void* p, int32_t image) {
            auto& s = ButtonCase::get(p);
            s.seen.push_back(append_build_calls_release);
            s.tree.handles.push_back(image);
        };
        hooks.create = [](void* p,
                          KingdomsWindow& panel,
                          const KingdomsUnitDef& type,
                          int32_t w,
                          int32_t h) -> KingdomsWindow& {
            auto& s = ButtonCase::get(p);
            auto& owner = s.tree;
            OA_CHECK(&type == &s.type && &panel == &owner.tree[1]);
            OA_CHECK(w == owner.build.width && h == owner.build.height);
            s.seen.push_back(append_build_calls_create);
            panel.children_end += 4;
            return owner.tree[2];
        };
        hooks.cursors.load_cursor_pair =
            [](void* p, const char* file, const char* name) -> int32_t {
            OA_CHECK(
                std::string_view(file) == "cursors.gaf" && std::string_view(name) == "cursornormal"
            );
            ButtonCase::get(p).seen.push_back(append_build_calls_cursor);
            return 9;
        };
        hooks.font = [](void* p, KingdomsWindow& button, const char* name, uint32_t colour) {
            OA_CHECK(button.cursor_id == 9);
            OA_CHECK(
                std::string_view(name) == "Times New Roman (100B).gaf" && colour == UINT32_MAX
            );
            ButtonCase::get(p).seen.push_back(append_build_calls_font);
        };
        card.picture_size = [](void* p, const char* file) {
            OA_CHECK(std::string_view(file) == "anims\\buildpic\\Icon.jpg");
            return ButtonCase::get(p).reply(append_build_calls_size);
        };
        card.load_picture = [](void* p, const char* file, int32_t mode) {
            OA_CHECK(std::string_view(file) == "buildpic\\Icon.jpg" && mode == 18);
            return ButtonCase::get(p).reply(append_build_calls_picture);
        };
        info.load = [](void* p, KingdomsGafFile& file, const char* path) {
            auto& s = ButtonCase::get(p);
            OA_CHECK(
                &file == &s.tree.build.art && std::string_view(path) == "anims\\buildbuttons.gaf"
            );
            return s.reply(append_build_calls_open);
        };
        info.probe = [](void* p, KingdomsGafFile&, const char* name) {
            OA_CHECK(std::string_view(name) == "Icon");
            return ButtonCase::get(p).reply(append_build_calls_probe) != 0;
        };
        info.image = [](void* p,
                        KingdomsWindow& button,
                        const char* file,
                        const char* name,
                        int32_t frame,
                        int32_t mode) {
            auto& s = ButtonCase::get(p);
            OA_CHECK(button.enabled && &button == &s.tree.tree[2]);
            s.seen.push_back(append_build_calls_art);
            for (const auto& call : s.calls) {
                if (call.called != append_build_calls_art)
                    continue;
                const bool custom = call.arguments[2].buffer == append_build_definition;
                OA_CHECK(std::string_view(file) == (custom ? "BuildButtons.gaf" : "gui.gaf"));
                OA_CHECK(std::string_view(name) == (custom ? "Icon" : "DefaultButton"));
                OA_CHECK(frame == call.arguments[3].offset && mode == call.arguments[4].offset);
            }
        };
        text_load_build_buttons(
            t.build,
            row.arg_desktop.buffer == append_build_desktop ? &t.tree[0] : nullptr,
            row.arg_definition.buffer == append_build_definition ? &sample.type : nullptr,
            hooks
        );
        std::vector<AppendBuildCalled> expected;
        std::vector<int32_t> images;
        for (const auto& call : sample.calls) {
            switch (call.called) {
            case append_build_calls_find:
            case append_build_calls_allocate:
            case append_build_calls_make:
            case append_build_calls_format:
                continue;
            case append_build_calls_layout:
                OA_CHECK(sample.refreshes == 2 && t.build.count == 1);
                continue;
            case append_build_calls_cursor:
                if (call.arguments[0].buffer == append_build_panel) {
                    OA_CHECK(t.tree[1].cursor_id == -1);
                    continue;
                }
                break;
            case append_build_calls_frame:
                OA_CHECK(
                    t.pictures.at(static_cast<size_t>(call.arguments[1].offset)) ==
                    call.arguments[2].offset
                );
                images.push_back(static_cast<int32_t>(call.arguments[2].offset));
                break;
            case append_build_calls_release:
                images.push_back(static_cast<int32_t>(call.arguments[0].offset));
                break;
            default:
                break;
            }
            expected.push_back(call.called);
        }
        OA_CHECK(images == t.handles && sample.seen == expected);
        if (!row.change_count)
            OA_CHECK(!t.tree[1].enabled && !t.tree[2].enabled && !sample.refreshes);
        for (const auto& change :
             std::span(append_build_changes).subspan(row.first_change, row.change_count)) {
            const auto& window = t.tree[change.buffer == append_build_panel ? 1 : 2];
            OA_CHECK(
                change.offset == offsetof(KingdomsWindow, enabled) && window.enabled == change.value
            );
        }
    }
}

// clang-format off
enum BattleAlignmentBuffer : int8_t { battle_alignment_desktop, battle_alignment_bar, battle_alignment_menu };

struct BattleAlignmentCase {
    const char* name{};
    oa::test::Ref owner{};
    int32_t desktop_left{};
    int32_t desktop_top{};
    int32_t desktop_width{};
    int32_t desktop_height{};
    int32_t desktop_cell[2]{};
    int32_t bar_left{};
    int32_t bar_top{};
    int32_t bar_width{};
    int32_t bar_height{};
    oa::test::Ref bar_parent{};
    int32_t menu_left{};
    int32_t menu_top{};
    int32_t menu_width{};
    int32_t menu_height{};
    oa::test::Ref menu_parent{};
    uint8_t result{};
    /// Index into battle_alignment_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_alignment_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleAlignmentCalled : uint8_t { battle_alignment_calls_find, battle_alignment_calls_width, battle_alignment_calls_screen_width, battle_alignment_calls_screen_height };

inline const auto& battle_alignment_cases = reference_file.cases<BattleAlignmentCase, 11>("battle_alignment");
inline const auto& battle_alignment_changes = reference_file.changes<110>("battle_alignment");
inline const auto& battle_alignment_calls = reference_file.calls<BattleAlignmentCalled, 3, 67>("battle_alignment");

// clang-format on

void test_battle_alignment() {
    for (const auto& row : battle_alignment_cases) {
        MenuTree t;
        auto& root = t.tree[0];
        auto& bar = t.tree[1];
        auto& side = t.tree[2];
        const auto calls =
            std::span(battle_alignment_calls).subspan(row.first_call, row.call_count);
        t.names[0] = calls[0].result.buffer == battle_alignment_bar ? "BottomBar" : "";
        t.names[1] = calls[1].result.buffer == battle_alignment_menu ? "UnitMenu" : "";
        root.children_end = MenuTree::slots + 2 * sizeof(oa_ref32);
        bar.children_end = bar.children_begin;
        bar.parent = side.parent = MenuTree::windows;
        root.left = row.desktop_left;
        root.top = row.desktop_top;
        root.width = row.desktop_width;
        root.height = row.desktop_height;
        bar.left = row.bar_left;
        bar.top = row.bar_top;
        bar.width = row.bar_width;
        bar.height = row.bar_height;
        side.left = row.menu_left;
        side.top = row.menu_top;
        side.width = row.menu_width;
        side.height = row.menu_height;
        SelectionDesktop desktop{};
        desktop.panel = root;
        desktop.menu.width = row.desktop_cell[0];
        desktop.menu.height = row.desktop_cell[1];
        const auto before = desktop;
        auto expected_bar = bar;
        const auto expected_side = side;
        unsigned refreshes = 0;
        for (const auto& call : calls) {
            if (call.called == battle_alignment_calls_width) {
                OA_CHECK(call.arguments[0].buffer == battle_alignment_bar);
                expected_bar.width = static_cast<int32_t>(call.arguments[1].offset);
                ++refreshes;
            } else if (call.called == battle_alignment_calls_screen_width) {
                t.screen_record.leading[2] = static_cast<uint32_t>(call.result.offset);
            } else if (call.called == battle_alignment_calls_screen_height) {
                t.screen_record.leading[3] = static_cast<uint32_t>(call.result.offset);
            }
        }
        t.ui.hooks.refresh = [](void* p, oa_ref32 ref) {
            auto& tree = MenuTree::get(p);
            OA_CHECK(ref == tree.entries[0]);
            ++tree.placements;
        };
        const auto aligned = ui_hud_align_unit_menu(desktop.menu, root, t.ui, 42);
        OA_CHECK(static_cast<uint8_t>(aligned) == row.result);
        OA_CHECK(t.placements == refreshes);
        desktop.panel = root;
        compare_record(desktop, before, row, battle_alignment_changes, battle_alignment_desktop);
        compare_record(bar, expected_bar, row, battle_alignment_changes, battle_alignment_bar);
        compare_record(side, expected_side, row, battle_alignment_changes, battle_alignment_menu);
    }
}

void test_build_buttons() {
    for (const auto& row : place_buttons_cases)
        check_button_layout(
            row, place_buttons_changes, place_buttons_calls, place_buttons_build, place_buttons_tree
        );
    for (const auto& row : open_buttons_cases)
        check_button_layout(
            row, open_buttons_changes, open_buttons_calls, open_buttons_build, open_buttons_tree
        );
    for (const auto& row : button_art_cases) {
        MenuTree t;
        t.build_menu("present");
        auto before = t.build;
        BuildMenuHooks hooks{};
        hooks.context = &t;
        hooks.load_gaf = [](void* p, KingdomsGafFile& art, const char* name) -> uint32_t {
            auto& f = MenuTree::get(p);
            OA_CHECK(&art == &f.build.art);
            OA_CHECK(f.path.empty());
            f.path = name;
            return 0;
        };
        auto& result = ui_hud_load_build_buttons(t.build, hooks);
        OA_CHECK(&result == &t.build && row.result.buffer == button_art_build);
        OA_CHECK(
            row.call_count == 1 &&
            button_art_calls[row.first_call].arguments[0].offset == offsetof(BuildMenu, art)
        );
        OA_CHECK(t.path == "anims\\buildbuttons.gaf");
        compare_record(t.build, before, row, button_art_changes, button_art_build);
    }
    for (const auto& row : hide_build_cases) {
        MenuTree t;
        t.build_menu(row.name);
        auto before = t.build;
        auto tree = t.tree;
        BuildMenuHooks hooks{};
        hooks.context = &t;
        hooks.place = [](void* p, BuildMenu& menu, KingdomsWindow& screen) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&menu == &f.build && &screen == &f.tree[0]);
            OA_CHECK(f.names[0].empty() || !f.tree[1].enabled);
            ++f.placements;
        };
        ui_hud_close_build_menu(
            t.build, row.parent.buffer == hide_build_tree ? &t.tree[0] : nullptr, t.ui, hooks
        );
        OA_CHECK(t.placements == row.call_count);
        for (const auto& call :
             std::span(hide_build_calls).subspan(row.first_call, row.call_count)) {
            OA_CHECK(
                call.arguments[0].buffer == hide_build_build &&
                call.arguments[1].buffer == hide_build_tree
            );
        }
        compare_record(t.build, before, row, hide_build_changes, hide_build_build);
        compare_record(t.tree, tree, row, hide_build_changes, hide_build_tree);
    }
}

void test_command_widgets() {
    for (const auto& row : hide_commands_cases) {
        MenuTree t;
        if (std::string_view(row.name) == "missing")
            t.names[0].clear();
        else if (row.parent.buffer == hide_commands_tree)
            for (size_t i = 2; i < t.tree.size(); ++i)
                t.tree[i].enabled = 1;
        const auto original = t.tree;
        ui_hud_set_unit_menu_help(
            row.parent.buffer == hide_commands_tree ? &t.tree[0] : nullptr, t.ui
        );
        compare_record(t.tree, original, row, hide_commands_changes, hide_commands_tree);
    }
    for (const auto& row : show_commands_cases) {
        MenuTree t;
        auto& s = t.summary;
        if (std::string_view(row.name) == "missing")
            t.names[0].clear();
        else if (std::string_view(row.name) == "bare")
            t.tree[1].children_end = t.tree[1].children_begin;
        else if (row.parent.buffer == show_commands_tree) {
            s.labels[0].characters = MenuTree::text;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 4; ++j)
                    s.images[i][j] = 40 + 4 * i + j;
        }
        s.fire = row.summary_fire;
        s.move = row.summary_move;
        s.stance = row.summary_stance;
        s.active = row.summary_active;
        s.weapon = row.summary_weapon;
        s.weapons = row.summary_mask;
        s.cloak = row.summary_cloak;
        s.stop = row.summary_flags[0];
        s.attack = row.summary_flags[1];
        s.can_move = row.summary_flags[2];
        s.guard = row.summary_flags[3];
        s.patrol = row.summary_flags[4];
        s.load = row.summary_flags[5];
        s.heal = row.summary_flags[6];
        s.clear = row.summary_flags[7];
        s.capture = row.summary_flags[8];
        const auto before = t.tree;
        const auto summary = s;
        const auto frames = t.pictures;
        CommandMenuHooks hooks{};
        hooks.context = &t;
        hooks.set_weapon_buttons = [](void* p, CommandSummary& orders, KingdomsWindow& screen) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&orders == &f.summary && &screen == &f.tree[0]);
            f.actions.push_back(show_commands_calls_finish);
        };
        ui_hud_build_command_menu(
            s, row.parent.buffer == show_commands_tree ? &t.tree[0] : nullptr, t.ui, hooks
        );
        compare_record(t.tree, before, row, show_commands_changes, show_commands_tree);
        compare_record(t.pictures, frames, row, show_commands_changes, show_commands_frames);
        compare_record(s, summary, row, show_commands_changes, show_commands_summary);
        std::vector<ShowCommandsCalled> expected;
        std::vector<int32_t> images;
        for (const auto& call :
             std::span(show_commands_calls).subspan(row.first_call, row.call_count)) {
            expected.push_back(call.called);
            if (call.called == show_commands_calls_retain ||
                call.called == show_commands_calls_release)
                images.push_back(static_cast<int32_t>(call.arguments[0].offset));
            else if (call.called == show_commands_calls_help) {
                OA_CHECK(
                    call.arguments[0].buffer == show_commands_text && call.arguments[1].offset == 0
                );
                OA_CHECK(call.result.offset == 99);
            } else {
                OA_CHECK(
                    call.arguments[0].buffer == show_commands_summary &&
                    call.arguments[1].buffer == show_commands_tree
                );
            }
        }
        OA_CHECK(t.actions == expected);
        OA_CHECK(t.handles == images);
    }
}

void test_clicks() {
    for (const auto& row : press_command_cases) {
        MenuTree t;
        t.tree[0].left = row.control_left;
        t.tree[0].top = row.control_top;
        ui_hud_click_command_button(
            row.target.buffer == press_command_control ? &t.tree[0] : nullptr, t.ui
        );
        OA_CHECK(t.messages.size() == row.call_count);
        for (size_t i = 0; i < t.messages.size(); ++i) {
            const auto& m = t.messages[i];
            OA_CHECK(t.clicked[i] == MenuTree::windows);
            OA_CHECK(
                m.code ==
                (press_command_calls[row.first_call + i].called == press_command_calls_down ? 513
                                                                                            : 514)
            );
            OA_CHECK(m.x == -321 && m.y == 701 && m.key == 0 && m.buttons == 0);
        }
    }
    for (const auto& row : shortcut_cases) {
        MenuTree t;
        if (!row.tree_toggle)
            t.tree[1].children_end = t.tree[1].children_begin;
        for (size_t i = 0; i < t.names.size(); ++i)
            if (t.names[i] == "Active" || t.names[i] == "Cloaked")
                t.tree[i + 1].state_index = row.tree_toggle;
        auto game = std::make_unique<KingdomsGame>();
        game->command_flags = row.game_flags;
        auto before = *game;
        ui_hud_sync_patrol_buttons(*game, row.name, t.ui);
        std::vector<ShortcutCalled> calls;
        std::vector<oa_ref32> targets;
        for (const auto& call : std::span(shortcut_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == shortcut_calls_click) {
                if (call.arguments[1].buffer != shortcut_tree)
                    continue;
                targets.insert(
                    targets.end(),
                    2,
                    MenuTree::windows + static_cast<oa_ref32>(call.arguments[1].offset)
                );
            }
            calls.push_back(call.called);
        }
        OA_CHECK(calls == t.route);
        OA_CHECK(targets == t.clicked);
        compare_record(*game, before, row, shortcut_changes, shortcut_game);
    }
}

enum BattleHoldBuffer : int8_t {
    battle_hold_saved,
    battle_hold_match,
    battle_hold_desktop,
    battle_hold_menu
};

struct BattleHoldCase {
    oa::test::Ref self{};
    uint8_t force{};
    uint8_t hide_menu{};
    uint8_t dismiss_menu{};
    int32_t unused{};
    uint8_t saved_paused{};
    uint8_t saved_hidden{};
    uint8_t saved_dismiss{};
    uint8_t saved_refresh{};
    int32_t match_menu_cursor{};
    uint32_t match_mission{};
    uint16_t match_pause{};
    uint16_t match_link{};
    uint8_t match_restart{};
    uint8_t desktop_closing{};
    int32_t desktop_cursor{};
    uint8_t menu_enabled{};
    uint8_t menu_closing{};
    oa::test::Ref game{};
    oa::test::Ref result{};
    /// Index into battle_hold_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_hold_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleHoldCalled : uint8_t {
    battle_hold_calls_gate,
    battle_hold_calls_lock,
    battle_hold_calls_unlock,
    battle_hold_calls_mode,
    battle_hold_calls_panel,
    battle_hold_calls_cast_window,
    battle_hold_calls_apply,
    battle_hold_calls_drop,
    battle_hold_calls_take,
    battle_hold_calls_visible,
    battle_hold_calls_hide,
    battle_hold_calls_selected,
    battle_hold_calls_clear
};

inline const auto& battle_hold_cases = reference_file.cases<BattleHoldCase, 4>("battle_hold");
inline const auto& battle_hold_changes = reference_file.changes<21>("battle_hold");
inline const auto& battle_hold_calls = reference_file.calls<BattleHoldCalled, 5, 49>("battle_hold");

enum BattleRangeBuffer : int8_t { battle_range_owner, battle_range_bar };

struct BattleRangeCase {
    oa::test::Ref root{};
    int32_t amount{};
    int32_t bar_now{};
    int32_t bar_step{};
    int32_t bar_limit{};
    /// Index into battle_range_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_range_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleRangeCalled : uint8_t { battle_range_calls_find, battle_range_calls_cast_window };

inline const auto& battle_range_cases = reference_file.cases<BattleRangeCase, 4>("battle_range");
inline const auto& battle_range_changes = reference_file.changes<9>("battle_range");
inline const auto& battle_range_calls =
    reference_file.calls<BattleRangeCalled, 5, 8>("battle_range");

enum BattleRestoreBuffer : int8_t {
    battle_restore_saved,
    battle_restore_match,
    battle_restore_desktop,
    battle_restore_menu
};

struct BattleRestoreCase {
    oa::test::Ref self{};
    uint8_t saved_paused{};
    uint8_t saved_hidden{};
    uint8_t saved_dismiss{};
    uint8_t saved_refresh{};
    int32_t match_menu_cursor{};
    uint32_t match_mission{};
    uint16_t match_pause{};
    uint16_t match_link{};
    uint8_t match_restart{};
    uint8_t desktop_closing{};
    int32_t desktop_cursor{};
    uint8_t menu_enabled{};
    uint8_t menu_closing{};
    oa::test::Ref game{};
    /// Index into battle_restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_restore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleRestoreCalled : uint8_t {
    battle_restore_calls_gate,
    battle_restore_calls_lock,
    battle_restore_calls_unlock,
    battle_restore_calls_mode,
    battle_restore_calls_panel,
    battle_restore_calls_cast_window,
    battle_restore_calls_apply,
    battle_restore_calls_drop,
    battle_restore_calls_take,
    battle_restore_calls_show,
    battle_restore_calls_close_menu,
    battle_restore_calls_refresh,
    battle_restore_calls_input,
    battle_restore_calls_cursor
};

inline const auto& battle_restore_cases =
    reference_file.cases<BattleRestoreCase, 8>("battle_restore");
inline const auto& battle_restore_changes = reference_file.changes<16>("battle_restore");
inline const auto& battle_restore_calls =
    reference_file.calls<BattleRestoreCalled, 5, 78>("battle_restore");

enum BattleValueBuffer : int8_t { battle_value_owner, battle_value_bar };

struct BattleValueCase {
    oa::test::Ref root{};
    int32_t amount{};
    int32_t bar_now{};
    int32_t bar_step{};
    int32_t bar_limit{};
    /// Index into battle_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BattleValueCalled : uint8_t { battle_value_calls_find, battle_value_calls_cast_window };

inline const auto& battle_value_cases = reference_file.cases<BattleValueCase, 7>("battle_value");
inline const auto& battle_value_changes = reference_file.changes<4>("battle_value");
inline const auto& battle_value_calls =
    reference_file.calls<BattleValueCalled, 5, 14>("battle_value");

namespace battle_tests {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;

/// Checks all the bytes the call wrote and all the bytes it left alone.
template <typename T, typename Changes>
void check_bytes(const T& actual, T before, Changes changes, int buffer) {
    auto* bytes = reinterpret_cast<uint8_t*>(&before);
    for (auto change : changes) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T))
                bytes[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(&actual, &before, sizeof(T)) == 0);
}

struct Bar {
    KingdomsWindow owner{};
    KingdomsProgress bar{};
    oa_ref32 child = 37;
    char name[12] = "ProgressBar";
    unsigned checked{};
    unsigned set{};
    CommandUi ui{};
    DesktopHooks hooks{};

    Bar() {
        bar.window.name = 11;
        owner.children_begin = 4;
        owner.children_end = 8;
        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ref == 4 || ref == f.child);
            return ref == 4 ? reinterpret_cast<uint8_t*>(&f.child)
                            : reinterpret_cast<uint8_t*>(&f.bar);
        };
        ui.store.reference_of = [](void* p, const void* ptr) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ptr == &f.bar);
            return f.child;
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 11);
            return static_cast<Bar*>(p)->name;
        };
        ui.hooks.context = this;
        ui.hooks.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ref == f.child);
            ++f.checked;
            return std::strcmp(kind, "Progress") == 0;
        };
        hooks.context = this;
        hooks.progress_value = [](void* p, KingdomsProgress& control, int32_t value) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(&control == &f.bar);
            ++f.set;
            if (value >= 0 && value <= control.range)
                control.value = value;
        };
    }
};

template <typename Cases, typename Calls, typename Changes, typename Action>
void check_progress(
    const Cases& cases, const Calls& calls, const Changes& changes, Action action, bool sets_value
) {
    for (const auto& c : cases) {
        Bar f;
        f.bar.value = c.bar_now;
        f.bar.block_after_value = c.bar_step;
        f.bar.range = c.bar_limit;
        const auto before = f.bar;
        const auto lookup = std::span(calls).subspan(c.first_call, c.call_count);
        OA_CHECK(lookup.front().arguments[0].buffer == c.root.buffer);
        const bool found = lookup.back().result.buffer >= 0;
        if (!found)
            f.owner.children_end = f.owner.children_begin;
        action(f, c.amount);
        OA_CHECK(f.checked == static_cast<unsigned>(found));
        OA_CHECK(f.set == static_cast<unsigned>(found && sets_value));
        check_bytes(f.bar, before, std::span(changes).subspan(c.first_change, c.change_count), 1);
    }
}

enum class Event {
    mode,
    menu,
    selected,
    clear,
    lock,
    panel,
    drop,
    take,
    apply,
    refresh,
    input,
    cursor,
    unlock
};

struct Call {
    Event event{};
    uint32_t value{};
    bool operator==(const Call&) const = default;
};

struct Battle {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    frontend::screens::ScreenMenuState counts{};
    frontend::screens::ScreenHooks screen{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords records{};
    ingame_menus::MenuHooks menu_hooks{};
    ingame_menus::Menus menus{game, settings, counts, screen, dialogs, records, menu_hooks};
    ingame_menus::BattleMenu menu{};
    KingdomsWindow desktop{};
    BattleHold hold{};
    CommandUi ui{};
    DesktopHooks hooks{};
    int32_t mode{};
    int32_t menu_cursor{};
    int32_t resting{};
    oa_ref32 service{};
    bool present{};
    uint8_t selected{};
    uint8_t closing{};
    std::vector<Call> actual{};
    std::vector<Call> expected{};

    static Battle& get(void* p) { return *static_cast<Battle*>(p); }

    Battle() {
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, oa_ref32 mission) {
            get(p).actual.push_back({Event::mode, mission});
            return get(p).mode;
        };
        dialogs.find_window = [](void* p, const char* name, const char* type) {
            OA_CHECK(std::strcmp(name, "F2Menu") == 0);
            OA_CHECK(std::strcmp(type, "Dialog") == 0);
            get(p).actual.push_back({Event::menu});
            return &get(p).menu.dialog.help.window;
        };
        records.store.context = this;
        records.store.bytes = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 9);
            return reinterpret_cast<uint8_t*>(&get(p).menu);
        };
        records.store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            OA_CHECK(ptr == &get(p).menu);
            return 9;
        };
        records.hooks.is_class = [](void*, oa_ref32 ref, const char* name) {
            return ref == 9 && std::strcmp(name, "F2Menu") == 0;
        };
        screen.text_lock = [](void*) -> oa_ref32 { return 17; };
        screen.text_acquire = [](void*, oa_ref32 ref) { OA_CHECK(ref == 17); };
        screen.text_release = screen.text_acquire;
        screen.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        ui.context = this;
        ui.lock = [](void* p) {
            get(p).actual.push_back({Event::lock});
            return get(p).service;
        };
        ui.unlock = [](void* p) { get(p).actual.push_back({Event::unlock}); };
        ui.desktop = [](void* p) {
            get(p).actual.push_back({Event::panel});
            return get(p).present ? &get(p).desktop : nullptr;
        };
        ui.hooks.context = this;
        ui.hooks.apply_cursor = [](void* p, int32_t id) {
            get(p).actual.push_back({Event::apply, static_cast<uint32_t>(id)});
        };
        hooks.context = this;
        hooks.has_selection = [](void* p) {
            get(p).actual.push_back({Event::selected});
            return get(p).selected;
        };
        hooks.clear_selection_display = [](void* p) { get(p).actual.push_back({Event::clear}); };
        hooks.menu_cursor = [](void* p, const KingdomsGame& g) {
            OA_CHECK(&g == &get(p).game);
            return get(p).menu_cursor;
        };
        hooks.window_cursor = [](void* p, KingdomsWindow& w, int32_t id) {
            OA_CHECK(&w == &get(p).desktop);
            get(p).actual.push_back({Event::drop, static_cast<uint32_t>(w.cursor_id)});
            w.cursor_id = id;
            get(p).actual.push_back({Event::take, static_cast<uint32_t>(id)});
        };
        hooks.refresh_selection = [](void* p) {
            get(p).actual.push_back({Event::refresh});
            get(p).desktop.close = get(p).closing;
        };
        hooks.dispatch_view_input = [](void* p) { get(p).actual.push_back({Event::input}); };
        hooks.resting_cursor = [](void* p, oa_ref32 ref) {
            get(p).actual.push_back({Event::cursor, ref});
            return get(p).resting;
        };
    }

    template <typename Case, typename Calls, typename Changes>
    void run(const Case& c, const Calls& calls, const Changes& changes) {
        hold = {c.saved_paused, c.saved_hidden, c.saved_dismiss, c.saved_refresh};
        game.pause_bit = c.match_pause;
        game.mission = c.match_mission;
        game.link_flags = c.match_link;
        game.restart = c.match_restart;
        menu_cursor = c.match_menu_cursor;
        desktop.close = c.desktop_closing;
        desktop.cursor_id = c.desktop_cursor;
        menu.dialog.help.window.enabled = c.menu_enabled;
        menu.dialog.help.window.close = c.menu_closing;
        const auto before_menu = menu;
        const auto before_game = std::make_unique<KingdomsGame>(game);
        const auto before_hold = hold;
        const auto before_desktop = desktop;
        const auto writes = std::span(changes).subspan(c.first_change, c.change_count);
        for (auto write : writes)
            if (write.buffer == battle_restore_desktop &&
                write.offset == offsetof(KingdomsWindow, close))
                closing = write.value;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            const auto value = static_cast<uint32_t>(call.arguments[0].offset);
            const auto result = call.result.offset;
            if constexpr (std::is_same_v<Case, BattleHoldCase>) {
                switch (call.called) {
                case battle_hold_calls_visible:
                case battle_hold_calls_hide:
                    expected.push_back({Event::menu});
                    break;
                case battle_hold_calls_selected:
                    selected = static_cast<uint8_t>(result);
                    expected.push_back({Event::selected});
                    break;
                case battle_hold_calls_clear:
                    expected.push_back({Event::clear});
                    break;
                case battle_hold_calls_mode:
                    mode = static_cast<int32_t>(result);
                    expected.push_back({Event::mode, value});
                    break;
                case battle_hold_calls_lock:
                    service = static_cast<oa_ref32>(result);
                    expected.push_back({Event::lock});
                    break;
                case battle_hold_calls_cast_window:
                    present = call.result.buffer == battle_hold_desktop;
                    expected.push_back({Event::panel});
                    break;
                case battle_hold_calls_drop:
                    expected.push_back({Event::drop, value});
                    break;
                case battle_hold_calls_take:
                    expected.push_back({Event::take, value});
                    break;
                case battle_hold_calls_apply:
                    expected.push_back({Event::apply, value});
                    break;
                case battle_hold_calls_unlock:
                    expected.push_back({Event::unlock});
                    break;
                default:
                    break;
                }
            } else {
                switch (call.called) {
                case battle_restore_calls_show:
                case battle_restore_calls_close_menu:
                    expected.push_back({Event::menu});
                    break;
                case battle_restore_calls_refresh:
                    expected.push_back({Event::refresh});
                    break;
                case battle_restore_calls_input:
                    expected.push_back({Event::input});
                    break;
                case battle_restore_calls_cursor:
                    resting = static_cast<int32_t>(result);
                    expected.push_back({Event::cursor, value});
                    break;
                case battle_restore_calls_mode:
                    mode = static_cast<int32_t>(result);
                    expected.push_back({Event::mode, value});
                    break;
                case battle_restore_calls_lock:
                    service = static_cast<oa_ref32>(result);
                    expected.push_back({Event::lock});
                    break;
                case battle_restore_calls_cast_window:
                    present = call.result.buffer == battle_restore_desktop;
                    expected.push_back({Event::panel});
                    break;
                case battle_restore_calls_drop:
                    expected.push_back({Event::drop, value});
                    break;
                case battle_restore_calls_take:
                    expected.push_back({Event::take, value});
                    break;
                case battle_restore_calls_apply:
                    expected.push_back({Event::apply, value});
                    break;
                case battle_restore_calls_unlock:
                    expected.push_back({Event::unlock});
                    break;
                default:
                    break;
                }
            }
        }
        if constexpr (std::is_same_v<Case, BattleHoldCase>) {
            auto& result = ui_hud_query_desktop_panel(
                ui, menus, hold, c.force, c.hide_menu, c.dismiss_menu, c.unused, hooks
            );
            OA_CHECK(c.result.buffer == battle_hold_saved && &result == &hold);
        } else {
            ui_hud_query_desktop(ui, menus, hold, hooks);
        }
        OA_CHECK(actual == expected);
        check_bytes(hold, before_hold, writes, 0);
        check_bytes(game, *before_game, writes, 1);
        check_bytes(desktop, before_desktop, writes, 2);
        check_bytes(menu, before_menu, writes, 3);
    }
};
} // namespace battle_tests

void test_desktop() {
    using namespace battle_tests;
    check_progress(
        battle_value_cases,
        battle_value_calls,
        battle_value_changes,
        [](Bar& f, int32_t value) { ui_hud_find_progress_bar(f.ui, f.owner, value, f.hooks); },
        true
    );
    check_progress(
        battle_range_cases,
        battle_range_calls,
        battle_range_changes,
        [](Bar& f, int32_t value) { ui_hud_find_progress_widget(f.ui, f.owner, value); },
        false
    );
    for (const auto& c : battle_hold_cases)
        std::make_unique<Battle>()->run(c, battle_hold_calls, battle_hold_changes);
    for (const auto& c : battle_restore_cases)
        std::make_unique<Battle>()->run(c, battle_restore_calls, battle_restore_changes);
}

enum ResetOrdersBuffer : int8_t { reset_orders_summary, reset_orders_root };

struct ResetOrdersCase {
    oa::test::Ref self{};
    oa::test::Ref desktop{};
    int32_t summary_images[12]{};
    /// Index into reset_orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reset_orders_cases = reference_file.cases<ResetOrdersCase, 2>("reset_orders");
inline const auto& reset_orders_changes = reference_file.changes<56>("reset_orders");

enum MergeOrdersBuffer : int8_t {
    merge_orders_summary,
    merge_orders_root,
    merge_orders_unit,
    merge_orders_definition,
    merge_orders_first,
    merge_orders_second,
    merge_orders_third,
    merge_orders_text
};

struct MergeOrdersCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref desktop{};
    oa::test::Ref selected{};
    uint32_t summary_orders[7]{};
    uint8_t summary_available[10]{};
    uint32_t summary_count{};
    int32_t summary_images[12]{};
    uint16_t summary_type{};
    oa::test::Ref summary_label{};
    uint32_t summary_length{};
    uint32_t summary_capacity{};
    uint16_t unit_type{};
    oa::test::Ref unit_first{};
    oa::test::Ref unit_second{};
    oa::test::Ref unit_third{};
    oa::test::Ref unit_definition{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t definition_cloak_cost{};
    uint32_t definition_traits{};
    uint32_t definition_capabilities{};
    uint8_t first_name[8]{};
    uint32_t first_buttons[4]{};
    uint8_t second_name[8]{};
    uint32_t second_buttons[4]{};
    uint8_t third_name[8]{};
    uint32_t third_buttons[4]{};
    uint8_t text_share{};
    /// Index into merge_orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into merge_orders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MergeOrdersCalled : uint8_t {
    merge_orders_calls_mutex,
    merge_orders_calls_lock,
    merge_orders_calls_unlock,
    merge_orders_calls_release,
    merge_orders_calls_image,
    merge_orders_calls_allocate,
    merge_orders_calls_free_text
};

inline const auto& merge_orders_cases = reference_file.cases<MergeOrdersCase, 31>("merge_orders");
inline const auto& merge_orders_changes = reference_file.changes<579>("merge_orders");
inline const auto& merge_orders_calls =
    reference_file.calls<MergeOrdersCalled, 5, 195>("merge_orders");

/// Replays the order of the recorded lock, picture and string operations.
struct SummaryCase {
    KingdomsUnitDef definition{};
    KingdomsWeapon first{};
    KingdomsWeapon second{};
    KingdomsWeapon third{};
    std::array<uint8_t, 166> text{};
    uint32_t next{};
    uint32_t end{};
    static constexpr oa_ref32 text_base = 939530752; ///< case storage used by the counted labels

    /// Returns the 32-bit value of a field in this case's reference space.
    static oa_ref32 value(oa::test::Ref ref) {
        if (ref.buffer == merge_orders_text)
            return text_base + static_cast<uint32_t>(ref.offset);
        if (ref.buffer < 0)
            return static_cast<uint32_t>(ref.offset);
        return static_cast<oa_ref32>(ref.buffer);
    }

    /// Checks the next service and its arguments, and supplies the recorded result.
    oa_ref32 take(MergeOrdersCalled called, std::initializer_list<uint32_t> args) {
        OA_CHECK(next < end);
        if (next >= end)
            return 0;
        const auto& expected = merge_orders_calls[next++];
        OA_CHECK(expected.called == called);
        OA_CHECK(args.size() == expected.argument_count);
        size_t i = 0;
        for (auto arg : args) {
            OA_CHECK(value(expected.arguments[i]) == arg);
            ++i;
        }
        return value(expected.result);
    }

    /// Uses the interface object returned by the lock for the pictures.
    static oa_ref32 lock(void* context) {
        auto& self = *static_cast<SummaryCase*>(context);
        const auto mutex = self.take(merge_orders_calls_mutex, {});
        return self.take(merge_orders_calls_lock, {mutex});
    }

    /// Releases the same interface lock.
    static void unlock(void* context) {
        auto& self = *static_cast<SummaryCase*>(context);
        const auto mutex = self.take(merge_orders_calls_mutex, {});
        self.take(merge_orders_calls_unlock, {mutex});
    }

    /// Returns the bytes of the definition, weapon record or allocated text.
    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& self = *static_cast<SummaryCase*>(context);
        switch (ref) {
        case merge_orders_first:
            return reinterpret_cast<uint8_t*>(&self.first);
        case merge_orders_second:
            return reinterpret_cast<uint8_t*>(&self.second);
        case merge_orders_third:
            return reinterpret_cast<uint8_t*>(&self.third);
        case merge_orders_definition:
            return reinterpret_cast<uint8_t*>(&self.definition);
        default:
            return &self.text.at(ref - text_base);
        }
    }

    /// Issues the allocated block's reference.
    static oa_ref32 allocate(void* context, uint32_t count) {
        return static_cast<SummaryCase*>(context)->take(merge_orders_calls_allocate, {count});
    }

    /// Checks that the block behind a private label is released.
    static void release(void* context, oa_ref32 block) {
        static_cast<SummaryCase*>(context)->take(merge_orders_calls_free_text, {block});
    }

    /// Checks each discarded picture handle.
    static void release_image(void* context, int32_t image) {
        static_cast<SummaryCase*>(context)->take(
            merge_orders_calls_release, {static_cast<uint32_t>(image)}
        );
    }

    /// Supplies the recorded picture handle for this button state.
    static int32_t image(
        void* context,
        oa_ref32 display,
        int32_t width,
        int32_t height,
        oa_ref32 picture,
        uint32_t flags
    ) {
        return static_cast<int32_t>(static_cast<SummaryCase*>(context)->take(
            merge_orders_calls_image,
            {display, static_cast<uint32_t>(width), static_cast<uint32_t>(height), picture, flags}
        ));
    }
};

/// Fills a weapon's menu fields.
KingdomsWeapon summary_weapon(const uint8_t (&name)[8], const uint32_t (&buttons)[4]) {
    KingdomsWeapon weapon{};
    std::memcpy(weapon.name, name, sizeof name);
    weapon.button_up = buttons[0];
    weapon.button_down = buttons[1];
    weapon.button_disabled = buttons[2];
    weapon.button_selected = buttons[3];
    return weapon;
}

/// Checks every change, including bytes left untouched in the counted strings.
void test_summary() {
    KingdomsWindow desktop{};
    for (const auto& c : reset_orders_cases) {
        std::array<uint8_t, sizeof(CommandSummary)> expected{};
        expected.fill(0xa5);
        auto summary = std::bit_cast<CommandSummary>(expected);
        for (size_t slot = 0; slot < 3; ++slot)
            for (size_t state = 0; state < 4; ++state)
                summary.images[slot][state] = c.summary_images[4 * slot + state];
        expected = std::bit_cast<decltype(expected)>(summary);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = reset_orders_changes[c.first_change + i];
            OA_CHECK(change.buffer == reset_orders_summary);
            expected.at(change.offset) = change.value;
        }
        ui_hud_reset_selected_orders(
            summary, c.desktop.buffer == reset_orders_root ? &desktop : nullptr
        );
        OA_CHECK(std::memcmp(&summary, expected.data(), expected.size()) == 0);
    }
    for (const auto& c : merge_orders_cases) {
        SummaryCase data{};
        data.next = c.first_call;
        data.end = c.first_call + c.call_count;
        data.text.fill(0xcc);
        data.text[100] = c.text_share;
        data.first = summary_weapon(c.first_name, c.first_buttons);
        data.second = summary_weapon(c.second_name, c.second_buttons);
        data.third = summary_weapon(c.third_name, c.third_buttons);
        data.definition.cloak_cost = std::bit_cast<float>(c.definition_cloak_cost);
        data.definition.trait_flags = c.definition_traits;
        data.definition.capability_flags = c.definition_capabilities;

        KingdomsUnit unit{};
        unit.def = SummaryCase::value(c.unit_definition);
        unit.type_index = c.unit_type;
        unit.weapons[0].weapon = SummaryCase::value(c.unit_first);
        unit.weapons[1].weapon = SummaryCase::value(c.unit_second);
        unit.weapons[2].weapon = SummaryCase::value(c.unit_third);
        unit.flags = c.unit_flags;
        unit.activity = c.unit_activity;
        CommandSummary summary{};
        summary.fire = c.summary_orders[0];
        summary.move = c.summary_orders[1];
        summary.stance = c.summary_orders[2];
        summary.active = c.summary_orders[3];
        summary.weapon = c.summary_orders[4];
        summary.weapons = c.summary_orders[5];
        summary.cloak = c.summary_orders[6];
        summary.stop = c.summary_available[0];
        summary.attack = c.summary_available[1];
        summary.can_move = c.summary_available[2];
        summary.guard = c.summary_available[3];
        summary.patrol = c.summary_available[4];
        summary.load = c.summary_available[5];
        summary.heal = c.summary_available[6];
        summary.clear = c.summary_available[7];
        summary.capture = c.summary_available[8];
        summary.blast = c.summary_available[9];
        for (size_t slot = 0; slot < 3; ++slot)
            for (size_t state = 0; state < 4; ++state)
                summary.images[slot][state] = c.summary_images[4 * slot + state];
        summary.count = c.summary_count;
        summary.unit_type = c.summary_type;
        summary.labels[0].characters = SummaryCase::value(c.summary_label);
        summary.labels[0].length = c.summary_length;
        summary.labels[0].capacity = c.summary_capacity;

        auto expected = std::bit_cast<std::array<uint8_t, sizeof(CommandSummary)>>(summary);
        auto text = data.text;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = merge_orders_changes[c.first_change + i];
            if (change.buffer == merge_orders_text)
                text.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == merge_orders_summary);
                expected.at(change.offset) = change.value;
            }
        }

        CommandUi ui{};
        ui.context = &data;
        ui.lock = SummaryCase::lock;
        ui.unlock = SummaryCase::unlock;
        ui.hooks.context = &data;
        ui.hooks.release_image = SummaryCase::release_image;
        ui.store.context = &data;
        ui.store.bytes = SummaryCase::bytes;
        ui.store.allocate = SummaryCase::allocate;
        ui.store.release = SummaryCase::release;
        ui_hud_merge_selected_orders(
            summary,
            c.desktop.buffer == merge_orders_root ? &desktop : nullptr,
            unit,
            ui,
            {&data, SummaryCase::image}
        );
        OA_CHECK(data.next == data.end);
        OA_CHECK(data.text == text);
        OA_CHECK(std::memcmp(&summary, expected.data(), expected.size()) == 0);
    }
}

// clang-format off
enum DispatchButtonBuffer : int8_t { dispatch_button_summary, dispatch_button_desktop, dispatch_button_note, dispatch_button_button, dispatch_button_caption, dispatch_button_game, dispatch_button_units, dispatch_button_scripts, dispatch_button_names };

struct DispatchButtonCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref owner{};
    oa::test::Ref event{};
    int32_t button_state{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    oa::test::Ref game_base{};
    uint32_t game_mouse{};
    uint32_t units_flags{};
    uint32_t units_second{};
    uint32_t units_third{};
    uint16_t units_bank{};
    uint16_t units_heading{};
    oa::test::Ref match{};
    oa::test::Ref script_begin{};
    oa::test::Ref script_end{};
    uint32_t selected{};
    uint32_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint32_t slot_after{};
    /// Index into dispatch_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchButtonCalled : uint8_t { dispatch_button_calls_issue, dispatch_button_calls_weapon, dispatch_button_calls_sound };
using DispatchButtonCall = oa::test::Call<DispatchButtonCalled, 7>;

inline const auto& dispatch_button_cases = reference_file.cases<DispatchButtonCase, 72>("dispatch_button");
inline const auto& dispatch_button_changes = reference_file.changes<144>("dispatch_button");
inline const auto& dispatch_button_calls = reference_file.calls<DispatchButtonCalled, 7, 75>("dispatch_button");

// clang-format on

namespace dispatch_checks {
using namespace oa::kingdoms;
namespace orders = oa::kingdoms::sim::orders;
namespace controls = oa::kingdoms::ui::gui;

constexpr std::string_view script_names[] = {
    "",
    "ACTIVATE",
    "CLOAK_OFF",
    "CLOAK_ON",
    "DEACTIVATE",
    "STANDING_FIREORDER",
    "STANDING_MOVEORDER",
    "STANDING_UNITORDER",
    "STOP"
};
constexpr std::string_view sound_names[] = {
    "specialorders", "immediateorders", "setfireorders", "setmoveorders"
};

/// Looks up one script in the match's sorted script table.
uint8_t script_index(const char* name) {
    const auto last = std::end(script_names);
    const auto where = std::find(std::begin(script_names), last, std::string_view(name));
    return where == last ? 0 : static_cast<uint8_t>(where - std::begin(script_names));
}

constexpr uint32_t first_chance = 1;

/// Binds the command menu to a local seat with one order slot.
struct Match {
    const DispatchButtonCase& row;
    KingdomsGame game{};
    KingdomsWindow desktop{};
    KingdomsWindow button{};
    std::string name{};
    KingdomsUnit units[6]{};
    orders::ScriptKind scripts[9]{};
    orders::KingdomsOrder nodes[2]{};
    uint8_t occupied[2]{};
    orders::OrderStore store{nodes, occupied, 2, 0};
    orders::OrderQueueEnv queue{};
    uint32_t chance{first_chance}; ///< the owner's C runtime generator
    orders::CommandIssue issue{};
    DispatchHooks hooks{};
    CommandUi ui{};
    uint32_t call_count{};
    uint32_t issued{};
    uint32_t dropped{};

    /// Checks that the next observation belongs to the right service.
    const DispatchButtonCall& next(DispatchButtonCalled service) {
        OA_CHECK(call_count < row.call_count);
        if (call_count >= row.call_count)
            return dispatch_button_calls[0];
        const auto& call = dispatch_button_calls[row.first_call + call_count++];
        OA_CHECK(call.called == service);
        return call;
    }

    /// Rebuilds the control, inclusive seat window, and available scripts and sounds.
    explicit Match(const DispatchButtonCase& input) : row(input), name(input.name) {
        button.name = 1;
        button.state_index = row.button_state;
        button.state_count = 7;
        game.local_seat = 1;
        game.order_mode = 18;
        game.command_flags = 0xffffffffu;
        game.mouse_keys = row.game_mouse;
        game.sound_count = 4;
        for (size_t i = 0; i < std::size(sound_names); ++i)
            std::memcpy(game.sound_key[i], sound_names[i].data(), sound_names[i].size());
        constexpr uint32_t pool = 10000;
        game.unit_array_begin = row.game_base.buffer == dispatch_button_units
                                    ? pool
                                    : static_cast<uint32_t>(row.game_base.offset);
        game.unit_array_end = pool + 1560;
        auto& seat = game.players[1];
        seat.units_begin = pool + static_cast<uint32_t>(row.game_first.offset);
        seat.units_end = pool + static_cast<uint32_t>(row.game_last.offset);
        seat.occupied = 1;
        seat.status = 1;
        units[1].flags = row.units_flags;
        units[1].weapons[1].weapon = row.units_second;
        units[1].weapons[2].weapon = row.units_third;
        units[1].bank = row.units_bank;
        units[1].heading = row.units_heading;
        units[2].flags = 16;
        units[3].flags = 0x01001010;
        units[4].flags = 0x01000000;
        units[5].flags = 0x01000010;

        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 2);
            return reinterpret_cast<uint8_t*>(&static_cast<Match*>(p)->button);
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            return static_cast<Match*>(p)->name.data();
        };
        hooks.context = this;
        hooks.selected_slot = [](void* p) -> uint16_t {
            const auto& data = static_cast<Match*>(p)->row;
            return data.selected == 1 ? static_cast<uint16_t>(data.slot) : 0;
        };
        hooks.switch_weapon = [](void* p, KingdomsUnit& unit, uint32_t index) {
            auto& self = *static_cast<Match*>(p);
            const auto& call = self.next(dispatch_button_calls_weapon);
            OA_CHECK(call.arguments[0].buffer == dispatch_button_units);
            OA_CHECK(call.arguments[0].offset == (&unit - self.units) * 312);
            OA_CHECK(call.arguments[1].offset == index);
        };
        hooks.play_named_sound =
            [](void* p, const char* sound, int32_t priority, int32_t flags, int32_t volume) {
                auto& self = *static_cast<Match*>(p);
                const auto& call = self.next(dispatch_button_calls_sound);
                int32_t index = 0;
                while (index < self.game.sound_count &&
                       std::strcmp(self.game.sound_key[index], sound) != 0)
                    ++index;
                OA_CHECK(call.arguments[0].offset == index);
                OA_CHECK(call.arguments[1].offset == priority);
                OA_CHECK(call.arguments[2].offset == flags);
                OA_CHECK(call.arguments[3].offset == volume);
            };

        issue.tables.units = units;
        issue.tables.unit_count = 6;
        issue.tables.scripts = scripts;
        issue.crt_seed = &chance;
        issue.hooks.envs.queue = &queue;
        issue.hooks.script_id = [](void*, uint8_t* out, const char* key) {
            *out = script_index(key);
            OA_CHECK(*out != 0);
        };
        queue.game = &game;
        queue.units = units;
        queue.unit_count = 6;
        queue.orders = &store;
        queue.hooks.context = this;
        queue.hooks.player_from_ref = [](void* p, oa_ref32) {
            return &static_cast<Match*>(p)->game.players[1];
        };
        queue.hooks.kind_for_name = [](void*, const char* key) { return script_index(key); };
        queue.hooks.drop_marked_orders = [](void* p, KingdomsUnit& unit, int32_t flag) {
            auto& self = *static_cast<Match*>(p);
            OA_CHECK(&unit == &self.units[1]);
            OA_CHECK(unit.node_list == 0);
            OA_CHECK(flag == 0);
            ++self.dropped;
        };
        queue.hooks.script_at = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            auto& self = *static_cast<Match*>(p);
            const auto& call = self.next(dispatch_button_calls_issue);
            ++self.issued;
            // The script id occupies only the first byte of the argument.
            OA_CHECK(kind == static_cast<uint8_t>(call.arguments[2].offset));
            OA_CHECK(call.arguments[0].buffer == dispatch_button_game);
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, mouse_x));
            OA_CHECK(self.nodes[1].count == call.arguments[4].offset);
            OA_CHECK(self.nodes[1].extra == call.arguments[5].offset);
            return &self.scripts[kind];
        };
    }
};

/// Checks all written bytes and the order of dispatch, sound and weapon calls.
void check_button(const DispatchButtonCase& row, bool slots = false) {
    Match match(row);
    if (slots) {
        auto& seat = match.game.players[1];
        seat.units_begin = static_cast<uint32_t>(row.game_first.offset) / 312u;
        seat.units_end = static_cast<uint32_t>(row.game_last.offset) / 312u;
        match.issue.tables.seat_slots = true;
    }
    auto expected_game = match.game;
    auto expected_button = match.button;
    CommandSummary summary{};
    std::memset(static_cast<void*>(&summary), 0xa5, sizeof(summary));
    auto expected_summary = summary;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = dispatch_button_changes[row.first_change + i];
        if (change.buffer == dispatch_button_game)
            reinterpret_cast<uint8_t*>(&expected_game)[change.offset] = change.value;
        else if (change.buffer == dispatch_button_button)
            reinterpret_cast<uint8_t*>(&expected_button)[change.offset] = change.value;
        else if (change.buffer == dispatch_button_summary)
            reinterpret_cast<uint8_t*>(&expected_summary)[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    const controls::WindowNotify event{0, 2, 0};
    uint32_t random_state{};
    ui_hud_sync_command_buttons(
        match.ui,
        summary,
        row.owner.buffer == dispatch_button_desktop ? &match.desktop : nullptr,
        row.event.buffer == dispatch_button_note ? &event : nullptr,
        match.game,
        match.issue,
        random_state,
        match.hooks
    );
    OA_CHECK(std::memcmp(&match.game, &expected_game, sizeof(match.game)) == 0);
    OA_CHECK(std::memcmp(&match.button, &expected_button, sizeof(match.button)) == 0);
    OA_CHECK(std::memcmp(&summary, &expected_summary, sizeof(summary)) == 0);
    OA_CHECK(match.call_count == row.call_count);
    // An order to chosen units takes one draw of the owner's chance, and nothing else does.
    uint32_t chance = dispatch_checks::first_chance;
    for (uint32_t order = 0; order < match.issued; ++order)
        oa::base::rand15::step(chance);
    OA_CHECK(match.chance == chance);
    if (match.issued != 0) {
        OA_CHECK(match.units[1].node_list == 1);
        OA_CHECK(match.nodes[1].target == 0);
        OA_CHECK(match.dropped == (row.game_mouse == 0 ? 1u : 0u));
    }
}
} // namespace dispatch_checks

/// Exercises both immediate and standing commands and the selection filters.
void test_dispatch() {
    for (const auto& row : dispatch_button_cases) {
        dispatch_checks::check_button(row);
        const std::string_view name(row.name);
        if (name == "PrimaryWeapon" || name == "SecondaryWeapon" || name == "SpecialWeapon")
            dispatch_checks::check_button(row, true);
    }
}

/// A pressed lamp stands until the battle has moved on and the units agree.
void test_pressed_lamps() {
    PressedLamps lamps;
    const auto shown = [&](uint32_t stance, uint32_t active, uint32_t cloak, uint32_t tick) {
        CommandSummary units{};
        units.stance = stance;
        units.active = active;
        units.cloak = cloak;
        show_pressed_lamps(lamps, units, tick);
        return std::array{units.stance, units.active, units.cloak};
    };
    using Shown = std::array<uint32_t, 3>;
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 0, 0}));
    press_lamp(lamps, "MOVE", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 0, 0}));
    press_lamp(lamps, "Offensive", 40);
    press_lamp(lamps, "ACTIVE", 40);
    press_lamp(lamps, "Cloaked", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{2, 1, 1}));
    // An order the selection does not have gets no lamp.
    constexpr uint32_t no_stance = 4, no_switch = 3;
    OA_CHECK((shown(no_stance, no_switch, no_switch, 40) == Shown{4, 3, 3}));
    // Back to what the units hold, in the same paused tick, is still a press.
    press_lamp(lamps, "Defensive", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 1, 1}));
    // The offensive order comes first, then the defensive one.
    OA_CHECK((shown(2, 1, 0, 41) == Shown{1, 1, 1}));
    OA_CHECK((shown(1, 1, 0, 42) == Shown{1, 1, 1}));
    // Taken orders follow the units again. The cloak has not come about yet.
    OA_CHECK((shown(0, 0, 0, 43) == Shown{0, 0, 1}));
    press_lamp(lamps, "Uncloaked", 43);
    OA_CHECK((shown(0, 0, 1, 43) == Shown{0, 0, 0}));
}

/// An incomplete owner table must stop the walk before the last unit is accessed.
void test_short_unit_pool() {
    const auto* row = std::find_if(
        std::begin(dispatch_button_cases), std::end(dispatch_button_cases), [](const auto& c) {
            return std::string_view(c.name) == "PrimaryWeapon";
        }
    );
    OA_CHECK(row != std::end(dispatch_button_cases));
    if (row == std::end(dispatch_button_cases))
        return;
    auto match = std::make_unique<dispatch_checks::Match>(*row);
    match->issue.tables.unit_count = 5;
    oa::test::expect_abort_with("unit pool", [&] {
        CommandSummary summary{};
        const gui::WindowNotify event{0, 2, 0};
        uint32_t random_state{};
        ui_hud_sync_command_buttons(
            match->ui,
            summary,
            &match->desktop,
            &event,
            match->game,
            match->issue,
            random_state,
            match->hooks
        );
    });
}
} // namespace

int main() {
    test_battle_alignment();
    test_build_buttons();
    test_append_build();
    test_command_widgets();
    test_clicks();
    test_desktop();
    test_summary();
    test_dispatch();
    test_pressed_lamps();
    test_short_unit_pool();
    return oa::test::check_exit_status();
}
