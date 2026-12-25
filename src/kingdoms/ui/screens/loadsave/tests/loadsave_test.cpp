// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The chooser, saved-game rows and the controls on both screens.
#include "oa/kingdoms/ui/screens_loadsave.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "saved_bank.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/test/check.hpp"

#include <chrono>
#include <fstream>
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::ingame_menus;
using namespace oa::kingdoms::ui::screens_loadsave;
using namespace std::string_view_literals;
using oa::formats::gui::Widget;
using oa::formats::gui::Kind;

// Reference cases, generated: set gmhnkntznt, 8 cases. Do not edit by hand.
enum OpenListBuffer : int8_t {
    open_list_game,
    open_list_book,
    open_list_window,
    open_list_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenListCase {
    const char* name{};
    int32_t mode{};
    OpenListRef game_mission{};
    OpenListRef game_ref{};
    OpenListRef campaign_ref{};
    /// Index into open_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenListCase open_list_cases[] = {
    {"save", 0, {-1, 0}, {open_list_game, 0}, {-1, 0}, 0, 2},
    {"other", 2, {-1, 0}, {open_list_game, 0}, {-1, 0}, 2, 2},
    {"empty", 1, {-1, 0}, {open_list_game, 0}, {-1, 0}, 4, 6},
    {"load", 1, {-1, 0}, {open_list_game, 0}, {-1, 0}, 10, 5},
    {"campaign", 1, {-1, 0}, {open_list_game, 0}, {open_list_book, 0}, 15, 5},
    {"no campaign", 1, {-1, 0}, {open_list_game, 0}, {-1, 0}, 20, 6},
    {"no box", 1, {-1, 0}, {open_list_game, 0}, {-1, 0}, 26, 4},
    {"no dialog", 0, {-1, 0}, {open_list_game, 0}, {-1, 0}, 30, 1},
};

enum OpenListCalled : uint8_t {
    open_list_calls_mission,
    open_list_calls_variant,
    open_list_calls_count,
    open_list_calls_allocate,
    open_list_calls_lookup,
    open_list_calls_notice,
    open_list_calls_prepare
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenListCall {
    OpenListCalled called{};
    uint8_t argument_count{};
    OpenListRef arguments[4]{};
    OpenListRef result{};
};

inline constexpr OpenListCall open_list_calls[] = {
    {open_list_calls_allocate, 1, {{-1, 594}}, {open_list_window, 0}},
    {open_list_calls_prepare, 2, {{open_list_window, 0}, {-1, 0}}, {open_list_window, 0}},
    {open_list_calls_allocate, 1, {{-1, 594}}, {open_list_window, 0}},
    {open_list_calls_prepare, 2, {{open_list_window, 0}, {-1, 2}}, {open_list_window, 0}},
    {open_list_calls_mission, 1, {{-1, 0}}, {-1, 2}},
    {open_list_calls_variant, 0, {}, {-1, 0}},
    {open_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {open_list_calls_allocate, 1, {{-1, 171}}, {open_list_window, 0}},
    {open_list_calls_lookup, 1, {{-3, 0}}, {open_list_message, 0}},
    {open_list_calls_notice,
     4,
     {{open_list_window, 0}, {open_list_message, 0}, {-1, 1}, {-1, 0}},
     {open_list_window, 0}},
    {open_list_calls_mission, 1, {{-1, 0}}, {-1, 2}},
    {open_list_calls_variant, 0, {}, {-1, 0}},
    {open_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {open_list_calls_allocate, 1, {{-1, 594}}, {open_list_window, 0}},
    {open_list_calls_prepare, 2, {{open_list_window, 0}, {-1, 1}}, {open_list_window, 0}},
    {open_list_calls_mission, 1, {{-1, 0}}, {-1, 1}},
    {open_list_calls_variant, 0, {}, {-1, 0}},
    {open_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 2}},
    {open_list_calls_allocate, 1, {{-1, 594}}, {open_list_window, 0}},
    {open_list_calls_prepare, 2, {{open_list_window, 0}, {-1, 1}}, {open_list_window, 0}},
    {open_list_calls_mission, 1, {{-1, 0}}, {-1, 1}},
    {open_list_calls_variant, 0, {}, {-1, 0}},
    {open_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {open_list_calls_allocate, 1, {{-1, 171}}, {open_list_window, 0}},
    {open_list_calls_lookup, 1, {{-3, 0}}, {open_list_message, 0}},
    {open_list_calls_notice,
     4,
     {{open_list_window, 0}, {open_list_message, 0}, {-1, 1}, {-1, 0}},
     {open_list_window, 0}},
    {open_list_calls_mission, 1, {{-1, 0}}, {-1, 2}},
    {open_list_calls_variant, 0, {}, {-1, 0}},
    {open_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {open_list_calls_allocate, 1, {{-1, 171}}, {-1, 0}},
    {open_list_calls_allocate, 1, {{-1, 594}}, {-1, 0}},
};

// End of reference cases gmhnkntznt.
// Reference cases, generated: set smmnqjqywn, 5 cases. Do not edit by hand.
enum FillListBuffer : int8_t {
    fill_list_dialog,
    fill_list_box,
    fill_list_old,
    fill_list_names,
    fill_list_temp,
    fill_list_window,
    fill_list_message
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillListCase {
    const char* name{};
    FillListRef self{};
    FillListRef dialog_list{};
    FillListRef dialog_names{};
    uint8_t dialog_loading{};
    uint8_t dialog_close{};
    /// Index into fill_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillListCase fill_list_cases[] = {
    {"empty", {fill_list_dialog, 0}, {fill_list_box, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 5},
    {"last deleted",
     {fill_list_dialog, 0},
     {fill_list_box, 0},
     {fill_list_old, 0},
     1u,
     0u,
     0,
     2,
     5,
     6},
    {"progress only",
     {fill_list_dialog, 0},
     {fill_list_box, 0},
     {fill_list_old, 0},
     0u,
     0u,
     2,
     14,
     11,
     11},
    {"load progress",
     {fill_list_dialog, 0},
     {fill_list_box, 0},
     {fill_list_old, 0},
     1u,
     0u,
     16,
     35,
     22,
     15},
    {"expansion only",
     {fill_list_dialog, 0},
     {fill_list_box, 0},
     {fill_list_old, 0},
     1u,
     0u,
     51,
     18,
     37,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillListChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillListChange fill_list_changes[] = {
    {fill_list_dialog, 186, 0x00}, {fill_list_dialog, 188, 0x00}, {fill_list_dialog, 186, 0x16},
    {fill_list_temp, 0, 0x68},     {fill_list_temp, 1, 0x69},     {fill_list_temp, 2, 0x67},
    {fill_list_temp, 3, 0x68},     {fill_list_temp, 4, 0x77},     {fill_list_temp, 5, 0x61},
    {fill_list_temp, 6, 0x74},     {fill_list_temp, 7, 0x65},     {fill_list_temp, 8, 0x72},
    {fill_list_temp, 9, 0x2e},     {fill_list_temp, 10, 0x74},    {fill_list_temp, 11, 0x61},
    {fill_list_temp, 12, 0x6b},    {fill_list_dialog, 23, 0x01},  {fill_list_dialog, 186, 0x16},
    {fill_list_temp, 0, 0x48},     {fill_list_temp, 1, 0x69},     {fill_list_temp, 2, 0x67},
    {fill_list_temp, 3, 0x68},     {fill_list_temp, 4, 0x77},     {fill_list_temp, 5, 0x61},
    {fill_list_temp, 6, 0x74},     {fill_list_temp, 7, 0x65},     {fill_list_temp, 8, 0x72},
    {fill_list_temp, 9, 0x2e},     {fill_list_temp, 10, 0x74},    {fill_list_temp, 11, 0x61},
    {fill_list_temp, 12, 0x6b},    {fill_list_temp, 14, 0x68},    {fill_list_temp, 15, 0x69},
    {fill_list_temp, 16, 0x67},    {fill_list_temp, 17, 0x68},    {fill_list_temp, 18, 0x77},
    {fill_list_temp, 19, 0x61},    {fill_list_temp, 20, 0x74},    {fill_list_temp, 21, 0x65},
    {fill_list_temp, 22, 0x72},    {fill_list_temp, 23, 0x45},    {fill_list_temp, 24, 0x58},
    {fill_list_temp, 25, 0x50},    {fill_list_temp, 26, 0x62},    {fill_list_temp, 27, 0x6f},
    {fill_list_temp, 28, 0x6f},    {fill_list_temp, 29, 0x6b},    {fill_list_temp, 30, 0x2e},
    {fill_list_temp, 31, 0x74},    {fill_list_temp, 32, 0x61},    {fill_list_temp, 33, 0x6b},
    {fill_list_dialog, 23, 0x01},  {fill_list_dialog, 186, 0x16}, {fill_list_temp, 0, 0x48},
    {fill_list_temp, 1, 0x69},     {fill_list_temp, 2, 0x67},     {fill_list_temp, 3, 0x68},
    {fill_list_temp, 4, 0x57},     {fill_list_temp, 5, 0x61},     {fill_list_temp, 6, 0x74},
    {fill_list_temp, 7, 0x65},     {fill_list_temp, 8, 0x72},     {fill_list_temp, 9, 0x45},
    {fill_list_temp, 10, 0x78},    {fill_list_temp, 11, 0x70},    {fill_list_temp, 12, 0x2e},
    {fill_list_temp, 13, 0x74},    {fill_list_temp, 14, 0x61},    {fill_list_temp, 15, 0x6b},
};

enum FillListCalled : uint8_t {
    fill_list_calls_variant,
    fill_list_calls_path,
    fill_list_calls_count,
    fill_list_calls_allocate,
    fill_list_calls_lookup,
    fill_list_calls_notice,
    fill_list_calls_release,
    fill_list_calls_selection,
    fill_list_calls_clear,
    fill_list_calls_reserve,
    fill_list_calls_enumerate,
    fill_list_calls_choose,
    fill_list_calls_hide
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillListCall {
    FillListCalled called{};
    uint8_t argument_count{};
    FillListRef arguments[6]{};
    FillListRef result{};
};

inline constexpr FillListCall fill_list_calls[] = {
    {fill_list_calls_selection, 1, {{fill_list_box, 0}}, {-1, 4}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_variant, 0, {}, {-1, 0}},
    {fill_list_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {fill_list_dialog, 338}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {fill_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_old, 0}}, {-1, 0}},
    {fill_list_calls_selection, 1, {{fill_list_box, 0}}, {-1, 4}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_variant, 0, {}, {-1, 0}},
    {fill_list_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {fill_list_dialog, 338}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {fill_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_old, 0}}, {-1, 0}},
    {fill_list_calls_selection, 1, {{fill_list_box, 0}}, {-1, 4}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_variant, 0, {}, {-1, 0}},
    {fill_list_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {fill_list_dialog, 338}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {fill_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {fill_list_names, 0}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {fill_list_temp, 0}},
    {fill_list_calls_enumerate,
     6,
     {{-2, 0}, {fill_list_temp, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_temp, 0}}, {-1, 0}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_old, 0}}, {-1, 0}},
    {fill_list_calls_selection, 1, {{fill_list_box, 0}}, {-1, 4}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_variant, 0, {}, {-1, 0}},
    {fill_list_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {fill_list_dialog, 338}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {fill_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 2}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {fill_list_names, 0}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {fill_list_temp, 0}},
    {fill_list_calls_enumerate,
     6,
     {{-2, 0}, {fill_list_temp, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_temp, 0}}, {-1, 0}},
    {fill_list_calls_choose, 2, {{fill_list_box, 0}, {-1, 4}}, {-1, 0}},
    {fill_list_calls_hide, 1, {{fill_list_dialog, 0}}, {-1, 0}},
    {fill_list_calls_allocate, 1, {{-1, 171}}, {fill_list_window, 0}},
    {fill_list_calls_lookup, 1, {{-3, 0}}, {fill_list_message, 0}},
    {fill_list_calls_notice,
     4,
     {{fill_list_window, 0}, {fill_list_message, 0}, {-1, 1}, {-1, 0}},
     {fill_list_window, 0}},
    {fill_list_calls_release, 1, {{fill_list_old, 0}}, {-1, 0}},
    {fill_list_calls_selection, 1, {{fill_list_box, 0}}, {-1, 4}},
    {fill_list_calls_clear, 1, {{fill_list_box, 0}}, {-1, 0}},
    {fill_list_calls_variant, 0, {}, {-1, 0}},
    {fill_list_calls_path,
     5,
     {{-1, 0}, {-2, 0}, {fill_list_dialog, 338}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {fill_list_calls_count, 2, {{-2, 0}, {-1, 0}}, {-1, 1}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {fill_list_names, 0}},
    {fill_list_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {fill_list_temp, 0}},
    {fill_list_calls_enumerate,
     6,
     {{-2, 0}, {fill_list_temp, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {fill_list_calls_release, 1, {{fill_list_temp, 0}}, {-1, 0}},
    {fill_list_calls_choose, 2, {{fill_list_box, 0}, {-1, 4}}, {-1, 0}},
    {fill_list_calls_hide, 1, {{fill_list_dialog, 0}}, {-1, 0}},
    {fill_list_calls_allocate, 1, {{-1, 171}}, {fill_list_window, 0}},
    {fill_list_calls_lookup, 1, {{-3, 0}}, {fill_list_message, 0}},
    {fill_list_calls_notice,
     4,
     {{fill_list_window, 0}, {fill_list_message, 0}, {-1, 1}, {-1, 0}},
     {fill_list_window, 0}},
};
// End of reference cases smmnqjqywn.

/// Hosts the menus on one desktop. The first allocation is the chooser or its notice.
struct Desktop {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsMatchSettings settings{};
    screens::ScreenMenuState counters{};
    screens::ScreenHooks screen{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords desktop{};
    MenuHooks hooks{};
    Menus menus{*game, settings, counters, screen, dialogs, desktop, hooks};
    FileHooks files{};
    frontend::TextLock lock{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};
    std::vector<uint8_t> bytes = std::vector<uint8_t>(65536);
    oa_ref32 used = 4;
    std::vector<uint32_t> allocations{}, released{};
    std::map<oa_ref32, Kind> kinds{};
    std::map<std::string, oa_ref32> controls{};
    std::vector<std::string> child_names{}, patterns{}, captions{}, reads{};
    std::vector<std::string_view> entries{};
    std::vector<uint8_t> image{};
    std::string path{}, message{}, menu{}, saved{}, erased{}, proposed{}, loaded{};
    int32_t mission = 2;
    uint32_t failed_size{};
    int clears{}, scans{}, notices{}, result = -1;
    bool corrupt{};
    const Widget* root{};
    const Widget* row_template{};
    SaveLoadGame* chooser{};

    static Desktop& get(void* p) { return *static_cast<Desktop*>(p); }

    oa_ref32 take(uint32_t size) {
        const auto start = used;
        used += size;
        if (used > bytes.size())
            throw std::runtime_error("desktop exhausted");
        return start;
    }

    template <class T>
    T& at(oa_ref32 slot) {
        return *reinterpret_cast<T*>(bytes.data() + slot);
    }

    oa_ref32 text(std::string_view name) {
        auto slot = take(static_cast<uint32_t>(name.size() + 1));
        std::memcpy(bytes.data() + slot, name.data(), name.size());
        return slot;
    }

    /// Makes the controls of one panel or group in screen order.
    void children(KingdomsWindow& parent, const std::vector<Widget>& widgets) {
        auto next = parent.children_begin = take(static_cast<uint32_t>(widgets.size() * 4));
        for (const auto& widget : widgets) {
            const auto kind = widget.kind;
            if (widget.name.text == "GameNameTemplate")
                row_template = &widget;
            const auto slot = take(
                kind == Kind::list_box      ? sizeof(KingdomsListBox)
                : kind == Kind::single_edit ? sizeof(KingdomsSingleEdit)
                : kind == Kind::slider      ? sizeof(KingdomsSlider)
                                            : sizeof(KingdomsWindow)
            );
            std::memcpy(bytes.data() + next, &slot, sizeof slot);
            next += sizeof slot;
            kinds[slot] = kind;
            auto& w = at<KingdomsWindow>(slot);
            w.name = text(widget.name.text);
            w.parent = desktop.store.reference_of(this, &parent);
            w.left = widget.x;
            w.top = widget.y;
            w.enabled = 1;
            w.width = widget.width;
            w.height = widget.height;
            w.state_count = widget.state_count;
            w.state_index = widget.state;
            if (controls.try_emplace(widget.name.text, slot).second)
                child_names.push_back(widget.name.text);
            if (!widget.children.empty())
                children(w, widget.children);
        }
        parent.children_end = next;
        parent.children_cap = next;
    }

    static Widget control(Kind kind, const char* name) {
        Widget item;
        item.kind = kind;
        item.name.text = name;
        item.width = 32;
        item.height = 20;
        if (kind == Kind::button) {
            item.state_count = 3;
            item.state = 2;
        }
        return item;
    }

    /// A control tree for exercising the same journeys without game data.
    static Widget panel(bool loading) {
        auto result = control(Kind::dialog, loading ? "LoadGame" : "SaveGame");
        result.width = 486;
        result.height = 344;
        result.help.text.text = "#enter#" + result.name.text + "#esc#Cancel";
        auto list = control(Kind::list_box, "GameList");
        auto slider = control(Kind::slider, "slider");
        slider.children = {
            control(Kind::scroll_button, "incbutton"),
            control(Kind::scroll_button, loading ? "sbutton" : "decbutton"),
            control(Kind::scroll_button, loading ? "decbutton" : "sbutton")
        };
        list.children.push_back(slider);
        auto row = control(Kind::group_box, "GameNameTemplate");
        row.children.push_back(control(Kind::static_widget, "FileName"));
        auto& items = result.children;
        list.children.push_back(row);
        items.push_back(list);
        for (auto* name : {"RadarView", "Static1", "Static2", "Static3", "Side", "Map", "GameTime"})
            items.push_back(control(Kind::static_widget, name));
        if (!loading)
            items.push_back(control(Kind::static_widget, "Static9"));
        items.push_back(control(Kind::button, "DeleteGame"));
        items.push_back(control(Kind::button, result.name.text.c_str()));
        items.push_back(control(Kind::button, "Cancel"));
        if (loading)
            items.push_back(control(Kind::static_widget, "Static12"));
        items.push_back(control(Kind::static_widget, "HelpText"));
        if (!loading)
            items.push_back(control(Kind::single_edit, "GameName"));
        return result;
    }

    void load(KingdomsWindow& w) {
        if (!root) {
            static const Widget load_panel = panel(true);
            static const Widget save_panel = panel(false);
            root = path == "guis\\LoadGame.gui" ? &load_panel : &save_panel;
        }
        w.width = root->width;
        w.height = root->height;
        children(w, root->children);
        w.enabled = 1;
    }

    Desktop() {
        auto& store = desktop.store;
        store.context = this;
        store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& d = get(p);
            d.allocations.push_back(size);
            if (d.failed_size == size)
                return 0;
            const auto ref = d.take(size);
            if (size % 256 == 0)
                std::fill_n(d.bytes.data() + ref, size, 0xcc);
            return ref;
        };
        store.bytes = [](void* p, oa_ref32 ref) { return &get(p).bytes.at(ref); };
        store.reference_of = [](void* p, const void* ptr) {
            return static_cast<oa_ref32>(static_cast<const uint8_t*>(ptr) - get(p).bytes.data());
        };
        store.release = [](void* p, oa_ref32 ref) { get(p).released.push_back(ref); };
        store.name_text = [](void* p, oa_ref32 ref) { return &get(p).at<char>(ref); };
        desktop.desktop = take(sizeof(KingdomsUiBlock));
        desktop.hooks.context = this;
        desktop.hooks.play_sound = [](void*, int32_t) {};
        desktop.hooks.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& d = get(p);
            return gui::window_contains(d.desktop, d.at<KingdomsWindow>(ref), x, y);
        };
        desktop.hooks.notify = [](void* p, oa_ref32 parent, const gui::WindowNotify* note) {
            auto& d = get(p);
            OA_CHECK(&d.at<KingdomsWindow>(parent) == &d.chooser->dialog.help.window);
            OA_CHECK(note && (note->code == gui::activated_code() || note->code == 2));
            if (note)
                ui_commit_save_name(
                    *d.chooser, {static_cast<uint32_t>(note->code), note->source}, d.menus
                );
        };
        desktop.hooks.is_class = [](void* p, oa_ref32 ref, const char* name) {
            switch (get(p).kinds.at(ref)) {
            case Kind::list_box:
                return name == "ListBox"sv;
            case Kind::single_edit:
                return name == "SingleEdit"sv;
            case Kind::group_box:
                return name == "GroupBox"sv;
            case Kind::static_widget:
                return name == "Static"sv;
            default:
                return false;
            }
        };
        bind_screen();
        bind_files();
        bind_actions();
    }

    void bind_screen() {
        screen.context = this;
        screen.construct_dialog = [](void*, KingdomsWindow&) {};
        screen.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) { return 7u; };
        screen.file_size = [](void* p, const char* path) {
            get(p).path = path;
            return 1u;
        };
        screen.take_bytes = desktop.store.allocate;
        screen.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        screen.make_stream = [](void*, uint32_t) { return 9u; };
        screen.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        screen.finish_stream = [](void*, oa_ref32) {};
        screen.destroy_stream = [](void*, oa_ref32, int32_t) {};
        screen.release_bytes = desktop.store.release;
        screen.prepare_load = [](void*, oa_ref32, int32_t*) {};
        screen.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) { get(p).load(w); };
        screen.find_child =
            [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        screen.deliver_click = [](void* p, KingdomsWindow& w, uint32_t code, int32_t x, int32_t y) {
            auto& d = get(p);
            if (code == 0x201)
                OA_CHECK(gui::press_button(d.desktop, w));
            else {
                OA_CHECK(code == 0x202);
                OA_CHECK(gui::release_button(d.desktop, w, {0x202, 0, x, y, 0}));
            }
        };
        screen.handle_command = [](void*, KingdomsWindow&, const screens::KeyPress&) { return 0; };
        screen.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        screen.view_size = [](void*) { return frontend::profiles::ViewSize{640, 480}; };
        screen.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        screen.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        screen.text_lock = [](void*) { return 1u; };
        screen.text_acquire = [](void*, oa_ref32) {};
        screen.text_release = [](void*, oa_ref32) {};
        screen.help_caption = [](void* p, oa_ref32, oa_ref32, int32_t*) {
            const auto* panel = get(p).root;
            return panel ? panel->help.text.text.c_str() : "";
        };
        screen.reserve_text = [](void* p, KingdomsStringObject& line, uint32_t size, int32_t) {
            line.characters = get(p).take(size + 1);
            return true;
        };
        screen.text_of = [](void* p, const KingdomsStringObject& line) {
            return &get(p).at<char>(line.characters);
        };
        screen.release_caption = [](void*, const char*) {};
        screen.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        screen.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        screen.cursor.context = this;
        screen.cursor.interface.context = this;
        screen.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).ui; };
        screen.cursor.interface.release = [](void*) {};
        screen.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        screen.cursor.release = [](void*) {};
        screen.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        screen.cursor.cursor = [](void*, KingdomsUi&) { return 0; };
        screen.cursor.select = [](void*, oa_ref32) {};
        screen.apply_cursor = [](void*, oa_ref32) {};
        screen.lookup = [](void*, const char* key) { return key; };
        screen.set_caption = [](void* p, KingdomsWindow& w, const char* label, int32_t style) {
            if (&get(p).at<char>(w.name) == "FileName"sv)
                OA_CHECK(style == 1);
            get(p).captions.emplace_back(label ? label : "");
        };
        screen.prepare_list = [](void* p, KingdomsListBox& list) {
            ++get(p).clears;
            list.item_count = 0;
            list.selection = 0;
        };
        screen.place_row = [](void*, KingdomsListBox& list, KingdomsWindow&) { ++list.item_count; };
        menus.selection.layout_slider = [](void*, KingdomsListBox&) {};
        menus.selection.notice_selection = [](void* p, KingdomsListBox&) { ++get(p).notices; };
        menus.selection.context = this;
        menus.brushes.set_highlight = [](void*, KingdomsListBox&, gui::ListColour c) {
            OA_CHECK(c.red == 190 && c.green == 175 && c.blue == 90 && c.alpha == 100);
        };
        menus.brushes.set_focused_highlight = menus.brushes.set_highlight;
    }

    void bind_files() {
        files.context = this;
        files.count = [](void* p, const char* pattern) {
            auto& d = get(p);
            d.patterns.emplace_back(pattern);
            return static_cast<uint32_t>(d.entries.size());
        };
        files.list = [](void* p, const char* pattern) -> std::span<const std::string_view> {
            auto& d = get(p);
            ++d.scans;
            OA_CHECK(d.patterns.back() == pattern);
            return d.entries;
        };
        files.capitalise = [](void*, char* name) {
            bool initial = true;
            for (; *name; ++name) {
                if (initial && *name >= 'a' && *name <= 'z')
                    *name = static_cast<char>(*name - 'a' + 'A');
                initial = *name == ' ';
            }
        };
        hooks.context = this;
        hooks.choose_save = [](void* p, int32_t mode) {
            auto& d = get(p);
            d.chooser = save_open_saved_games_list(mode, d.menus, d.files);
        };
        hooks.write_row = [](void* p, std::ostream& out, KingdomsWindow& row) {
            out << &get(p).at<char>(row.name);
        };
        hooks.read_row = [](void* p, std::istream& in) -> KingdomsWindow& {
            auto& d = get(p);
            std::string group;
            in >> group;
            OA_CHECK(group == "GameNameTemplate");
            auto& w = d.at<KingdomsWindow>(d.take(sizeof(KingdomsWindow)));
            OA_CHECK(d.row_template != nullptr);
            if (d.row_template)
                d.children(w, d.row_template->children);
            return w;
        };
        hooks.fill_names = [](void* p, SaveLoadGame& dialog, std::istream& rows) {
            auto& d = get(p);
            fill_saved_game_list(dialog, rows, d.menus, d.files);
        };
        hooks.filename = [](void* p, oa_ref32 ref, int32_t index) -> const char* {
            auto* name = &get(p).at<char>(ref);
            for (int32_t row = 0; row < index; ++row)
                name += std::strlen(name) + 1;
            return name;
        };
        hooks.save_path =
            [](void*, char (&out)[256], const char* folder, const char* name, const char* ext) {
                std::snprintf(out, 256, "%s\\%s.%s", folder, name, ext);
            };
        menus.files.context = this;
        menus.files.read_file = [](void* p, const char* path, bank::ByteImage* out) {
            auto& d = get(p);
            d.reads.emplace_back(path);
            return !d.image.empty() &&
                   bank::byte_image_assign(
                       out, d.image.data(), static_cast<uint32_t>(d.image.size())
                   );
        };
    }

    void bind_actions() {
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, uint32_t mission) {
            OA_CHECK(mission == get(p).game->mission);
            return get(p).mission;
        };
        dialogs.prepare_box = [](void*, frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        dialogs.fill_box = [](void* p,
                              frontend::KingdomsMesgBox*,
                              const char* text,
                              int32_t kind,
                              void (*answer)(int32_t)) {
            OA_CHECK(kind == 1 && !answer);
            get(p).message = text;
        };
        hooks.erase = [](void* p, const char* path) {
            auto& d = get(p);
            d.erased = path;
            d.entries.erase(d.entries.begin() + d.list().selection);
        };
        hooks.make_folder = [](void*, const char* path) { OA_CHECK(path == "SavedGames"sv); };
        hooks.write_summary = [](void* p, const char* path, const char* label, int32_t flag) {
            OA_CHECK(label == "No Description"sv && flag == 0);
            get(p).saved = path;
        };
        hooks.set_name = [](void* p, KingdomsSingleEdit& edit, const char* name) {
            get(p).proposed = name;
            edit.text.characters = get(p).text(name);
            edit.text.length = static_cast<uint32_t>(std::strlen(name));
        };
        dialogs.text_object = [](void* p) { return &get(p).lock; };
        dialogs.bind_text = [](void*, frontend::TextLock* lock) { return lock; };
        dialogs.pop_text = [](void*, frontend::TextLock*) {};
        dialogs.read_saved_name = [](void* p, void* source) {
            auto& d = get(p);
            OA_CHECK(source == &d.list());
            return d.hooks.filename(p, d.chooser->names, d.list().selection);
        };
        dialogs.compose_saved_name = [](void*, void*, const char* name) { return name; };
        dialogs.load_script = [](void* p, const char* path) {
            get(p).loaded = path;
            return get(p).corrupt ? 0u : 77u;
        };
        dialogs.open_section = [](void*, uint32_t, const char*) { return 1; };
        dialogs.has_iron_plague = [](void*) -> uint8_t { return 1; };
        dialogs.read_number = [](void*, uint32_t, const char*, int32_t value) { return value; };
        dialogs.read_text = [](void*, uint32_t, const char*, int32_t) { return "forest"; };
        dialogs.mission_exists = [](void*, uint32_t, const char*) { return 1; };
        dialogs.has_key = [](void*, uint32_t, const char*) { return 0; };
        dialogs.find_window = [](void*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        dialogs.close_battle_window = [](void*) {};
        dialogs.report_load = [](void* p, int32_t value) { get(p).result = value; };
        dialogs.abandon_load = [](void*) {};
        dialogs.strings.context = this;
        dialogs.strings.allocate = desktop.store.allocate;
        dialogs.strings.bytes = desktop.store.bytes;
        dialogs.lookup = screen.lookup;
        dialogs.open_screen = [](void* p, void*, const char* name, int32_t flag) {
            OA_CHECK(flag == 1);
            get(p).menu = name;
        };
        dialogs.choose_skirmish = [](void*, frontend::FrontMenu*) {};
    }

    void key(int32_t code) {
        screen.find_child = [](void* p, KingdomsWindow* w, const char* name, const char* kind) {
            return gui::window_named(get(p).desktop, *w, name, kind);
        };
        screens::KeyPress pressed{};
        pressed.key = code;
        (void)screens::activate_help_key(chooser->dialog.help, &pressed, counters, screen);
    }

    KingdomsListBox& list() { return at<KingdomsListBox>(chooser->list); }

    void open(bool loading) {
        const auto sender = take(sizeof(KingdomsWindow));
        at<KingdomsWindow>(sender).name = text(loading ? "LoadGame" : "SaveGame");
        BattleMenu pause{};
        ui_bind_pause_menu(pause, {1, sender}, menus);
        OA_CHECK(chooser != nullptr);
    }

    void click(const std::string& name, uint32_t kind = 1) {
        auto& w = at<KingdomsWindow>(controls.at(name));
        if (name == "GameList") {
            if (kind == 2) {
                gui::ToolkitAccess access(desktop.store, desktop.hooks, desktop.desktop);
                access.deliver_notify(&chooser->dialog.help.window, &w, 2, 0, nullptr);
            } else
                gui::activate_button(desktop, w);
            return;
        }
        OA_CHECK(gui::press_button(desktop, w));
        OA_CHECK(gui::desktop_captured(desktop) == &w);
        OA_CHECK(
            gui::release_button(
                desktop, w, {0x202, 0, w.left + w.width / 2, w.top + w.height / 2, 0}
            )
        );
        OA_CHECK(!gui::desktop_captured(desktop));
    }

    void type(std::string_view value) {
        auto& line = at<KingdomsSingleEdit>(chooser->edit);
        line.text.characters = take(256);
        line.text.length = 0;
        desktop.hooks.edit_insert_character = [](void* p, oa_ref32 slot, int32_t key) {
            auto& d = get(p);
            auto& edit = d.at<KingdomsSingleEdit>(slot);
            d.at<char>(edit.text.characters + edit.text.length++) = static_cast<char>(key);
        };
        for (const auto key : value) {
            const gui::WindowMessage event{6, key};
            OA_CHECK(gui::gui_dispatch_edit_key(line, &event, desktop));
        }
        OA_CHECK(&at<char>(line.text.characters) == value);
    }
};

/// Checks the opening decision, including both allocation failures.
void opening() {
    for (const auto& c : open_list_cases) {
        Desktop d;
        d.menus.campaign = c.campaign_ref.buffer == open_list_book ? "Darien" : nullptr;
        bool prepare = false, notice = false, scan = false;
        uint32_t allocation = 0;
        for (auto& call : std::span(open_list_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case open_list_calls_mission:
                d.mission = static_cast<int32_t>(call.result.offset);
                break;
            case open_list_calls_count:
                d.entries.resize(static_cast<size_t>(call.result.offset), "Fleet.tak");
                scan = true;
                break;
            case open_list_calls_allocate:
                allocation = static_cast<uint32_t>(call.arguments[0].offset);
                if (call.result.buffer < 0)
                    d.failed_size = allocation;
                break;
            case open_list_calls_prepare:
                prepare = true;
                break;
            case open_list_calls_notice:
                notice = true;
                break;
            default:
                break;
            }
        }
        d.chooser = save_open_saved_games_list(c.mode, d.menus, d.files);
        OA_CHECK(!d.allocations.empty() && d.allocations.front() == allocation);
        OA_CHECK((d.chooser != nullptr) == prepare);
        OA_CHECK(d.message == (notice ? "NO_SAVED_GAMES" : ""));
        OA_CHECK(d.patterns.size() == static_cast<size_t>(scan) + static_cast<size_t>(prepare));
        const auto* pattern = d.mission == 1 ? (d.menus.campaign ? "SavedGames\\Darien\\*.tak"
                                                                 : "SavedGames\\\\*.tak")
                                             : "SavedGames\\*.tak";
        for (const auto& path : d.patterns)
            OA_CHECK(path == pattern);
        if (d.chooser) {
            OA_CHECK(d.chooser->loading == (c.mode == 1));
            OA_CHECK(d.path == (c.mode == 1 ? "guis\\LoadGame.gui" : "guis\\SaveGame.gui"));
            OA_CHECK(d.counters.open_dialogs == 1);
        }
    }
}

/// Replays the recorded directory bytes, including the case of deleting the last file.
void filtering() {
    for (const auto& c : fill_list_cases) {
        Desktop d;
        SaveLoadGame dialog{};
        std::memcpy(dialog.folder, "SavedGames", sizeof "SavedGames");
        dialog.loading = c.dialog_loading;
        dialog.list = d.take(sizeof(KingdomsListBox));
        auto& list = d.at<KingdomsListBox>(dialog.list);
        dialog.dialog.help.window.enabled = 1;
        dialog.dialog.count_when_open = 1;
        d.counters.open_dialogs = 3;
        d.counters.counted_dialogs = 2;
        if (c.dialog_names.buffer == fill_list_old)
            dialog.names = d.take(256);
        const auto previous = dialog.names;
        std::array<char, 768> names{};
        bool closed = false;
        for (auto& change : std::span(fill_list_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == fill_list_temp)
                names.at(change.offset) = static_cast<char>(change.value);
            else if (change.offset == 23)
                closed = change.value != 0;
        }
        for (auto* name = names.data(); *name; name += std::strlen(name) + 1)
            d.entries.emplace_back(name);
        int clears = 0, queries = 0;
        uint32_t reserved = 0;
        bool notice = false, hidden = false, selected = false;
        for (auto& call : std::span(fill_list_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case fill_list_calls_clear:
                ++clears;
                break;
            case fill_list_calls_selection:
                list.selection = static_cast<int32_t>(call.result.offset);
                break;
            case fill_list_calls_enumerate:
                ++queries;
                break;
            case fill_list_calls_reserve:
                reserved = static_cast<uint32_t>(call.arguments[1].offset);
                break;
            case fill_list_calls_notice:
                notice = true;
                break;
            case fill_list_calls_hide:
                hidden = true;
                break;
            case fill_list_calls_choose:
                selected = true;
                break;
            default:
                break;
            }
        }
        fill_saved_game_list(dialog, d.menus.save_rows, d.menus, d.files);
        OA_CHECK(d.clears == clears && d.scans == queries);
        OA_CHECK(d.patterns == std::vector<std::string>{"SavedGames\\*.tak"});
        OA_CHECK(d.released.size() == static_cast<size_t>(previous != 0));
        if (previous)
            OA_CHECK(!d.released.empty() && d.released.front() == previous);
        OA_CHECK((dialog.names != 0) == (reserved != 0));
        if (reserved) {
            OA_CHECK(!d.allocations.empty() && d.allocations.front() == reserved);
            OA_CHECK(d.at<char>(dialog.names) == 0);
        }
        OA_CHECK(list.item_count == 0);
        OA_CHECK(list.selection == (selected ? -1 : 0));
        OA_CHECK(d.notices == static_cast<int>(selected));
        OA_CHECK(dialog.dialog.help.window.close == static_cast<uint8_t>(closed));
        OA_CHECK(dialog.dialog.help.window.enabled == static_cast<uint8_t>(!hidden));
        OA_CHECK(d.counters.open_dialogs == (hidden ? 2 : 3));
        OA_CHECK(d.counters.counted_dialogs == (hidden ? 1 : 2));
        OA_CHECK(d.message == (notice ? "NO_SAVED_GAMES" : ""));
    }
}

/// Selects and deletes across a mixture of ordinary saves and progress files.
void rows() {
    Desktop d;
    d.entries = {
        "highwater.tak",
        "fleet.tak",
        "HighWaterEXPdarien.tak",
        "sea fort.TAK",
        "HighwaterX.tak",
        "other.tak",
        "../bad.tak",
        "x",
        "bad.txt",
        "bad\\path.tak",
        "bad\0name.tak"sv
    };
    d.open(false);
    if (!d.chooser)
        return;
    OA_CHECK(d.list().item_count == 4);
    OA_CHECK((d.captions == std::vector<std::string>{"Fleet", "Sea Fort", "HighwaterX", "Other"}));
    OA_CHECK(d.reads.size() == 2 && d.reads.front() == "SavedGames\\Fleet.tak");
    d.list().selection = 2;
    d.click("GameList");
    OA_CHECK(d.proposed == "HighwaterX");
    OA_CHECK(d.reads.back() == "SavedGames\\HighwaterX.tak");
    d.entries = {"fleet.tak", "sea fort.TAK", "HighwaterX.tak"};
    // The previous reader tried to read past the row. Refresh must rewind it.
    d.menus.save_rows.setstate(std::ios::failbit);
    d.click("DeleteGame");
    OA_CHECK(d.erased == "SavedGames\\HighwaterX.tak");
    OA_CHECK(d.list().item_count == 2 && d.list().selection == 1);
    OA_CHECK(d.reads.back() == "SavedGames\\Sea Fort.TAK");
    d.click("GameList");
    d.click("SaveGame");
    OA_CHECK(d.saved == "SavedGames\\Sea Fort.tak");
    OA_CHECK(d.chooser->dialog.help.window.close == 1);
}

/// The boundary of the filename block and a directory which grows mid-scan.
void boundaries() {
    Desktop d;
    const std::string longest = std::string(251, 'a') + ".tak";
    const std::string over = std::string(252, 'b') + ".tak";
    d.entries = {longest, over, ".tak", "Z.TAK", "highwaterExp.TAK", "highwaterex.tak", "foo.tak"};
    d.files.count = [](void* p, const char* pattern) {
        Desktop::get(p).patterns.emplace_back(pattern);
        return 6u;
    };
    d.open(false);
    if (!d.chooser)
        return;
    OA_CHECK(d.list().item_count == 4);
    OA_CHECK(d.captions.size() == 4);
    if (d.captions.size() == 4) {
        OA_CHECK(d.captions[0] == "A" + std::string(250, 'a'));
        OA_CHECK(d.captions[1].empty());
        OA_CHECK(d.captions[2] == "Z");
        OA_CHECK(d.captions[3] == "Highwaterex");
    }
    Desktop failed;
    failed.entries = {"Fleet.tak"};
    failed.failed_size = 256;
    failed.open(false);
    OA_CHECK(
        failed.chooser && !failed.chooser->names && failed.list().item_count == 0 &&
        failed.scans == 0
    );

    // At the last count that fits a desktop byte request the allocator may still refuse it.
    Desktop full;
    full.files.count = [](void*, const char*) { return 0xffffffu; };
    full.failed_size = 0xffffff00u;
    full.open(false);
    OA_CHECK(std::ranges::find(full.allocations, 0xffffff00u) != full.allocations.end());
    OA_CHECK(
        full.chooser && !full.chooser->names && full.list().item_count == 0 && full.scans == 0
    );
}

void preview() {
    Desktop d;
    bank::Bank account{};
    OA_CHECK(bank::bank_reset(&account));
    (void)bank::bank_open_account(&account, "Summary");
    OA_CHECK(bank::bank_set_text(&account, "Side", "Veruna"));
    OA_CHECK(bank::bank_set_text(&account, "Map", "Vale"));
    OA_CHECK(bank::bank_set_int(&account, "Game Time", 111690));
    OA_CHECK(bank::bank_set_int(&account, "BetweenMissions", 1));
    bank::ByteImage image{};
    OA_CHECK(
        bank::bank_write_image(
            &account, "Kingdoms Saved Game v1", false, &image, data::persist::bank_layout
        )
    );
    if (image.data)
        d.image.assign(image.data, image.data + image.size);
    bank::byte_image_free(&image);
    bank::bank_destroy(&account);
    d.entries = {"Fleet.tak"};
    d.open(true);
    if (!d.chooser)
        return;
    OA_CHECK((d.captions == std::vector<std::string>{"Fleet", "Veruna", "Vale", "01:02:03"}));
    d.click("DeleteGame");
    OA_CHECK(d.erased == "SavedGames\\Fleet.tak" && !d.chooser->names);
    OA_CHECK(!d.chooser->dialog.help.window.close && d.message.empty());
    OA_CHECK(
        (d.captions == std::vector<std::string>{"Fleet", "Veruna", "Vale", "01:02:03", "", "", ""})
    );
    d.click("LoadGame");
    OA_CHECK(d.loaded.empty());
}

void save_names() {
    Desktop d;
    d.open(false);
    if (!d.chooser)
        return;
    d.click("SaveGame");
    OA_CHECK(d.message == "YOU_MUST_ENTER_A_GAME_NAME");
    d.type("bad?");
    d.click("SaveGame");
    OA_CHECK(d.message == "ENTER_VALID_FILENAME");
    OA_CHECK(d.saved.empty() && !d.chooser->dialog.help.window.close);
    d.type("Fleet");
    d.click("SaveGame");
    OA_CHECK(d.saved == "SavedGames\\Fleet.tak" && d.chooser->dialog.help.window.close);
}

void load_selection() {
    for (bool corrupt : {false, true}) {
        for (bool twice : {false, true}) {
            Desktop d;
            d.entries = {"Harbor.tak"};
            d.corrupt = corrupt;
            d.open(true);
            if (!d.chooser)
                continue;
            d.click("GameList");
            OA_CHECK(d.loaded.empty());
            if (twice)
                d.click("GameList", 2);
            else
                d.click("LoadGame");
            OA_CHECK(d.loaded == "SavedGames\\Harbor.tak");
            OA_CHECK(d.result == (corrupt ? 0 : 1));
            OA_CHECK(d.menu == (corrupt ? "MainMenu1.gui" : ""));
            OA_CHECK(d.message == (corrupt ? "SAVED_GAME_CURRUPT" : ""));
            OA_CHECK(d.chooser->dialog.help.window.close == static_cast<uint8_t>(!corrupt));
        }
    }
}

/// The text a control of the panel shows, empty without one.
std::string label(const Widget& panel, std::string_view name) {
    for (const auto& w : panel.children)
        if (w.name.text == name && w.state >= 0 && static_cast<size_t>(w.state) < w.texts.size())
            return w.texts[static_cast<size_t>(w.state)].text.text;
    return {};
}

/// The installed panel and the menu use the same desktop events and files.
void installed_input(oa::AssetStore& store, const Widget& root, bool loading) {
    namespace fs = std::filesystem;
    using Action = Chooser::Action;
    const auto folder = oa::test::make_scratch_directory("kingdoms-saves");
    std::vector<SaveRequest> accepted;
    SaveSession session{folder, SaveMode::skirmish, {}, [&](const SaveRequest& r) {
                            accepted.push_back(r);
                        }};
    const auto open = [&]() {
        accepted.clear();
        return Chooser(store, session, root.name.text);
    };
    {
        auto empty = open();
        OA_CHECK(label(empty.panel(), "FileName").empty() && accepted.empty());
        if (loading)
            OA_CHECK(empty.take_notice() == "NO_SAVED_GAMES" && empty.action() == Action::cancel);
        else {
            OA_CHECK(empty.action() == Action::none && empty.take_notice().empty());
            empty.input({6, 'x'});
            empty.input({6, 8});
            OA_CHECK(label(empty.panel(), "GameName").empty());
            empty.input({6, 8});
            OA_CHECK(label(empty.panel(), "GameName").empty());
            for (int i = 0; i < 256; ++i)
                empty.input({6, 'a'});
            // Leave room for the folder, separator, extension and terminator.
            OA_CHECK(label(empty.panel(), "GameName") == std::string(240, 'a'));
            empty.input({6, 0x193});
            empty.input({6, 'x'});
            OA_CHECK(label(empty.panel(), "GameName") == std::string(240, 'a'));
            empty.input({6, 8});
            OA_CHECK(label(empty.panel(), "GameName") == std::string(239, 'a'));
        }
    }
    if (!loading) {
        // The bar stays with nothing to scroll: greyed, its thumb at the end.
        auto empty = open();
        const auto panel = empty.panel();
        const auto part = [&](std::string_view name) {
            const auto found = std::ranges::find_if(panel.children, [&](const Widget& w) {
                return w.name.text == name;
            });
            OA_CHECK(found != panel.children.end());
            return found != panel.children.end() ? *found : Widget{};
        };
        for (const auto name : {"slider"sv, "incbutton"sv, "decbutton"sv, "sbutton"sv})
            OA_CHECK(part(name).state == 0 && !part(name).frames.empty());
        const auto thumb = part("sbutton");
        OA_CHECK(thumb.y + thumb.height == part("decbutton").y);

        // The name takes the keys from the start, and its caret follows them.
        auto line = part("GameName");
        OA_CHECK(line.kind == Kind::single_edit && line.active != 0);
        OA_CHECK(line.caret == 0 && line.edit_text.text.empty());
        for (const char c : "keep"sv)
            empty.input({6, c});
        for (const auto& w : empty.panel().children)
            if (w.name.text == "GameName")
                OA_CHECK(w.active != 0 && w.caret == 4 && w.edit_text.text == "keep");

        // Tab leaves the name for the list and comes back. Away from it the name has no
        // caret and takes no letters.
        const auto name_is = [&](bool active, std::string_view text) {
            for (const auto& w : empty.panel().children)
                if (w.name.text == "GameName")
                    OA_CHECK((w.active != 0) == active && w.edit_text.text == text);
        };
        empty.input({6, 9});
        name_is(false, "keep");
        empty.input({6, 'q'});
        empty.input({6, 8});
        name_is(false, "keep");
        empty.input({6, 9});
        name_is(true, "keep");
        empty.input({6, 's'});
        name_is(true, "keeps");

        // The name takes the letters its control has room for. A narrow letter still fits
        // where a wide one did not, and the room of marked text is free again.
        auto wide = session;
        int32_t room = 0;
        wide.text_width = [&](const Widget& control, const std::string& text) {
            room = control.width - 2 * control.inset;
            constexpr int32_t narrow = 2, broad = 20;
            int32_t width = 0;
            for (const char c : text)
                width += c == 'i' ? narrow : broad;
            return width;
        };
        auto measured = Chooser(store, wide, root.name.text);
        for (int i = 0; i < 30; ++i)
            measured.input({6, 'm'});
        const auto name = [&] { return label(measured.panel(), "GameName"); };
        const auto broad_letters = static_cast<size_t>(room / 20);
        OA_CHECK(broad_letters > 1 && name() == std::string(broad_letters, 'm'));
        for (int i = 0; i < 30; ++i)
            measured.input({6, 'i'});
        const auto narrow_letters = static_cast<size_t>(room % 20 / 2);
        OA_CHECK(narrow_letters > 0);
        OA_CHECK(name() == std::string(broad_letters, 'm') + std::string(narrow_letters, 'i'));
        measured.input({6, 0x18f});
        measured.input({6, 0x195}, {.shift = true});
        measured.input({6, 'w'});
        OA_CHECK(
            name() == "w" + std::string(broad_letters - 1, 'm') + std::string(narrow_letters, 'i')
        );

        // Over a battle the box stands in the middle of the battlefield.
        struct Place {
            int32_t width, height, x, y;
        };

        for (const auto& c : {Place{640, 480, 13, 44}, Place{1920, 1080, 653, 344}}) {
            auto over = session;
            over.battle_width = c.width;
            over.battle_height = c.height;
            const auto placed = Chooser(store, over, root.name.text).panel();
            OA_CHECK(placed.x == c.x && placed.y == c.y);
        }
    }
    const auto stamp = fs::file_time_type::clock::now();
    for (int i = 0; i < 30; ++i) {
        auto path = folder / (i == 29 ? "zulu.tak" : "fleet " + std::to_string(i) + ".tak");
        test::write_bank(path, "Veruna", i == 3 ? "Coast" : "Vale", "Abnar's Terrace", 1);
        fs::last_write_time(path, stamp - std::chrono::seconds(std::min(i, 28) * 2));
    }
    std::ofstream(folder / "highwater.tak");
    std::ofstream(folder / "highwaterEXPdarien.tak");
    std::ofstream(folder / "ignore.txt");
    std::ofstream(folder / ".hidden.tak");
    fs::create_directory(folder / "directory.tak");
    // Both installed panels start at 6,26 and are centred at 77,68.
    constexpr int32_t dx = 71, dy = 42;
    const auto press = [](Chooser& d, int32_t x, int32_t y) {
        x += dx;
        y += dy;
        d.input({0x201, 0, x, y, 1});
        d.input({0x202, 0, x, y, 0});
    };
    auto d = open();
    const auto shown = d.panel();
    OA_CHECK(shown.x == 77 && shown.y == 68);
    OA_CHECK(label(shown, "FileName") == "Fleet 0");
    OA_CHECK(label(shown, "Side") == "Veruna" && label(shown, "Map") == "Vale");
    OA_CHECK(label(shown, "GameTime") == "01:02:03");
    OA_CHECK(d.radar_width() == 2 && d.radar().size() == 6);
    if (d.radar().size() == 6)
        OA_CHECK(d.radar().front() == 0x0201 && d.radar().back() == 0x0c0b);
    for (const auto& w : root.children) {
        if (w.kind != Kind::static_widget)
            continue;
        press(d, w.x + w.width / 2, w.y + w.height / 2);
        OA_CHECK(d.action() == Action::none && accepted.empty() && d.take_notice().empty());
        OA_CHECK(label(d.panel(), "GameName").empty() && label(d.panel(), "FileName") == "Fleet 0");
        OA_CHECK(fs::exists(folder / "fleet 0.tak"));
    }
    const int32_t top = loading ? 89 : 152;
    const int32_t bottom = loading ? 284 : 281;
    const int32_t page = loading ? 9 : 6;
    const auto visible = [loading](const Widget& panel, int highlight) {
        std::vector<std::string> names;
        int buttons = 0;
        int bands = 0;
        for (const auto& row : panel.children) {
            if (row.kind == Kind::group_box && row.active) {
                ++bands;
                OA_CHECK(row.x == 129);
                OA_CHECK(row.width == (loading ? 192 : 189));
                OA_CHECK(row.y == (loading ? 131 + highlight * 20 : 194 + highlight * 19));
            }
            if (row.name.text == "FileName") {
                OA_CHECK(row.x == 135);
                OA_CHECK((row.active != 0) == (static_cast<int>(names.size()) == highlight));
                names.push_back(row.texts.at(static_cast<size_t>(row.state)).text.text);
            }
            if (row.name.text == "incbutton" || row.name.text == "decbutton" ||
                row.name.text == "sbutton") {
                OA_CHECK(row.state == 2);
                ++buttons;
            }
        }
        OA_CHECK(buttons == 3);
        OA_CHECK(bands == (highlight < 0 ? 0 : 1));
        return names;
    };
    OA_CHECK(visible(shown, 0).size() == static_cast<size_t>(page));
    const auto visible_first = [](const Widget& panel) { return label(panel, "FileName"); };
    // Two presses at the same spot keep the fourth game under the pointer.
    auto rows = open();
    const auto first_page = visible(shown, 0);
    const int32_t fourth = loading ? 159 : 218;
    for (int i = 0; i < 2; ++i) {
        press(rows, 90, fourth);
        OA_CHECK(visible(rows.panel(), 3) == first_page);
        OA_CHECK(label(rows.panel(), "Map") == "Coast");
        OA_CHECK(rows.action() == Action::none && accepted.empty());
    }
    if (loading) {
        rows.input({0x203, 0, 90 + dx, fourth + dy, 1});
        OA_CHECK(rows.action() == Action::load && accepted.size() == 1);
        OA_CHECK(!accepted.empty() && accepted.front().path == folder / "fleet 3.tak");
        accepted.clear();
    }
    // Dragging an arrow across the track still moves just one row.
    d.input({0x201, 0, 249 + dx, bottom - 10 + dy, 1});
    d.input({0x200, 0, 249 + dx, top + 32 + dy, 1});
    d.input({0x202, 0, 249 + dx, top + 32 + dy, 0});
    OA_CHECK(visible(d.panel(), -1).front() == "Fleet 1");
    press(d, 249, top + 10);
    OA_CHECK(visible(d.panel(), 0).front() == "Fleet 0");
    auto scrolled = open();
    press(scrolled, 249, bottom - 26);
    OA_CHECK(visible(scrolled.panel(), -1).front() == "Fleet 1");
    press(scrolled, 90, fourth);
    OA_CHECK(visible(scrolled.panel(), 3).front() == "Fleet 1");
    OA_CHECK(label(scrolled.panel(), "GameName") == (loading ? "" : "Fleet 4"));
    if (!loading) {
        // The name keeps the keys after a press in the list, and a press on the chosen
        // saved game leaves it as it is.
        scrolled.input({6, 'x'});
        press(scrolled, 90, fourth);
        OA_CHECK(label(scrolled.panel(), "GameName") == "Fleet 4x");
        OA_CHECK(visible(scrolled.panel(), 3).front() == "Fleet 1");
        scrolled.input({6, 8});
    }
    press(scrolled, 249, top + 10);
    OA_CHECK(visible(scrolled.panel(), 4) == first_page);
    d.input({0x201, 0, 249 + dx, top + 32 + dy, 1});
    d.input({0x200, 0, 249 + dx, bottom - 32 + dy, 1});
    d.input({0x202, 0, 249 + dx, bottom - 32 + dy, 0});
    OA_CHECK(visible(d.panel(), -1).front() == "Fleet " + std::to_string(30 - page));
    d.input({0x200, 0, 249 + dx, top + 32 + dy, 1});
    OA_CHECK(visible(d.panel(), -1).front() == "Fleet " + std::to_string(30 - page));
    OA_CHECK(d.action() == Action::none && label(d.panel(), "GameName").empty());
    const auto final_page = visible(d.panel(), -1);
    OA_CHECK(final_page.size() == static_cast<size_t>(page));
    if (final_page.size() >= 2) {
        OA_CHECK(final_page[final_page.size() - 2] == "Fleet 28");
        OA_CHECK(final_page.back() == "Zulu");
    }
    press(d, 90, top + 10);
    OA_CHECK(visible(d.panel(), 0) == final_page && d.action() == Action::none);
    OA_CHECK(label(d.panel(), "GameName") == (loading ? "" : "Fleet 24"));
    press(d, 90, top + 28);
    OA_CHECK(label(d.panel(), "GameName") == (loading ? "" : "Fleet 25"));
    OA_CHECK(visible(d.panel(), 1) == final_page);
    OA_CHECK(d.action() == Action::none && accepted.empty());
    if (loading) {
        d.input({0x203, 0, 90 + dx, top + 28 + dy, 1});
        OA_CHECK(
            d.action() == Action::load && accepted.size() == 1 &&
            accepted.front().path == folder / "fleet 22.tak"
        );
    } else {
        press(d, 120, 97);
        for (char c : " ax"sv)
            d.input({6, c});
        d.input({6, 8});
        OA_CHECK(label(d.panel(), "GameName") == "Fleet 25 a");
        press(d, 430, 332);
        OA_CHECK(
            d.action() == Action::save && accepted.size() == 1 &&
            accepted.front().path == folder / "Fleet 25 a.tak"
        );
        OA_CHECK(!fs::exists(accepted.at(0).path));
    }
    // The keys choose as in the original, whose list moves only for a row out of view. Page
    // Up and Page Down show the chosen row first.
    constexpr int32_t home = 0x18f, end = 0x190, page_up = 0x191, page_down = 0x192;
    constexpr int32_t up = 0x194, down = 0x196;
    auto keyboard = open();
    const auto name_after = [&](int32_t key) {
        keyboard.input({6, key});
        return label(keyboard.panel(), "GameName");
    };
    if (!loading) {
        // While the name has the keys, none of them reaches the list.
        for (const int32_t key : {down, up, end, home, page_down, page_up}) {
            OA_CHECK(name_after(key).empty());
            OA_CHECK(visible(keyboard.panel(), 0) == first_page);
        }
        press(keyboard, 90, fourth);
        for (const int32_t key : {down, up, page_down, page_up}) {
            OA_CHECK(name_after(key) == "Fleet 3");
            OA_CHECK(visible(keyboard.panel(), 3) == first_page);
        }
        press(keyboard, 90, top + 10);
        keyboard.input({6, 9});
    }
    // Up and Down never bring another save's name into the field: Enter would save over it.
    const auto kept = [&](const char* name) { return loading ? std::string{} : name; };
    OA_CHECK(name_after(down) == kept("Fleet 0"));
    OA_CHECK(visible(keyboard.panel(), 1) == first_page);
    OA_CHECK(name_after(up) == kept("Fleet 0"));
    OA_CHECK(visible(keyboard.panel(), 0) == first_page);
    for (int row = 1; row <= page; ++row)
        OA_CHECK(name_after(down) == kept("Fleet 0"));
    OA_CHECK(visible(keyboard.panel(), page - 1).front() == "Fleet 1");
    for (int row = 1; row < page; ++row)
        keyboard.input({6, up});
    OA_CHECK(visible(keyboard.panel(), 0).front() == "Fleet 1");
    OA_CHECK(name_after(end) == kept("Zulu"));
    OA_CHECK(visible(keyboard.panel(), page - 1) == final_page);
    OA_CHECK(name_after(up) == kept("Zulu"));
    OA_CHECK(visible(keyboard.panel(), page - 2) == final_page);
    OA_CHECK(name_after(home) == kept("Fleet 0"));
    OA_CHECK(visible(keyboard.panel(), 0) == first_page);
    keyboard.input({6, page_down});
    OA_CHECK(visible(keyboard.panel(), 0).front() == "Fleet " + std::to_string(page));
    OA_CHECK(name_after(page_up) == kept("Fleet 0"));
    OA_CHECK(visible(keyboard.panel(), 0) == first_page);
    keyboard.input({6, down});
    keyboard.input({6, 13});
    OA_CHECK(keyboard.action() == (loading ? Action::load : Action::save));
    OA_CHECK(
        accepted.size() == 1 &&
        accepted.front().path == folder / (loading ? "fleet 1.tak" : "fleet 0.tak")
    );
    // A button held beside the knob moves the list until the knob is under the pointer, and
    // one held on an arrow goes on as well. Without a held button the pulses do nothing.
    auto bar = open();
    OA_CHECK(!bar.pulse(60));
    const auto hold = [&](int32_t y) {
        bar.input({0x201, 0, 249 + dx, y + dy, 1});
        const auto pressed = visible_first(bar.panel());
        bool moved = false;
        for (int pulse = 0; pulse < 90; ++pulse)
            moved = bar.pulse(1) || moved;
        const auto held = visible_first(bar.panel());
        OA_CHECK(!bar.pulse(90) && visible_first(bar.panel()) == held);
        bar.input({0x202, 0, 249 + dx, y + dy, 0});
        OA_CHECK(!bar.pulse(90) && visible_first(bar.panel()) == held);
        OA_CHECK(moved == (held != pressed));
        return std::pair{pressed, held};
    };
    const auto [paged, reached] = hold((top + bottom) / 2);
    OA_CHECK(paged == "Fleet 1");
    OA_CHECK(reached != paged && reached != final_page.front());
    OA_CHECK(hold(bottom - 10).second == final_page.front());
    OA_CHECK(label(bar.panel(), "GameName").empty() && bar.action() == Action::none);
    auto cancel = open();
    press(cancel, 70, 330);
    OA_CHECK(cancel.action() == Action::cancel && accepted.empty());
    auto escape = open();
    escape.input({6, 27});
    OA_CHECK(escape.action() == Action::cancel);
    auto remove = open();
    press(remove, 150, 300);
    OA_CHECK(!fs::exists(folder / "fleet 0.tak") && fs::exists(folder / "highwater.tak"));
    OA_CHECK(remove.action() == Action::none && label(remove.panel(), "FileName") == "Fleet 1");
    if (loading) {
        std::ofstream(folder / "fleet 1.tak", std::ios::trunc) << "damaged";
        auto bad = open();
        OA_CHECK(bad.radar().empty());
        press(bad, 90, top + 28);
        OA_CHECK(!bad.radar().empty());
        bad.input({6, 0x194});
        OA_CHECK(bad.radar().empty() && label(bad.panel(), "Map").empty());
        press(bad, 90, top + 10);
        OA_CHECK(bad.action() == Action::none && bad.take_notice().empty());
        press(bad, 430, 332);
        OA_CHECK(bad.action() == Action::corrupt && bad.take_notice() == "SAVED_GAME_CURRUPT");
    } else {
        auto edit = open();
        // The box is told once, and the name takes the keys after it.
        edit.input({6, 9});
        press(edit, 430, 332);
        OA_CHECK(edit.action() == Action::none);
        OA_CHECK(edit.take_notice() == "YOU_MUST_ENTER_A_GAME_NAME" && edit.take_notice().empty());
        for (char c : "bad?"sv)
            edit.input({6, c});
        edit.input({6, 13});
        OA_CHECK(edit.action() == Action::none && edit.take_notice() == "ENTER_VALID_FILENAME");
        OA_CHECK(label(edit.panel(), "GameName") == "bad?");
        OA_CHECK(label(edit.panel(), "HelpText") != "ENTER_VALID_FILENAME");

        // Progress files never appear in Load Game. Keep the name editable.
        for (auto stem : {"highwater"sv, "HighWaterEXP"sv, "highwaterexpedition"sv}) {
            auto reserved = open();
            for (char c : stem)
                reserved.input({6, c});
            reserved.input({6, 13});
            OA_CHECK(reserved.action() == Action::none && accepted.empty());
            OA_CHECK(reserved.take_notice() == "ENTER_VALID_FILENAME");
            OA_CHECK(label(reserved.panel(), "GameName") == stem);
            if (stem == "highwater"sv) {
                for (char c : "fall"sv)
                    reserved.input({6, c});
                reserved.input({6, 13});
                OA_CHECK(reserved.action() == Action::save && reserved.take_notice().empty());
                OA_CHECK(
                    accepted.size() == 1 && accepted.front().path == folder / "highwaterfall.tak"
                );
            }
        }
    }
    fs::remove_all(folder);
    fs::create_directory(folder);
    const auto newer = folder / "Fleet.tak";
    const auto older = folder / "fleet.tak";
    test::write_bank(newer, "Veruna", "North", "maps/Abnar's Terrace.ota", 1);
    if (!fs::exists(older)) {
        test::write_bank(older, "Aramon", "South", "Abnar's Terrace.OTA", 7);
        std::ofstream(folder / "highwater.tak");
        fs::last_write_time(newer, stamp);
        fs::last_write_time(folder / "highwater.tak", stamp - std::chrono::seconds(2));
        fs::last_write_time(older, stamp - std::chrono::seconds(4));
        for (int row : {0, 1}) {
            auto pair = open();
            press(pair, 90, top + 10);
            // Another saved game's name comes into the field, the chosen one's does not.
            OA_CHECK(label(pair.panel(), "GameName").empty());
            press(pair, 90, top + 28);
            if (!row)
                press(pair, 90, top + 10);
            OA_CHECK(label(pair.panel(), "FileName") == "Fleet");
            OA_CHECK(label(pair.panel(), "Map") == (row ? "South" : "North"));
            OA_CHECK(label(pair.panel(), "Side") == (row ? "Aramon" : "Veruna"));
            OA_CHECK(pair.radar().size() == 6 && pair.radar().front() == (row ? 0x207 : 0x201));
            OA_CHECK(accepted.empty());
            pair.input({6, 13});
            pair.input({6, 13});
            OA_CHECK(accepted.size() == 1 && accepted.front().path == (row ? older : newer));
            OA_CHECK(
                accepted.at(0).loading == loading && accepted.at(0).mode == SaveMode::skirmish
            );
            if (loading)
                OA_CHECK(accepted.at(0).max_units == 321);
        }
        if (!loading) {
            auto typed = open();
            press(typed, 90, top + 28);
            press(typed, 120, 97);
            typed.input({6, 'x'});
            typed.input({6, 8});
            typed.input({6, 13});
            OA_CHECK(accepted.size() == 1 && accepted.front().path == newer);
        }
        auto pair = open();
        press(pair, 90, top + 28);
        press(pair, 150, 300);
        OA_CHECK(fs::exists(newer) && !fs::exists(older) && accepted.empty());
        OA_CHECK(label(pair.panel(), "Map") == "North");
        OA_CHECK(pair.radar().size() == 6 && pair.radar().front() == 0x201);
    }
    if (loading) {
        session.mode = SaveMode::campaign;
        session.player = "Marin";
        auto book = open();
        book.input({6, 13});
        OA_CHECK(
            accepted.size() == 1 && accepted.front().path == newer &&
            accepted.front().mode == SaveMode::campaign &&
            accepted.front().campaign == "the iron plague.tdf"
        );
        session.mode = SaveMode::skirmish;
        test::write_bank(newer, "Veruna", "North", "Abnar's Terrace.Ota", 1);
        auto mixed = open();
        mixed.input({6, 13});
        OA_CHECK(accepted.size() == 1 && accepted.front().path == newer);
        // Deleting row zero can change the preview without changing the selection index.
        const auto damaged = folder / "damaged.tak";
        std::ofstream(damaged) << "damaged";
        fs::last_write_time(damaged, fs::last_write_time(newer) - std::chrono::seconds(10));
        auto refresh = open();
        OA_CHECK(label(refresh.panel(), "Map") == "North");
        press(refresh, 150, 300);
        const auto remaining = refresh.panel();
        OA_CHECK(label(remaining, "FileName") == "Damaged" && refresh.radar().empty());
        for (auto name : {"Side", "Map", "GameTime"})
            OA_CHECK(label(remaining, name).empty());
        fs::remove(damaged);
        test::write_bank(newer, "Veruna", "Lost", "missing map.ota", 5);
        auto missing = open();
        missing.input({6, 13});
        OA_CHECK(accepted.empty() && missing.action() == Action::corrupt);
    } else {
        const auto original = folder / (std::string(245, 'a') + ".tak");
        std::error_code ec;
        fs::rename(newer, original, ec);
        if (!ec) {
            const auto other = folder / "other.tak";
            test::write_bank(other, "Aramon", "South", "Abnar's Terrace.ota", 7);
            fs::last_write_time(other, stamp + std::chrono::seconds(60));
            auto limited = open();
            press(limited, 90, top + 28);
            OA_CHECK(label(limited.panel(), "GameName") == "A" + std::string(239, 'a'));
            limited.input({6, 13});
            OA_CHECK(accepted.size() == 1 && accepted.front().path == original);
        }
    }
    fs::remove_all(folder);
    for (auto invalid :
         {SaveSession{{}, session.mode, {}, session.accept},
          SaveSession{folder, session.mode, {}, {}}}) {
        bool rejected = false;
        try {
            Chooser chooser(store, invalid, root.name.text);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        OA_CHECK(rejected);
    }
}

/// Checks that the in-memory journey visits the same controls as the installed screen.
void check_children(const Widget& actual, const Widget& expected) {
    OA_CHECK(actual.children.size() == expected.children.size());
    if (actual.children.size() != expected.children.size())
        return;
    for (size_t i = 0; i < actual.children.size(); ++i) {
        const auto& child = actual.children[i];
        const auto& item = expected.children[i];
        OA_CHECK(child.name.text == item.name.text && child.kind == item.kind);
        check_children(child, item);
    }
}

// Check alternate layouts in a temporary loose archive without touching the installation.
void alternate_layouts(const Widget& root) {
    namespace fs = std::filesystem;
    const auto directory = oa::test::make_scratch_directory("kingdoms-save-layout");
    fs::create_directory(directory / "guis");
    auto write = [&](const oa::formats::gui::Document& doc) {
        std::ofstream file(directory / "guis" / "savegame.gui", std::ios::binary);
        for (const auto& token : oa::formats::gui::tokens(doc))
            file << token << ' ';
        file.close();
        OA_CHECK(file.good());
    };
    bool accepted = false;
    const SaveSession session{directory, SaveMode::skirmish, {}, [&](const SaveRequest&) {
                                  accepted = true;
                              }};
    auto rejects = [&](const oa::formats::gui::Document& doc, std::string_view reason) {
        write(doc);
        oa::AssetStore store(directory);
        bool caught = false;
        try {
            Chooser dialog(store, session, "SaveGame");
        } catch (const std::runtime_error& error) {
            caught = error.what() == reason;
        }
        OA_CHECK(caught);
    };
    rejects({{root, root}}, "Cannot read saved-game dialog.");
    const auto find = [](Widget& panel, std::string_view name) -> Widget& {
        for (auto& w : panel.children)
            if (w.name.text == name)
                return w;
        throw std::runtime_error("Missing layout control.");
    };
    auto panel = root;
    auto& row = find(find(panel, "GameList"), "GameNameTemplate");
    const auto height = row.height;
    row.height = 0;
    rejects({{panel}}, "Empty saved-game row.");
    row.height = height;
    panel.width = 485;
    find(panel, "GameName").state = 0;
    write({{panel}});
    oa::AssetStore store(directory);
    Chooser dialog(store, session, "SaveGame");
    dialog.input({6, 'a'});
    auto shown = dialog.panel();
    OA_CHECK(shown.x == 77);
    auto& edit = find(shown, "GameName");
    OA_CHECK(edit.state == 0 && edit.texts.at(0).text.text == "a");
    // Home and End are the name's while it is typed.
    for (const auto& [code, caret] : {std::pair{0x18f, 0}, {0x190, 1}}) {
        dialog.input({6, code});
        auto moved = dialog.panel();
        OA_CHECK(find(moved, "GameName").caret == caret);
    }
    OA_CHECK(edit.texts.size() == std::max<size_t>(1, find(panel, "GameName").texts.size()));

    // An installed slider can be shortened until there is no room to move its thumb.
    auto& slider = find(find(panel, "GameList"), "slider");
    const auto& up = find(slider, "incbutton");
    find(slider, "decbutton").y = up.y + up.height + find(slider, "sbutton").height;
    write({{panel}});
    for (int i = 0; i < 10; ++i)
        std::ofstream(directory / ("row " + std::to_string(i) + ".tak"));
    oa::AssetStore short_store(directory);
    Chooser short_track(short_store, session, "SaveGame");
    auto before = short_track.panel();
    const auto& thumb = find(before, "sbutton");
    const auto x = thumb.x + thumb.width / 2;
    const auto y = thumb.y + thumb.height / 2;
    short_track.input({0x201, 0, x, y, 1});
    short_track.input({0x200, 0, x, y + 60, 1});
    short_track.input({0x202, 0, x, y + 60, 0});
    auto after = short_track.panel();
    OA_CHECK(find(after, "sbutton").y == thumb.y);
    OA_CHECK(find(after, "FileName").active && !accepted);
    fs::remove_all(directory);
}

void installed(oa::AssetStore& store, bool loading) {
    const auto file = store.read(loading ? "guis/loadgame.gui" : "guis/savegame.gui");
    const auto doc = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()}
    );
    OA_CHECK(doc.ok() && doc.value->roots.size() == 1);
    if (!doc.ok() || doc.value->roots.size() != 1)
        return;
    const auto& root = doc.value->roots.front();
    OA_CHECK(root.name.text == (loading ? "LoadGame" : "SaveGame"));
    OA_CHECK(root.enter_key == root.name.text && root.escape_key == "Cancel");
    OA_CHECK(root.width == 486 && root.height == 344);
    OA_CHECK(root.frames.size() == 2 && root.frames[1].frame == 1);
    check_children(root, Desktop::panel(loading));
    installed_input(store, root, loading);
    if (!loading)
        alternate_layouts(root);
}

/// A save names its map or mission by file. The box shows the title the
/// installed wording gives that file, and a map without one by its file.
void titles(oa::AssetStore& store) {
    const auto folder = oa::test::make_scratch_directory("load-titles");
    constexpr std::array<std::pair<const char*, const char*>, 4> named{{
        {"abnar's terrace", "Abnar's Terrace"},
        {"takx01_dh", "Blood and Gold"},
        {"takmission01_mt", "All Hell Broken Loose"},
        {"my own map", "my own map"},
    }};
    language::bind_files(&store);
    for (const auto& [file, title] : named) {
        test::write_bank(folder / "one.tak", "TAROS", file, file, 1);
        for (const char* button : {"LoadGame", "SaveGame"}) {
            SaveSession session;
            session.folder = folder;
            session.accept = [](const SaveRequest&) {};
            const Chooser box(store, std::move(session), button);
            const auto shown = box.panel();
            OA_CHECK(label(shown, "Map") == title);
            OA_CHECK(label(shown, "Side") == "TAROS");
        }
    }
    language::bind_files(nullptr);
    std::filesystem::remove_all(folder);
}

void screens_test() {
    // These are the mission kind values exchanged with the frontend.
    OA_CHECK(static_cast<int32_t>(SaveMode::campaign) == 1);
    OA_CHECK(static_cast<int32_t>(SaveMode::skirmish) == 2);
    OA_CHECK(static_cast<int32_t>(SaveMode::multiplayer) == 3);
    const auto folder = oa::test::kingdoms_game_directory();
    if (folder.empty()) {
        if (oa::test::kingdoms_game_data_required())
            (void)oa::test::require_kingdoms_game_directory("saved-game dialogs");
        load_selection();
        save_names();
        return;
    }
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    installed(store, true);
    installed(store, false);
    titles(store);
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        screens_test();
    } else {
        opening();
        filtering();
        rows();
        boundaries();
        preview();
        save_names();
        load_selection();
    }
    return oa::test::check_exit_status();
}
