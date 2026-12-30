// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List rows, control streams, edit keys and the caret.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/toolkit/operations.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/list_edit_test.txt"
};

enum CaretColourBuffer : int8_t { caret_colour_edit };

struct CaretColourCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t edit_colour{};
    uint32_t result{};
};

inline const auto& caret_colour_cases = reference_file.cases<CaretColourCase, 3>("caret_colour");

enum SelectRowBuffer : int8_t { select_row_list };

struct SelectRowCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t index{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selection{};
    int32_t list_page{};
    /// Index into select_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectRowCalled : uint8_t { select_row_calls_layout, select_row_calls_notice };

using SelectRowCall = oa::test::Call<SelectRowCalled, 1>;

inline const auto& select_row_cases = reference_file.cases<SelectRowCase, 17>("select_row");
inline const auto& select_row_changes = reference_file.changes<47>("select_row");
inline const auto& select_row_calls = reference_file.calls<SelectRowCalled, 1, 28>("select_row");

enum FirstChildHitBuffer : int8_t {
    first_child_hit_list,
    first_child_hit_list_vt,
    first_child_hit_kids,
    first_child_hit_child0,
    first_child_hit_child1,
    first_child_hit_child_vt,
    first_child_hit_mark,
    first_child_hit_parent
};

struct FirstChildHitCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref list_calls{};
    oa::test::Ref list_begin{};
    oa::test::Ref list_end{};
    uint8_t list_enabled{};
    oa::test::Ref list_parent{};
    uint32_t list_vt_accept{};
    oa::test::Ref kids_first{};
    oa::test::Ref kids_second{};
    oa::test::Ref child0_calls{};
    oa::test::Ref child1_calls{};
    uint32_t child_vt_hit{};
    uint8_t parent_enabled{};
    oa::test::Ref result{};
    /// Index into first_child_hit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into first_child_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FirstChildHitCalled : uint8_t { first_child_hit_calls_accept, first_child_hit_calls_child };

using FirstChildHitCall = oa::test::Call<FirstChildHitCalled, 3>;

inline const auto& first_child_hit_cases =
    reference_file.cases<FirstChildHitCase, 15>("first_child_hit");
inline const auto& first_child_hit_changes = reference_file.changes<1>("first_child_hit");
inline const auto& first_child_hit_calls =
    reference_file.calls<FirstChildHitCalled, 3, 22>("first_child_hit");

enum ListKeyBuffer : int8_t {
    list_key_list,
    list_key_list_vt,
    list_key_message,
    list_key_parent,
    list_key_parent_vt
};

struct ListKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref note{};
    oa::test::Ref list_calls{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selection{};
    int32_t list_page{};
    oa::test::Ref list_parent{};
    uint32_t list_vt_choose{};
    int32_t message_kind{};
    int32_t message_key{};
    oa::test::Ref parent_calls{};
    uint32_t parent_vt_handle{};
    uint32_t result{};
    /// Index into list_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ListKeyCalled : uint8_t {
    list_key_calls_choose,
    list_key_calls_pass,
    list_key_calls_layout,
    list_key_calls_notice
};

using ListKeyCall = oa::test::Call<ListKeyCalled, 2>;

inline const auto& list_key_cases = reference_file.cases<ListKeyCase, 24>("list_key");
inline const auto& list_key_changes = reference_file.changes<11>("list_key");
inline const auto& list_key_calls = reference_file.calls<ListKeyCalled, 2, 20>("list_key");

enum EditKeyBuffer : int8_t { edit_key_edit, edit_key_table, edit_key_msg };

struct EditKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref edit_calls{};
    int32_t edit_selection_start{};
    int32_t edit_selection_end{};
    uint8_t edit_notifies_typing{};
    uint8_t edit_enabled{};
    int32_t edit_state{};
    uint32_t table_changed{};
    uint32_t table_takes{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into edit_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditKeyCalled : uint8_t {
    edit_key_calls_takes,
    edit_key_calls_changed,
    edit_key_calls_erase_selection,
    edit_key_calls_insert,
    edit_key_calls_key_is_down,
    edit_key_calls_move_end,
    edit_key_calls_erase_char,
    edit_key_calls_move_home,
    edit_key_calls_move_left,
    edit_key_calls_move_word_left,
    edit_key_calls_move_right,
    edit_key_calls_move_word_right
};

using EditKeyCall = oa::test::Call<EditKeyCalled, 2>;

inline const auto& edit_key_cases = reference_file.cases<EditKeyCase, 17>("edit_key");
inline const auto& edit_key_calls = reference_file.calls<EditKeyCalled, 2, 44>("edit_key");

enum DrawBandBuffer : int8_t { draw_band_edit };

struct DrawBandCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t edit_left{};
    int32_t edit_top{};
    int32_t edit_width{};
    int32_t edit_content{};
    uint32_t edit_font{};
    uint32_t edit_colour{};
    int32_t edit_band{};
    int32_t edit_inset{};
    /// Index into draw_band_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawBandCalled : uint8_t {
    draw_band_calls_measure,
    draw_band_calls_line,
    draw_band_calls_paint
};

using DrawBandCall = oa::test::Call<DrawBandCalled, 5>;

inline const auto& draw_band_cases = reference_file.cases<DrawBandCase, 12>("draw_band");
inline const auto& draw_band_calls = reference_file.calls<DrawBandCalled, 5, 25>("draw_band");

template <typename Ref>
void check_number(const Ref& ref, int32_t value) {
    OA_CHECK(ref.buffer == -1);
    OA_CHECK(static_cast<uint32_t>(ref.offset) == static_cast<uint32_t>(value));
}

template <typename T, typename Change>
void expect_bytes(
    const T& before,
    const T& after,
    uint32_t first,
    uint32_t count,
    const Change* changes,
    int8_t buffer
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < expected.size());
        if (change.offset < expected.size()) {
            expected[change.offset] = change.value;
        }
    }
    OA_CHECK((std::bit_cast<std::array<uint8_t, sizeof(T)>>(after) == expected));
}

template <typename Call>
struct Play {
    const Call* at{};
    uint32_t left{};

    const Call& take(uint8_t kind) {
        static const Call none{};
        OA_CHECK(left > 0);
        if (left == 0) {
            return none;
        }
        const auto& call = *at;
        OA_CHECK(static_cast<uint8_t>(call.called) == kind);
        ++at;
        --left;
        return call;
    }
};

void fill_bytes(void* object, std::size_t size, uint8_t byte) {
    auto* bytes = static_cast<uint8_t*>(object);
    for (std::size_t i = 0; i < size; ++i) {
        bytes[i] = byte;
    }
}

enum EditClassBuffer : int8_t { edit_class_edit, edit_class_word };

struct EditClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref query{};
    int32_t edit_count{};
    uint8_t word_chars[12]{};
    uint8_t result{};
};

inline const auto& edit_class_cases = reference_file.cases<EditClassCase, 5>("edit_class");

void test_edit_names() {
    for (const auto& c : edit_class_cases) {
        const auto name = std::bit_cast<std::array<char, 12>>(c.word_chars);
        const auto* asked = c.query.buffer < 0 ? nullptr : name.data();
        OA_CHECK(single_edit_class_name_is(asked) == (c.result != 0));
    }
}

void test_caret() {
    for (const auto& c : caret_colour_cases) {
        KingdomsSingleEdit edit{};
        fill_bytes(&edit, sizeof edit, 0xaa);
        edit.colour = static_cast<int32_t>(c.edit_colour);
        OA_CHECK(single_edit_caret_colour(edit) == c.result);
    }
}

void test_select() {
    for (const auto& c : select_row_cases) {
        KingdomsListBox list{};
        list.item_count = c.list_count;
        list.first_visible = c.list_top;
        list.selection = c.list_selection;
        list.last_visible = c.list_page;
        const auto before = list;

        struct SelectPlay {
            Play<SelectRowCall> play;
            KingdomsListBox* list{};
        } play{{select_row_calls + c.first_call, c.call_count}, &list};

        ListSelectHooks hooks{
            &play,
            [](void* p, KingdomsListBox& rows) {
                auto& play = *static_cast<SelectPlay*>(p);
                const auto& call = play.play.take(select_row_calls_layout);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == select_row_list);
                OA_CHECK(&rows == play.list);
            },
            [](void* p, KingdomsListBox& rows) {
                auto& play = *static_cast<SelectPlay*>(p);
                const auto& call = play.play.take(select_row_calls_notice);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == select_row_list);
                OA_CHECK(&rows == play.list);
            },
        };
        gui_select_list_index(list, c.index, hooks);
        expect_bytes(
            before, list, c.first_change, c.change_count, select_row_changes, select_row_list
        );
        OA_CHECK(play.play.left == 0);
    }
}

/// Each buffer has its own block. Offsets within it are byte positions.
template <typename Ref>
oa_ref32 address(Ref ref) {
    if (ref.buffer < 0) {
        OA_CHECK(ref.offset == 0);
        return 0;
    }
    return static_cast<oa_ref32>((ref.buffer + 1) * 256 + ref.offset);
}

struct TestStore {
    struct Entry {
        oa_ref32 ref{};
        void* object{};
    };

    std::vector<Entry> entries{};

    ToolkitStore store() {
        ToolkitStore result{};
        result.context = this;
        result.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            for (const auto& entry : static_cast<TestStore*>(context)->entries) {
                if (ref == entry.ref) {
                    return static_cast<uint8_t*>(entry.object);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        result.reference_of = [](void* context, const void* object) -> oa_ref32 {
            for (const auto& entry : static_cast<TestStore*>(context)->entries) {
                if (object == entry.object) {
                    return entry.ref;
                }
            }
            OA_CHECK(false);
            return 0;
        };
        return result;
    }
};

void test_hit() {
    for (const auto& c : first_child_hit_cases) {
        KingdomsListBox list{};
        auto& window = list.window;
        window.children_begin = address(c.list_begin);
        window.children_end = address(c.list_end);
        window.enabled = c.list_enabled;
        window.parent = address(c.list_parent);
        KingdomsWindow parent{}, child0{}, child1{}, mark{};
        parent.enabled = c.parent_enabled;
        oa_ref32 slots[] = {address(c.kids_first), address(c.kids_second)};
        TestStore owner{{
            {address(c.self), &window},
            {address(oa::test::Ref{first_child_hit_kids, 0}), &slots[0]},
            {address(oa::test::Ref{first_child_hit_kids, 4}), &slots[1]},
            {address(oa::test::Ref{first_child_hit_child0, 0}), &child0},
            {address(oa::test::Ref{first_child_hit_child1, 0}), &child1},
            {address(oa::test::Ref{first_child_hit_mark, 0}), &mark},
            {address(oa::test::Ref{first_child_hit_parent, 0}), &parent},
        }};

        struct HitPlay {
            Play<FirstChildHitCall> calls{};
            KingdomsWindow* list{};
            bool shorten{};
        } play{
            {first_child_hit_calls + c.first_call, c.call_count},
            &window,
            std::string_view(c.name) == "first child shortens the list"
        };

        DesktopRecords records{owner.store()};
        records.hooks.context = &play;
        records.hooks.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            const auto& call = static_cast<HitPlay*>(p)->calls.take(first_child_hit_calls_accept);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(address(call.arguments[0]) == ref);
            check_number(call.arguments[1], x);
            check_number(call.arguments[2], y);
            return (call.result.offset & 0xff) != 0;
        };
        records.hooks.hit_test = [](void* p, oa_ref32 child, int32_t x, int32_t y) {
            auto& state = *static_cast<HitPlay*>(p);
            const auto& call = state.calls.take(first_child_hit_calls_child);
            if (state.shorten) {
                state.list->children_end = state.list->children_begin + 4;
            }
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(address(call.arguments[0]) == child);
            check_number(call.arguments[1], x);
            check_number(call.arguments[2], y);
            return address(call.result);
        };
        const auto before = list;
        OA_CHECK(gui_first_child_hit(list, c.x, c.y, records) == address(c.result));
        OA_CHECK(play.calls.left == 0);
        expect_bytes(
            before,
            list,
            c.first_change,
            c.change_count,
            first_child_hit_changes,
            first_child_hit_list
        );
    }
}

struct KeyPlay {
    Play<ListKeyCall> play{};
    KingdomsListBox* list{};
    const WindowMessage* message{};

    const ListKeyCall& receive(ListKeyCalled kind, KingdomsListBox& rows) {
        const auto& call = play.take(kind);
        OA_CHECK(&rows == list);
        OA_CHECK(call.arguments[0].buffer == list_key_list);
        return call;
    }
};

void test_key() {
    for (const auto& c : list_key_cases) {
        KingdomsListBox list{};
        list.item_count = c.list_count;
        list.first_visible = c.list_top;
        list.selection = c.list_selection;
        list.last_visible = c.list_page;
        list.window.parent = address(c.list_parent);
        KingdomsWindow parent{};
        TestStore owner{{{address(c.self), &list.window}, {address(c.list_parent), &parent}}};
        const WindowMessage message{c.message_kind, c.message_key};
        const WindowMessage* passed = c.note.buffer < 0 ? nullptr : &message;
        const auto before = list;
        KeyPlay play{{list_key_calls + c.first_call, c.call_count}, &list, passed};
        DesktopRecords records{owner.store()};
        records.hooks.context = &play;
        records.hooks.handle =
            [](void* p, oa_ref32 target, int32_t code, const WindowMessage* key) {
                auto& state = *static_cast<KeyPlay*>(p);
                const auto& call = state.play.take(list_key_calls_pass);
                OA_CHECK(code == 6);
                OA_CHECK(call.argument_count == 2);
                OA_CHECK(address(call.arguments[0]) == target);
                OA_CHECK(call.arguments[1].buffer == list_key_message);
                OA_CHECK(key == state.message);
                return (call.result.offset & 0xff) != 0;
            };
        ListSelectHooks hooks{
            &play,
            [](void* p, KingdomsListBox& rows) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_layout, rows);
                OA_CHECK(call.argument_count == 1);
            },
            [](void* p, KingdomsListBox& rows) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_notice, rows);
                OA_CHECK(call.argument_count == 1);
            },
            [](void* p, KingdomsListBox& rows, int32_t index) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_choose, rows);
                OA_CHECK(call.argument_count == 2);
                check_number(call.arguments[1], index);
            },
        };
        OA_CHECK(list_box_on_key(list, passed, hooks, records) == ((c.result & 0xff) != 0));
        expect_bytes(before, list, c.first_change, c.change_count, list_key_changes, list_key_list);
        OA_CHECK(play.play.left == 0);
    }
}

struct EditPlay {
    Play<EditKeyCall> play{};
    bool inserted{};

    template <EditKeyCalled Kind>
    static void action(void* p, oa_ref32 edit) {
        const auto& call = static_cast<EditPlay*>(p)->play.take(Kind);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(address(call.arguments[0]) == edit);
    }

    template <EditKeyCalled Kind, typename Value = bool>
    static void command(void* p, oa_ref32 edit, Value value) {
        auto& state = *static_cast<EditPlay*>(p);
        const auto& call = state.play.take(Kind);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(address(call.arguments[0]) == edit);
        check_number(call.arguments[1], value);
        if constexpr (Kind == edit_key_calls_insert) {
            state.inserted = true;
        }
    }
};

enum EditLeftBuffer : int8_t { edit_left_line };

struct EditLeftCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t extend{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edit_left_cases = reference_file.cases<EditLeftCase, 20>("edit_left");
inline const auto& edit_left_changes = reference_file.changes<36>("edit_left");

enum EditRightBuffer : int8_t { edit_right_line };

struct EditRightCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t extend{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& edit_right_cases = reference_file.cases<EditRightCase, 20>("edit_right");
inline const auto& edit_right_changes = reference_file.changes<36>("edit_right");

enum EditSpanBuffer : int8_t { edit_span_line };

struct EditSpanCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EditSpanCalled : uint8_t { edit_span_calls_erase };

using EditSpanCall = oa::test::Call<EditSpanCalled, 2>;

inline const auto& edit_span_cases = reference_file.cases<EditSpanCase, 10>("edit_span");
inline const auto& edit_span_changes = reference_file.changes<15>("edit_span");
inline const auto& edit_span_calls = reference_file.calls<EditSpanCalled, 2, 10>("edit_span");

/// Checks fixed-line editing through the same key handler as the menu.
void test_edit_steps() {
    const auto initial = [](const auto& c) {
        KingdomsSingleEdit line{};
        line.text_length = c.line_length;
        line.selection_start = c.line_start;
        line.selection_end = c.line_end;
        line.caret = c.line_caret;
        return line;
    };
    const auto step = [&](const auto& c, int32_t key, const auto* changes, int8_t buffer) {
        auto line = initial(c);
        const auto before = line;
        TestStore owner{{{address(c.self), &line}}};
        OA_CHECK(!edit_line_key(line, {6, key}, owner.store(), {.shift = c.extend != 0}));
        expect_bytes(before, line, c.first_change, c.change_count, changes, buffer);
    };
    for (const auto& c : edit_left_cases)
        step(c, 403, edit_left_changes, edit_left_line);
    for (const auto& c : edit_right_cases)
        step(c, 405, edit_right_changes, edit_right_line);
    for (const auto& c : edit_span_cases) {
        auto line = initial(c);
        const auto before = line;
        Play<EditSpanCall> play{edit_span_calls + c.first_call, c.call_count};
        oa::ui::toolkit::ops::gui_erase_edit_span(
            &line, [&](KingdomsSingleEdit* field, bool forward) {
                const auto& call = play.take(edit_span_calls_erase);
                OA_CHECK(call.argument_count == 2);
                OA_CHECK(field == &line);
                OA_CHECK(address(call.arguments[0]) == address(c.self));
                check_number(call.arguments[1], forward);
            }
        );
        OA_CHECK(play.left == 0);
        expect_bytes(
            before, line, c.first_change, c.change_count, edit_span_changes, edit_span_line
        );
    }
}

void test_edit_key() {
    for (const auto& c : edit_key_cases) {
        KingdomsSingleEdit edit{};
        edit.window.enabled = c.edit_enabled;
        edit.window.state_index = c.edit_state;
        edit.selection_start = c.edit_selection_start;
        edit.selection_end = c.edit_selection_end;
        edit.notifies_typing = c.edit_notifies_typing;
        const WindowMessage message{c.msg_code, c.msg_key};
        const WindowMessage* passed = c.msg_ref.buffer < 0 ? nullptr : &message;
        const auto before = edit;
        TestStore owner{{{address(c.self), &edit}}};
        EditPlay state{{edit_key_calls + c.first_call, c.call_count}};
        DesktopRecords records{owner.store()};
        auto& hooks = records.hooks;
        hooks.context = &state;
        hooks.key_is_down = [](void* p, int32_t key) {
            const auto& call = static_cast<EditPlay*>(p)->play.take(edit_key_calls_key_is_down);
            OA_CHECK(call.argument_count == 1);
            check_number(call.arguments[0], key);
            return (call.result.offset & 0xff) != 0;
        };
        hooks.edit_changed = EditPlay::action<edit_key_calls_changed>;
        hooks.edit_erase_selection = EditPlay::action<edit_key_calls_erase_selection>;
        hooks.edit_insert_character = EditPlay::command<edit_key_calls_insert, int32_t>;
        hooks.edit_erase_character = EditPlay::command<edit_key_calls_erase_char>;
        hooks.edit_move_end = EditPlay::command<edit_key_calls_move_end>;
        hooks.edit_move_home = EditPlay::command<edit_key_calls_move_home>;
        hooks.edit_move_left = EditPlay::command<edit_key_calls_move_left>;
        hooks.edit_move_right = EditPlay::command<edit_key_calls_move_right>;
        hooks.edit_move_word_left = EditPlay::command<edit_key_calls_move_word_left>;
        hooks.edit_move_word_right = EditPlay::command<edit_key_calls_move_word_right>;

        // The shared handler decides whether a key types a character internally.
        bool typed = false;
        if (passed != nullptr) {
            const auto& takes = state.play.take(edit_key_calls_takes);
            OA_CHECK(address(takes.arguments[0]) == address(c.self));
            check_number(takes.arguments[1], message.key);
            typed = (takes.result.offset & 0xff) != 0;
        }
        OA_CHECK(gui_dispatch_edit_key(edit, passed, records) == ((c.result & 0xff) != 0));
        OA_CHECK(state.inserted == typed);
        OA_CHECK(state.play.left == 0);
        OA_CHECK(std::memcmp(&before, &edit, sizeof edit) == 0);
    }
}

/// One line in a block with not a byte to spare: its text, and the terminator at the limit.
struct TypedLine {
    KingdomsSingleEdit edit{};
    std::vector<char> text{};

    TypedLine(std::string_view typed, int32_t limit) : text(static_cast<std::size_t>(limit) + 1) {
        edit.text.characters = text_place;
        edit.length_limit = limit;
        set_edit_line(edit, typed, store());
    }

    [[nodiscard]] ToolkitStore store() {
        ToolkitStore made{};
        made.context = this;
        made.bytes = [](void* p, oa_ref32 place) -> uint8_t* {
            auto& line = *static_cast<TypedLine*>(p);
            return place == edit_place ? reinterpret_cast<uint8_t*>(&line.edit)
                                       : reinterpret_cast<uint8_t*>(line.text.data()) +
                                             (static_cast<std::ptrdiff_t>(place) - text_place);
        };
        made.reference_of = [](void*, const void*) -> oa_ref32 { return edit_place; };
        return made;
    }

    bool press(int32_t key, LineModifiers held = {}) {
        return edit_line_key(edit, {ToolkitAccess::codes().key_down, key}, store(), held);
    }

    void mark(int32_t from, int32_t to) {
        edit.selection_start = from;
        edit.selection_end = edit.caret = to;
    }

    [[nodiscard]] bool marks(int32_t from, int32_t to, int32_t caret) const {
        return edit.selection_start == from && edit.selection_end == to && edit.caret == caret;
    }

    static constexpr oa_ref32 edit_place = 1;
    static constexpr oa_ref32 text_place = 0x10000;
};

/// Every key comes back from an empty, a full and a marked line, whatever is held with it.
void test_line_takes_every_key() {
    constexpr std::string_view full = "Lord Darien";
    constexpr auto limit = static_cast<int32_t>(full.size());
    // Past Alt and the system key, and a few codes that are no key of the toolkit.
    std::vector<int32_t> pressed{-1, INT32_MIN, INT32_MAX, 0x4000004a, 0x4000004d};
    for (int32_t key = 0; key <= 0x1a0; ++key)
        pressed.push_back(key);
    for (const auto typed : {std::string_view{}, full})
        for (const bool marked : {false, true})
            for (const LineModifiers held :
                 {LineModifiers{false, false},
                  LineModifiers{true, false},
                  LineModifiers{false, true},
                  LineModifiers{true, true}})
                for (const auto key : pressed) {
                    TypedLine line(typed, limit);
                    // A window of its own and a change notice alter nothing here.
                    line.edit.window.parent = TypedLine::edit_place;
                    line.edit.notifies_typing = line.edit.scrolls = 1;
                    if (marked)
                        line.mark(0, line.edit.text_length);
                    const bool changed = line.press(key, held);
                    const auto& edit = line.edit;
                    OA_CHECK(edit.text_length >= 0 && edit.text_length <= limit);
                    OA_CHECK(edit.caret >= 0 && edit.caret <= edit.text_length);
                    OA_CHECK(
                        edit.selection_start >= 0 && edit.selection_start <= edit.selection_end &&
                        edit.selection_end <= edit.text_length
                    );
                    OA_CHECK(line.text[static_cast<std::size_t>(edit.text_length)] == 0);
                    OA_CHECK(
                        changed || std::string_view(line.text.data(), line.text.size() - 1)
                                           .substr(0, typed.size()) == typed
                    );
                }
}

/// The caret keys move by a letter, a word or the whole line, and Shift marks what they pass.
void test_line_caret_keys() {
    constexpr auto keys = toolkit_rules::keys();
    constexpr LineModifiers shift{true, false}, control{false, true}, both{true, true};
    TypedLine line("Lord of Darien", 20);
    OA_CHECK(!line.press(keys.home) && line.marks(0, 0, 0));
    OA_CHECK(!line.press(keys.end) && line.marks(0, 0, 14));
    OA_CHECK(!line.press(keys.left, control) && line.marks(0, 0, 8));
    OA_CHECK(!line.press(keys.left, control) && line.marks(0, 0, 5));
    OA_CHECK(!line.press(keys.right, control) && line.marks(0, 0, 8));
    OA_CHECK(!line.press(keys.home, shift) && line.marks(0, 8, 0));
    OA_CHECK(!line.press(keys.right, both) && line.marks(5, 8, 5));
    OA_CHECK(!line.press(keys.end, shift) && line.marks(8, 14, 14));
    OA_CHECK(line.press('X') && std::string_view(line.text.data()) == "Lord of X");
    OA_CHECK(line.marks(0, 0, 9));
    OA_CHECK(!line.press(keys.home) && line.press(keys.del));
    OA_CHECK(std::string_view(line.text.data()) == "ord of X" && line.marks(0, 0, 0));
    // Control with a letter, a digit or a mark is a command and types nothing.
    for (int32_t key = toolkit_rules::first_typed_key + 1; key < keys.del; ++key)
        for (const auto held : {control, both})
            OA_CHECK(!line.press(key, held));
    OA_CHECK(std::string_view(line.text.data()) == "ord of X" && line.marks(0, 0, 0));
}

/// A letter of several bytes is typed, passed, marked and rubbed out as one.
void test_line_takes_whole_letters() {
    constexpr auto keys = toolkit_rules::keys();
    constexpr LineModifiers shift{true, false};
    const auto shown = [](const TypedLine& line) { return std::string_view(line.text.data()); };
    // Cyrillic, Japanese and Bengali letters beside ASCII; a line feed types nothing.
    constexpr std::string_view typed = "a\xd0\x96\n\xe5\x9f\x8e\xe0\xa6\x95z";
    const auto letters = letter_keys(typed);
    OA_CHECK(letters.size() == 5 && letters.front() == 'a' && letters.back() == 'z');
    TypedLine line("", 20);
    for (const auto key : letters) {
        OA_CHECK(edits_line(key));
        OA_CHECK(is_letter_key(key) == (key != 'a' && key != 'z'));
        OA_CHECK(line.press(key));
    }
    OA_CHECK(shown(line) == "a\xd0\x96\xe5\x9f\x8e\xe0\xa6\x95z");
    OA_CHECK(!line.press(keys.left) && line.marks(0, 0, 9));
    OA_CHECK(!line.press(keys.left) && line.marks(0, 0, 6));
    OA_CHECK(line.press(keys.backspace) && shown(line) == "a\xd0\x96\xe0\xa6\x95z");
    OA_CHECK(line.press(keys.del) && shown(line) == "a\xd0\x96z" && line.marks(0, 0, 3));
    OA_CHECK(!line.press(keys.left, shift) && line.marks(1, 3, 1));
    OA_CHECK(line.press(letters[2]) && shown(line) == "a\xe5\x9f\x8ez" && line.marks(0, 0, 4));
    OA_CHECK(!line.press(keys.home) && !line.press(keys.right) && !line.press(keys.right));
    OA_CHECK(line.marks(0, 0, 4));
    // A letter never goes in by halves: one byte is left, then a narrower letter still fits.
    TypedLine full("abc", 4);
    OA_CHECK(!full.press(letters[1]) && shown(full) == "abc");
    OA_CHECK(full.press('d') && shown(full) == "abcd");
}

void test_draw() {
    for (const auto& c : draw_band_cases) {
        KingdomsSingleEdit edit{};
        edit.window.left = c.edit_left;
        edit.window.top = c.edit_top;
        edit.window.width = c.edit_width;
        edit.window.height = c.edit_content;
        edit.window.font_id = static_cast<int32_t>(c.edit_font);
        edit.colour = static_cast<int32_t>(c.edit_colour);
        edit.text_size = c.edit_band;
        edit.inset = c.edit_inset;
        const auto before = edit;

        struct DrawPlay {
            Play<DrawBandCall> play;
            const KingdomsSingleEdit* edit{};
        } play{{draw_band_calls + c.first_call, c.call_count}, &edit};

        EditDrawHooks hooks{
            &play,
            [](void* p, const KingdomsSingleEdit& band) -> int32_t {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_measure);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == draw_band_edit);
                OA_CHECK(&band == play.edit);
                return static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
            },
            [](void* p, int32_t font) -> int32_t {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_line);
                OA_CHECK(call.argument_count == 1);
                check_number(call.arguments[0], font);
                return static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
            },
            [](void* p, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t colour) {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_paint);
                OA_CHECK(call.argument_count == 5);
                check_number(call.arguments[0], x);
                check_number(call.arguments[1], y);
                check_number(call.arguments[2], width);
                check_number(call.arguments[3], height);
                check_number(call.arguments[4], static_cast<int32_t>(colour));
            },
        };
        gui_draw_inset_centered(edit, hooks);
        OA_CHECK(
            (std::bit_cast<std::array<uint8_t, sizeof edit>>(edit) ==
             std::bit_cast<std::array<uint8_t, sizeof edit>>(before))
        );
        OA_CHECK(play.play.left == 0);
    }
}

void test_unset_ends() {
    oa::test::expect_not_implemented("list chooses row", [] {
        KingdomsListBox list{};
        const WindowMessage message{6, 399};
        (void)list_box_on_key(list, &message, {}, {});
    });
    oa::test::expect_not_implemented("list slider layout", [] {
        KingdomsListBox list{};
        gui_select_list_index(list, 1, {});
    });
    oa::test::expect_not_implemented("list selection notice", [] {
        KingdomsListBox list{};
        ListSelectHooks hooks{};
        hooks.layout_slider = [](void*, KingdomsListBox&) {};
        gui_select_list_index(list, 1, hooks);
    });
    oa::test::expect_not_implemented("edit text width", [] { gui_draw_inset_centered({}, {}); });
    oa::test::expect_not_implemented("font line height", [] {
        KingdomsSingleEdit edit{};
        edit.text_size = -1;
        EditDrawHooks hooks{};
        hooks.text_width = [](void*, const KingdomsSingleEdit&) { return 0; };
        gui_draw_inset_centered(edit, hooks);
    });
    oa::test::expect_not_implemented("draw centered run", [] {
        EditDrawHooks hooks{};
        hooks.text_width = [](void*, const KingdomsSingleEdit&) { return 0; };
        gui_draw_inset_centered({}, hooks);
    });
}

} // namespace

int main() {
    test_edit_names();
    test_caret();
    test_select();
    test_hit();
    test_key();
    test_edit_key();
    test_line_takes_every_key();
    test_line_caret_keys();
    test_line_takes_whole_letters();
    test_edit_steps();
    test_draw();
    test_unset_ends();
    return oa::test::check_exit_status();
}
