// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window names, brushes, cursors, fonts, focus, keys and the saved layout.

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/window_record_test.txt"
};

enum SumFlaggedLinksBuffer : int8_t {
    sum_flagged_links_unit,
    sum_flagged_links_a,
    sum_flagged_links_b,
    sum_flagged_links_c
};

struct SumFlaggedLinksCase {
    const char* name{};
    oa::test::Ref unit_ref{};
    uint32_t id{};
    oa::test::Ref unit_plain{};
    oa::test::Ref unit_flagged{};
    uint32_t a_parameter{};
    int32_t a_amount{};
    uint32_t a_marks{};
    oa::test::Ref a_next{};
    uint32_t b_parameter{};
    int32_t b_amount{};
    uint32_t b_marks{};
    oa::test::Ref b_next{};
    uint32_t c_parameter{};
    int32_t c_amount{};
    uint32_t c_marks{};
    oa::test::Ref c_next{};
    int32_t result{};
};

inline const auto& sum_flagged_links_cases =
    reference_file.cases<SumFlaggedLinksCase, 14>("sum_flagged_links");

enum ClearBrushBuffer : int8_t { clear_brush_window };

struct ClearBrushCase {
    const char* name{};
    oa::test::Ref window_ref{};
    int32_t window_brush{};
    /// Index into clear_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_brush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClearBrushCalled : uint8_t { clear_brush_calls_release_brush };

using ClearBrushCall = oa::test::Call<ClearBrushCalled, 1>;

inline const auto& clear_brush_cases = reference_file.cases<ClearBrushCase, 4>("clear_brush");
inline const auto& clear_brush_changes = reference_file.changes<9>("clear_brush");
inline const auto& clear_brush_calls = reference_file.calls<ClearBrushCalled, 1, 2>("clear_brush");

enum SetWidgetCursorBuffer : int8_t {
    set_widget_cursor_window,
    set_widget_cursor_first,
    set_widget_cursor_second
};

struct SetWidgetCursorCase {
    const char* name{};
    oa::test::Ref window_ref{};
    oa::test::Ref first_ref{};
    oa::test::Ref second_ref{};
    int32_t window_cursor{};
    uint8_t first_chars[8]{};
    uint8_t second_chars[8]{};
    /// Index into set_widget_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetWidgetCursorCalled : uint8_t {
    set_widget_cursor_calls_load_pair,
    set_widget_cursor_calls_load_name
};

using SetWidgetCursorCall = oa::test::Call<SetWidgetCursorCalled, 2>;

inline const auto& set_widget_cursor_cases =
    reference_file.cases<SetWidgetCursorCase, 6>("set_widget_cursor");
inline const auto& set_widget_cursor_changes = reference_file.changes<12>("set_widget_cursor");
inline const auto& set_widget_cursor_calls =
    reference_file.calls<SetWidgetCursorCalled, 2, 4>("set_widget_cursor");

enum SetWidgetFontBuffer : int8_t { set_widget_font_window };

struct SetWidgetFontCase {
    const char* name{};
    oa::test::Ref window_ref{};
    uint32_t first_ref{};
    uint32_t second_ref{};
    int32_t window_font{};
    /// Index into set_widget_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetWidgetFontCalled : uint8_t {
    set_widget_font_calls_release_font,
    set_widget_font_calls_create_font
};

using SetWidgetFontCall = oa::test::Call<SetWidgetFontCalled, 2>;

inline const auto& set_widget_font_cases =
    reference_file.cases<SetWidgetFontCase, 4>("set_widget_font");
inline const auto& set_widget_font_changes = reference_file.changes<10>("set_widget_font");
inline const auto& set_widget_font_calls =
    reference_file.calls<SetWidgetFontCalled, 2, 6>("set_widget_font");

enum SetWidgetTextBuffer : int8_t { set_widget_text_window, set_widget_text_text };

struct SetWidgetTextCase {
    const char* name{};
    oa::test::Ref window_ref{};
    oa::test::Ref text_ref{};
    int32_t window_help{};
    uint8_t text_chars[8]{};
    /// Index into set_widget_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetWidgetTextCalled : uint8_t {
    set_widget_text_calls_release_text,
    set_widget_text_calls_create_text
};

using SetWidgetTextCall = oa::test::Call<SetWidgetTextCalled, 2>;

inline const auto& set_widget_text_cases =
    reference_file.cases<SetWidgetTextCase, 7>("set_widget_text");
inline const auto& set_widget_text_changes = reference_file.changes<11>("set_widget_text");
inline const auto& set_widget_text_calls =
    reference_file.calls<SetWidgetTextCalled, 2, 7>("set_widget_text");

enum LoadFromStreamBuffer : int8_t {
    load_from_stream_window,
    load_from_stream_stream,
    load_from_stream_frames,
    load_from_stream_texts,
    load_from_stream_sounds,
    load_from_stream_namebuf,
    load_from_stream_child,
    load_from_stream_children
};

struct LoadFromStreamCase {
    const char* name{};
    oa::test::Ref window_ref{};
    oa::test::Ref stream_ref{};
    int32_t window_left{};
    int32_t window_top{};
    int32_t window_width{};
    int32_t window_height{};
    uint8_t window_enabled{};
    uint8_t window_hittable{};
    uint8_t window_active{};
    uint8_t window_close{};
    int32_t window_brush{};
    int32_t window_cursor{};
    int32_t window_font{};
    oa::test::Ref window_name{};
    oa::test::Ref window_parent{};
    int32_t window_state_index{};
    int32_t window_state_count{};
    oa::test::Ref window_frame_begin{};
    oa::test::Ref window_frame_end{};
    oa::test::Ref window_frame_cap{};
    oa::test::Ref window_text_begin{};
    oa::test::Ref window_text_end{};
    oa::test::Ref window_text_cap{};
    oa::test::Ref window_sound_begin{};
    oa::test::Ref window_sound_end{};
    oa::test::Ref window_sound_cap{};
    int32_t window_help{};
    oa::test::Ref window_kids{};
    oa::test::Ref window_kids_end{};
    oa::test::Ref window_kids_cap{};
    int32_t stream_numbers[12]{};
    uint8_t stream_flags[4]{};
    uint8_t stream_letters[2]{};
    oa::test::Ref result{};
    /// Index into load_from_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadFromStreamCalled : uint8_t {
    load_from_stream_calls_read_int,
    load_from_stream_calls_read_byte,
    load_from_stream_calls_read_brush,
    load_from_stream_calls_read_cursor,
    load_from_stream_calls_read_font,
    load_from_stream_calls_allocate,
    load_from_stream_calls_skip_space,
    load_from_stream_calls_read_chars,
    load_from_stream_calls_set_count,
    load_from_stream_calls_read_frame,
    load_from_stream_calls_read_text,
    load_from_stream_calls_read_sound,
    load_from_stream_calls_read_child,
    load_from_stream_calls_focus,
    load_from_stream_calls_detach,
    load_from_stream_calls_grow,
    load_from_stream_calls_drop
};

using LoadFromStreamCall = oa::test::Call<LoadFromStreamCalled, 3>;

inline const auto& load_from_stream_cases =
    reference_file.cases<LoadFromStreamCase, 5>("load_from_stream");
inline const auto& load_from_stream_changes = reference_file.changes<288>("load_from_stream");
inline const auto& load_from_stream_calls =
    reference_file.calls<LoadFromStreamCalled, 3, 147>("load_from_stream");

enum FocusTargetBuffer : int8_t {
    focus_target_window,
    focus_target_parent,
    focus_target_from,
    focus_target_hooks,
    focus_target_target
};

struct FocusTargetCase {
    const char* name{};
    oa::test::Ref window_ref{};
    oa::test::Ref from_ref{};
    uint32_t backwards{};
    oa::test::Ref window_calls{};
    uint8_t window_hittable{};
    oa::test::Ref window_parent{};
    oa::test::Ref parent_calls{};
    uint32_t hooks_focus{};
    oa::test::Ref result{};
    /// Index into focus_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FocusTargetCalled : uint8_t { focus_target_calls_is_shown, focus_target_calls_parent_focus };

using FocusTargetCall = oa::test::Call<FocusTargetCalled, 3>;

inline const auto& focus_target_cases = reference_file.cases<FocusTargetCase, 6>("focus_target");
inline const auto& focus_target_calls =
    reference_file.calls<FocusTargetCalled, 3, 8>("focus_target");

enum KeyDownBuffer : int8_t {
    key_down_window,
    key_down_parent,
    key_down_self_vt,
    key_down_parent_vt,
    key_down_message,
    key_down_target
};

struct KeyDownCase {
    const char* name{};
    oa::test::Ref window_ref{};
    oa::test::Ref message_ref{};
    oa::test::Ref window_calls{};
    oa::test::Ref window_parent{};
    oa::test::Ref parent_calls{};
    uint32_t self_vt_focus{};
    uint32_t parent_vt_focus{};
    uint32_t parent_vt_key{};
    int32_t message_code{};
    uint32_t result{};
    /// Index into key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KeyDownCalled : uint8_t {
    key_down_calls_key_is_down,
    key_down_calls_focus,
    key_down_calls_self_focus,
    key_down_calls_parent_focus,
    key_down_calls_parent_key
};

using KeyDownCall = oa::test::Call<KeyDownCalled, 3>;

inline const auto& key_down_cases = reference_file.cases<KeyDownCase, 11>("key_down");
inline const auto& key_down_calls = reference_file.calls<KeyDownCalled, 3, 14>("key_down");

// Each small buffer starts on its own 256-byte boundary. Keeping their
// spacing lets us apply the recorded byte changes to child references.
constexpr oa_ref32 default_block(int buffer) {
    return static_cast<oa_ref32>(16 + buffer) * 256u;
}

template <class Ref>
oa_ref32 default_ref(Ref ref) {
    const auto offset = static_cast<oa_ref32>(ref.offset);
    return ref.buffer < 0 ? offset : default_block(ref.buffer) + offset;
}

template <class Call>
struct DefaultScript {
    const Call* calls{};
    uint32_t remaining{};
    void* blocks[8]{};

    Call take() {
        OA_CHECK(remaining != 0);
        if (remaining == 0)
            return {};
        --remaining;
        return *calls++;
    }

    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& script = *static_cast<DefaultScript*>(context);
        const auto buffer = (ref - default_block(0)) / 256u;
        OA_CHECK(buffer < 8 && script.blocks[buffer] != nullptr);
        if (buffer >= 8 || script.blocks[buffer] == nullptr)
            return nullptr;
        return static_cast<uint8_t*>(script.blocks[buffer]) + ref % 256u;
    }

    static oa_ref32 reference(void* context, const void* object) {
        if (object == nullptr)
            return 0;
        auto& script = *static_cast<DefaultScript*>(context);
        for (int buffer = 0; buffer < 8; ++buffer) {
            if (script.blocks[buffer] == object)
                return default_block(buffer);
        }
        OA_CHECK(false);
        return 0;
    }

    DesktopRecords records() {
        DesktopRecords result{};
        result.store = {this, bytes, reference};
        result.hooks.context = this;
        return result;
    }
};

void check_default_focus() {
    for (const auto& row : focus_target_cases) {
        using Script = DefaultScript<FocusTargetCall>;
        Script script{focus_target_calls + row.first_call, row.call_count};
        KingdomsWindow window{}, parent{}, from{}, target{};
        script.blocks[focus_target_window] = &window;
        script.blocks[focus_target_parent] = &parent;
        script.blocks[focus_target_from] = &from;
        script.blocks[focus_target_target] = &target;
        window.calls = default_ref(row.window_calls);
        window.parent = default_ref(row.window_parent);
        window.hittable = row.window_hittable;
        parent.calls = default_ref(row.parent_calls);

        // The shared body computes visibility from these bytes itself.
        const auto shown = script.take();
        OA_CHECK(shown.called == focus_target_calls_is_shown);
        OA_CHECK(default_ref(shown.arguments[0]) == default_ref(row.window_ref));
        window.enabled = static_cast<uint8_t>(shown.result.offset);
        parent.enabled = 1;
        auto records = script.records();
        records.hooks.focus_target = [](void* context, oa_ref32 owner, oa_ref32 child, bool back) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == focus_target_calls_parent_focus);
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(child == default_ref(call.arguments[1]));
            OA_CHECK(static_cast<int64_t>(back) == call.arguments[2].offset);
            return default_ref(call.result);
        };
        const auto before = window;
        const auto parent_before = parent;
        auto* start = static_cast<KingdomsWindow*>(script.blocks[row.from_ref.buffer]);
        auto* result = window_focus_target(records, window, start, row.backwards != 0);
        OA_CHECK(Script::reference(&script, result) == default_ref(row.result));
        OA_CHECK(script.remaining == 0);
        OA_CHECK(std::memcmp(&before, &window, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent_before, &parent, sizeof parent) == 0);
    }
}

void check_default_keys() {
    for (const auto& row : key_down_cases) {
        using Script = DefaultScript<KeyDownCall>;
        Script script{key_down_calls + row.first_call, row.call_count};
        KingdomsWindow window{}, parent{}, target{};
        WindowMessage message{};
        KingdomsUiBlock desktop{};
        script.blocks[key_down_window] = &window;
        script.blocks[key_down_parent] = &parent;
        script.blocks[key_down_target] = &target;
        script.blocks[key_down_message] = &message;
        script.blocks[6] = &desktop;
        window.calls = default_ref(row.window_calls);
        window.parent = default_ref(row.window_parent);
        parent.calls = default_ref(row.parent_calls);
        message.key = row.message_code;
        auto records = script.records();
        records.desktop = default_block(6);
        records.hooks.key_is_down = [](void* context, int32_t code) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == key_down_calls_key_is_down);
            OA_CHECK(code == call.arguments[0].offset);
            return static_cast<uint8_t>(call.result.offset) != 0;
        };
        records.hooks.focus_target = [](void* context, oa_ref32 owner, oa_ref32 child, bool back) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(
                call.called ==
                (owner == child ? key_down_calls_self_focus : key_down_calls_parent_focus)
            );
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(child == default_ref(call.arguments[1]));
            // Only the low byte of the direction word describes the key.
            OA_CHECK(
                static_cast<uint8_t>(back) == static_cast<uint8_t>(default_ref(call.arguments[2]))
            );
            return default_ref(call.result);
        };
        records.hooks.handle =
            [](void* context, oa_ref32 owner, int32_t code, const WindowMessage* key) {
                const auto call = static_cast<Script*>(context)->take();
                OA_CHECK(call.called == key_down_calls_parent_key);
                OA_CHECK(owner == default_ref(call.arguments[0]));
                OA_CHECK(code == 6);
                OA_CHECK(Script::reference(context, key) == default_ref(call.arguments[1]));
                return static_cast<uint8_t>(call.result.offset) != 0;
            };
        // Observe the desktop's focus assignment as it notifies the new owner.
        records.hooks.dispatch = [](void* context, oa_ref32 owner, const WindowMessage* note) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == key_down_calls_focus);
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(note != nullptr && note->code == 4);
            return true;
        };

        const auto before = window;
        const auto parent_before = parent;
        const auto key_before = message;
        const auto* key = row.message_ref.buffer < 0
                              ? nullptr
                              : static_cast<WindowMessage*>(script.blocks[row.message_ref.buffer]);
        auto* receiver = static_cast<KingdomsWindow*>(script.blocks[row.window_ref.buffer]);
        const bool handled = window_key_down(records, *receiver, key);
        OA_CHECK(handled == (static_cast<uint8_t>(row.result) != 0));
        OA_CHECK(script.remaining == 0);
        oa_ref32 focus = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = key_down_calls[row.first_call + i];
            if (call.called == key_down_calls_focus)
                focus = default_ref(call.arguments[0]);
        }
        OA_CHECK(static_cast<oa_ref32>(desktop.leading[4]) == focus);
        OA_CHECK(std::memcmp(&before, &window, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent_before, &parent, sizeof parent) == 0);
        OA_CHECK(std::memcmp(&key_before, &message, sizeof message) == 0);
    }
}

void check_default_cases() {
    check_default_focus();
    check_default_keys();
}

enum LastChildHitBuffer : int8_t {
    last_child_hit_windows,
    last_child_hit_slots,
    last_child_hit_methods
};

struct LastChildHitCase {
    const char* name{};
    oa::test::Ref root{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref windows_begin{};
    oa::test::Ref windows_end{};
    oa::test::Ref windows_branch{};
    oa::test::Ref windows_branch_end{};
    oa::test::Ref windows_calls0{};
    oa::test::Ref windows_calls1{};
    oa::test::Ref windows_calls2{};
    oa::test::Ref windows_calls3{};
    oa::test::Ref windows_parent1{};
    oa::test::Ref windows_parent2{};
    oa::test::Ref windows_parent3{};
    uint8_t windows_enabled0{};
    uint8_t windows_enabled1{};
    uint8_t windows_enabled2{};
    uint8_t windows_enabled3{};
    oa::test::Ref slots_children[4]{};
    oa::test::Ref result{};
    /// Index into last_child_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LastChildHitCalled : uint8_t { last_child_hit_calls_contains };

using LastChildHitCall = oa::test::Call<LastChildHitCalled, 3>;

inline const auto& last_child_hit_cases =
    reference_file.cases<LastChildHitCase, 8>("last_child_hit");
inline const auto& last_child_hit_calls =
    reference_file.calls<LastChildHitCalled, 3, 19>("last_child_hit");

enum ChildAtPointBuffer : int8_t {
    child_at_point_windows,
    child_at_point_slots,
    child_at_point_methods
};

struct ChildAtPointCase {
    const char* name{};
    oa::test::Ref root{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref windows_begin{};
    oa::test::Ref windows_end{};
    oa::test::Ref windows_branch{};
    oa::test::Ref windows_branch_end{};
    oa::test::Ref windows_calls0{};
    oa::test::Ref windows_calls1{};
    oa::test::Ref windows_calls2{};
    oa::test::Ref windows_calls3{};
    oa::test::Ref windows_parent1{};
    oa::test::Ref windows_parent2{};
    oa::test::Ref windows_parent3{};
    uint8_t windows_enabled0{};
    uint8_t windows_enabled1{};
    uint8_t windows_enabled2{};
    uint8_t windows_enabled3{};
    oa::test::Ref slots_children[4]{};
    oa::test::Ref result{};
    /// Index into child_at_point_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChildAtPointCalled : uint8_t { child_at_point_calls_contains, child_at_point_calls_child };

inline const auto& child_at_point_cases =
    reference_file.cases<ChildAtPointCase, 7>("child_at_point");
inline const auto& child_at_point_calls =
    reference_file.calls<ChildAtPointCalled, 3, 15>("child_at_point");

enum FindChildByNameBuffer : int8_t {
    find_child_by_name_windows,
    find_child_by_name_slots,
    find_child_by_name_methods,
    find_child_by_name_names
};

struct FindChildByNameCase {
    const char* name{};
    oa::test::Ref root{};
    oa::test::Ref query{};
    oa::test::Ref kind{};
    oa::test::Ref windows_begin{};
    oa::test::Ref windows_end{};
    oa::test::Ref windows_branch{};
    oa::test::Ref windows_branch_end{};
    oa::test::Ref windows_calls0{};
    oa::test::Ref windows_calls1{};
    oa::test::Ref windows_calls2{};
    oa::test::Ref windows_calls3{};
    oa::test::Ref windows_first{};
    oa::test::Ref windows_last{};
    oa::test::Ref windows_inner{};
    oa::test::Ref slots_children[4]{};
    uint8_t names_text[12]{};
    oa::test::Ref result{};
    /// Index into find_child_by_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FindChildByNameCalled : uint8_t { find_child_by_name_calls_kind };

using FindChildByNameCall = oa::test::Call<FindChildByNameCalled, 2>;

inline const auto& find_child_by_name_cases =
    reference_file.cases<FindChildByNameCase, 8>("find_child_by_name");
inline const auto& find_child_by_name_calls =
    reference_file.calls<FindChildByNameCalled, 2, 6>("find_child_by_name");

enum ClampWidgetBuffer : int8_t { clamp_widget_windows, clamp_widget_slots, clamp_widget_desk };

struct ClampWidgetCase {
    const char* name{};
    oa::test::Ref root{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref windows_begin{};
    oa::test::Ref windows_end{};
    oa::test::Ref windows_parent{};
    oa::test::Ref windows_child_parent{};
    int32_t windows_box[4]{};
    int32_t windows_child[4]{};
    int32_t windows_bounds[4]{};
    oa::test::Ref slots_children[4]{};
    int32_t desk_width{};
    int32_t desk_height{};
    oa::test::Ref desktop{};
    /// Index into clamp_widget_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clamp_widget_cases = reference_file.cases<ClampWidgetCase, 6>("clamp_widget");
inline const auto& clamp_widget_changes = reference_file.changes<31>("clamp_widget");

// Each block has its own range of byte references. The first two blocks
// always hold the windows and child references. The move cases put the
// desktop where the searches put their method table.
constexpr oa_ref32 routing_block = 1024;

oa_ref32 routing_ref(const auto& ref) {
    return static_cast<oa_ref32>(ref.buffer + 1) * routing_block +
           static_cast<oa_ref32>(ref.offset);
}

struct RoutingTree {
    KingdomsWindow windows[4]{};
    oa_ref32 slots[4]{};
    KingdomsUiBlock desktop{};
    char names[12]{};

    explicit RoutingTree(const auto& row) {
        windows[0].children_begin = routing_ref(row.windows_begin);
        windows[0].children_end = routing_ref(row.windows_end);
        for (uint32_t i = 0; i < 4; ++i) {
            slots[i] = routing_ref(row.slots_children[i]);
        }
    }

    void branch(const auto& row) {
        windows[1].children_begin = routing_ref(row.windows_branch);
        windows[1].children_end = routing_ref(row.windows_branch_end);
        windows[0].calls = routing_ref(row.windows_calls0);
        windows[1].calls = routing_ref(row.windows_calls1);
        windows[2].calls = routing_ref(row.windows_calls2);
        windows[3].calls = routing_ref(row.windows_calls3);
    }

    void check(const RoutingTree& expected) const {
        OA_CHECK(std::memcmp(windows, expected.windows, sizeof windows) == 0);
        OA_CHECK(std::memcmp(slots, expected.slots, sizeof slots) == 0);
        OA_CHECK(std::memcmp(&desktop, &expected.desktop, sizeof desktop) == 0);
        OA_CHECK(std::memcmp(names, expected.names, sizeof names) == 0);
    }

    KingdomsWindow* window(const auto& ref) {
        const oa_ref32 value = routing_ref(ref);
        if (value == 0) {
            return nullptr;
        }
        for (uint32_t i = 0; i < 4; ++i) {
            if (value == routing_block + i * sizeof(KingdomsWindow)) {
                return &windows[i];
            }
        }
        std::abort();
    }

    char* text(oa_ref32 ref) {
        if (ref == 0) {
            return nullptr;
        }
        const auto offset = ref - 4 * routing_block;
        if (offset >= sizeof names) {
            std::abort();
        }
        return names + offset;
    }

    DesktopRecords records() {
        DesktopRecords result{};
        result.store.context = this;
        result.store.bytes = [](void* context, oa_ref32 value) -> uint8_t* {
            auto& tree = *static_cast<RoutingTree*>(context);
            if (value - routing_block < sizeof tree.windows) {
                return reinterpret_cast<uint8_t*>(&tree.windows) + (value - routing_block);
            }
            if (value - 2 * routing_block < sizeof tree.slots) {
                return reinterpret_cast<uint8_t*>(&tree.slots) + (value - 2 * routing_block);
            }
            if (value == 3 * routing_block) {
                return reinterpret_cast<uint8_t*>(&tree.desktop);
            }
            std::abort();
        };
        result.store.reference_of = [](void* context, const void* window) -> oa_ref32 {
            auto& tree = *static_cast<RoutingTree*>(context);
            for (uint32_t i = 0; i < 4; ++i) {
                if (window == &tree.windows[i]) {
                    return routing_block + i * static_cast<oa_ref32>(sizeof(KingdomsWindow));
                }
            }
            std::abort();
        };
        result.store.name_text = [](void* context, oa_ref32 ref) {
            return static_cast<RoutingTree*>(context)->text(ref);
        };
        return result;
    }
};

template <class Call>
struct RoutingCalls {
    const Call* next{};
    const Call* end{};

    const Call& take(oa_ref32 window) {
        if (next == end) {
            std::abort();
        }
        const auto& call = *next++;
        OA_CHECK(window == routing_ref(call.arguments[0]));
        return call;
    }

    const Call& point(oa_ref32 window, int32_t x, int32_t y) {
        const auto& call = take(window);
        OA_CHECK(call.argument_count == 3);
        OA_CHECK(static_cast<uint32_t>(x) == call.arguments[1].offset);
        OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
        return call;
    }
};

template <class Call>
void check_point_search(const auto& row, const Call* calls) {
    RoutingTree tree(row);
    tree.branch(row);
    tree.windows[0].enabled = row.windows_enabled0;
    tree.windows[1].enabled = row.windows_enabled1;
    tree.windows[2].enabled = row.windows_enabled2;
    tree.windows[3].enabled = row.windows_enabled3;
    tree.windows[1].parent = routing_ref(row.windows_parent1);
    tree.windows[2].parent = routing_ref(row.windows_parent2);
    tree.windows[3].parent = routing_ref(row.windows_parent3);
    const RoutingTree before = tree;
    auto records = tree.records();
    RoutingCalls<Call> script{calls + row.first_call, calls + row.first_call + row.call_count};
    records.hooks.context = &script;
    records.hooks.contains = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
        auto& answers = *static_cast<RoutingCalls<Call>*>(context);
        const auto& call = answers.point(window, x, y);
        if constexpr (std::is_same_v<Call, LastChildHitCall>) {
            OA_CHECK(call.called == last_child_hit_calls_contains);
        } else {
            OA_CHECK(call.called == child_at_point_calls_contains);
        }
        return call.result.offset != 0;
    };
    auto& root = *tree.window(row.root);
    KingdomsWindow* hit = nullptr;
    if constexpr (std::is_same_v<Call, LastChildHitCall>) {
        hit = window_hit(records, root, row.x, row.y);
    } else {
        records.hooks.child_hit = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
            auto& answers = *static_cast<RoutingCalls<Call>*>(context);
            const auto& call = answers.point(window, x, y);
            OA_CHECK(call.called == child_at_point_calls_child);
            return routing_ref(call.result);
        };
        hit = window_child_at(records, root, row.x, row.y);
    }
    OA_CHECK(hit == tree.window(row.result));
    OA_CHECK(script.next == script.end);
    tree.check(before);
}

void check_child_names(const FindChildByNameCase& row) {
    RoutingTree tree(row);
    tree.branch(row);
    std::memcpy(tree.names, row.names_text, sizeof tree.names);
    tree.windows[1].name = routing_ref(row.windows_first);
    tree.windows[2].name = routing_ref(row.windows_last);
    tree.windows[3].name = routing_ref(row.windows_inner);
    const RoutingTree before = tree;
    auto records = tree.records();
    const auto* first = find_child_by_name_calls + row.first_call;

    struct ClassTest {
        RoutingTree& tree;
        RoutingCalls<FindChildByNameCall> answers;
    } script{tree, {first, first + row.call_count}};

    records.hooks.context = &script;
    records.hooks.is_class = [](void* context, oa_ref32 window, const char* kind) {
        auto& test = *static_cast<ClassTest*>(context);
        const auto& call = test.answers.take(window);
        OA_CHECK(call.called == find_child_by_name_calls_kind);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(std::strcmp(kind, test.tree.text(routing_ref(call.arguments[1]))) == 0);
        return call.result.offset != 0;
    };
    const auto* found = window_named(
        records,
        *tree.window(row.root),
        tree.text(routing_ref(row.query)),
        tree.text(routing_ref(row.kind))
    );
    OA_CHECK(found == tree.window(row.result));
    OA_CHECK(script.answers.next == script.answers.end);
    tree.check(before);
}

void check_move_case(const ClampWidgetCase& row) {
    RoutingTree tree(row);
    tree.desktop.leading[2] = row.desk_width;
    tree.desktop.leading[3] = row.desk_height;
    tree.windows[0].parent = routing_ref(row.windows_parent);
    tree.windows[1].parent = routing_ref(row.windows_child_parent);
    auto box = [](KingdomsWindow& window, const int32_t* coords) {
        window.left = coords[0];
        window.top = coords[1];
        window.width = coords[2];
        window.height = coords[3];
    };
    box(tree.windows[0], row.windows_box);
    box(tree.windows[1], row.windows_child);
    box(tree.windows[2], row.windows_bounds);

    RoutingTree expected = tree;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = clamp_widget_changes[row.first_change + i];
        OA_CHECK(change.buffer == clamp_widget_windows);
        reinterpret_cast<uint8_t*>(&expected.windows)[change.offset] = change.value;
    }
    auto records = tree.records();
    records.desktop = routing_ref(row.desktop);
    gui_clamp_widget_in_parent(records, *tree.window(row.root), row.x, row.y);
    tree.check(expected);
}

void check_routing_cases() {
    for (const auto& row : last_child_hit_cases) {
        check_point_search(row, last_child_hit_calls);
    }
    for (const auto& row : child_at_point_cases) {
        check_point_search(row, child_at_point_calls);
    }
    for (const auto& row : find_child_by_name_cases) {
        check_child_names(row);
    }
    for (const auto& row : clamp_widget_cases) {
        check_move_case(row);
    }
}

enum WindowReparentBuffer : int8_t {
    window_reparent_window,
    window_reparent_old,
    window_reparent_next,
    window_reparent_before,
    window_reparent_after,
    window_reparent_other,
    window_reparent_sibling
};

struct WindowReparentCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref parent{};
    int32_t window_font{};
    oa::test::Ref window_parent{};
    int32_t old_font{};
    oa::test::Ref old_begin{};
    oa::test::Ref old_end{};
    oa::test::Ref old_cap{};
    int32_t next_font{};
    oa::test::Ref next_begin{};
    oa::test::Ref next_end{};
    oa::test::Ref next_cap{};
    oa::test::Ref before_kids[3]{};
    oa::test::Ref after_kids[3]{};
    /// Index into window_reparent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_reparent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WindowReparentCalled : uint8_t {
    window_reparent_calls_detach,
    window_reparent_calls_attach,
    window_reparent_calls_add_font
};

using WindowReparentCall = oa::test::Call<WindowReparentCalled, 1>;

inline const auto& window_reparent_cases =
    reference_file.cases<WindowReparentCase, 9>("window_reparent");
inline const auto& window_reparent_changes = reference_file.changes<46>("window_reparent");
inline const auto& window_reparent_calls =
    reference_file.calls<WindowReparentCalled, 1, 6>("window_reparent");

enum WindowColourBuffer : int8_t { window_colour_window };

struct WindowColourCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
    int32_t window_brush{};
    /// Index into window_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WindowColourCalled : uint8_t { window_colour_calls_release, window_colour_calls_create };

using WindowColourCall = oa::test::Call<WindowColourCalled, 4>;

inline const auto& window_colour_cases = reference_file.cases<WindowColourCase, 4>("window_colour");
inline const auto& window_colour_changes = reference_file.changes<12>("window_colour");
inline const auto& window_colour_calls =
    reference_file.calls<WindowColourCalled, 4, 6>("window_colour");

enum WindowCaptionBuffer : int8_t {
    window_caption_window,
    window_caption_slots,
    window_caption_caption
};

struct WindowCaptionCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t state{};
    oa::test::Ref text{};
    int32_t style{};
    int32_t window_count{};
    oa::test::Ref window_begin{};
    int32_t slots_texts[4]{};
    uint8_t caption_chars[6]{};
    /// Index into window_caption_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WindowCaptionCalled : uint8_t { window_caption_calls_release, window_caption_calls_create };

using WindowCaptionCall = oa::test::Call<WindowCaptionCalled, 2>;

inline const auto& window_caption_cases =
    reference_file.cases<WindowCaptionCase, 7>("window_caption");
inline const auto& window_caption_changes = reference_file.changes<15>("window_caption");
inline const auto& window_caption_calls =
    reference_file.calls<WindowCaptionCalled, 2, 5>("window_caption");

/// Byte positions in the case store, spaced a page of 256 bytes apart so a
/// reference copied into a child list has the same bytes as in the case.
constexpr oa_ref32 resource_base = 0x38001000u;
constexpr oa_ref32 resource_stride = 256u;

oa_ref32 resource_value(auto ref) {
    const auto offset = static_cast<oa_ref32>(ref.offset);
    return ref.buffer < 0
               ? offset
               : resource_base + resource_stride * static_cast<oa_ref32>(ref.buffer) + offset;
}

/// Holds the case's input records and saves a copy for the byte comparisons.
struct CaseStore {
    struct Block {
        uint8_t* bytes{};
        size_t size{};
        uint8_t expected[sizeof(KingdomsWindow)]{};
    };

    Block blocks[9]{};
    DesktopRecords records{};

    static CaseStore& get(void* context) { return *static_cast<CaseStore*>(context); }

    CaseStore() {
        records.store.context = this;
        records.store.bytes = [](void* context, oa_ref32 ref) { return get(context).resolve(ref); };
        records.store.reference_of = [](void* context, const void* record) -> oa_ref32 {
            auto& scene = get(context);
            oa_ref32 ref = resource_base;
            for (const auto& block : scene.blocks) {
                if (block.bytes == record) {
                    return ref;
                }
                ref += resource_stride;
            }
            OA_CHECK(false);
            return 0;
        };
        records.hooks.context = this;
    }

    template <class T>
    void bind(size_t index, T& value) {
        auto& block = blocks[index];
        static_assert(sizeof(T) <= sizeof(block.expected));
        block.bytes = reinterpret_cast<uint8_t*>(&value);
        block.size = sizeof(T);
        std::memcpy(block.expected, block.bytes, block.size);
    }

    uint8_t* resolve(oa_ref32 ref) {
        if (ref == 0) {
            return nullptr;
        }
        const auto index = (ref - resource_base) / resource_stride;
        const auto offset = ref % resource_stride;
        if (index >= std::size(blocks) || offset >= blocks[index].size) {
            OA_CHECK(false);
            return nullptr;
        }
        return blocks[index].bytes + offset;
    }

    const char* text(auto ref) {
        return reinterpret_cast<const char*>(resolve(resource_value(ref)));
    }

    oa_ref32 reference(const void* object) {
        return records.store.reference_of(records.store.context, object);
    }
};

template <class Call>
struct ResourceCase : CaseStore {
    const Call* calls{};
    uint32_t cursor;
    uint32_t end;

    static ResourceCase& get(void* context) { return *static_cast<ResourceCase*>(context); }

    ResourceCase(const auto& row, const Call* sequence)
        : calls(sequence), cursor(row.first_call), end(cursor + row.call_count) {
        records.hooks.context = this;
    }

    int32_t call(int kind, std::initializer_list<uint32_t> args) {
        if (cursor >= end) {
            OA_CHECK(cursor < end);
            return -1;
        }
        const auto& event = calls[cursor++];
        OA_CHECK(event.called == kind);
        OA_CHECK(event.argument_count == args.size());
        size_t i = 0;
        for (const auto argument : args) {
            if (i < event.argument_count) {
                OA_CHECK(resource_value(event.arguments[i]) == argument);
            }
            ++i;
        }
        return static_cast<int32_t>(event.result.offset);
    }

    void check(const auto& row, const auto& changes) {
        OA_CHECK(cursor == end);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            auto& block = blocks[static_cast<size_t>(change.buffer)];
            OA_CHECK(change.offset < block.size);
            if (change.offset < block.size) {
                block.expected[change.offset] = change.value;
            }
        }
        for (const auto& block : blocks) {
            if (block.bytes != nullptr) {
                OA_CHECK(std::memcmp(block.bytes, block.expected, block.size) == 0);
            }
        }
    }
};

void check_resource_cases() {
    for (const auto& row : window_reparent_cases) {
        using Scene = ResourceCase<WindowReparentCall>;
        Scene scene(row, window_reparent_calls);
        KingdomsWindow child{}, old{}, next{}, other{}, sibling{};
        child.parent = resource_value(row.window_parent);
        child.font_id = row.window_font;
        old.font_id = row.old_font;
        old.children_begin = resource_value(row.old_begin);
        old.children_end = resource_value(row.old_end);
        old.children_cap = resource_value(row.old_cap);
        next.font_id = row.next_font;
        next.children_begin = resource_value(row.next_begin);
        next.children_end = resource_value(row.next_end);
        next.children_cap = resource_value(row.next_cap);
        oa_ref32 before[4]{}, after[4]{};
        for (size_t i = 0; i < std::size(row.before_kids); ++i) {
            before[i] = resource_value(row.before_kids[i]);
            after[i] = resource_value(row.after_kids[i]);
        }
        scene.bind(window_reparent_window, child);
        scene.bind(window_reparent_old, old);
        scene.bind(window_reparent_next, next);
        scene.bind(window_reparent_before, before);
        scene.bind(window_reparent_after, after);
        scene.bind(window_reparent_other, other);
        scene.bind(window_reparent_sibling, sibling);
        auto& hooks = scene.records.hooks;
        hooks.desktop_remove = [](void* context, oa_ref32 ref) {
            Scene::get(context).call(window_reparent_calls_detach, {ref});
        };
        hooks.desktop_add = [](void* context, oa_ref32 ref) {
            Scene::get(context).call(window_reparent_calls_attach, {ref});
        };
        hooks.add_font = [](void* context, int32_t font) {
            Scene::get(context).call(window_reparent_calls_add_font, {static_cast<uint32_t>(font)});
        };
        auto* parent = reinterpret_cast<KingdomsWindow*>(scene.resolve(resource_value(row.parent)));
        util_set_active_child(scene.records, child, parent);
        scene.check(row, window_reparent_changes);
    }
    for (const auto& row : window_colour_cases) {
        using Scene = ResourceCase<WindowColourCall>;
        Scene scene(row, window_colour_calls);
        KingdomsWindow window{};
        window.brush_id = row.window_brush;
        scene.bind(window_colour_window, window);
        auto& hooks = scene.records.hooks;
        hooks.release_color = [](void* context, int32_t brush) {
            Scene::get(context).call(window_colour_calls_release, {static_cast<uint32_t>(brush)});
        };
        hooks.create_color = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            return Scene::get(context).call(window_colour_calls_create, {r, g, b, a});
        };
        gui_set_brush(scene.records, window, row.red, row.green, row.blue, row.alpha);
        scene.check(row, window_colour_changes);
    }
    for (const auto& row : window_caption_cases) {
        using Scene = ResourceCase<WindowCaptionCall>;
        Scene scene(row, window_caption_calls);
        KingdomsWindow window{};
        window.state_count = row.window_count;
        window.text_begin = resource_value(row.window_begin);
        int32_t slots[4]{};
        char caption[6]{};
        std::memcpy(slots, row.slots_texts, sizeof slots);
        std::memcpy(caption, row.caption_chars, sizeof caption);
        scene.bind(window_caption_window, window);
        scene.bind(window_caption_slots, slots);
        scene.bind(window_caption_caption, caption);
        auto& hooks = scene.records.hooks;
        hooks.release_text = [](void* context, int32_t text) {
            Scene::get(context).call(window_caption_calls_release, {static_cast<uint32_t>(text)});
        };
        hooks.create_text = [](void* context, const char* text, int32_t style) {
            auto& replay = Scene::get(context);
            const auto& store = replay.records.store;
            const auto ref = store.reference_of(store.context, text);
            return replay.call(window_caption_calls_create, {ref, static_cast<uint32_t>(style)});
        };
        const auto* text = reinterpret_cast<const char*>(scene.resolve(resource_value(row.text)));
        gui_set_state_text(scene.records, window, row.state, text, row.style);
        scene.check(row, window_caption_changes);
    }
}

void check_sum() {
    for (const auto& row : sum_flagged_links_cases) {
        KingdomsUnit unit{};
        unit.node_list = resource_value(row.unit_plain);
        unit.flagged_node_list = resource_value(row.unit_flagged);
        UnitLinkReader links{};
        auto input = row;
        links.context = &input;
        links.read = [](void* context,
                        oa_ref32 piece,
                        uint32_t& marks,
                        uint32_t& parameter,
                        int32_t& amount) {
            const auto& c = *static_cast<SumFlaggedLinksCase*>(context);
            switch (piece) {
            case resource_base + resource_stride* sum_flagged_links_a:
                marks = c.a_marks;
                parameter = c.a_parameter;
                amount = c.a_amount;
                return resource_value(c.a_next);
            case resource_base + resource_stride* sum_flagged_links_b:
                marks = c.b_marks;
                parameter = c.b_parameter;
                amount = c.b_amount;
                return resource_value(c.b_next);
            default:
                OA_CHECK(piece == resource_base + resource_stride * sum_flagged_links_c);
                marks = c.c_marks;
                parameter = c.c_parameter;
                amount = c.c_amount;
                return resource_value(c.c_next);
            }
        };
        OA_CHECK(gui_sum_flagged_links(unit, links, row.id) == row.result);
    }
}

struct CursorScript : CursorCalls {
    ResourceCase<SetWidgetCursorCall>* scene{};
};

void check_handles() {
    for (auto row : clear_brush_cases) {
        using Scene = ResourceCase<ClearBrushCall>;
        Scene scene(row, clear_brush_calls);
        KingdomsWindow window{};
        window.brush_id = row.window_brush;
        scene.bind(clear_brush_window, window);
        scene.records.hooks.release_color = [](void* context, int32_t handle) {
            Scene::get(context).call(
                clear_brush_calls_release_brush, {static_cast<uint32_t>(handle)}
            );
        };
        gui_clear_brush(window, scene.records);
        scene.check(row, clear_brush_changes);
    }
    for (auto row : set_widget_cursor_cases) {
        using Scene = ResourceCase<SetWidgetCursorCall>;
        Scene scene(row, set_widget_cursor_calls);
        KingdomsWindow window{};
        window.cursor_id = row.window_cursor;
        scene.bind(set_widget_cursor_window, window);
        scene.bind(set_widget_cursor_first, row.first_chars);
        scene.bind(set_widget_cursor_second, row.second_chars);
        CursorScript cursors{};
        cursors.scene = &scene;
        cursors.load_name = [](CursorCalls* self, const char* name) {
            auto& script = *static_cast<CursorScript*>(self)->scene;
            return script.call(set_widget_cursor_calls_load_name, {script.reference(name)});
        };
        WindowHooks hooks{};
        hooks.context = &scene;
        hooks.load_cursor_pair = [](void* context, const char* first, const char* second) {
            auto& script = Scene::get(context);
            return script.call(
                set_widget_cursor_calls_load_pair,
                {script.reference(first), script.reference(second)}
            );
        };
        gui_set_widget_cursor(
            window, scene.text(row.first_ref), scene.text(row.second_ref), &cursors, hooks
        );
        scene.check(row, set_widget_cursor_changes);
    }
    for (const auto& row : set_widget_font_cases) {
        using Scene = ResourceCase<SetWidgetFontCall>;
        Scene scene(row, set_widget_font_calls);
        KingdomsWindow window{};
        window.font_id = row.window_font;
        scene.bind(set_widget_font_window, window);
        KingdomsFontHandler fonts{};
        scene.records.hooks.release_font = [](void* context, int32_t font) {
            Scene::get(context).call(
                set_widget_font_calls_release_font, {static_cast<uint32_t>(font)}
            );
        };
        DesktopServiceHooks handlers{};
        handlers.context = &scene;
        handlers.load_font =
            [](void* context, KingdomsFontHandler&, oa_ref32 file, uint32_t color) {
                return Scene::get(context).call(set_widget_font_calls_create_font, {file, color});
            };
        gui_set_widget_font(window, row.first_ref, row.second_ref, scene.records, &fonts, handlers);
        scene.check(row, set_widget_font_changes);
    }
    for (auto row : set_widget_text_cases) {
        using Scene = ResourceCase<SetWidgetTextCall>;
        Scene scene(row, set_widget_text_calls);
        KingdomsWindow window{};
        window.help_text = row.window_help;
        scene.bind(set_widget_text_window, window);
        scene.bind(set_widget_text_text, row.text_chars);
        scene.records.hooks.release_text = [](void* context, int32_t id) {
            Scene::get(context).call(
                set_widget_text_calls_release_text, {static_cast<uint32_t>(id)}
            );
        };
        scene.records.hooks.create_text = [](void* context, const char* text, int32_t style) {
            auto& script = Scene::get(context);
            return script.call(
                set_widget_text_calls_create_text,
                {script.reference(text), static_cast<uint32_t>(style)}
            );
        };
        gui_set_widget_text(window, scene.text(row.text_ref), scene.records);
        scene.check(row, set_widget_text_changes);
    }
}

/// The standard stream supplies numeric fields and counted bytes. Script only
/// the resource readers, the builder, name ownership and desktop calls.
struct Layout : ResourceCase<LoadFromStreamCall>, BrushCalls, CursorCalls, FontCalls {
    using ResourceCase<LoadFromStreamCall>::ResourceCase;
    KingdomsWindow window{}, child{};
    KingdomsUiBlock desktop{};
    std::istringstream input;
    oa_ref32 stream{};
    int next_block = load_from_stream_frames;
    char* name{};
    uint32_t state_bytes{};

    ~Layout() { std::free(name); }

    static Layout& layout(void* p) { return *static_cast<Layout*>(p); }

    void skip_stream_calls() {
        while (cursor < end) {
            switch (calls[cursor].called) {
            case load_from_stream_calls_read_int:
            case load_from_stream_calls_read_byte:
            case load_from_stream_calls_skip_space:
            case load_from_stream_calls_read_chars:
            case load_from_stream_calls_set_count:
                ++cursor;
                break;
            default:
                return;
            }
        }
    }

    int32_t read(LoadFromStreamCalled kind, const void* source) {
        OA_CHECK(source == &input);
        skip_stream_calls();
        return call(kind, {stream});
    }

    WindowLoadSource source(const LoadFromStreamCase& row) {
        stream = resource_value(row.stream_ref);
        std::ostringstream bytes;
        size_t number = 0, flag = 0;
        for (auto i = cursor; i < end; ++i) {
            const auto& event = calls[i];
            switch (event.called) {
            case load_from_stream_calls_set_count:
                OA_CHECK(resource_value(event.arguments[0]) == resource_value(row.window_ref));
                state_bytes = static_cast<uint32_t>(event.arguments[1].offset) * 4;
                break;
            case load_from_stream_calls_read_int:
                bytes << ' ' << row.stream_numbers[number++];
                break;
            case load_from_stream_calls_read_byte:
                bytes << ' ' << static_cast<int>(row.stream_flags[flag++]);
                break;
            case load_from_stream_calls_skip_space:
                bytes << static_cast<char>(event.arguments[2].offset);
                break;
            case load_from_stream_calls_read_chars:
                bytes.write(
                    reinterpret_cast<const char*>(row.stream_letters), event.arguments[2].offset
                );
                break;
            default:
                break;
            }
        }
        OA_CHECK(number == std::size(row.stream_numbers));
        OA_CHECK(flag == std::size(row.stream_flags));
        input.str(bytes.str());
        records.store.context = this;
        records.store.bytes = [](void* p, oa_ref32 ref) { return layout(p).resolve(ref); };
        records.store.reference_of = [](void* p, const void* object) {
            const auto& blocks = layout(p).blocks;
            for (size_t i = 0; i < std::size(blocks); ++i) {
                if (blocks[i].bytes == object)
                    return resource_base + static_cast<oa_ref32>(i) * resource_stride;
            }
            OA_CHECK(false);
            return oa_ref32{};
        };
        records.store.adopt_name = [](void* p, char* text, oa_ref32 previous) {
            auto& s = layout(p);
            s.skip_stream_calls();
            OA_CHECK(previous == 0);
            s.name = text;
            OA_CHECK(s.cursor < s.end);
            const auto& event = s.calls[s.cursor++];
            OA_CHECK(event.called == load_from_stream_calls_allocate);
            auto& block = s.blocks[load_from_stream_namebuf];
            block.size = static_cast<size_t>(event.arguments[0].offset);
            block.bytes = reinterpret_cast<uint8_t*>(text);
            std::memset(block.expected, 0xee, block.size);
            return resource_value(event.result);
        };
        records.store.allocate = [](void* p, uint32_t bytes) {
            auto& s = layout(p);
            OA_CHECK(s.next_block <= load_from_stream_sounds);
            // The state rows are rebuilt with no old states to release.
            OA_CHECK(s.window.state_count == 0);
            if (s.state_bytes == 0) {
                // Independent rows grow after the empty state list is installed.
                s.skip_stream_calls();
                if (s.cursor == s.end) {
                    OA_CHECK(s.cursor < s.end);
                    return oa_ref32{};
                }
                const auto block = s.calls[s.cursor].result;
                s.call(load_from_stream_calls_grow, {bytes});
                // Each new row replaces a null block, so there is nothing to free.
                s.call(load_from_stream_calls_drop, {0});
                ++s.next_block;
                return resource_value(block);
            }
            OA_CHECK(bytes == s.state_bytes);
            return resource_base + resource_stride * static_cast<oa_ref32>(s.next_block++);
        };
        records.hooks.context = this;
        records.hooks.desktop_remove = [](void* p, oa_ref32 ref) {
            layout(p).call(load_from_stream_calls_detach, {ref});
        };
        records.hooks.dispatch = [](void* p, oa_ref32 ref, const WindowMessage* message) {
            auto& s = layout(p);
            OA_CHECK(message->code == 4);
            s.skip_stream_calls();
            s.call(load_from_stream_calls_focus, {ref});
            return true;
        };
        BrushCalls::load_stream = [](BrushCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_brush, in);
        };
        CursorCalls::load_stream = [](CursorCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_cursor, in);
        };
        FontCalls::load_stream = [](FontCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_font, in);
        };
        WindowLoadSource result{};
        result.context = this;
        result.brushes = this;
        result.cursors = this;
        result.fonts = this;
        result.stream_ref = stream;
        result.resources.context = this;
        result.resources.read_frame = [](void* p, KingdomsImageHandler&, std::istream& in) {
            return layout(p).read(load_from_stream_calls_read_frame, &in);
        };
        result.resources.read_text = [](void* p, KingdomsTextHandler&, std::istream& in) {
            return layout(p).read(load_from_stream_calls_read_text, &in);
        };
        result.desktop.context = this;
        result.desktop.read_sound = [](void* p, KingdomsSoundHandler&, oa_ref32 ref) {
            auto& s = layout(p);
            s.skip_stream_calls();
            return s.call(load_from_stream_calls_read_sound, {ref});
        };
        result.read_child = [](void* p, std::istream& in) {
            auto& s = layout(p);
            s.skip_stream_calls();
            OA_CHECK(&in == &s.input);
            s.call(load_from_stream_calls_read_child, {s.stream, 0});
            return &s.child;
        };
        return result;
    }
};

void check_load() {
    for (const auto& row : load_from_stream_cases) {
        Layout scene(row, load_from_stream_calls);
        auto& window = scene.window;
        window.left = row.window_left;
        window.top = row.window_top;
        window.width = row.window_width;
        window.height = row.window_height;
        window.enabled = row.window_enabled;
        window.hittable = row.window_hittable;
        window.active = row.window_active;
        window.close = row.window_close;
        window.brush_id = row.window_brush;
        window.cursor_id = row.window_cursor;
        window.font_id = row.window_font;
        window.name = resource_value(row.window_name);
        window.parent = resource_value(row.window_parent);
        window.children_begin = resource_value(row.window_kids);
        window.children_end = resource_value(row.window_kids_end);
        window.children_cap = resource_value(row.window_kids_cap);
        window.state_index = row.window_state_index;
        window.state_count = row.window_state_count;
        window.frame_begin = resource_value(row.window_frame_begin);
        window.frame_end = resource_value(row.window_frame_end);
        window.frame_cap = resource_value(row.window_frame_cap);
        window.text_begin = resource_value(row.window_text_begin);
        window.text_end = resource_value(row.window_text_end);
        window.text_cap = resource_value(row.window_text_cap);
        window.sound_begin = resource_value(row.window_sound_begin);
        window.sound_end = resource_value(row.window_sound_end);
        window.sound_cap = resource_value(row.window_sound_cap);
        window.help_text = row.window_help;
        uint8_t rows[3][12];
        std::memset(rows, 0xa5, sizeof rows);
        oa_ref32 children[3]{};
        scene.bind(load_from_stream_window, window);
        scene.bind(load_from_stream_child, scene.child);
        scene.bind(load_from_stream_children, children);
        scene.bind(load_from_stream_frames, rows[0]);
        scene.bind(load_from_stream_texts, rows[1]);
        scene.bind(load_from_stream_sounds, rows[2]);
        scene.bind(8, scene.desktop);
        scene.records.desktop = scene.reference(&scene.desktop);
        auto source = scene.source(row);
        KingdomsImageHandler pictures{};
        KingdomsTextHandler texts{};
        KingdomsSoundHandler sounds{};
        source.pictures = &pictures;
        source.texts = &texts;
        source.sounds = &sounds;
        auto& result = window_load_from_stream(window, scene.input, source, scene.records);
        OA_CHECK(scene.reference(&result) == resource_value(row.result));
        OA_CHECK(!scene.input.fail());
        OA_CHECK(scene.input.peek() == std::char_traits<char>::eof());
        scene.skip_stream_calls();
        // The recorded focus call stops at the desktop boundary. The shared
        // desktop also stores the new focus and dispatches focus gained.
        KingdomsUiBlock expected_desktop{};
        for (auto i = row.first_call; i < row.first_call + row.call_count; ++i) {
            const auto& call = load_from_stream_calls[i];
            if (call.called == load_from_stream_calls_focus) {
                expected_desktop.leading[4] =
                    static_cast<int32_t>(resource_value(call.arguments[0]));
            }
        }
        std::memcpy(scene.blocks[8].expected, &expected_desktop, sizeof expected_desktop);
        scene.check(row, load_from_stream_changes);
    }
}

void check_load_edges() {
    oa::test::expect_not_implemented("negative window name length", [] {
        KingdomsWindow blank{};
        std::istringstream bad("1 0 0 0 0 0 0 0 0 -1");
        (void)window_load_from_stream(blank, bad, {}, {});
    });
    oa::test::expect_not_implemented("child window", [] {
        KingdomsWindow blank{};
        std::istringstream bad("1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1");
        WindowLoadSource source{};
        source.read_child = [](void*, std::istream&) -> KingdomsWindow* { return nullptr; };
        (void)window_load_from_stream(blank, bad, source, {});
    });
}

} // namespace

int main() {
    check_sum();
    check_handles();
    check_resource_cases();
    check_default_cases();
    check_routing_cases();
    check_load();
    check_load_edges();
    return oa::test::check_exit_status();
}
