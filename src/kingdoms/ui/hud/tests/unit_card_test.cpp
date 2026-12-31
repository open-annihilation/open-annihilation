// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::hud;

void screen_stream(frontend::screens::ScreenHooks& screen) {
    screen.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 99; };
    screen.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    screen.make_stream = [](void*, uint32_t) -> oa_ref32 { return 32; };
    screen.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    screen.prepare_load = [](void*, oa_ref32, int32_t* out) { *out = 1; };
    screen.finish_stream = [](void*, oa_ref32) {};
    screen.destroy_stream = [](void*, oa_ref32, int32_t) {};
    screen.release_bytes = [](void*, oa_ref32) {};
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/unit_card_test.txt"
};

namespace bar_tests {
enum BarSlotsBuffer : int8_t { bar_slots_bar, bar_slots_slots, bar_slots_progress };

struct BarSlotsCase {
    oa::test::Ref bar_ref{};
    /// Index into bar_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BarSlotsCalled : uint8_t {
    bar_slots_calls_find,
    bar_slots_calls_cast,
    bar_slots_calls_allocate,
    bar_slots_calls_wrap
};

inline const auto& bar_slots_cases = reference_file.cases<BarSlotsCase, 3>("bar_slots");
inline const auto& bar_slots_calls = reference_file.calls<BarSlotsCalled, 5, 34>("bar_slots");

enum BottomBuffer : int8_t { bottom_bar, bottom_loaded, bottom_desk };

struct BottomCase {
    oa::test::Ref bar_ref{};
    oa::test::Ref loaded_ref{};
    uint16_t bar_type{};
    oa::test::Ref loaded_parent{};
    uint8_t loaded_close{};
    oa::test::Ref result{};
    /// Index into bottom_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bottom_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BottomCalled : uint8_t {
    bottom_calls_init,
    bottom_calls_stream,
    bottom_calls_save,
    bottom_calls_read,
    bottom_calls_load,
    bottom_calls_parent,
    bottom_calls_bars,
    bottom_calls_release,
    bottom_calls_end
};

inline const auto& bottom_cases = reference_file.cases<BottomCase, 1>("bottom");
inline const auto& bottom_changes = reference_file.changes<6>("bottom");
inline const auto& bottom_calls = reference_file.calls<BottomCalled, 2, 9>("bottom");

enum MarkerBuffer : int8_t { marker_drag };

struct MarkerCase {
    oa::test::Ref drag_ref{};
    int32_t drag_x{};
    int32_t drag_y{};
    int32_t drag_end_x{};
    int32_t drag_end_y{};
    uint8_t drag_down{};
    /// Index into marker_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MarkerCalled : uint8_t { marker_calls_solid, marker_calls_line };

inline const auto& marker_cases = reference_file.cases<MarkerCase, 3>("marker");
inline const auto& marker_calls = reference_file.calls<MarkerCalled, 5, 4>("marker");

enum TilesBuffer : int8_t { tiles_panel, tiles_row };

struct TilesCase {
    oa::test::Ref panel_ref{};
    int32_t panel_width{};
    int32_t panel_top{};
    oa::test::Ref panel_images{};
    int32_t row_image{};
    uint8_t result{};
    /// Index into tiles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TilesCalled : uint8_t { tiles_calls_size, tiles_calls_draw, tiles_calls_children };

inline const auto& tiles_cases = reference_file.cases<TilesCase, 6>("tiles");
inline const auto& tiles_calls = reference_file.calls<TilesCalled, 5, 19>("tiles");

using present::core::PictureRect;

void check_marker() {
    struct Ink {
        PictureRect box{};
        uint32_t fill{};
        std::array<uint32_t, 5> line{};
        int calls{};
    };

    // Coordinates of the rectangle passed to the fill operation.
    constexpr PictureRect boxes[] = {
        {24, -93, 30, -87}, {2147483644, 2147483645, -2147483646, -2147483645}
    };
    size_t index{};
    for (const auto& row : marker_cases) {
        Ink ink{};
        HudDragHooks hooks{};
        hooks.context = &ink;
        hooks.solid = [](void* p, const PictureRect& box, uint32_t colour) {
            auto& out = *static_cast<Ink*>(p);
            OA_CHECK(out.calls++ == 0);
            out.box = box;
            out.fill = colour;
        };
        hooks.line = [](void* p, int32_t x, int32_t y, int32_t ex, int32_t ey, uint32_t colour) {
            auto& out = *static_cast<Ink*>(p);
            OA_CHECK(out.calls++ == 1);
            out.line = {uint32_t(x), uint32_t(y), uint32_t(ex), uint32_t(ey), colour};
        };
        HudDrag drag{{row.drag_x, row.drag_y}, {row.drag_end_x, row.drag_end_y}, {}, row.drag_down};
        ui_hud_draw_drag_marker(drag, hooks);
        OA_CHECK(uint32_t(ink.calls) == row.call_count);
        if (row.call_count) {
            OA_CHECK(std::memcmp(&ink.box, &boxes[index], sizeof ink.box) == 0);
            ++index;
            const auto* calls = marker_calls + row.first_call;
            OA_CHECK(ink.fill == calls[0].arguments[1].offset);
            for (size_t i = 0; i < 5; ++i)
                OA_CHECK(ink.line[i] == calls[1].arguments[i].offset);
        }
    }
}

struct Display {
    gui::DesktopRecords records{};
    SelectionDesktop desktop{};
    KingdomsUiBlock focus{};
    BottomBar bar{};
    KingdomsStatic banner{};
    KingdomsWindow slots[6]{};
    gui::AnimStatic labels[4]{};
    std::array<oa_ref32, 10> children{};
    std::array<int32_t, 2> frames{};
    std::array<std::string, 6> names{
        "UnitInfo1", "HealthBar", "ManaBar", "UnitInfo2", "HealthBar", "ManaBar"
    };
    std::vector<std::pair<oa_ref32, void*>> objects{};
    std::vector<int> events{};
    std::vector<uint32_t> allocations{};
    std::vector<oa_ref32> controls{};
    bool fail{};

    static Display& get(void* p) { return *static_cast<Display*>(p); }

    Display() {
        records.desktop = 1;
        desktop.panel.font_id = -1;
        objects = {{1, &focus}, {2, &desktop.panel}, {3, &bar.panel}, {4, &banner}};
        for (int i = 0; i < 6; ++i) {
            objects.emplace_back(10 + i, &slots[i]);
            slots[i].name = i + 1;
        }
        for (int i = 0; i < 4; ++i)
            objects.emplace_back(20 + i, &labels[i]);
        for (int i = 0; i < 10; ++i)
            objects.emplace_back(100 + 4 * i, &children[i]);
        for (int i = 0; i < 2; ++i)
            objects.emplace_back(200 + 4 * i, &frames[i]);
        desktop.panel.children_begin = desktop.panel.children_end = 100;
        desktop.panel.children_cap = 108;
        auto& store = records.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            for (auto [id, object] : get(p).objects)
                if (id == ref)
                    return static_cast<uint8_t*>(object);
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* p, const void* object) -> oa_ref32 {
            for (auto [id, byte] : get(p).objects)
                if (byte == object)
                    return id;
            OA_CHECK(false);
            return 0;
        };
        store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref - 1).data(); };
        store.allocate = [](void* p, uint32_t bytes) -> oa_ref32 {
            auto& d = get(p);
            d.allocations.push_back(bytes);
            if (bytes == 121)
                return 4;
            return d.fail ? 0 : 19 + static_cast<oa_ref32>(d.allocations.size());
        };
        auto& h = records.hooks;
        h.context = this;
        h.desktop_remove = [](void* p, oa_ref32 id) { get(p).events.push_back(100 + int(id)); };
        h.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            OA_CHECK(std::string_view(kind) == "Static");
            get(p).controls.push_back(ref);
            return true;
        };
    }
};

void check_tiles() {
    oa::test::expect_abort([] {
        Display d;
        d.bar.panel.width = 32;
        d.bar.panel.frame_begin = 200;
        d.frames = {99, 42};
        UnitBarHooks hooks{};
        hooks.measure = [](void*, int32_t, int32_t& w, int32_t& h) {
            w = 0;
            h = 5;
        };
        d.records.hooks.draw_image = [](void*, int32_t, int32_t, int32_t, int32_t, int32_t) {
            std::_Exit(1);
        };
        (void)ui_hud_draw_bottom_bar(d.bar, d.records, hooks);
    });
    for (const auto& row : tiles_cases) {
        Display d;
        d.frames = {99, row.row_image};
        auto& panel = d.bar.panel;
        panel.width = row.panel_width;
        panel.top = row.panel_top;
        panel.frame_begin = 200;
        panel.children_begin = 108;
        panel.children_end = 112;
        d.children[2] = 10;
        UnitBarHooks hooks{};
        hooks.context = &d;
        hooks.measure = [](void* p, int32_t id, int32_t& w, int32_t& h) {
            auto& out = Display::get(p);
            out.events.push_back(id);
            w = id == 21 ? 1 : 16;
            h = 5;
        };
        d.records.hooks.draw_image =
            [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) {
                auto& events = Display::get(p).events;
                events.insert(events.end(), {x, y, w, h, id});
            };
        d.records.hooks.handle =
            [](void* p, oa_ref32 id, int32_t code, const gui::WindowMessage* msg) {
                OA_CHECK(id == 10 && code == 1 && msg == nullptr);
                Display::get(p).events.push_back(-1);
                return true;
            };
        OA_CHECK(uint8_t(ui_hud_draw_bottom_bar(d.bar, d.records, hooks)) == row.result);
        std::vector<int> expected;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = tiles_calls[row.first_call + i];
            if (call.called == tiles_calls_children)
                expected.push_back(-1);
            else if (call.called == tiles_calls_size)
                expected.push_back(static_cast<int>(call.arguments[0].offset));
            else
                for (auto arg : call.arguments)
                    expected.push_back(static_cast<int32_t>(arg.offset));
        }
        OA_CHECK(d.events == expected);
    }
}

void check_construct() {
    for (const auto& row : bottom_cases) {
        Display d;
        d.bar.picture_type = row.bar_type;
        d.fail = true;
        d.records.hooks.desktop_remove = [](void* p, oa_ref32 id) {
            auto& display = Display::get(p);
            display.events.push_back(100 + int(id));
            display.children[2] = 10;
            display.children[3] = 11;
            display.bar.panel.children_begin = 108;
            display.bar.panel.children_end = 112;
            display.slots[0].children_begin = 112;
            display.slots[0].children_end = 116;
        };
        KingdomsPanel loaded{};
        loaded.parent = 2;
        loaded.close = row.loaded_close;
        loaded.left = 51;
        UnitBarHooks hooks{};
        hooks.panel_calls = 78;
        hooks.bar_calls = 41;
        hooks.panels.context = &d;
        hooks.panels.construct_window = [](void* p, KingdomsWindow& w) -> KingdomsWindow& {
            OA_CHECK(&w == &Display::get(p).bar.panel);
            Display::get(p).events.push_back(9);
            return w;
        };
        hooks.animation.context = &d;
        hooks.animation.widget_type = [](void* p, KingdomsWindow& source) -> int32_t {
            auto& display = Display::get(p);
            OA_CHECK(display.bar.panel.calls == 41 && !display.bar.picture_type);
            OA_CHECK(source.left == 51 && !source.close);
            display.events.push_back(10);
            return 8;
        };
        hooks.animation.write_fields = [](void* p, KingdomsWindow& source, std::ostream& fields) {
            Display::get(p).events.push_back(11);
            fields << "5 1 " << int32_t(source.left) << " 29 61 23 1 0 0 0 0 0 0 0 0 0 0";
        };
        const auto* calls = bottom_calls + row.first_call;
        OA_CHECK(calls[5].arguments[1].buffer == row.loaded_parent.buffer);
        OA_CHECK(&d.bar.construct(loaded, d.records, hooks) == &d.bar);
        OA_CHECK(d.bar.panel.parent == 2 && d.children[0] == 3);
        OA_CHECK(d.bar.panel.calls == 41 && d.bar.panel.left == 51 && d.bar.panel.top == 29);
        OA_CHECK(d.bar.panel.width == 61 && d.bar.panel.height == 23 && d.bar.panel.enabled);
        OA_CHECK(
            d.bar.picture_type == 0 &&
            loaded.close == bottom_changes[row.first_change + row.change_count - 1].value
        );
        OA_CHECK((d.events == std::vector<int>{9, 10, 11, 103}));
        OA_CHECK(calls[6].called == bottom_calls_bars);
        OA_CHECK(d.controls == std::vector<oa_ref32>{11});
        OA_CHECK(d.allocations.size() == 1);
    }
}

struct LabelRows {
    gui::AnimRange states[2]{};
    uint32_t flags[2]{};
    int32_t images[2]{};
    gui::AnimBuffer<int32_t> pictures[2]{{400, {images, 1}}, {404, {images + 1, 1}}};
    KingdomsProgress child{};

    gui::AnimStore rows() { return {{250, states}, {300, flags}, pictures}; }
};

struct Progress {
    LabelRows labels[4]{};
    KingdomsUi ui{};
    int32_t handles[2]{-1, -1};
    std::vector<oa_ref32> names{};
    size_t next{};
    size_t children{};

    static Progress& get(void* p) { return *static_cast<Progress*>(p); }

    UnitBarHooks hooks() {
        UnitBarHooks h{};
        h.context = this;
        h.storage = [](void* p, gui::AnimStatic&) {
            auto& state = get(p);
            return state.labels[state.next++].rows();
        };
        auto& a = h.animation;
        a.context = this;
        a.static_init = [](void*, KingdomsWindow& w) { w = {}; };
        a.resize_states = [](void*, KingdomsWindow& w, int32_t count) { w.state_count = count; };
        a.set_state = [](void*, KingdomsWindow& w, int32_t index) { w.state_index = index; };
        a.set_width = [](void*, KingdomsWindow& w, int32_t width) { w.width = width; };
        a.set_height = [](void*, KingdomsWindow& w, int32_t height) { w.height = height; };
        a.shown = [](void*, const KingdomsWindow& w) { return w.enabled != 0; };
        a.set_name = [](void* p, KingdomsWindow& w, oa_ref32 name) {
            get(p).names.push_back(name);
            w.name = name;
        };
        a.set_parent = [](void*, KingdomsWindow& w, oa_ref32 parent) { w.parent = parent; };
        a.acquire = [](void* p) -> const KingdomsUi& { return get(p).ui; };
        a.handles = [](void* p, oa_ref32) -> std::span<const int32_t> { return get(p).handles; };
        a.images.copy_indexed_strings = [](void*,
                                           oa_ref32,
                                           int32_t,
                                           oa_ref32& file,
                                           oa_ref32& label,
                                           uint32_t& tag,
                                           uint32_t& kind) {
            file = label = 0;
            tag = kind = 0;
        };
        a.take_name = [](void*, oa_ref32) { return std::string{}; };
        a.label = [](void*, const KingdomsUi&, int32_t) { return std::string{}; };
        a.state_text = [](void*, KingdomsWindow&, int32_t, const char*, int32_t) {};
        a.unlock = [](void*) {};
        auto& widget = h.widgets;
        widget.context = this;
        widget.make_progress = [](void* p, uint32_t bytes) {
            OA_CHECK(bytes == 134);
            auto& state = get(p);
            return &state.labels[state.children++].child;
        };
        widget.create_progress = [](void*, KingdomsProgress& child) { return &child; };
        widget.place_child = [](void*,
                                KingdomsProgress*,
                                const char* name,
                                int32_t,
                                int32_t,
                                int32_t,
                                int32_t,
                                KingdomsWindow*,
                                int32_t) { OA_CHECK(std::string_view(name) == "ProgressBar"); };
        widget.set_colour = [](void*, KingdomsProgress*, int32_t, int32_t, int32_t, int32_t) {};
        return h;
    }
};

void check_bars() {
    for (const auto& row : bar_slots_cases) {
        Display d;
        Progress progress;
        auto hooks = progress.hooks();
        const auto* calls = bar_slots_calls + row.first_call;
        std::vector<uint32_t> expected;
        std::vector<oa_ref32> labels;
        std::vector<oa_ref32> controls;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            auto& event = calls[i];
            if (event.called == bar_slots_calls_allocate) {
                d.fail = event.result.buffer == -1;
                expected.push_back(static_cast<uint32_t>(event.arguments[0].offset));
            } else if (event.called == bar_slots_calls_wrap)
                labels.push_back(static_cast<oa_ref32>(1 + event.arguments[1].offset / 121));
            else if (event.called == bar_slots_calls_cast)
                controls.push_back(static_cast<oa_ref32>(10 + event.arguments[0].offset / 121));
        }
        if (calls[0].result.buffer == bar_slots_slots) {
            d.children = {0, 0, 10, 13, 11, 12, 14, 15};
            d.bar.panel.children_begin = 108;
            d.bar.panel.children_end = 116;
            d.slots[0].children_begin = 116;
            d.slots[0].children_end = 124;
            d.slots[3].children_begin = 124;
            d.slots[3].children_end = 132;
            for (auto& slot : d.slots)
                slot.state_count = 2;
        }
        ui_hud_place_unit_bars(d.bar, d.records, hooks);
        OA_CHECK(d.controls == controls && d.allocations == expected);
        OA_CHECK(progress.names == labels && progress.children == labels.size());
        for (auto id : controls)
            OA_CHECK(d.slots[id - 10].close == !d.fail);
    }
}

void check_bar() {
    check_marker();
    check_tiles();
    check_construct();
    check_bars();
}

} // namespace bar_tests

namespace card_tests {
enum CardButtonsBuffer : int8_t {
    card_buttons_panel,
    card_buttons_menu,
    card_buttons_game,
    card_buttons_units,
    card_buttons_defs,
    card_buttons_weapons,
    card_buttons_primary,
    card_buttons_secondary,
    card_buttons_special
};

struct CardButtonsCase {
    oa::test::Ref root{};
    oa::test::Ref game_units{};
    oa::test::Ref game_last{};
    oa::test::Ref units_defn{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_mana{};
    oa::test::Ref units_primary{};
    oa::test::Ref units_secondary{};
    oa::test::Ref units_special{};
    uint32_t defs_special{};
    /// Bit pattern.
    uint32_t weapons_first{};
    /// Bit pattern.
    uint32_t weapons_second{};
    /// Bit pattern.
    uint32_t weapons_third{};
    uint8_t primary_enabled{};
    oa::test::Ref primary_table{};
    int32_t primary_brush{};
    int32_t primary_state{};
    int32_t primary_count{};
    oa::test::Ref primary_frames{};
    uint8_t secondary_enabled{};
    oa::test::Ref secondary_table{};
    int32_t secondary_brush{};
    int32_t secondary_state{};
    int32_t secondary_count{};
    oa::test::Ref secondary_frames{};
    uint8_t special_enabled{};
    oa::test::Ref special_table{};
    int32_t special_brush{};
    int32_t special_state{};
    int32_t special_count{};
    oa::test::Ref special_frames{};
    oa::test::Ref game_ref{};
    uint32_t selected{};
    uint16_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint16_t slot_after{};
    /// Index into card_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CardButtonsCalled : uint8_t { card_buttons_calls_find };

inline const auto& card_buttons_cases = reference_file.cases<CardButtonsCase, 19>("card_buttons");
inline const auto& card_buttons_changes = reference_file.changes<27>("card_buttons");
inline const auto& card_buttons_calls =
    reference_file.calls<CardButtonsCalled, 3, 55>("card_buttons");

enum CardFeatureBuffer : int8_t {
    card_feature_feature,
    card_feature_panel,
    card_feature_prefs,
    card_feature_options,
    card_feature_table,
    card_feature_label,
    card_feature_health,
    card_feature_mana,
    card_feature_experience,
    card_feature_health_back,
    card_feature_mana_back,
    card_feature_kills
};

struct CardFeatureCase {
    oa::test::Ref definition{};
    oa::test::Ref root{};
    oa::test::Ref prefs_options{};
    uint8_t options_details{};
    uint8_t options_names{};
    uint8_t label_enabled{};
    oa::test::Ref label_table{};
    int32_t label_brush{};
    int32_t label_state{};
    int32_t label_count{};
    oa::test::Ref label_frames{};
    uint8_t health_enabled{};
    oa::test::Ref health_table{};
    int32_t health_brush{};
    int32_t health_state{};
    int32_t health_count{};
    oa::test::Ref health_frames{};
    uint8_t mana_enabled{};
    oa::test::Ref mana_table{};
    int32_t mana_brush{};
    int32_t mana_state{};
    int32_t mana_count{};
    oa::test::Ref mana_frames{};
    uint8_t experience_enabled{};
    oa::test::Ref experience_table{};
    int32_t experience_brush{};
    int32_t experience_state{};
    int32_t experience_count{};
    oa::test::Ref experience_frames{};
    uint8_t health_back_enabled{};
    oa::test::Ref health_back_table{};
    int32_t health_back_brush{};
    int32_t health_back_state{};
    int32_t health_back_count{};
    oa::test::Ref health_back_frames{};
    uint8_t mana_back_enabled{};
    oa::test::Ref mana_back_table{};
    int32_t mana_back_brush{};
    int32_t mana_back_state{};
    int32_t mana_back_count{};
    oa::test::Ref mana_back_frames{};
    uint8_t kills_enabled{};
    oa::test::Ref kills_table{};
    int32_t kills_brush{};
    int32_t kills_state{};
    int32_t kills_count{};
    oa::test::Ref kills_frames{};
    oa::test::Ref settings{};
    /// Index into card_feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CardFeatureCalled : uint8_t {
    card_feature_calls_find,
    card_feature_calls_cast,
    card_feature_calls_caption,
    card_feature_calls_lookup
};

inline const auto& card_feature_cases = reference_file.cases<CardFeatureCase, 4>("card_feature");
inline const auto& card_feature_changes = reference_file.changes<26>("card_feature");
inline const auto& card_feature_calls =
    reference_file.calls<CardFeatureCalled, 5, 50>("card_feature");

enum CardUnitBuffer : int8_t {
    card_unit_bar,
    card_unit_panel,
    card_unit_game,
    card_unit_mode,
    card_unit_unit,
    card_unit_player,
    card_unit_defs,
    card_unit_extra,
    card_unit_table,
    card_unit_images,
    card_unit_label,
    card_unit_health,
    card_unit_mana,
    card_unit_experience,
    card_unit_health_back,
    card_unit_mana_back,
    card_unit_picture,
    card_unit_kills
};

struct CardUnitCase {
    oa::test::Ref self{};
    oa::test::Ref selected{};
    oa::test::Ref root{};
    uint16_t bar_kind{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_mode{};
    uint32_t mode_value{};
    uint16_t unit_kind{};
    oa::test::Ref unit_extra{};
    int16_t unit_health{};
    oa::test::Ref unit_defn{};
    oa::test::Ref unit_player{};
    /// Bit pattern.
    uint32_t unit_mana{};
    uint16_t unit_kills{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint32_t defs_health{};
    /// Bit pattern.
    uint32_t defs_cap{};
    uint32_t defs_flags{};
    int32_t images_first{};
    int32_t images_second{};
    uint8_t label_enabled{};
    oa::test::Ref label_table{};
    int32_t label_brush{};
    int32_t label_state{};
    int32_t label_count{};
    oa::test::Ref label_frames{};
    uint8_t health_enabled{};
    oa::test::Ref health_table{};
    int32_t health_brush{};
    int32_t health_state{};
    int32_t health_count{};
    oa::test::Ref health_frames{};
    uint8_t mana_enabled{};
    oa::test::Ref mana_table{};
    int32_t mana_brush{};
    int32_t mana_state{};
    int32_t mana_count{};
    oa::test::Ref mana_frames{};
    uint8_t experience_enabled{};
    oa::test::Ref experience_table{};
    int32_t experience_brush{};
    int32_t experience_state{};
    int32_t experience_count{};
    oa::test::Ref experience_frames{};
    uint8_t health_back_enabled{};
    oa::test::Ref health_back_table{};
    int32_t health_back_brush{};
    int32_t health_back_state{};
    int32_t health_back_count{};
    oa::test::Ref health_back_frames{};
    uint8_t mana_back_enabled{};
    oa::test::Ref mana_back_table{};
    int32_t mana_back_brush{};
    int32_t mana_back_state{};
    int32_t mana_back_count{};
    oa::test::Ref mana_back_frames{};
    uint8_t picture_enabled{};
    oa::test::Ref picture_table{};
    int32_t picture_brush{};
    int32_t picture_state{};
    int32_t picture_count{};
    oa::test::Ref picture_frames{};
    uint8_t kills_enabled{};
    oa::test::Ref kills_table{};
    int32_t kills_brush{};
    int32_t kills_state{};
    int32_t kills_count{};
    oa::test::Ref kills_frames{};
    oa::test::Ref game_ref{};
    /// Index into card_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CardUnitCalled : uint8_t {
    card_unit_calls_find,
    card_unit_calls_cast,
    card_unit_calls_caption,
    card_unit_calls_limit,
    card_unit_calls_amount,
    card_unit_calls_color,
    card_unit_calls_level,
    card_unit_calls_size,
    card_unit_calls_load,
    card_unit_calls_release,
    card_unit_calls_retain
};

using CardUnitCall = oa::test::Call<CardUnitCalled, 5>;

inline const auto& card_unit_cases = reference_file.cases<CardUnitCase, 13>("card_unit");
inline const auto& card_unit_changes = reference_file.changes<211>("card_unit");
inline const auto& card_unit_calls = reference_file.calls<CardUnitCalled, 5, 278>("card_unit");

using namespace oa::kingdoms;

struct CardScene {
    KingdomsWindow root{};
    std::array<KingdomsWindow, 8> controls{};
    std::array<std::string, 8> names{};
    std::array<oa_ref32, 8> links{};
    std::array<int32_t, 3> images{};
    CardHooks hooks{};
    std::vector<std::string> classes{};
    std::vector<std::string> captions{};
    std::vector<oa_ref32> costs{};
    std::vector<std::string> lookups{};
    int requests{};
    KingdomsPlayer player{};
    KingdomsUnitDef definition{};
    KingdomsUnit units[3]{};
    double prices[3]{};
    std::span<const CardUnitCall> effects{};

    static CardScene& get(void* context) { return *static_cast<CardScene*>(context); }

    CardUnitCall next(CardUnitCalled called) {
        if (effects.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto call = effects.front();
        OA_CHECK(call.called == called);
        effects = effects.subspan(1);
        return call;
    }

    void progress(CardUnitCalled kind, KingdomsWindow& window, uint32_t value) {
        const auto call = next(kind);
        OA_CHECK(&window == &controls[call.arguments[0].buffer - card_unit_label]);
        OA_CHECK(value == call.arguments[1].offset);
    }

    CardScene() {
        root.children_begin = 100;
        root.children_end = 132;
        names = {
            "UnitText",
            "HealthBar",
            "ManaBar",
            "Experience",
            "HealthBack",
            "ManaBack",
            "UnitImage",
            "KillCount"
        };
        for (std::size_t i = 0; i < controls.size(); ++i) {
            links[i] = static_cast<oa_ref32>(i + 1);
            auto& control = controls[i];
            control.name = links[i];
            control.brush_id = -1;
            control.enabled = 2;
            control.state_count = 3;
        }
        controls[6].frame_begin = 200;
        hooks.context = this;
        hooks.store.context = this;
        hooks.toolkit.context = this;
        hooks.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = get(p);
            if (ref >= 200)
                return reinterpret_cast<uint8_t*>(s.images.data()) + (ref - 200);
            if (ref >= 100)
                return reinterpret_cast<uint8_t*>(s.links.data()) + (ref - 100);
            return reinterpret_cast<uint8_t*>(&s.controls.at(ref - 1));
        };
        hooks.store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            auto& s = get(p);
            for (std::size_t i = 0; i < s.controls.size(); ++i)
                if (&s.controls[i] == address)
                    return static_cast<oa_ref32>(i + 1);
            OA_CHECK(false);
            return 0;
        };
        hooks.store.name_text = [](void* p, oa_ref32 ref) {
            return get(p).names.at(ref - 1).data();
        };
        hooks.toolkit.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& s = get(p);
            s.classes.push_back(s.names.at(ref - 1) + "/" + name);
            return true;
        };
        hooks.toolkit.create_color = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            const auto call = get(p).next(card_unit_calls_color);
            OA_CHECK(r == call.arguments[0].offset);
            OA_CHECK(g == call.arguments[1].offset);
            OA_CHECK(b == call.arguments[2].offset);
            OA_CHECK(a == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.toolkit.add_image = [](void* p, int32_t id) {
            const auto call = get(p).next(card_unit_calls_retain);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        hooks.toolkit.release_image = [](void* p, int32_t id) {
            const auto call = get(p).next(card_unit_calls_release);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        hooks.definition = [](void* p, oa_ref32 id) -> const KingdomsUnitDef* {
            OA_CHECK(id == 11);
            return &get(p).definition;
        };
        hooks.type = [](void* p, uint16_t index) -> const KingdomsUnitDef* {
            OA_CHECK(index == 1);
            return &get(p).definition;
        };
        hooks.owner = [](void* p, oa_ref32 id) -> const KingdomsPlayer* {
            OA_CHECK(id == 22);
            return &get(p).player;
        };
        hooks.suffix = [](void*, oa_ref32 id) {
            OA_CHECK(id == 33);
            return "Extra";
        };
        hooks.lookup = [](void* p, const char* name) {
            get(p).lookups.emplace_back(name);
            return name;
        };
        hooks.caption = [](void* p, KingdomsWindow& window, const char* text, int32_t style) {
            auto& s = get(p);
            s.captions.emplace_back(text);
            if (s.effects.empty()) {
                OA_CHECK(&window == &s.controls.front());
                OA_CHECK(style == 1);
            } else {
                const auto call = s.next(card_unit_calls_caption);
                const auto index = call.arguments[0].buffer - card_unit_label;
                OA_CHECK(&window == &s.controls.at(static_cast<std::size_t>(index)));
                OA_CHECK(style == call.arguments[2].offset);
            }
        };
        hooks.progress_limit = [](void* p, KingdomsWindow& w, uint32_t n) {
            get(p).progress(card_unit_calls_limit, w, n);
        };
        hooks.progress_amount = [](void* p, KingdomsWindow& w, uint32_t n) {
            get(p).progress(card_unit_calls_amount, w, n);
        };
        hooks.level = [](void* p, const KingdomsUnit& u) {
            OA_CHECK(&u == &get(p).units[1]);
            const auto call = get(p).next(card_unit_calls_level);
            OA_CHECK(call.arguments[0].buffer == card_unit_unit);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.picture_size = [](void* p, const char* path) {
            const std::string file(path);
            OA_CHECK(file == "anims\\buildpic\\Icon.jpg");
            return static_cast<int32_t>(get(p).next(card_unit_calls_size).result.offset);
        };
        hooks.load_picture = [](void* p, const char* path, int32_t mode) {
            const std::string file(path);
            OA_CHECK(file == "buildpic\\Icon.jpg");
            const auto call = get(p).next(card_unit_calls_load);
            OA_CHECK(mode == call.arguments[1].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.selected_slot = [](void* p, const HudSelection& current) -> uint16_t {
            ++get(p).requests;
            return current.count == 1 ? current.last_slot : 0;
        };
        hooks.mana_cost = [](void* p, oa_ref32 ref, const KingdomsUnit& u) {
            auto& s = get(p);
            OA_CHECK(&u == &s.units[1]);
            s.costs.push_back(ref);
            return s.prices[ref - 1];
        };
    }
};

template <class T>
void card_patch(T& expected, uint32_t offset, uint8_t value) {
    OA_CHECK(offset < sizeof(T));
    if (offset < sizeof(T))
        reinterpret_cast<uint8_t*>(&expected)[offset] = value;
}

void check_card_buttons() {
    for (const auto& row : card_buttons_cases) {
        CardScene s;
        s.names = {"UnitMenu", "PrimaryWeapon", "SecondaryWeapon", "SpecialWeapon", "", "", "", ""};
        s.root.children_end = 104;
        s.controls[0].children_begin = 104;
        s.controls[0].children_end = 116;
        s.controls[1].state_index = row.primary_state;
        s.controls[2].state_index = row.secondary_state;
        s.controls[3].state_index = row.special_state;
        auto& unit = s.units[1];
        unit.flags = row.units_flags;
        unit.mana_current = std::bit_cast<float>(row.units_mana);
        const auto calls = std::span(card_buttons_calls).subspan(row.first_call, row.call_count);
        const oa::test::Ref slots[] = {row.units_primary, row.units_secondary, row.units_special};
        const bool menu = calls.front().result.buffer == card_buttons_menu;
        if (!menu)
            s.links[0] = 0;
        std::size_t lookup = 1;
        for (uint32_t i = 0; i < 3; ++i) {
            if (slots[i].buffer == card_buttons_weapons) {
                unit.weapons[i].weapon = i + 1;
                if (lookup < calls.size() && calls[lookup++].result.buffer < 0)
                    s.links[i + 1] = 0;
            }
        }
        s.units[2] = unit;
        s.prices[0] = std::bit_cast<float>(row.weapons_first);
        s.prices[1] = std::bit_cast<float>(row.weapons_second);
        s.prices[2] = std::bit_cast<float>(row.weapons_third);
        auto expected = s.controls;
        for (const auto& change :
             std::span(card_buttons_changes).subspan(row.first_change, row.change_count))
            card_patch(
                expected.at(static_cast<std::size_t>(change.buffer - card_buttons_primary + 1)),
                change.offset,
                change.value
            );
        ui_hud_set_weapon_buttons(
            s.root, {row.selected, row.slot}, std::span(s.units).first(2), s.hooks
        );
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(s.requests == (menu ? (row.selected == 1 && row.slot ? 2 : 1) : 0));
        std::vector<oa_ref32> buttons;
        for (const auto& call : calls) {
            OA_CHECK(call.called == card_buttons_calls_find);
            if (call.result.buffer < 0)
                continue;
            if (call.arguments[0].buffer == card_buttons_menu)
                buttons.push_back(
                    static_cast<oa_ref32>(call.result.buffer - card_buttons_primary + 1)
                );
            else
                OA_CHECK(call.result.buffer == card_buttons_menu);
        }
        OA_CHECK(s.costs == buttons);
    }
}

const std::vector<std::string> card_classes{
    "UnitText/Static",
    "HealthBar/AnimProgressBar",
    "ManaBar/AnimProgressBar",
    "Experience/Static",
    "HealthBack/Static",
    "ManaBack/Static"
};

void check_card_features() {
    for (const auto& row : card_feature_cases) {
        CardScene s;
        const auto calls = std::span(card_feature_calls).subspan(row.first_call, row.call_count);
        auto classes = card_classes;
        if (calls.front().result.buffer < 0) {
            s.links[0] = 0;
            classes.erase(classes.begin());
        }
        auto expected = s.controls;
        for (const auto& change :
             std::span(card_feature_changes).subspan(row.first_change, row.change_count)) {
            const auto index =
                change.buffer == card_feature_kills ? 7 : change.buffer - card_feature_label;
            card_patch(expected.at(static_cast<std::size_t>(index)), change.offset, change.value);
        }
        KingdomsFeature feature{};
        std::memcpy(feature.name, "Rock", sizeof("Rock"));
        std::memcpy(feature.description, "Heavy", sizeof("Heavy"));
        ui_hud_fill_unit_bars(
            feature, s.root, row.options_names != 0, row.options_details != 0, s.hooks
        );
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(s.classes == classes);
        std::vector<std::string> lookups;
        std::vector<std::string> captions;
        for (const auto& call : calls) {
            if (call.called == card_feature_calls_lookup)
                lookups.emplace_back(call.arguments[0].offset == 128 ? "Heavy" : "Rock");
            if (call.called == card_feature_calls_caption) {
                OA_CHECK(call.arguments[2].offset == 1);
                captions.emplace_back(call.arguments[1].buffer < 0 ? "(Rock) Heavy" : "Heavy");
            }
        }
        OA_CHECK(s.captions == captions);
        OA_CHECK(s.lookups == lookups);
    }
}

void check_card_units() {
    const std::vector<std::string> captions[] = {
        {"Name"},
        {"Seat:  Extra", "17"},
        {"Seat"},
        {"Name:  Extra"},
        {"Name", "300"},
        {"Name", "1"},
        {"Name"},
        {},
        {"Name"},
        {"Seat", "3"},
        {"Name"},
        {},
        {"Seat"}
    };
    OA_CHECK(std::size(captions) == std::size(card_unit_cases));
    std::size_t index = 0;
    for (const auto& row : card_unit_cases) {
        CardScene s;
        BottomBar bar{};
        bar.picture_type = row.bar_kind;
        s.controls[3].state_index = row.experience_state;
        s.images = {row.images_first, row.images_second, 0};
        s.hooks.game_mode = row.mode_value;
        auto& unit = s.units[1];
        unit.type_index = row.unit_kind;
        unit.def = 11;
        unit.seat = 22;
        unit.heap_block = row.unit_extra.buffer == card_unit_extra ? 33u : 0u;
        unit.health = row.unit_health;
        unit.kill_count = row.unit_kills;
        unit.mana_current = std::bit_cast<float>(row.unit_mana);
        s.player.occupied = row.player_occupied;
        s.player.status = row.player_status;
        s.definition.max_damage = row.defs_health;
        s.definition.max_mana = std::bit_cast<float>(row.defs_cap);
        s.definition.capability_flags = row.defs_flags;
        std::memcpy(s.definition.name, "Name", sizeof("Name"));
        std::memcpy(s.definition.unitname, "Icon", sizeof("Icon"));
        std::memcpy(s.player.name, "Seat", sizeof("Seat"));
        std::vector<CardUnitCall> effects;
        std::vector<std::string> classes;
        std::size_t child = 0;
        for (const auto& call :
             std::span(card_unit_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == card_unit_calls_find) {
                OA_CHECK(call.arguments[0].buffer == card_unit_panel);
                if (call.result.buffer < 0)
                    s.links.at(child) = 0;
                else if (child < 6)
                    classes.push_back(card_classes.at(child));
                else if (child == 6)
                    classes.emplace_back("UnitImage/Static");
                ++child;
            } else if (call.called == card_unit_calls_cast)
                OA_CHECK(call.arguments[0].buffer == call.result.buffer);
            else
                effects.push_back(call);
        }
        s.effects = effects;
        auto expected = s.controls;
        auto expected_bar = bar;
        auto expected_images = s.images;
        for (const auto& change :
             std::span(card_unit_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == card_unit_bar)
                card_patch(expected_bar, change.offset, change.value);
            else if (change.buffer == card_unit_images)
                card_patch(expected_images, change.offset, change.value);
            else
                card_patch(
                    expected.at(static_cast<std::size_t>(change.buffer - card_unit_label)),
                    change.offset,
                    change.value
                );
        }
        ui_hud_fill_selected_unit_card(
            bar, row.selected.buffer == card_unit_unit ? &unit : nullptr, s.root, s.hooks
        );
        OA_CHECK(s.effects.empty());
        OA_CHECK(s.classes == classes);
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(std::memcmp(&expected_bar, &bar, sizeof(bar)) == 0);
        OA_CHECK(s.images == expected_images);
        OA_CHECK(s.captions == captions[index++]);
    }
}

/// The line that names a unit ends in its level from level 1 on.
void check_card_level() {
    for (const int32_t level : {0, 1, 10}) {
        CardScene s;
        for (auto& link : s.links)
            link = 0;
        s.links[0] = 1;
        s.hooks.level_shown = true;
        static int32_t shown;
        shown = level;
        s.hooks.level = [](void*, const KingdomsUnit&) { return shown; };
        auto& unit = s.units[1];
        unit.type_index = 1;
        unit.def = 11;
        unit.seat = 22;
        unit.heap_block = 33;
        std::memcpy(s.definition.name, "Name", sizeof("Name"));
        BottomBar bar{};
        ui_hud_fill_selected_unit_card(bar, &unit, s.root, s.hooks);
        const std::string ending = level == 0 ? "" : " - Vet" + std::to_string(level);
        OA_CHECK(s.captions == std::vector<std::string>{"Name:  Extra" + ending});
    }
}

void check_card() {
    check_card_buttons();
    check_card_features();
    check_card_units();
    check_card_level();
}

} // namespace card_tests

namespace text_tests {
enum InfoCloseBuffer : int8_t {
    info_close_dialog,
    info_close_event,
    info_close_control,
    info_close_label
};

struct InfoCloseCase {
    oa::test::Ref self{};
    oa::test::Ref notice{};
    uint8_t dialog_closed{};
    oa::test::Ref event_source{};
    oa::test::Ref control_label{};
    uint32_t label_text{};
    /// Index into info_close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& info_close_cases = reference_file.cases<InfoCloseCase, 4>("info_close");
inline const auto& info_close_changes = reference_file.changes<1>("info_close");

enum InfoArtBuffer : int8_t { info_art_dialog };

struct InfoArtCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into info_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoArtCalled : uint8_t { info_art_calls_construct, info_art_calls_load };

inline const auto& info_art_cases = reference_file.cases<InfoArtCase, 1>("info_art");
inline const auto& info_art_calls = reference_file.calls<InfoArtCalled, 5, 2>("info_art");

enum InfoMotionBuffer : int8_t {
    info_motion_dialog,
    info_motion_game,
    info_motion_types,
    info_motion_control,
    info_motion_table,
    info_motion_suffix
};

struct InfoMotionCase {
    oa::test::Ref self{};
    uint32_t kind{};
    oa::test::Ref game_types{};
    uint8_t types_mobile{};
    int32_t types_speed{};
    int32_t types_accel{};
    uint16_t types_turn{};
    oa::test::Ref control_table{};
    oa::test::Ref game_ref{};
    /// Index into info_motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoMotionCalled : uint8_t {
    info_motion_calls_child,
    info_motion_calls_probe,
    info_motion_calls_image,
    info_motion_calls_caption,
    info_motion_calls_lookup,
    info_motion_calls_scale
};

inline const auto& info_motion_cases = reference_file.cases<InfoMotionCase, 6>("info_motion");
inline const auto& info_motion_calls = reference_file.calls<InfoMotionCalled, 5, 86>("info_motion");

enum InfoOpenBuffer : int8_t {
    info_open_game,
    info_open_desktop,
    info_open_dialog,
    info_open_unit,
    info_open_name
};

struct InfoOpenCase {
    uint8_t game_seat{};
    oa::test::Ref desktop_label{};
    uint16_t unit_kind{};
    oa::test::Ref game_ref{};
    /// Index into info_open_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoOpenCalled : uint8_t {
    info_open_calls_lock,
    info_open_calls_acquire,
    info_open_calls_release,
    info_open_calls_cursor,
    info_open_calls_window,
    info_open_calls_hit,
    info_open_calls_type,
    info_open_calls_hover,
    info_open_calls_sight,
    info_open_calls_allocate,
    info_open_calls_init,
    info_open_calls_stats
};

inline const auto& info_open_cases = reference_file.cases<InfoOpenCase, 4>("info_open");
inline const auto& info_open_calls = reference_file.calls<InfoOpenCalled, 3, 50>("info_open");

enum InfoHelpBuffer : int8_t {
    info_help_bar,
    info_help_game,
    info_help_pool,
    info_help_desktop,
    info_help_menu,
    info_help_ball,
    info_help_back,
    info_help_title,
    info_help_rate,
    info_help_table,
    info_help_unit,
    info_help_carrier,
    info_help_cargo,
    info_help_type,
    info_help_features,
    info_help_options,
    info_help_bits,
    info_help_action
};

struct InfoHelpCase {
    oa::test::Ref self{};
    oa::test::Ref bar_parent{};
    oa::test::Ref game_pool{};
    uint8_t game_local{};
    uint8_t game_viewer{};
    uint16_t game_feature{};
    oa::test::Ref game_features{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_made{};
    /// Bit pattern.
    uint32_t pool_used{};
    int32_t ball_frames{};
    int32_t ball_frame{};
    uint8_t back_enabled{};
    oa::test::Ref rate_table{};
    uint8_t unit_seat{};
    oa::test::Ref unit_carrier{};
    uint8_t carrier_seat{};
    oa::test::Ref carrier_definition{};
    oa::test::Ref carrier_chain{};
    oa::test::Ref cargo_next{};
    uint32_t type_flags{};
    uint32_t features_flags{};
    oa::test::Ref options_bits{};
    uint8_t bits_names{};
    uint8_t bits_details{};
    oa::test::Ref action_table{};
    oa::test::Ref game_ref{};
    uint32_t panels{};
    oa::test::Ref options_ref{};
    /// Index into info_help_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into info_help_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoHelpCalled : uint8_t {
    info_help_calls_hover,
    info_help_calls_sight,
    info_help_calls_hover_window,
    info_help_calls_match,
    info_help_calls_selected,
    info_help_calls_first,
    info_help_calls_desktop,
    info_help_calls_lookup,
    info_help_calls_help,
    info_help_calls_child,
    info_help_calls_cast,
    info_help_calls_action,
    info_help_calls_target,
    info_help_calls_caption
};

inline const auto& info_help_cases = reference_file.cases<InfoHelpCase, 7>("info_help");
inline const auto& info_help_changes = reference_file.changes<14>("info_help");
inline const auto& info_help_calls = reference_file.calls<InfoHelpCalled, 5, 133>("info_help");
using namespace oa::kingdoms;

/// Windows, names and vector storage for the two screens.
struct InfoScene {
    InfoHooks hooks{};
    KingdomsGame game{};
    KingdomsUnitDef def{};
    KingdomsUnit unit{};
    KingdomsUnit carrier{};
    KingdomsUnit cargo[2]{};
    KingdomsPlayerPool pool{};
    KingdomsFeature feature{};
    UnitInfoDialog dialog{};
    BottomBar bar{};
    KingdomsUiBlock desk{};
    std::array<KingdomsWindow, 14> windows{};
    std::array<std::string, 14> names{
        "InGameDesktop",
        "UnitMenu",
        "CrystalBall",
        "PositiveM",
        "NegativeM",
        "ActionText",
        "ActionTextBack",
        "UnitImage",
        "MaxVelocity",
        "Acceleration",
        "TurnRate",
        "UnitInfo1",
        "UnitInfo2",
        "UnitText"
    };
    std::array<oa_ref32, 14> links{};
    std::vector<std::string> captions{};
    std::string help_title{"TITLE"};
    std::vector<std::string> help{};
    std::vector<std::string> lookups{};
    std::vector<std::string> classes{};
    std::vector<std::string> effects{};
    std::vector<InfoOpenCalled> open_calls{};
    std::vector<InfoMotionCalled> motion_calls{};
    std::vector<InfoArtCalled> art_calls{};
    std::vector<InfoHelpCalled> help_calls{};
    bool picture{};
    bool hit{};
    bool hover{};
    bool existing{};
    bool in_sight{};
    bool opening{};
    bool updating{};
    int32_t selected{};
    uint16_t hit_type{};
    uint16_t shown_type{};
    KingdomsUi interface{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};
    frontend::screens::ScreenMenuState menu{};
    frontend::screens::ScreenHooks screen{};
    int32_t image_frame{}, image_mode{};
    int32_t scale{};
    uint32_t allocation{};
    oa_ref32 receiver{};

    static InfoScene& get(void* p) { return *static_cast<InfoScene*>(p); }

    void attach(KingdomsWindow& root, uint32_t first, uint32_t last) {
        root.children_begin = 100u + 4u * first;
        root.children_end = 100u + 4u * last;
    }

    InfoScene() {
        for (uint32_t i = 0; i < windows.size(); ++i) {
            windows[i].name = i + 1;
            windows[i].help_text = -1;
            windows[i].enabled = 1;
            links[i] = i + 1;
        }
        hooks.context = this;
        hooks.card.context = this;
        hooks.desktop = 80;
        hooks.dialog_calls = 22;
        hooks.card.store.context = this;
        hooks.card.toolkit.context = this;
        hooks.card.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = get(p);
            if (ref == 80)
                return reinterpret_cast<uint8_t*>(&s.desk);
            if (ref >= 100)
                return reinterpret_cast<uint8_t*>(s.links.data()) + (ref - 100);
            return reinterpret_cast<uint8_t*>(&s.windows.at(ref - 1));
        };
        hooks.card.store.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& s = get(p);
            for (uint32_t i = 0; i < s.windows.size(); ++i)
                if (&s.windows[i] == record)
                    return i + 1;
            OA_CHECK(false);
            return 0;
        };
        hooks.card.store.name_text = [](void* p, oa_ref32 ref) {
            return get(p).names.at(ref - 1).data();
        };
        hooks.card.toolkit.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& s = get(p);
            s.classes.push_back(s.names.at(ref - 1) + "/" + name);
            if (!s.updating)
                s.motion_calls.push_back(info_motion_calls_child);
            return true;
        };
        hooks.card.toolkit.create_text = [](void* p, const char* text, int32_t style) -> int32_t {
            auto& s = get(p);
            OA_CHECK(style == 0);
            s.help_calls.push_back(info_help_calls_help);
            s.help.emplace_back(text);
            return static_cast<int32_t>(s.help.size());
        };
        hooks.card.lookup = [](void* p, const char* key) -> const char* {
            auto& s = get(p);
            s.lookups.emplace_back(key);
            if (s.updating) {
                s.help_calls.push_back(info_help_calls_lookup);
                return s.help_title.c_str();
            }
            s.motion_calls.push_back(info_motion_calls_lookup);
            return "u";
        };
        hooks.card.caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            auto& s = get(p);
            s.captions.emplace_back(text ? text : "");
            s.effects.push_back(s.names.at(w.name - 1));
            OA_CHECK(style == (&w == &s.windows[13] ? 1 : 0));
            if (s.updating)
                s.help_calls.push_back(info_help_calls_caption);
            else
                s.motion_calls.push_back(info_motion_calls_caption);
        };
        hooks.card.type = [](void* p, uint16_t type) -> const KingdomsUnitDef* {
            auto& s = get(p);
            s.shown_type = type;
            if (s.opening)
                s.open_calls.push_back(info_open_calls_stats);
            return &s.def;
        };
        hooks.card.definition = [](void* p, oa_ref32 ref) -> const KingdomsUnitDef* {
            OA_CHECK(ref == 52);
            return &get(p).def;
        };
        hooks.menu = &menu;
        hooks.screen = &screen;
        screen.context = this;
        screen.dialog_calls = 11;
        screen_stream(screen);
        screen.construct_dialog = [](void* p, KingdomsWindow& window) {
            auto& s = get(p);
            OA_CHECK(&window == &s.dialog.base.help.window);
            s.art_calls.push_back(info_art_calls_construct);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_init);
        };
        screen.file_size = [](void*, const char* path) -> uint32_t {
            OA_CHECK(std::string_view(path) == "guis\\UnitInfo.gui");
            return 12;
        };
        screen.load_dialog = [](void*, KingdomsWindow& w, oa_ref32) { OA_CHECK(w.calls == 11); };
        screen.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        screen.cursor.context = this;
        screen.cursor.interface.context = this;
        screen.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).interface; };
        screen.cursor.interface.release = [](void*) {};
        screen.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        screen.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        screen.cursor.cursor = [](void*, KingdomsUi&) -> int32_t { return 0; };
        screen.cursor.select = [](void*, oa_ref32) {};
        screen.cursor.release = [](void*) {};
        screen.apply_cursor = [](void*, oa_ref32) {};
        screen.find_child =
            [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        screen.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        screen.view_size = [](void*) { return frontend::profiles::ViewSize{640, 480}; };
        screen.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        screen.parent_enabled = [](void*, const KingdomsWindow& w) -> uint8_t { return w.enabled; };
        screen.text_lock = [](void*) -> oa_ref32 { return 1; };
        screen.text_acquire = [](void*, oa_ref32) {};
        screen.text_release = [](void*, oa_ref32) {};
        screen.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) {
            return "enter=Ok esc=Cancel";
        };
        screen.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        screen.release_caption = [](void*, const char*) {};
        screen.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        screen.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) -> oa_ref32 {
            return 44;
        };
        hooks.load = [](void* p, KingdomsGafFile& pictures, const char* path) -> int32_t {
            auto& s = get(p);
            OA_CHECK(&pictures == &s.dialog.pictures);
            OA_CHECK(s.dialog.base.help.window.calls == 22);
            OA_CHECK(std::string(path) == "anims\\buildbuttons.gaf");
            const KingdomsGafFile empty{};
            OA_CHECK(std::memcmp(&pictures, &empty, sizeof empty) == 0);
            s.art_calls.push_back(info_art_calls_load);
            pictures.name = 91;
            return 1;
        };
        hooks.probe = [](void* p, KingdomsGafFile& pictures, const char* unit_name) {
            auto& s = get(p);
            OA_CHECK(&pictures == &s.dialog.pictures);
            OA_CHECK(std::string(unit_name) == "Priest");
            s.motion_calls.push_back(info_motion_calls_probe);
            return s.picture;
        };
        hooks.image = [](void* p,
                         KingdomsWindow& w,
                         const char* archive,
                         const char* name,
                         int32_t frame,
                         int32_t mode) {
            auto& s = get(p);
            OA_CHECK(&w == &s.windows[7]);
            OA_CHECK(std::string(archive) == "buildbuttons.gaf");
            OA_CHECK(std::string(name) == "Priest");
            s.motion_calls.push_back(info_motion_calls_image);
            s.image_frame = frame;
            s.image_mode = mode;
        };
        hooks.scale = [](void* p) {
            auto& s = get(p);
            s.motion_calls.push_back(info_motion_calls_scale);
            return s.scale;
        };
        hooks.get_lock = [](void* p) -> oa_ref32 {
            get(p).open_calls.push_back(info_open_calls_lock);
            return 11;
        };
        hooks.acquire = [](void* p, oa_ref32 ref) -> oa_ref32 {
            OA_CHECK(ref == 11);
            get(p).open_calls.push_back(info_open_calls_acquire);
            return 12;
        };
        hooks.release = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 11);
            get(p).open_calls.push_back(info_open_calls_release);
        };
        hooks.cursor = [](void* p, oa_ref32 ref, int32_t& x, int32_t& y) {
            OA_CHECK(ref == 12);
            get(p).open_calls.push_back(info_open_calls_cursor);
            x = 25;
            y = 47;
        };
        hooks.find = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            auto& s = get(p);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_window);
            else
                s.help_calls.push_back(info_help_calls_desktop);
            if (std::string(name) == "InGameDesktop") {
                OA_CHECK(s.opening ? kind && std::string(kind) == "Panel" : !kind);
                return &s.windows[0];
            }
            OA_CHECK(std::string(name) == "UnitInfo");
            OA_CHECK(kind && std::string(kind) == "Dialog");
            return s.existing ? &s.dialog.base.help.window : nullptr;
        };
        hooks.card.toolkit.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& s = get(p);
            OA_CHECK(ref == 1 && x == 25 && y == 47);
            s.open_calls.push_back(info_open_calls_hit);
            return s.hit;
        };
        hooks.type_id = [](void* p, oa_ref32 ref) {
            auto& s = get(p);
            OA_CHECK(ref == 1);
            s.open_calls.push_back(info_open_calls_type);
            return s.hit_type;
        };
        hooks.hover = [](void* p) -> const KingdomsUnit* {
            auto& s = get(p);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_hover);
            else
                s.help_calls.push_back(info_help_calls_hover);
            return s.hover ? &s.unit : nullptr;
        };
        hooks.sight =
            [](void* p, const KingdomsPlayer& player, const KingdomsUnit& target) -> int32_t {
            auto& s = get(p);
            OA_CHECK(&player == &s.game.players[2]);
            OA_CHECK(&target == &s.unit);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_sight);
            else
                s.help_calls.push_back(info_help_calls_sight);
            return s.in_sight ? 1 : 0;
        };
        hooks.allocate = [](void* p, uint32_t bytes) {
            auto& s = get(p);
            s.open_calls.push_back(info_open_calls_allocate);
            s.allocation = bytes;
            return &s.dialog;
        };
        hooks.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit* {
            auto& s = get(p);
            if (ref == 51)
                return &s.carrier;
            OA_CHECK(ref == 53 || ref == 54);
            return &s.cargo[ref == 54 ? 1 : 0];
        };
        hooks.feature = [](void* p, oa_ref32 base, uint16_t index) -> const KingdomsFeature* {
            OA_CHECK(base == 55 && index == 1);
            return &get(p).feature;
        };
        hooks.pool = [](void* p, oa_ref32 ref) -> const KingdomsPlayerPool& {
            OA_CHECK(ref == 56);
            return get(p).pool;
        };
        hooks.action = [](void* p, const KingdomsUnit& owner) {
            auto& s = get(p);
            OA_CHECK(&owner == &s.carrier);
            s.help_calls.push_back(info_help_calls_action);
            return "TITLE";
        };
        hooks.target = [](void* p, const KingdomsUnit& owner) -> const KingdomsUnit* {
            auto& s = get(p);
            OA_CHECK(&owner == &s.carrier);
            s.help_calls.push_back(info_help_calls_target);
            return nullptr;
        };
        std::memcpy(def.unitname, "Priest", sizeof("Priest"));
        attach(dialog.base.help.window, 7, 11);
    }
};

void check_info_close() {
    for (const auto& c : info_close_cases) {
        InfoScene s;
        auto text = c.label_text;
        s.names[0].clear();
        for (; text; text >>= 8)
            s.names[0].push_back(static_cast<char>(text & 255));
        s.dialog.base.help.window.close = c.dialog_closed;
        auto expected = s.dialog;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_close_changes[c.first_change + i];
            OA_CHECK(change.buffer == info_close_dialog && change.offset == 23);
            expected.base.help.window.close = change.value;
        }
        ui_hud_close_unit_info(s.dialog, {17, 1, 2}, s.hooks.card);
        OA_CHECK(std::memcmp(&s.dialog, &expected, sizeof expected) == 0);
    }
}

void check_info_art() {
    oa::test::expect_abort([] {
        InfoScene s;
        s.hooks.screen = nullptr;
        (void)ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
    });
    oa::test::expect_abort([] {
        InfoScene s;
        s.hooks.menu = nullptr;
        (void)ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
    });
    for (const auto& c : info_art_cases) {
        InfoScene s;
        std::memset(&s.dialog.pictures, 0xa5, sizeof s.dialog.pictures);
        auto& result = ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
        OA_CHECK(&result == &s.dialog && c.result.buffer == info_art_dialog);
        OA_CHECK(result.pictures.name == 91);
        OA_CHECK(s.art_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_art_calls[c.first_call + i];
            OA_CHECK(s.art_calls.at(i) == call.called);
            if (call.called == info_art_calls_construct) {
                OA_CHECK(s.dialog.base.count_when_open == call.arguments[2].offset);
                OA_CHECK(s.dialog.base.place_when_open == call.arguments[3].offset);
                OA_CHECK(s.dialog.base.dismiss_on_close == call.arguments[4].offset);
            } else {
                OA_CHECK(call.arguments[0].offset == offsetof(UnitInfoDialog, pictures));
            }
        }
    }
}

void check_info_motion() {
    const std::vector<std::string> expected[] = {
        {"24.0 u ", "18.00 u", "5400 u "},
        {"u", "u", "u"},
        {"-2.9 u ", "2.20 u", "10800 u "},
        {"2.3 u ", "1.13 u", "1013 u "},
        {"-2.3 u ", "-1.13 u", "338 u "},
        {"0.0 u ", "0.04 u", "5400 u "},
    };
    std::size_t row = 0;
    for (const auto& c : info_motion_cases) {
        InfoScene s;
        s.def.bmcode = c.types_mobile;
        s.def.max_velocity = c.types_speed;
        s.def.acceleration = c.types_accel;
        s.def.turn_rate = c.types_turn;
        const auto* calls = info_motion_calls + c.first_call;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            if (calls[i].called == info_motion_calls_probe)
                s.picture = calls[i].result.offset != 0;
            if (calls[i].called == info_motion_calls_scale)
                s.scale = static_cast<int32_t>(calls[i].result.offset);
        }
        ui_hud_format_motion_stats(s.dialog, static_cast<uint16_t>(c.kind), s.hooks);
        OA_CHECK(s.shown_type == 1);
        OA_CHECK(s.motion_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            OA_CHECK(s.motion_calls.at(i) == calls[i].called);
            if (calls[i].called == info_motion_calls_image) {
                OA_CHECK(s.image_frame == calls[i].arguments[3].offset);
                OA_CHECK(s.image_mode == calls[i].arguments[4].offset);
            }
        }
        OA_CHECK(
            (s.classes ==
             std::vector<std::string>{
                 "UnitImage/Static", "MaxVelocity/Static", "Acceleration/Static", "TurnRate/Static"
             })
        );
        OA_CHECK(
            (s.effects == std::vector<std::string>{"MaxVelocity", "Acceleration", "TurnRate"})
        );
        if (c.types_mobile)
            OA_CHECK((s.lookups == std::vector<std::string>{"m/s", "m/s/s", "deg/s"}));
        else
            OA_CHECK((s.lookups == std::vector<std::string>{"N\\A", "N\\A", "N\\A"}));
        OA_CHECK(s.captions == expected[row]);
        ++row;
    }
}

void check_info_open() {
    for (const auto& c : info_open_cases) {
        InfoScene s;
        s.opening = true;
        s.unit.type_index = c.unit_kind;
        s.game.periodic_seat = c.game_seat;
        const auto* calls = info_open_calls + c.first_call;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[i];
            switch (call.called) {
            case info_open_calls_hit:
                s.hit = call.result.buffer == info_open_desktop;
                break;
            case info_open_calls_type:
                s.hit_type = static_cast<uint16_t>(call.result.offset);
                break;
            case info_open_calls_hover:
                s.hover = call.result.buffer == info_open_unit;
                break;
            case info_open_calls_window:
                s.existing = call.result.buffer == info_open_dialog;
                break;
            case info_open_calls_sight:
                s.in_sight = call.result.offset != 0;
                break;
            default:
                break;
            }
        }
        ui_hud_open_unit_info(s.game, s.hooks);
        OA_CHECK(s.open_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[i];
            OA_CHECK(s.open_calls.at(i) == call.called);
            if (call.called == info_open_calls_stats)
                OA_CHECK(s.shown_type == call.arguments[1].offset);
            if (call.called == info_open_calls_allocate)
                OA_CHECK(s.allocation == call.arguments[0].offset);
        }
    }
}

/// Brings the help, the cards and the captions up to date the way the battle screen does.
void update_info(InfoScene& s) {
    const InfoHooks& hooks = s.hooks;
    const KingdomsGame& game = s.game;
    const gui::DesktopRecords records{hooks.card.store, hooks.card.toolkit, hooks.desktop};
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    const KingdomsUnit* unit = nullptr;
    const KingdomsFeature* feature = nullptr;
    if (!hooks.panels) {
        const auto* hovered = hooks.hover(&s);
        if (hovered && hooks.sight(&s, game.players[game.periodic_seat], *hovered)) {
            if (hovered->carrier)
                hovered = hooks.unit(&s, hovered->carrier);
            const auto* window = access.hover(access.resolve<KingdomsUiBlock>(hooks.desktop));
            if (window && gui::toolkit_ops::window_is_named(window, "InGameDesktop", access))
                unit = hovered;
        }
        if (!unit)
            feature = info_hover_feature(game, hooks);
        if (!unit && !feature) {
            s.help_calls.push_back(info_help_calls_selected);
            if (s.selected == 1) {
                s.help_calls.push_back(info_help_calls_first);
                unit = &s.carrier;
            }
        }
    }
    if (auto* desktop = hooks.find(&s, "InGameDesktop", nullptr))
        info_desktop_help(*desktop, unit, game, records, hooks);
    if (auto* panel = gui::window_named(records, s.bar.panel, "UnitInfo1", nullptr)) {
        if (feature)
            ui_hud_fill_unit_bars(
                *feature, *panel, hooks.show_names, hooks.show_details, hooks.card
            );
        else
            ui_hud_fill_selected_unit_card(s.bar, unit, *panel, hooks.card);
    }
    auto* action = gui::window_named(records, s.bar.panel, "ActionText", "Static");
    const auto* target = info_order_target(unit, game, action, hooks);
    if (auto* panel = gui::window_named(records, s.bar.panel, "UnitInfo2", nullptr))
        ui_hud_fill_selected_unit_card(s.bar, target, *panel, hooks.card);
    if (auto* back = gui::window_named(records, s.bar.panel, "ActionTextBack", "Static"))
        back->enabled = unit || target;
    if (auto* parent = access.parent(&s.bar.panel)) {
        if (auto* menu = gui::window_named(records, *parent, "UnitMenu", "Panel"))
            info_resource_controls(*menu, game.players[game.local_seat], records, hooks);
    }
}

/// The order target of a unit shows to its owner, and with allied_orders to a
/// viewer its owner allies.
void check_allied_orders() {
    KingdomsGame game{};
    game.periodic_seat = 0;
    KingdomsUnit unit{};
    InfoHooks hooks{};
    hooks.context = &unit;
    hooks.target = [](void* context, const KingdomsUnit&) -> const KingdomsUnit* {
        return static_cast<const KingdomsUnit*>(context);
    };
    const auto shown = [&] { return info_order_target(&unit, game, nullptr, hooks) != nullptr; };
    OA_CHECK(shown());
    constexpr uint8_t ally = 1;
    unit.seat_byte = ally;
    game.players[ally].allied[0] = 1;
    OA_CHECK(!shown());
    hooks.allied_orders = true;
    OA_CHECK(shown());
    game.players[ally].allied[0] = 0;
    game.players[0].allied[ally] = 1;
    OA_CHECK(!shown());
}

void check_info_help() {
    const std::vector<std::string> help[] = {
        {"TITLE\n14/21", "+3\n-5"},
        {"TITLE\n20/20", "+1\n-1"},
        {"TITLE 2", "+1\n-0"},
        {"TITLE\n-4/-4", "+0\n-0"},
        {"TITLE\n2/45", "+0\n-3"},
        {std::string(249, 'T') + "\n14/21", "+3\n-5"},
        {"TITLE\n1/1", "+3\n-5"},
    };
    const std::vector<std::string> captions[] = {
        {"", "+3", "-5"},
        {"", "+1", "-1"},
        {"TITLE", "+1", "-0"},
        {"TITLE", "+0", "-0"},
        {"", "+0", "-3"},
        {"", "+3", "-5"},
        {"", "+3", "-5"},
    };
    std::size_t row = 0;
    for (const auto& c : info_help_cases) {
        InfoScene s;
        if (row == 5)
            s.help_title.assign(249, 'T');
        s.updating = true;
        s.game.local_seat = c.game_local;
        s.game.periodic_seat = c.game_viewer;
        s.game.hover_feature = c.game_feature;
        s.game.feature_defs = 55;
        s.game.players[1].float_object = 56;
        s.feature.flags = c.features_flags;
        s.def.capability_flags = c.type_flags;
        s.unit.seat_byte = c.unit_seat;
        s.unit.carrier = 51;
        s.carrier.seat_byte = c.carrier_seat;
        s.carrier.def = 52;
        s.carrier.chain = 53;
        s.cargo[0].chain_next = 54;
        s.desk.leading[6] = 1;
        s.hooks.panels = static_cast<int32_t>(c.panels);
        s.hooks.show_names = c.bits_names != 0;
        s.hooks.show_details = c.bits_details != 0;
        s.pool.cap = std::bit_cast<float>(c.pool_cap);
        s.pool.samples[0] = {
            std::bit_cast<float>(c.pool_level),
            std::bit_cast<float>(c.pool_made),
            std::bit_cast<float>(c.pool_used)
        };
        s.bar.panel.parent = 1;
        auto& ball = s.windows[2];
        auto& back = s.windows[6];
        ball.state_count = c.ball_frames;
        ball.state_index = c.ball_frame;
        back.enabled = c.back_enabled;
        s.attach(s.bar.panel, 5, 7);
        s.attach(s.windows[0], 1, 2);
        s.attach(s.windows[1], 2, 5);
        std::vector<InfoHelpCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_help_calls[c.first_call + i];
            if (call.called == info_help_calls_match && !call.result.offset)
                s.names[0] = "Other";
            if (call.called == info_help_calls_hover)
                s.hover = call.result.buffer == info_help_unit;
            if (call.called == info_help_calls_sight)
                s.in_sight = call.result.offset != 0;
            if (call.called == info_help_calls_selected)
                s.selected = static_cast<int32_t>(call.result.offset);
            if (call.called != info_help_calls_child && call.called != info_help_calls_cast &&
                call.called != info_help_calls_match && call.called != info_help_calls_hover_window)
                expected.push_back(call.called);
        }
        update_info(s);
        OA_CHECK(s.help_calls == expected);
        OA_CHECK(s.help == help[row]);
        OA_CHECK(s.captions == captions[row]);
        OA_CHECK((s.effects == std::vector<std::string>{"ActionText", "PositiveM", "NegativeM"}));
        OA_CHECK((
            s.classes ==
            std::vector<std::string>{
                "ActionText/Static", "ActionTextBack/Static", "UnitMenu/Panel", "CrystalBall/Static"
            }
        ));
        OA_CHECK(s.lookups.size() == 1);
        OA_CHECK(
            s.lookups.at(0) ==
            (row == 2 ? "TRANSPORT_CARRYING_HELPTEXT" : "CRYSTALBALL_MOGRIUM_MESSAGE")
        );
        OA_CHECK(s.windows[0].help_text == 1 && ball.help_text == 2);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_help_changes[c.first_change + i];
            if (change.buffer == info_help_ball) {
                OA_CHECK(change.offset == 60);
                OA_CHECK(ball.state_index == change.value);
            } else {
                OA_CHECK(change.buffer == info_help_back && change.offset == 20);
                OA_CHECK(back.enabled == change.value);
            }
        }
        ++row;
    }
}

enum InfoPanelsBuffer : int8_t {
    info_panels_bar,
    info_panels_game,
    info_panels_features,
    info_panels_options,
    info_panels_bits,
    info_panels_unit,
    info_panels_type,
    info_panels_first,
    info_panels_second,
    info_panels_top,
    info_panels_bottom,
    info_panels_table,
    info_panels_title
};

struct InfoPanelsCase {
    oa::test::Ref self{};
    uint8_t game_local{};
    uint8_t game_viewer{};
    uint16_t game_feature{};
    oa::test::Ref game_features{};
    uint32_t features_flags{};
    oa::test::Ref options_bits{};
    uint8_t bits_names{};
    uint8_t bits_details{};
    uint8_t unit_seat{};
    oa::test::Ref unit_definition{};
    oa::test::Ref top_table{};
    uint8_t top_enabled{};
    uint8_t bottom_enabled{};
    oa::test::Ref game_ref{};
    oa::test::Ref options_ref{};
    /// Index into info_panels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into info_panels_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoPanelsCalled : uint8_t {
    info_panels_calls_hover,
    info_panels_calls_selected,
    info_panels_calls_first,
    info_panels_calls_desktop,
    info_panels_calls_lookup,
    info_panels_calls_child,
    info_panels_calls_cast,
    info_panels_calls_target,
    info_panels_calls_caption,
    info_panels_calls_mode
};

inline const auto& info_panels_cases = reference_file.cases<InfoPanelsCase, 3>("info_panels");
inline const auto& info_panels_changes = reference_file.changes<6>("info_panels");
inline const auto& info_panels_calls =
    reference_file.calls<InfoPanelsCalled, 5, 101>("info_panels");

void check_info_panels() {
    constexpr const char* captions[] = {"(TITLE) TITLE", "Priest", "TITLE"};
    std::size_t row = 0;
    for (const auto& c : info_panels_cases) {
        InfoScene s;
        s.updating = true;
        s.hooks.find = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            InfoScene::get(p).help_calls.push_back(info_help_calls_desktop);
            OA_CHECK(std::string(name) == "InGameDesktop" && !kind);
            return nullptr;
        };
        s.game.local_seat = c.game_local;
        s.game.periodic_seat = c.game_viewer;
        s.game.hover_feature = c.game_feature;
        s.game.feature_defs = 55;
        s.feature.flags = c.features_flags;
        s.carrier.seat_byte = c.unit_seat;
        s.carrier.def = 52;
        std::memcpy(s.def.name, "Priest", sizeof("Priest"));
        s.hooks.show_names = c.bits_names != 0;
        s.hooks.show_details = c.bits_details != 0;
        auto& top = s.windows[13];
        auto& bottom = s.windows[10];
        top.enabled = c.top_enabled;
        bottom.enabled = c.bottom_enabled;
        s.names[10] = "UnitText";
        s.attach(s.bar.panel, 11, 13);
        s.attach(s.windows[11], 13, 14);
        s.attach(s.windows[12], 10, 11);
        std::vector<InfoHelpCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_panels_calls[c.first_call + i];
            switch (call.called) {
            case info_panels_calls_hover:
                expected.push_back(info_help_calls_hover);
                break;
            case info_panels_calls_selected:
                s.selected = static_cast<int32_t>(call.result.offset);
                expected.push_back(info_help_calls_selected);
                break;
            case info_panels_calls_first:
                expected.push_back(info_help_calls_first);
                break;
            case info_panels_calls_desktop:
                expected.push_back(info_help_calls_desktop);
                break;
            case info_panels_calls_lookup:
                expected.push_back(info_help_calls_lookup);
                break;
            case info_panels_calls_caption:
                expected.push_back(info_help_calls_caption);
                break;
            case info_panels_calls_target:
                expected.push_back(info_help_calls_target);
                break;
            default:
                break;
            }
        }
        update_info(s);
        OA_CHECK(s.help_calls == expected);
        OA_CHECK(s.captions == std::vector<std::string>{captions[row]});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_panels_changes[c.first_change + i];
            OA_CHECK(change.offset == 20);
            OA_CHECK(
                (change.buffer == info_panels_top ? top.enabled : bottom.enabled) == change.value
            );
        }
        ++row;
    }
}

enum InfoFastBuffer : int8_t {
    info_fast_dialog,
    info_fast_game,
    info_fast_types,
    info_fast_control,
    info_fast_table,
    info_fast_suffix
};

struct InfoFastCase {
    oa::test::Ref self{};
    uint32_t kind{};
    oa::test::Ref game_types{};
    uint8_t types_mobile{};
    int32_t types_speed{};
    int32_t types_accel{};
    uint16_t types_turn{};
    oa::test::Ref control_table{};
    oa::test::Ref game_ref{};
    /// Index into info_fast_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InfoFastCalled : uint8_t {
    info_fast_calls_child,
    info_fast_calls_probe,
    info_fast_calls_image,
    info_fast_calls_caption,
    info_fast_calls_lookup,
    info_fast_calls_scale
};

inline const auto& info_fast_cases = reference_file.cases<InfoFastCase, 1>("info_fast");
inline const auto& info_fast_calls = reference_file.calls<InfoFastCalled, 5, 15>("info_fast");

void check_info_fast() {
    for (const auto& c : info_fast_cases) {
        InfoScene s;
        s.def.bmcode = c.types_mobile;
        s.def.max_velocity = c.types_speed;
        s.def.acceleration = c.types_accel;
        s.def.turn_rate = c.types_turn;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_fast_calls[c.first_call + i];
            if (call.called == info_fast_calls_probe)
                s.picture = call.result.offset != 0;
            if (call.called == info_fast_calls_scale)
                s.scale = static_cast<int32_t>(call.result.offset);
        }
        ui_hud_format_motion_stats(s.dialog, static_cast<uint16_t>(c.kind), s.hooks);
        OA_CHECK(s.shown_type == 1);
        OA_CHECK(s.motion_calls.size() == c.call_count);
        OA_CHECK(
            (s.captions == std::vector<std::string>{"393216.0 u ", "-393216.00 u", "5400 u "})
        );
    }
}

void check_text() {
    check_info_fast();
    check_info_panels();
    check_info_close();
    check_info_art();
    check_info_motion();
    check_info_open();
    check_allied_orders();
    check_info_help();
}

} // namespace text_tests

} // namespace

int main() {
    bar_tests::check_bar();
    card_tests::check_card();
    text_tests::check_text();
    return oa::test::check_exit_status();
}
