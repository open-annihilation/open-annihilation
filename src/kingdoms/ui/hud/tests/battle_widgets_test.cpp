// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle controls, radar image lifetime and end-of-match panels.
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::hud;
namespace orders = sim::orders;
namespace profiles = frontend::profiles;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/battle_widgets_test.txt"
};

enum BuildQuantityBuffer : int8_t {
    build_quantity_button,
    build_quantity_product,
    build_quantity_game,
    build_quantity_units,
    build_quantity_order
};

struct BuildQuantityCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t button_enabled{};
    oa::test::Ref button_definition{};
    uint16_t product_id{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t units_motion{};
    uint32_t units_flags{};
    oa::test::Ref units_head{};
    uint32_t order_kind{};
    uint32_t order_marks{};
    int32_t order_amount{};
    oa::test::Ref world{};
    uint32_t selected{};
    uint16_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint16_t slot_after{};
    /// Index into build_quantity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildQuantityCalled : uint8_t { build_quantity_calls_caption };

inline const auto& build_quantity_cases =
    reference_file.cases<BuildQuantityCase, 16>("build_quantity");
inline const auto& build_quantity_calls =
    reference_file.calls<BuildQuantityCalled, 3, 15>("build_quantity");

enum ActionBuffer : int8_t { action_button, action_label, action_game, action_units, action_defs };

struct ActionCase {
    oa::test::Ref self{};
    uint8_t add{};
    oa::test::Ref button_label{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_defs{};
    uint32_t game_keys{};
    uint8_t game_mode{};
    uint16_t game_old{};
    uint32_t game_ghost{};
    uint32_t game_commands{};
    uint32_t game_latch{};
    uint32_t units_flags{};
    uint8_t defs_code{};
    oa::test::Ref world{};
    /// Index into action_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into action_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ActionCalled : uint8_t {
    action_calls_lookup,
    action_calls_selected,
    action_calls_queue,
    action_calls_free_ghost,
    action_calls_play,
    action_calls_release_drag
};

inline const auto& action_cases = reference_file.cases<ActionCase, 32>("action");
inline const auto& action_changes = reference_file.changes<24>("action");
inline const auto& action_calls = reference_file.calls<ActionCalled, 4, 85>("action");

enum AdjustBuffer : int8_t { adjust_unit, adjust_piece, adjust_scripts };

struct AdjustCase {
    uint32_t type_word{};
    oa::test::Ref owner{};
    uint32_t parameter{};
    int32_t amount{};
    oa::test::Ref unit_head{};
    uint8_t piece_kind{};
    int32_t piece_count{};
    int32_t piece_extra{};
    oa::test::Ref table{};
    /// Index into adjust_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& adjust_cases = reference_file.cases<AdjustCase, 10>("adjust");
inline const auto& adjust_changes = reference_file.changes<14>("adjust");

enum AddBuffer : int8_t { add_button, add_point, add_game, add_desk };

struct AddCase {
    oa::test::Ref self{};
    oa::test::Ref msg{};
    uint32_t button_state{};
    uint32_t button_count{};
    uint32_t point_x{};
    uint32_t point_y{};
    uint8_t game_mode{};
    oa::test::Ref desk_capture{};
    oa::test::Ref world{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into add_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddCalled : uint8_t { add_calls_hit, add_calls_act };

inline const auto& add_cases = reference_file.cases<AddCase, 6>("add");
inline const auto& add_changes = reference_file.changes<8>("add");
inline const auto& add_calls = reference_file.calls<AddCalled, 3, 3>("add");

enum BuildClassBuffer : int8_t { build_class_text };

struct BuildClassCase {
    oa::test::Ref query{};
    uint8_t text_data[14]{};
    uint8_t result{};
};

inline const auto& build_class_cases = reference_file.cases<BuildClassCase, 5>("build_class");

enum ButtonBuffer : int8_t { button_button, button_definition, button_label };

struct ButtonCase {
    oa::test::Ref self{};
    oa::test::Ref unit{};
    /// Bit pattern.
    uint32_t definition_cost{};
    uint8_t definition_text[5]{};
    uint8_t label_text[5]{};
    oa::test::Ref result{};
    /// Index into button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonCalled : uint8_t { button_calls_base, button_calls_lookup, button_calls_caption };

inline const auto& button_cases = reference_file.cases<ButtonCase, 4>("button");
inline const auto& button_changes = reference_file.changes<20>("button");
inline const auto& button_calls = reference_file.calls<ButtonCalled, 2, 12>("button");

enum DefeatBuffer : int8_t { defeat_holder, defeat_desktop, defeat_panel };

struct DefeatCase {
    uint32_t cursor{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into defeat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DefeatCalled : uint8_t {
    defeat_calls_lock,
    defeat_calls_enter,
    defeat_calls_leave,
    defeat_calls_find,
    defeat_calls_allocate,
    defeat_calls_select,
    defeat_calls_load,
    defeat_calls_attach,
    defeat_calls_place
};

inline const auto& defeat_cases = reference_file.cases<DefeatCase, 4>("defeat");
inline const auto& defeat_calls = reference_file.calls<DefeatCalled, 2, 32>("defeat");

enum HoverBuffer : int8_t { hover_unit, hover_definition };

struct HoverCase {
    uint32_t unused{};
    oa::test::Ref unit_definition{};
    uint8_t definition_text[32]{};
    /// Index into hover_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HoverCalled : uint8_t { hover_calls_hovered, hover_calls_copy };

inline const auto& hover_cases = reference_file.cases<HoverCase, 3>("hover");
inline const auto& hover_calls = reference_file.calls<HoverCalled, 3, 5>("hover");

enum PressBuffer : int8_t { press_button, press_point, press_game, press_desk, press_audio };

struct PressCase {
    oa::test::Ref self{};
    oa::test::Ref message{};
    uint32_t button_state{};
    uint32_t button_count{};
    oa::test::Ref button_sounds{};
    uint8_t game_mode{};
    oa::test::Ref desk_capture{};
    uint32_t audio_ids[3]{};
    oa::test::Ref world{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PressCalled : uint8_t { press_calls_play };

inline const auto& press_cases = reference_file.cases<PressCase, 5>("press");
inline const auto& press_changes = reference_file.changes<6>("press");
inline const auto& press_calls = reference_file.calls<PressCalled, 1, 3>("press");

enum ShadeBuffer : int8_t { shade_tokens, shade_game };

struct ShadeCase {
    oa::test::Ref command{};
    uint32_t game_cache{};
    oa::test::Ref world{};
    uint32_t first{};
    uint32_t second{};
    bool first_written{};
    uint32_t first_after{};
    bool second_written{};
    uint32_t second_after{};
    /// Index into shade_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShadeCalled : uint8_t { shade_calls_token, shade_calls_rebuild };

inline const auto& shade_cases = reference_file.cases<ShadeCase, 3>("shade");
inline const auto& shade_calls = reference_file.calls<ShadeCalled, 3, 9>("shade");

enum SubtractBuffer : int8_t { subtract_button, subtract_point, subtract_game, subtract_desk };

struct SubtractCase {
    oa::test::Ref self{};
    oa::test::Ref msg{};
    uint32_t button_state{};
    uint32_t button_count{};
    uint32_t point_x{};
    uint32_t point_y{};
    uint8_t game_mode{};
    oa::test::Ref desk_capture{};
    oa::test::Ref world{};
    oa::test::Ref desktop{};
    uint8_t result{};
    /// Index into subtract_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into subtract_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SubtractCalled : uint8_t { subtract_calls_hit, subtract_calls_act };

inline const auto& subtract_cases = reference_file.cases<SubtractCase, 6>("subtract");
inline const auto& subtract_changes = reference_file.changes<8>("subtract");
inline const auto& subtract_calls = reference_file.calls<SubtractCalled, 3, 3>("subtract");

enum VictoryBuffer : int8_t { victory_holder, victory_desktop, victory_panel };

struct VictoryCase {
    uint32_t cursor{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into victory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VictoryCalled : uint8_t {
    victory_calls_lock,
    victory_calls_enter,
    victory_calls_leave,
    victory_calls_find,
    victory_calls_allocate,
    victory_calls_select,
    victory_calls_load,
    victory_calls_attach,
    victory_calls_place
};

inline const auto& victory_cases = reference_file.cases<VictoryCase, 4>("victory");
inline const auto& victory_calls = reference_file.calls<VictoryCalled, 2, 32>("victory");

/// Applies each recorded byte to the initial contents of the corresponding buffer.
template <class Record, class Row, class Change>
Record changed(Record initial, int buffer, const Row& row, const Change& changes) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof initial);
        if (change.offset < sizeof initial)
            reinterpret_cast<uint8_t*>(&initial)[change.offset] = change.value;
    }
    return initial;
}

template <class T>
void same(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

void check_names() {
    for (const auto& c : build_class_cases)
        OA_CHECK(
            static_cast<uint8_t>(BuildButton::class_name_is(
                c.query.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.text_data)
            )) == c.result
        );
}

void check_shades() {
    for (const auto& c : shade_cases) {
        struct Console {
            uint32_t next{};
            int32_t first{};
            int32_t second{};
        } console{c.first_call};

        BattleHooks h{};
        h.context = &console;
        h.token = [](void* p, int32_t index, int32_t fallback) {
            const auto& call = shade_calls[static_cast<Console*>(p)->next++];
            OA_CHECK(call.called == shade_calls_token);
            OA_CHECK(index == call.arguments[1].offset && fallback == call.arguments[2].offset);
            return int32_t(call.result.offset);
        };
        h.shades = [](void* p, int32_t first, int32_t second) {
            auto& q = *static_cast<Console*>(p);
            q.first = first;
            q.second = std::min(31 - first, second);
        };
        sim::core::cache::ObjectCache cache{};
        cache.held = c.game_cache;
        ui_hud_store_shade_pair(cache, h);
        OA_CHECK(
            uint32_t(console.first) == c.first_after && uint32_t(console.second) == c.second_after
        );
        OA_CHECK(shade_calls[console.next].called == shade_calls_rebuild);
        OA_CHECK(cache.held == 0);
    }
}

void check_hover() {
    for (const auto& c : hover_cases) {
        KingdomsGame game{};
        game.unit_array_begin = 3000;
        game.unit_array_end = 3312;
        game.hover_unit = hover_calls[c.first_call].result.buffer == hover_unit ? 1 : 0;
        std::array<KingdomsUnit, 2> units{};
        units[1].flags = 0x1000000;
        units[1].def = 92;
        Desktop desktop{game, units};
        KingdomsUnitDef def{};
        std::memcpy(def.unitname, c.definition_text, 32);
        BattleHooks h{};
        h.context = &def;
        h.definition = [](void* p, oa_ref32 ref) -> const KingdomsUnitDef& {
            OA_CHECK(ref == 92);
            return *static_cast<KingdomsUnitDef*>(p);
        };
        std::array<char, 32> buffer{};
        buffer.fill('!');
        auto expected = buffer;
        if (c.call_count == 2) {
            const auto& copy = hover_calls[c.first_call + 1];
            OA_CHECK(
                copy.called == hover_calls_copy && copy.arguments[1].buffer == hover_definition
            );
            const size_t limit = static_cast<size_t>(copy.arguments[2].offset) - 1;
            const auto* end = std::find(c.definition_text, c.definition_text + limit, 0);
            *std::copy(c.definition_text, end, expected.begin()) = '\0';
        }
        ui_hud_copy_hover_unit_name(buffer, desktop, h);
        OA_CHECK(buffer == expected);
    }
}

/// A screen store with distinct live blocks and observable releases.
struct Screen {
    struct Block {
        uint32_t id{};
        uint8_t* data{};
        size_t size{};
    };

    std::vector<Block> blocks;
    std::vector<uint32_t> freed;
    std::vector<std::string> events;
    BattleDisplay display{};
    KingdomsUi ui{};
    KingdomsUiBlock desk{};
    KingdomsWindow parent{};
    KingdomsWindow panel{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 4> children{};
    std::array<uint8_t, 128> storage{};
    std::array<int32_t, 2> frames{-1, -1};
    uint32_t allocation{8000};
    uint32_t requested{};
    int depth{};
    int image{};
    int32_t caption_style{};
    const ButtonCase* option{};
    std::vector<char> caption;
    std::string path;
    std::array<oa_ref32, 22> cursors{};
    oa_ref32 destroyed{};
    bool found{true};

    template <class T>
    void bind(uint32_t id, T& object) {
        blocks.push_back({id, reinterpret_cast<uint8_t*>(&object), sizeof object});
    }

    static Screen& get(void* p) { return *static_cast<Screen*>(p); }

    explicit Screen(uint32_t owner = 500, uint32_t overlay = 750) {
        bind(1200, desk);
        bind(owner, parent);
        bind(overlay, panel);
        bind(1000, children);
        bind(1100, frames);
        parent.children_begin = 1000;
        parent.children_end = 1000;
        parent.children_cap = 1016;
        auto& r = display.records;
        r.desktop = 1200;
        auto& store = r.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            for (const auto& block : get(p).blocks)
                if (ref >= block.id && ref - block.id < block.size)
                    return block.data + (ref - block.id);
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* p, const void* obj) -> oa_ref32 {
            for (const auto& block : get(p).blocks)
                if (block.data == obj)
                    return block.id;
            OA_CHECK(false);
            return 0;
        };
        store.allocate = [](void* p, uint32_t size) {
            auto& q = get(p);
            q.requested = size;
            OA_CHECK(size <= q.storage.size());
            if (q.allocation)
                q.bind(q.allocation, q.storage);
            q.events.push_back("allocate");
            return q.allocation;
        };
        store.release = [](void* p, oa_ref32 ref) {
            get(p).freed.push_back(ref);
            get(p).events.push_back("release");
        };
        auto& h = r.hooks;
        h.context = this;
        h.control_table = [](void*, oa_ref32, gui::ControlTable kind) {
            return gui::CallTable{kind == gui::ControlTable::label ? 13u : 14u};
        };
        h.construct_window = [](void* p, oa_ref32) { get(p).events.push_back("window"); };
        h.desktop_remove = [](void* p, oa_ref32) { get(p).events.push_back("attach"); };
        h.create_text = [](void* p, const char* text, int32_t style) {
            auto& q = get(p);
            q.caption_style = style;
            q.events.push_back("caption");
            q.caption.assign(text, text + std::strlen(text) + 1);
            return 90;
        };
        h.add_image = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(id == q.frames[1]);
            q.events.push_back("install");
        };
        h.release_image = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(q.depth == 1 && id == q.image);
            q.events.push_back("drop");
        };
        h.release_font = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(q.depth == 1);
            q.events.push_back("font " + std::to_string(id));
        };
        h.destroy_window = [](void* p, oa_ref32 ref) {
            auto& q = get(p);
            OA_CHECK(q.display.saved_cursor == 0);
            OA_CHECK(ref == 0 || ref == q.display.records.store.reference_of(p, &q.panel));
            q.destroyed = ref;
            q.events.push_back("destroy");
        };
        display.hooks.context = this;
        auto& screens = display.screens;
        screens.context = this;
        screens.apply_cursor = [](void* p, oa_ref32 held) {
            OA_CHECK(get(p).display.saved_cursor == held);
            get(p).events.push_back("restore");
        };
        auto& lock = screens.cursor.interface;
        lock.context = this;
        lock.acquire = [](void* p) -> KingdomsUi& {
            auto& q = get(p);
            if (++q.depth == 1)
                q.events.push_back("enter");
            return q.ui;
        };
        lock.release = [](void* p) {
            auto& q = get(p);
            if (--q.depth == 0)
                q.events.push_back("leave");
        };
    }
};

void check_quantities() {
    // The caption argument is a temporary string. Each entry is its text at the call.
    constexpr std::string_view labels[] = {
        "+3", "+9999999", "+++", "", "+++", "", "", "", "", "", "", "", "", "", "", "+-1"
    };
    static_assert(std::size(labels) == oa::test::row_count<decltype(build_quantity_cases)>);
    for (size_t i = 0; i < std::size(build_quantity_cases); ++i) {
        const auto& c = build_quantity_cases[i];
        Screen q;
        KingdomsGame game{};
        std::array<KingdomsUnit, 2> units{};
        Desktop desktop{game, units};
        game.unit_array_begin = 1000 + static_cast<uint32_t>(c.game_begin.offset);
        game.unit_array_end = 1000 + static_cast<uint32_t>(c.game_end.offset);
        units[1].motion = c.units_motion;
        units[1].flags = c.units_flags;
        units[1].node_list = c.units_head.buffer == build_quantity_order ? 1 : 0;
        orders::KingdomsOrder order{};
        order.marks = c.order_marks;
        order.count = static_cast<int32_t>(c.order_kind);
        order.extra = c.order_amount;
        gui::UnitLinkReader links{};
        links.context = &order;
        links.read = [](void* p, oa_ref32 ref, uint32_t& marks, uint32_t& id, int32_t& amount) {
            OA_CHECK(ref == 1);
            const auto& piece = *static_cast<const orders::KingdomsOrder*>(p);
            marks = piece.marks;
            id = static_cast<uint32_t>(piece.count);
            amount = piece.extra;
            return piece.next;
        };
        BuildButton button{};
        KingdomsUnitDef def{};
        def.id = c.product_id;
        q.bind(2000, def);
        button.definition = c.button_definition.buffer == build_quantity_product ? 2000 : 0;
        button.window.enabled = c.button_enabled;
        std::array<int32_t, 3> faces{-1, 71, 72};
        q.bind(3000, faces);
        button.window.text_begin = 3000;
        button.window.text_end = button.window.text_cap = 3012;
        button.window.state_count = 3;
        auto& hooks = q.display.records.hooks;
        hooks.release_text = [](void* p, int32_t id) { Screen::get(p).freed.push_back(id); };
        const HudSelection selection{c.selected, c.slot};
        button.update_quantity(selection, desktop, links, q.display.records);
        OA_CHECK(selection.count == c.selected && selection.last_slot == c.slot);
        if (!c.call_count) {
            OA_CHECK(q.freed.empty() && q.caption.empty());
            OA_CHECK(faces[1] == 71 && faces[2] == 72);
            continue;
        }
        OA_CHECK(c.call_count == 1);
        const auto& call = build_quantity_calls[c.first_call];
        OA_CHECK(call.called == build_quantity_calls_caption && call.argument_count == 3);
        OA_CHECK(call.arguments[0].buffer == c.self.buffer);
        OA_CHECK((q.freed == std::vector<uint32_t>{72, 71}));
        OA_CHECK(faces[0] == -1);
        if (call.arguments[1].buffer == -1) {
            OA_CHECK(q.caption.empty() && faces[1] == -1 && faces[2] == -1);
        } else {
            OA_CHECK(q.caption_style == call.arguments[2].offset);
            OA_CHECK(faces[1] == 90 && faces[2] == 90);
            OA_CHECK(
                q.caption.size() == labels[i].size() + 1 &&
                std::memcmp(q.caption.data(), labels[i].data(), q.caption.size()) == 0
            );
        }
    }
}

void check_button() {
    constexpr std::string_view captions[] = {
        "Gate\nCost 7", "Gate\nCost -6", "Gate\nCost 512", "Gate\nCost 0"
    };
    static_assert(std::size(captions) == oa::test::row_count<decltype(button_cases)>);
    for (size_t i = 0; i < std::size(button_cases); ++i) {
        const auto& c = button_cases[i];
        Screen q;
        q.option = &c;
        BuildButton button{};
        KingdomsUnitDef def{};
        def.build_cost = std::bit_cast<float>(c.definition_cost);
        std::memcpy(def.name, c.definition_text, sizeof c.definition_text);
        const auto expected = changed(button, button_button, c, button_changes);
        q.bind(expected.definition, def);
        q.display.button_calls = 321;
        q.display.text.context = &q;
        q.display.text.construct_button = [](void* p, KingdomsNoFocusButton* b) {
            Screen::get(p).events.push_back("base");
            b->help_text = -1;
        };
        q.display.hooks.label = [](void* p, const char* key) {
            OA_CHECK(std::string_view(key) == "UNIT_COST_HELPTEXT");
            Screen::get(p).events.push_back("label");
            return reinterpret_cast<const char*>(Screen::get(p).option->label_text);
        };
        OA_CHECK(&button.construct(def, q.display) == &button);
        OA_CHECK(c.call_count == 3);
        OA_CHECK(button_calls[c.first_call].called == button_calls_base);
        OA_CHECK(button_calls[c.first_call + 1].called == button_calls_lookup);
        OA_CHECK(button_calls[c.first_call + 2].called == button_calls_caption);
        OA_CHECK(
            q.caption.size() == captions[i].size() + 1 &&
            std::memcmp(q.caption.data(), captions[i].data(), q.caption.size()) == 0
        );
        OA_CHECK(
            button.window.help_text == 90 && button.window.calls == 321 &&
            button.definition == expected.definition
        );
        OA_CHECK((q.events == std::vector<std::string>{"base", "label", "caption"}));
    }
}

struct Builder {
    Screen screen;
    KingdomsGame game{};
    BuildButton button{};
    std::array<KingdomsUnit, 3> units{};
    std::array<KingdomsUnitDef, 2> defs{};
    Desktop desktop{game, units, {}, defs};
    uint32_t drag_latch{};
    orders::OrderPieceEnv pieces{};
    orders::VtolBuildHooks orders_hooks{};
    orders::OrderQueueEnv queue{};
    orders::KingdomsOrder nodes[2]{};
    uint8_t live[2]{0, 1};
    orders::OrderStore store{nodes, live, 2, 0};
    orders::ScriptKind script{};
    BuildControls controls{desktop, drag_latch, pieces, orders_hooks, screen.display};
    uint16_t type{1};
    uint16_t slot{1};
    bool hit{};
    int32_t hit_x{}, hit_y{};
    uint32_t lookup_count{};
    std::vector<ActionCalled> calls;
    char label[24]{"Gate"};

    static Builder& get(void* p) { return *static_cast<Builder*>(p); }

    Builder() {
        screen.bind(0x38001000, button);
        auto& d = screen.display;
        d.records.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 51);
            return reinterpret_cast<char*>(Screen::get(p).display.records.store.bytes(p, 51));
        };
        screen.bind(51, label);
        button.window.name = 51;
        game.unit_array_begin = 3000;
        game.unit_array_end = 3312;
        units[1].flags = 0x1000010;
        units[1].node_list = 1;
        units[1].seat_byte = 2;
        nodes[1].extra = 40;
        nodes[1].count = 1;
        nodes[1].kind = 7;
        pieces.queue = &queue;
        queue.game = &game;
        queue.orders = &store;
        queue.units = units.data();
        queue.unit_count = 3;
        pieces.hooks.context = this;
        pieces.hooks.script_by_kind = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            OA_CHECK(kind == 7);
            return &get(p).script;
        };
        orders_hooks.context = this;
        orders_hooks.type_id = [](void* p, const char* name) {
            auto& q = get(p);
            OA_CHECK(name == q.label);
            if (!q.lookup_count++)
                q.calls.push_back(action_calls_lookup);
            return q.type;
        };
        orders_hooks.find_named_index = [](void* p, const char* name) -> uint8_t {
            auto& q = get(p);
            OA_CHECK(std::string_view(name) == (q.type ? "BUILDINGBUILD" : "BUILDWEAPON"));
            q.calls.push_back(action_calls_queue);
            return 7;
        };
        auto& h = d.hooks;
        h.context = this;
        h.selected = [](void* p) {
            get(p).calls.push_back(action_calls_selected);
            return get(p).slot;
        };
        desktop.hooks.context = this;
        desktop.hooks.release_drag = [](void* p) {
            auto& q = get(p);
            constexpr uint32_t drag_flags = 0x28;
            OA_CHECK((q.game.command_flags & drag_flags) == 0 && q.drag_latch != 0);
            q.drag_latch = 0;
            q.calls.push_back(action_calls_release_drag);
        };
        desktop.hooks.release_order = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == get(p).desktop.order_object && ref != 0);
            get(p).calls.push_back(action_calls_free_ghost);
        };
        h.play = [](void* p, const char* sound, int32_t group, int32_t option, int32_t volume) {
            OA_CHECK(
                std::string_view(sound) == "addbuild" && group == 7 && option == 0 && volume == 127
            );
            OA_CHECK(get(p).game.order_mode == 14 && get(p).game.order_def == 1);
            get(p).calls.push_back(action_calls_play);
        };
        d.records.hooks.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& q = *static_cast<Builder*>(Screen::get(p).display.hooks.context);
            OA_CHECK(
                ref == 0x38001000 && q.screen.desk.leading[5] == 0 &&
                q.button.window.state_index == 2
            );
            q.hit_x = x;
            q.hit_y = y;
            return q.hit;
        };
    }
};

void check_action() {
    std::array<bool, oa::test::row_count<decltype(adjust_cases)>> exercised{};
    for (const auto& c : action_cases) {
        Builder q;
        auto& game = q.game;
        game.unit_array_end = game.unit_array_begin + uint32_t(c.game_end.offset);
        if (c.game_begin.buffer < 0)
            game.unit_array_begin = uint32_t(c.game_begin.offset);
        game.order_mode = c.game_mode;
        game.mouse_keys = c.game_keys;
        game.order_def = c.game_old;
        game.command_flags = c.game_commands;
        q.desktop.order_object = c.game_ghost;
        q.drag_latch = c.game_latch;
        q.units[1].flags = c.units_flags;
        q.defs[1].bmcode = c.defs_code;
        auto expected = game;
        int32_t adjustment{};
        std::vector<ActionCalled> calls;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = action_calls[c.first_call + i];
            calls.push_back(call.called);
            if (call.called == action_calls_lookup)
                q.type = uint16_t(call.result.offset);
            if (call.called == action_calls_selected)
                q.slot = uint16_t(call.result.offset);
            if (call.called == action_calls_queue)
                adjustment = int32_t(call.arguments[2].offset);
        }
        if (!q.type) {
            std::memcpy(q.label, "MAKEWEAPON1", 12);
            q.nodes[1].count = 0;
        }
        auto node = q.nodes[1];
        auto unit = q.units[1];
        if (adjustment && adjustment != -10000000) {
            const auto* row = std::find_if(
                std::begin(adjust_cases), std::end(adjust_cases), [&](const AdjustCase& a) {
                    return a.amount == adjustment && a.piece_count == node.count;
                }
            );
            OA_CHECK(row != std::end(adjust_cases));
            if (row == std::end(adjust_cases))
                continue;
            exercised[static_cast<size_t>(row - adjust_cases)] = true;
            OA_CHECK(row->type_word == node.kind && row->piece_kind == node.kind);
            OA_CHECK(row->parameter == uint32_t(node.count) && row->piece_extra == node.extra);
            OA_CHECK(row->unit_head.buffer == adjust_piece && unit.node_list == 1);
            node = changed(node, adjust_piece, *row, adjust_changes);
            unit = changed(unit, adjust_unit, *row, adjust_changes);
        }
        expected = changed(expected, action_game, c, action_changes);
        ui_hud_build_action(q.button, c.add, q.controls);
        OA_CHECK(q.calls == calls);
        same(game, expected);
        OA_CHECK(q.drag_latch == 0);
        OA_CHECK(
            q.desktop.order_object ==
            (std::find(calls.begin(), calls.end(), action_calls_free_ghost) == calls.end()
                 ? c.game_ghost
                 : 0u)
        );
        if (adjustment == -10000000) {
            OA_CHECK(q.units[1].node_list == 0 && !q.live[1]);
        } else {
            same(q.nodes[1], node);
            OA_CHECK(q.units[1].node_list == unit.node_list && q.live[1] == 1);
        }
    }
    OA_CHECK(std::all_of(exercised.begin(), exercised.end(), [](bool ran) { return ran; }));
}

template <class Cases, class Calls, class Changes, class Release>
void check_release(
    const Cases& cases, const Calls& calls, const Changes& changes, Release release
) {
    for (const auto& c : cases) {
        Builder q;
        q.game.order_mode = c.game_mode;
        q.button.window.state_index = c.button_state;
        q.button.window.state_count = c.button_count;
        q.screen.desk.leading[5] = c.desk_capture.buffer < 0 ? 0 : 0x38001000;
        gui::WindowMessage message{};
        message.x = int32_t(c.point_x);
        message.y = int32_t(c.point_y);
        if (c.call_count)
            q.hit = uint8_t(calls[c.first_call].result.offset) != 0;
        const auto desk = changed(q.screen.desk, c.desktop.buffer, c, changes);
        const auto button = changed(q.button, c.self.buffer, c, changes);
        OA_CHECK(
            static_cast<uint8_t>(
                release(q.button, c.msg.buffer < 0 ? nullptr : &message, q.controls)
            ) == c.result
        );
        same(q.screen.desk, desk);
        same(q.button, button);
        if (c.call_count) {
            OA_CHECK(q.hit_x == calls[c.first_call].arguments[1].offset);
            OA_CHECK(q.hit_y == calls[c.first_call].arguments[2].offset);
        } else
            OA_CHECK(!q.hit_x && !q.hit_y);
        if (c.call_count == 2) {
            if (calls[c.first_call + 1].arguments[1].offset)
                OA_CHECK(q.game.order_mode == 14);
            else
                OA_CHECK(q.units[1].node_list == 0);
        } else
            OA_CHECK(q.calls.empty());
    }
}

void check_presses() {
    for (const auto& c : press_cases) {
        Builder q;
        q.game.order_mode = c.game_mode;
        auto& screen = q.screen;
        std::array<uint32_t, 3> sounds{};
        std::copy_n(c.audio_ids, 3, sounds.begin());
        screen.bind(4000, sounds);
        q.button.window.sound_begin = 4000;
        q.button.window.state_count = c.button_count;
        q.button.window.state_index = c.button_state;
        screen.display.records.hooks.play_sound = [](void* p, int32_t id) {
            Screen::get(p).events.push_back(std::to_string(id));
        };
        const auto expected = changed(q.button, press_button, c, press_changes);
        const auto desk = changed(screen.desk, press_desk, c, press_changes);
        OA_CHECK(
            static_cast<uint8_t>(
                ui_hud_build_button_press(q.button, q.game, screen.display.records)
            ) == c.result
        );
        same(q.button, expected);
        same(screen.desk, desk);
        OA_CHECK(screen.events.size() == c.call_count);
        if (c.call_count && !screen.events.empty())
            OA_CHECK(
                screen.events.front() ==
                std::to_string(press_calls[c.first_call].arguments[0].offset)
            );
    }
    check_release(add_cases, add_calls, add_changes, ui_hud_build_button_add);
    check_release(subtract_cases, subtract_calls, subtract_changes, ui_hud_build_button_subtract);
}

void bind_panel(Screen& q) {
    auto& h = q.display.screens;
    h.windows.context = &q;
    h.windows.panel = [](void* p, const char* name, const char* filter) -> KingdomsWindow* {
        OA_CHECK(std::string_view(name) == "InGameDesktop" && !filter);
        auto& s = Screen::get(p);
        s.events.push_back("find");
        return s.found ? &s.parent : nullptr;
    };
    q.cursors[20] = 67;
    h.cursors = [](void* p) -> std::span<const oa_ref32> { return Screen::get(p).cursors; };
    h.cursor.context = &q;
    h.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return Screen::get(p).draw; };
    h.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
    h.cursor.cursor = [](void*, KingdomsUi&) { return 34; };
    h.cursor.select = [](void* p, oa_ref32 id) {
        OA_CHECK(id == 67 && Screen::get(p).depth == 2);
        Screen::get(p).events.push_back("select");
    };
    h.cursor.release = [](void*) {};
    h.file_size = [](void* p, const char* path) -> uint32_t {
        Screen::get(p).path = path;
        Screen::get(p).events.push_back("load");
        return 10;
    };
    h.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 45; };
    h.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    h.make_stream = [](void*, uint32_t) -> oa_ref32 { return 42; };
    h.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    h.build_widget = [](void*, oa_ref32, oa_ref32& out) { out = 750; };
    h.finish_stream = [](void*, oa_ref32) {};
    h.destroy_stream = [](void*, oa_ref32, int32_t) {};
    h.release_bytes = [](void*, oa_ref32) {};
    h.view_size = [](void*) { return profiles::ViewSize{640, 480}; };
    h.windows.move = [](void* p, KingdomsWindow& window, int32_t x, int32_t y) {
        auto& s = Screen::get(p);
        OA_CHECK(&s.panel == &window && window.parent == 500 && x == 256 && y == 216);
        s.events.push_back("place");
    };
}

template <class Cases, class Calls>
void check_panels(
    const Cases& cases, const Calls& calls, void (*show)(BattleDisplay&), const char* file
) {
    for (const auto& c : cases) {
        Screen q;
        bind_panel(q);
        q.display.saved_cursor = c.cursor;
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[c.first_call + i];
            switch (static_cast<int>(call.called)) {
            case victory_calls_enter:
                events.push_back("enter");
                break;
            case victory_calls_leave:
                events.push_back("leave");
                break;
            case victory_calls_find:
                events.push_back("find");
                q.found = call.result.buffer >= 0;
                break;
            case victory_calls_allocate:
                events.push_back("allocate");
                q.allocation = call.result.buffer < 0 ? 0 : c.cursor_after;
                break;
            case victory_calls_select:
                events.push_back("select");
                break;
            case victory_calls_load:
                events.push_back("load");
                break;
            case victory_calls_attach:
                events.push_back("attach");
                break;
            case victory_calls_place:
                events.push_back("place");
                break;
            default:
                break;
            }
        }
        show(q.display);
        OA_CHECK(q.events == events && q.depth == 0);
        OA_CHECK(q.display.saved_cursor == (c.cursor_written ? c.cursor_after : c.cursor));
        if (q.found)
            OA_CHECK(q.path == file && q.children[0] == 750);
        if (c.cursor_written) {
            int32_t saved{};
            std::memcpy(&saved, q.storage.data(), 4);
            OA_CHECK(q.requested == 4 && saved == 34);
        }
    }
}

void check_bindings() {
    oa::test::expect_not_implemented("end cursor", [] {
        Screen q;
        bind_panel(q);
        q.display.screens.cursors = [](void* p) -> std::span<const oa_ref32> {
            return std::span(Screen::get(p).cursors).first(20);
        };
        ui_hud_show_victory_text(q.display);
    });
    oa::test::expect_not_implemented("build definition", [] {
        Builder q;
        q.desktop.definitions = q.desktop.definitions.first(1);
        ui_hud_build_action(q.button, 1, q.controls);
    });
    Builder q;
    q.desktop.units = q.desktop.units.first(1);
    ui_hud_build_action(q.button, 1, q.controls);
    OA_CHECK((q.calls == std::vector<ActionCalled>{action_calls_lookup, action_calls_selected}));
}

} // namespace

int main() {
    check_names();
    check_shades();
    check_hover();
    check_button();
    check_quantities();
    check_action();
    check_presses();
    check_panels(victory_cases, victory_calls, ui_hud_show_victory_text, "guis\\VictoryText.gui");
    check_panels(defeat_cases, defeat_calls, ui_hud_show_defeat_text, "guis\\DefeatText.gui");
    check_bindings();
    return oa::test::check_exit_status();
}
