// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks animated widget state, drawing order, chat layout and dialog layering.
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <sstream>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/anim_controls_test.txt"
};

enum ButtonDrawBuffer : int8_t {
    button_draw_widget,
    button_draw_rows,
    button_draw_pics,
    button_draw_delays,
    button_draw_texts
};

struct ButtonDrawCase {
    oa::test::Ref self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    oa::test::Ref widget_start{};
    oa::test::Ref widget_end{};
    oa::test::Ref widget_delays{};
    oa::test::Ref widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_limit{};
    oa::test::Ref rows_next{};
    oa::test::Ref rows_stop{};
    oa::test::Ref rows_cap{};
    oa::test::Ref rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    int32_t texts_ids[2]{};
    uint8_t result{};
    /// Index into button_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ButtonDrawCalled : uint8_t {
    button_draw_calls_shown,
    button_draw_calls_brush,
    button_draw_calls_image,
    button_draw_calls_text,
    button_draw_calls_focus,
    button_draw_calls_children,
    button_draw_calls_plain
};

inline const auto& button_draw_cases = reference_file.cases<ButtonDrawCase, 9>("button_draw");
inline const auto& button_draw_changes = reference_file.changes<15>("button_draw");
inline const auto& button_draw_calls = reference_file.calls<ButtonDrawCalled, 6, 30>("button_draw");

enum CaptionsBuffer : int8_t { captions_widget, captions_label };

struct CaptionsCase {
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t style{};
    /// Index into captions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CaptionsCalled : uint8_t { captions_calls_caption };

inline const auto& captions_cases = reference_file.cases<CaptionsCase, 1>("captions");
inline const auto& captions_calls = reference_file.calls<CaptionsCalled, 4, 7>("captions");

enum ChatBuffer : int8_t {
    chat_widget,
    chat_table,
    chat_stream,
    chat_player,
    chat_message,
    chat_listbox,
    chat_row,
    chat_who,
    chat_what,
    chat_stream_table
};

struct ChatCase {
    oa::test::Ref self{};
    oa::test::Ref author{};
    oa::test::Ref content{};
    int32_t span{};
    oa::test::Ref widget_table{};
    uint8_t widget_status{};
    oa::test::Ref widget_stream{};
    oa::test::Ref stream_table{};
    oa::test::Ref player_table{};
    int32_t player_width{};
    oa::test::Ref message_table{};
    int32_t message_x{};
    int32_t message_width{};
    int32_t listbox_count{};
    /// Index into chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChatCalled : uint8_t {
    chat_calls_seek,
    chat_calls_factory,
    chat_calls_find,
    chat_calls_caption,
    chat_calls_set_width,
    chat_calls_insert,
    chat_calls_select
};

inline const auto& chat_cases = reference_file.cases<ChatCase, 6>("chat");
inline const auto& chat_changes = reference_file.changes<5>("chat");
inline const auto& chat_calls = reference_file.calls<ChatCalled, 5, 39>("chat");

enum ClassNameBuffer : int8_t { class_name_widget, class_name_label };

struct ClassNameCase {
    oa::test::Ref self{};
    oa::test::Ref label_ptr{};
    uint8_t result{};
};

inline const auto& class_name_cases = reference_file.cases<ClassNameCase, 4>("class_name");

enum CopyButtonBuffer : int8_t {
    copy_button_widget,
    copy_button_fill,
    copy_button_source,
    copy_button_handles,
    copy_button_file,
    copy_button_sequence,
    copy_button_title,
    copy_button_parent,
    copy_button_lock,
    copy_button_resources
};

struct CopyButtonCase {
    oa::test::Ref self{};
    oa::test::Ref original{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    uint8_t widget_pressed{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t source_w{};
    int32_t source_h{};
    uint8_t source_accept{};
    uint8_t source_active{};
    oa::test::Ref source_label{};
    oa::test::Ref source_parent{};
    int32_t source_count{};
    oa::test::Ref source_frames{};
    oa::test::Ref source_texts{};
    oa::test::Ref source_sounds{};
    int32_t handles_ids[5]{};
    oa::test::Ref result{};
    /// Index into copy_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyButtonCalled : uint8_t {
    copy_button_calls_base,
    copy_button_calls_resize,
    copy_button_calls_allocate,
    copy_button_calls_pictures,
    copy_button_calls_delays,
    copy_button_calls_free,
    copy_button_calls_set_state,
    copy_button_calls_parent,
    copy_button_calls_lock,
    copy_button_calls_acquire,
    copy_button_calls_info,
    copy_button_calls_set_frames,
    copy_button_calls_label,
    copy_button_calls_caption,
    copy_button_calls_unlock,
    copy_button_calls_init,
    copy_button_calls_stream,
    copy_button_calls_write,
    copy_button_calls_read,
    copy_button_calls_load,
    copy_button_calls_sound,
    copy_button_calls_retain,
    copy_button_calls_close,
    copy_button_calls_finish
};

inline const auto& copy_button_cases = reference_file.cases<CopyButtonCase, 1>("copy_button");
inline const auto& copy_button_changes = reference_file.changes<20>("copy_button");
inline const auto& copy_button_calls = reference_file.calls<CopyButtonCalled, 6, 38>("copy_button");

enum CopyStaticBuffer : int8_t {
    copy_static_widget,
    copy_static_fill,
    copy_static_source,
    copy_static_handles,
    copy_static_file,
    copy_static_sequence,
    copy_static_title,
    copy_static_parent,
    copy_static_lock,
    copy_static_resources
};

struct CopyStaticCase {
    oa::test::Ref self{};
    oa::test::Ref original{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t source_w{};
    int32_t source_h{};
    uint8_t source_accept{};
    uint8_t source_active{};
    oa::test::Ref source_label{};
    oa::test::Ref source_parent{};
    int32_t source_count{};
    oa::test::Ref source_frames{};
    oa::test::Ref source_texts{};
    oa::test::Ref source_sounds{};
    int32_t handles_ids[5]{};
    oa::test::Ref result{};
    /// Index into copy_static_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_static_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyStaticCalled : uint8_t {
    copy_static_calls_base,
    copy_static_calls_resize,
    copy_static_calls_allocate,
    copy_static_calls_pictures,
    copy_static_calls_delays,
    copy_static_calls_free,
    copy_static_calls_set_state,
    copy_static_calls_parent,
    copy_static_calls_lock,
    copy_static_calls_acquire,
    copy_static_calls_info,
    copy_static_calls_set_frames,
    copy_static_calls_label,
    copy_static_calls_caption,
    copy_static_calls_unlock,
    copy_static_calls_set_width,
    copy_static_calls_set_height,
    copy_static_calls_shown,
    copy_static_calls_focus,
    copy_static_calls_name
};

inline const auto& copy_static_cases = reference_file.cases<CopyStaticCase, 2>("copy_static");
inline const auto& copy_static_changes = reference_file.changes<44>("copy_static");
inline const auto& copy_static_calls = reference_file.calls<CopyStaticCalled, 6, 54>("copy_static");

enum DestroyBuffer : int8_t { destroy_widget, destroy_rows, destroy_pics, destroy_delays };

struct DestroyCase {
    oa::test::Ref self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    oa::test::Ref widget_start{};
    oa::test::Ref widget_end{};
    oa::test::Ref widget_delays{};
    oa::test::Ref widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_limit{};
    oa::test::Ref rows_next{};
    oa::test::Ref rows_stop{};
    oa::test::Ref rows_cap{};
    oa::test::Ref rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyCalled : uint8_t {
    destroy_calls_release,
    destroy_calls_free,
    destroy_calls_destroy_base
};

inline const auto& destroy_cases = reference_file.cases<DestroyCase, 2>("destroy");
inline const auto& destroy_changes = reference_file.changes<30>("destroy");
inline const auto& destroy_calls = reference_file.calls<DestroyCalled, 1, 12>("destroy");

enum IntervalBuffer : int8_t { interval_widget };

struct IntervalCase {
    oa::test::Ref self{};
    int32_t requested{};
    int32_t widget_period{};
    int32_t result{};
    /// Index into interval_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& interval_cases = reference_file.cases<IntervalCase, 4>("interval");
inline const auto& interval_changes = reference_file.changes<6>("interval");

enum MakeButtonBuffer : int8_t { make_button_widget, make_button_fill };

struct MakeButtonCase {
    oa::test::Ref self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    uint8_t widget_pressed{};
    oa::test::Ref result{};
    /// Index into make_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeButtonCalled : uint8_t {
    make_button_calls_base,
    make_button_calls_resize,
    make_button_calls_allocate,
    make_button_calls_pictures,
    make_button_calls_delays,
    make_button_calls_free
};

inline const auto& make_button_cases = reference_file.cases<MakeButtonCase, 1>("make_button");
inline const auto& make_button_changes = reference_file.changes<17>("make_button");
inline const auto& make_button_calls = reference_file.calls<MakeButtonCalled, 4, 6>("make_button");

enum MakeStaticBuffer : int8_t { make_static_widget, make_static_fill };

struct MakeStaticCase {
    oa::test::Ref self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    oa::test::Ref result{};
    /// Index into make_static_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_static_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeStaticCalled : uint8_t {
    make_static_calls_base,
    make_static_calls_resize,
    make_static_calls_allocate,
    make_static_calls_pictures,
    make_static_calls_delays,
    make_static_calls_free
};

inline const auto& make_static_cases = reference_file.cases<MakeStaticCase, 1>("make_static");
inline const auto& make_static_changes = reference_file.changes<16>("make_static");
inline const auto& make_static_calls = reference_file.calls<MakeStaticCalled, 4, 6>("make_static");

enum NamesBuffer : int8_t { names_widget, names_file, names_sequence };

struct NamesCase {
    oa::test::Ref self{};
    oa::test::Ref filename{};
    oa::test::Ref seq{};
    int32_t index{};
    int32_t options{};
    int32_t widget_count{};
    uint8_t result{};
    /// Index into names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NamesCalled : uint8_t { names_calls_replace };

inline const auto& names_cases = reference_file.cases<NamesCase, 4>("names");
inline const auto& names_calls = reference_file.calls<NamesCalled, 6, 14>("names");

enum ReplaceBuffer : int8_t {
    replace_widget,
    replace_rows,
    replace_pics,
    replace_delays,
    replace_file,
    replace_sequence
};

struct ReplaceCase {
    oa::test::Ref self{};
    int32_t slot{};
    oa::test::Ref filename{};
    oa::test::Ref seq{};
    int32_t options{};
    int32_t flags{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    oa::test::Ref widget_start{};
    oa::test::Ref widget_end{};
    oa::test::Ref widget_delays{};
    oa::test::Ref widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_limit{};
    oa::test::Ref rows_next{};
    oa::test::Ref rows_stop{};
    oa::test::Ref rows_cap{};
    oa::test::Ref rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    /// Index into replace_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReplaceCalled : uint8_t { replace_calls_release, replace_calls_count, replace_calls_frame };

inline const auto& replace_cases = reference_file.cases<ReplaceCase, 8>("replace");
inline const auto& replace_changes = reference_file.changes<25>("replace");
inline const auto& replace_calls = reference_file.calls<ReplaceCalled, 4, 12>("replace");

enum StaticDrawBuffer : int8_t {
    static_draw_widget,
    static_draw_rows,
    static_draw_pics,
    static_draw_delays,
    static_draw_texts
};

struct StaticDrawCase {
    oa::test::Ref self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    oa::test::Ref widget_start{};
    oa::test::Ref widget_end{};
    oa::test::Ref widget_delays{};
    oa::test::Ref widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_limit{};
    oa::test::Ref rows_next{};
    oa::test::Ref rows_stop{};
    oa::test::Ref rows_cap{};
    oa::test::Ref rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    int32_t texts_ids[2]{};
    uint8_t result{};
    /// Index into static_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into static_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StaticDrawCalled : uint8_t {
    static_draw_calls_shown,
    static_draw_calls_brush,
    static_draw_calls_image,
    static_draw_calls_text,
    static_draw_calls_focus,
    static_draw_calls_children,
    static_draw_calls_plain
};

inline const auto& static_draw_cases = reference_file.cases<StaticDrawCase, 9>("static_draw");
inline const auto& static_draw_changes = reference_file.changes<15>("static_draw");
inline const auto& static_draw_calls = reference_file.calls<StaticDrawCalled, 6, 36>("static_draw");

/// Applies all recorded edits to a copy so unchanged fields are checked too.
template <class T, class Case, class Change>
T edited(T before, const Case& c, const Change* changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes + c.first_change, c.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    return before;
}

template <class T>
void same(const T& a, const T& b) {
    OA_CHECK(std::memcmp(&a, &b, sizeof(T)) == 0);
}

struct Argument {
    int buffer{};
    uint32_t value{};

    Argument(int32_t number) : buffer(-1), value(static_cast<uint32_t>(number)) {}

    Argument(int id, int64_t offset) : buffer(id), value(static_cast<uint32_t>(offset)) {}

    bool operator==(const Argument&) const = default;
};

struct Call {
    std::string_view name;
    std::vector<Argument> args;
    Argument result{0};
};

/// Replays the service results in order and checks the arguments at each step.
struct Trace {
    std::vector<Call> calls;
    size_t cursor{};
    std::span<const int32_t> ids{};
    const KingdomsWindow* target{};
    KingdomsUi ui{};
    KingdomsWindow source{};
    KingdomsWindow row{};
    KingdomsWindow player{};
    KingdomsWindow message{};
    KingdomsListBox list{};
    std::vector<std::string> sequences;
    int32_t state_slots{};
    int32_t flag_slots{};

    oa::ui::toolkit::Desktop desktop{};
    oa::ui::toolkit::ImageService images{};
    oa::ui::toolkit::ColorService colors{};
    oa::ui::toolkit::DrawService draw{};
    oa::ui::toolkit::TextService texts{};
    oa::ui::toolkit::Services previous{};

    Trace() {
        oa::ui::toolkit::Services current{};
        current.desktop = &desktop;
        current.images = &images;
        current.colors = &colors;
        current.draw = &draw;
        current.texts = &texts;
        images.self = colors.self = draw.self = texts.self = this;
        previous = oa::ui::toolkit::services_install(current);
    }

    ~Trace() { oa::ui::toolkit::services_install(previous); }

    template <class Case, class Entry>
    void read(const Case& c, const Entry* entries, std::initializer_list<std::string_view> names) {
        for (const auto& e : std::span(entries + c.first_call, c.call_count)) {
            const auto name = names.begin()[e.called];
            if constexpr (std::extent_v<decltype(e.arguments)> >= 3) {
                if (name == "pictures") {
                    state_slots = static_cast<int32_t>(e.arguments[2].offset);
                    continue;
                } else if (name == "delays") {
                    flag_slots = static_cast<int32_t>(e.arguments[2].offset);
                    continue;
                }
            }
            // The two dimension queries read the installed desktop directly.
            if (name == "width") {
                desktop.width = static_cast<int32_t>(e.result.offset);
                continue;
            }
            if (name == "height") {
                desktop.height = static_cast<int32_t>(e.result.offset);
                continue;
            }
            if (!name.empty()) {
                Call call{name, {}, Argument(e.result.buffer, e.result.offset)};
                for (const auto& arg : std::span(e.arguments, e.argument_count)) {
                    call.args.emplace_back(arg.buffer, arg.offset);
                }
                calls.push_back(call);
            }
        }
    }

    Argument next(std::string_view name, std::initializer_list<Argument> args = {}) {
        OA_CHECK(cursor < calls.size());
        if (cursor >= calls.size())
            return 0;
        const auto& e = calls[cursor++];
        OA_CHECK(e.name == name);
        OA_CHECK(std::ranges::equal(args, e.args));
        return e.result;
    }

    Argument object(const KingdomsWindow& w) const {
        if (&w == target)
            return {0, 0};
        if (&w == &source)
            return {copy_static_source, 0};
        if (&w == &row)
            return {chat_row, 0};
        if (&w == &player)
            return {chat_player, 0};
        if (&w == &message)
            return {chat_message, 0};
        OA_CHECK(&w == &list.window);
        return {chat_listbox, 0};
    }
};

Trace& trace(void* context) {
    return *static_cast<Trace*>(context);
}

AnimHooks window_hooks(Trace& t) {
    AnimHooks h{};
    h.context = &t;
    h.shown = [](void* p, const KingdomsWindow& w) {
        return trace(p).next("shown", {trace(p).object(w)}).value != 0;
    };
    t.colors.fill = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
        trace(p).next("brush", {x, y, w, height, id});
    };
    t.images.draw = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
        trace(p).next("image", {x, y, w, height, id});
    };
    t.texts.draw =
        [](void* p, int32_t font, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
            trace(p).next("text", {font, x, y, w, height, id});
        };
    t.draw.focus_frame = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height) {
        trace(p).next("focus", {x, y, w, height});
    };
    h.children = [](void* p, KingdomsWindow& w) {
        trace(p).next("children", {trace(p).object(w)});
    };
    h.plain_draw = [](void* p, KingdomsWindow& w) {
        return trace(p).next("plain", {trace(p).object(w)}).value != 0;
    };
    h.set_width = [](void* p, KingdomsWindow& w, int32_t width) {
        trace(p).next("set_width", {trace(p).object(w), width});
        w.width = width;
    };
    h.set_height = [](void* p, KingdomsWindow& w, int32_t height) {
        trace(p).next("set_height", {trace(p).object(w), height});
        w.height = height;
    };
    h.handles = [](void* p, oa_ref32 base) { return trace(p).ids.subspan(base - 1); };
    t.images.release = [](void* p, int32_t id) { trace(p).next("release", {id}); };
    return h;
}

enum LabelTickBuffer : int8_t { label_tick_widget };

struct LabelTickCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    /// Index into label_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into label_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LabelTickCalled : uint8_t { label_tick_calls_advance };

inline const auto& label_tick_cases = reference_file.cases<LabelTickCase, 8>("label_tick");
inline const auto& label_tick_changes = reference_file.changes<9>("label_tick");
inline const auto& label_tick_calls = reference_file.calls<LabelTickCalled, 1, 5>("label_tick");

enum LabelAdvanceBuffer : int8_t {
    label_advance_widget,
    label_advance_owner,
    label_advance_table,
    label_advance_rows,
    label_advance_bits,
    label_advance_frames
};

struct LabelAdvanceCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref widget_parent{};
    int32_t widget_state{};
    int32_t widget_period{};
    int32_t widget_frame{};
    oa::test::Ref widget_lists{};
    oa::test::Ref widget_flags{};
    oa::test::Ref owner_methods{};
    oa::test::Ref table_handler{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_end{};
    oa::test::Ref rows_other{};
    oa::test::Ref rows_limit{};
    uint32_t bits_play{};
    int32_t frames_a{};
    int32_t frames_b{};
    int32_t frames_c{};
    int32_t frames_d{};
    int32_t frames_e{};
    int32_t frames_f{};
    /// Index into label_advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into label_advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LabelAdvanceCalled : uint8_t {
    label_advance_calls_notice,
    label_advance_calls_owner,
    label_advance_calls_lock,
    label_advance_calls_delay,
    label_advance_calls_unlock
};

inline const auto& label_advance_cases = reference_file.cases<LabelAdvanceCase, 9>("label_advance");
inline const auto& label_advance_changes = reference_file.changes<22>("label_advance");
inline const auto& label_advance_calls =
    reference_file.calls<LabelAdvanceCalled, 2, 49>("label_advance");

struct LabelClock {
    KingdomsUi ui{};
    bool locked{};
    bool switch_state{};
    int notifications{};
    int reads{};
    int32_t image{};
    uint32_t delay{};

    AnimHooks hooks() {
        AnimHooks h{};
        h.context = this;
        h.acquire = [](void* p) -> const KingdomsUi& {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(!playback.locked);
            playback.locked = true;
            return playback.ui;
        };
        h.unlock = [](void* p) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(playback.locked);
            playback.locked = false;
        };
        h.frame_delay = [](void* p, oa_ref32 images, int32_t id) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(playback.locked && images == playback.ui.image_handler);
            ++playback.reads;
            playback.image = id;
            return playback.delay;
        };
        h.notify_parent = [](void* p, KingdomsWindow& label, int32_t code) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(!playback.locked && playback.reads == 0);
            OA_CHECK(label.parent && code == 200);
            ++playback.notifications;
            if (playback.switch_state) {
                label.state_index = 1;
            }
        };
        return h;
    }
};

void check_playback() {
    std::array<AnimRange, 2> rows{};
    std::array<uint32_t, 2> flags{};
    std::array<int32_t, 6> ids{};
    AnimBuffer<int32_t> pictures[] = {{64, std::span(ids).first(3)}, {76, std::span(ids).last(3)}};
    for (size_t i = 0; i < rows.size(); ++i) {
        rows[i].begin = pictures[i].base;
        rows[i].end = rows[i].begin + 12;
    }
    AnimStore store{{8, rows}, {48, flags}, pictures};
    for (const auto& c : label_tick_cases) {
        AnimStatic label{};
        LabelClock playback{};
        label.animation.interval = c.widget_period;
        label.animation.elapsed = c.widget_elapsed;
        const auto expected = edited(label, c, label_tick_changes, label_tick_widget);
        label.pulse(store, playback.hooks());
        OA_CHECK(label.animation.elapsed == expected.animation.elapsed);
        int advances = 0;
        for (const auto& call : std::span(label_tick_calls + c.first_call, c.call_count)) {
            if (call.called == label_tick_calls_advance &&
                call.arguments[0].buffer == c.self.buffer &&
                call.arguments[0].offset == c.self.offset) {
                ++advances;
            }
        }
        OA_CHECK(playback.reads == advances);
        OA_CHECK(label.animation.frame == advances);
        OA_CHECK(!playback.locked);
    }
    for (const auto& c : label_advance_cases) {
        AnimStatic label{};
        auto& a = label.animation;
        a.window.state_index = c.widget_state;
        a.window.parent = c.widget_parent.buffer == label_advance_owner ? 1 : 0;
        a.interval = c.widget_period;
        a.frame = c.widget_frame;
        flags = {c.bits_play, 0};
        ids = {c.frames_a, c.frames_b, c.frames_c, c.frames_d, c.frames_e, c.frames_f};
        const auto expected = edited(label, c, label_advance_changes, label_advance_widget);
        const auto expected_flags = edited(flags, c, label_advance_changes, label_advance_bits);
        LabelClock playback{};
        playback.ui.image_handler = 42;
        playback.switch_state = std::string_view(c.name) == "switch";
        int notices = 0;
        int32_t image = 0;
        for (const auto& call : std::span(label_advance_calls + c.first_call, c.call_count)) {
            if (call.called == label_advance_calls_notice) {
                ++notices;
            } else if (call.called == label_advance_calls_delay) {
                image = static_cast<int32_t>(call.arguments[1].offset);
                playback.delay = static_cast<uint32_t>(call.result.offset);
            }
        }
        label.gui_advance_button_notify(store, playback.hooks());
        OA_CHECK(playback.notifications == notices);
        OA_CHECK(playback.reads == 1 && playback.image == image && !playback.locked);
        same(label, expected);
        same(flags, expected_flags);
    }
}

void check_simple() {
    for (const auto& c : interval_cases) {
        AnimStatic label{};
        label.animation.interval = c.widget_period;
        auto expected = edited(label, c, interval_changes, interval_widget);
        OA_CHECK(label.set_interval(c.requested) == c.result);
        same(label, expected);
    }
    const char* labels[] = {"AnimStatic", "animStatic", "AnimStatic1", nullptr};
    size_t index = 0;
    for (const auto& c : class_name_cases) {
        OA_CHECK(static_cast<int>(AnimStatic::class_name_is(labels[index++])) == c.result);
    }
    for (const auto& c : captions_cases) {
        AnimButton button{};
        Trace t{};
        t.target = &button.animation.window;
        t.read(c, captions_calls, {"caption"});
        auto h = window_hooks(t);
        h.state_text =
            [](void* p, KingdomsWindow& w, int32_t state, const char* text, int32_t style) {
                OA_CHECK(std::string_view(text) == "Ready");
                trace(p).next("caption", {trace(p).object(w), state, {captions_label, 0}, style});
            };
        gui_init_control_slots(button, "Ready", c.style, h);
        OA_CHECK(t.cursor == t.calls.size());
    }
    index = 0;
}

/// Uses distinct ranges for the two states so a wrong row or frame is visible.
struct Playback {
    std::array<AnimRange, 2> rows{};
    std::array<int32_t, 5> pictures{};
    std::array<uint32_t, 2> flags{};
    AnimBuffer<int32_t> buffers[2]{};

    template <class Case>
    AnimStore setup(Animation& a, const Case& c) {
        auto& w = a.window;
        w.left = c.widget_x;
        w.top = c.widget_y;
        w.width = c.widget_w;
        w.height = c.widget_h;
        w.brush_id = c.widget_brush;
        w.font_id = c.widget_font;
        w.text_begin = 1;
        w.active = c.widget_focus;
        w.state_index = c.widget_state;
        w.state_count = c.widget_count;
        a.frame = c.widget_frame;
        a.last_state = c.widget_last;
        if (c.widget_start.buffer >= 0) {
            a.sequences.begin = 256;
            a.sequences.end = 256 + static_cast<uint32_t>(c.widget_end.offset);
            a.flags.begin = 512;
            rows[0].begin = 768;
            rows[0].end = 768 + static_cast<uint32_t>(c.rows_limit.offset);
            rows[0].capacity = 768 + static_cast<uint32_t>(c.rows_cap.offset);
            rows[1].begin = 768 + static_cast<uint32_t>(c.rows_next.offset);
            rows[1].end = 768 + static_cast<uint32_t>(c.rows_stop.offset);
            rows[1].capacity = 768 + static_cast<uint32_t>(c.rows_second_cap.offset);
        }
        std::ranges::copy(c.pics_ids, pictures.begin());
        std::ranges::copy(c.delays_bits, flags.begin());
        buffers[0] = {rows[0].begin, std::span(pictures).first(2)};
        buffers[1] = {rows[1].begin, std::span(pictures).subspan(2)};
        return {{256, rows}, {512, flags}, buffers};
    }
};

template <class Widget, class Case, class Entry, class Change>
void check_draw(const Case& c, const Entry* calls, const Change* changes) {
    Trace t{};
    Widget widget{};
    Playback data{};
    auto store = data.setup(widget.animation, c);
    t.ids = c.texts_ids;
    t.target = &widget.animation.window;
    t.read(c, calls, {"shown", "brush", "image", "text", "focus", "children", "plain"});
    const auto expected = edited(widget, c, changes, c.self.buffer);
    const auto expected_flags = edited(data.flags, c, changes, c.widget_delays.buffer);
    OA_CHECK(static_cast<int>(widget.draw(store, window_hooks(t))) == c.result);
    same(widget, expected);
    same(data.flags, expected_flags);
    OA_CHECK(t.cursor == t.calls.size());
}

void check_sequences() {
    for (const auto& c : replace_cases) {
        Trace t{};
        AnimStatic label{};
        Playback data{};
        auto store = data.setup(label.animation, c);
        const auto expected = edited(data.rows, c, replace_changes, replace_rows);
        const auto flags = edited(data.flags, c, replace_changes, replace_delays);
        const auto pictures = edited(data.pictures, c, replace_changes, replace_pics);
        t.read(c, replace_calls, {"release", "count", "frame"});
        window_hooks(t);
        t.images.frame_count = [](void* p, const char* file, const char* seq, int32_t flags) {
            OA_CHECK(std::string_view(file) == "a.gaf" && std::string_view(seq) == "idle");
            return static_cast<int32_t>(
                trace(p).next("count", {{replace_file, 0}, {replace_sequence, 0}, flags}).value
            );
        };
        t.images.load = [](void* p, const char* file, const char* seq, int32_t i, int32_t options) {
            OA_CHECK(std::string_view(file) == "a.gaf" && std::string_view(seq) == "idle");
            return static_cast<int32_t>(
                trace(p).next("frame", {{replace_file, 0}, {replace_sequence, 0}, i, options}).value
            );
        };
        label.set_state_frames(
            c.slot,
            c.filename.buffer < 0 ? nullptr : "a.gaf",
            c.seq.buffer < 0 ? nullptr : "idle",
            c.options,
            c.flags,
            store
        );
        const auto check_replacement = [&] {
            same(data.rows, expected);
            same(data.pictures, pictures);
            same(data.flags, flags);
        };
        check_replacement();
        if (std::ranges::any_of(t.calls, [](const Call& call) {
                return call.name == "count" && call.result.value == 0;
            })) {
            // With no image service, the same sequence has no frames.
            store = data.setup(label.animation, c);
            oa::ui::toolkit::services_install({});
            label.set_state_frames(c.slot, "a.gaf", "idle", c.options, c.flags, store);
            check_replacement();
        }
        OA_CHECK(t.cursor == t.calls.size());
    }
    for (const auto& c : destroy_cases) {
        Trace t{};
        AnimStatic label{};
        Playback data{};
        auto store = data.setup(label.animation, c);
        auto expected = edited(label, c, destroy_changes, destroy_widget);
        auto expected_rows = edited(data.rows, c, destroy_changes, destroy_rows);
        t.target = &label.animation.window;
        t.read(c, destroy_calls, {"release", "", "destroy_base"});
        auto h = window_hooks(t);
        h.static_calls = 17;
        h.release_window = [](void* p, KingdomsWindow& w) {
            OA_CHECK(w.calls == 17);
            trace(p).next("destroy_base", {trace(p).object(w)});
        };
        label.destroy(store, h);
        OA_CHECK(t.cursor == t.calls.size());
        expected.animation.window.calls = 17;
        same(label, expected);
        same(data.rows, expected_rows);
    }
}

struct Slots {
    AnimRange rows[10]{};
    uint32_t flags[10]{};
    int32_t ids[10]{};
    AnimBuffer<int32_t> buffers[10]{};

    AnimStore storage(size_t size) {
        for (uint32_t i = 0; i < 10; ++i) {
            buffers[i] = {1024 + i * 4, std::span(ids + i, 1)};
            flags[i] = 75;
            ids[i] = 43;
        }
        return {
            {256, std::span(rows, size)}, {512, std::span(flags, size)}, std::span(buffers, size)
        };
    }
};

void check_limits() {
    AnimHooks h{};
    h.static_init = [](void*, KingdomsWindow&) {};
    h.resize_states = [](void*, KingdomsWindow& w, int32_t count) { w.state_count = count; };
    Slots slots{};
    auto store = slots.storage(2);
    AnimStatic label{};
    oa::test::expect_abort("animation states full\n", [&] {
        label.construct(slots.storage(1), h);
    });
    oa::test::expect_abort("animation states full\n", [&] {
        store.sequences.base = 0;
        label.construct(store, h);
    });
    oa::test::expect_abort("animation flags full\n", [&] {
        store.flags.base = UINT32_MAX - 7;
        label.construct(store, h);
    });
    oa::test::expect_abort("animation picture lists full\n", [&] {
        store.pictures = store.pictures.first(1);
        label.construct(store, h);
    });
    store.flags.base = UINT32_MAX - 8;
    label.construct(store, h);
    OA_CHECK(label.animation.flags.end == UINT32_MAX);
    Trace t{};
    t.images.release = [](void*, int32_t) {};
    t.images.frame_count = [](void*, const char*, const char*, int32_t) { return 2; };
    t.images.load = [](void*, const char*, const char*, int32_t, int32_t) { return 3; };
    oa::test::expect_abort("animation pictures full\n", [&] {
        label.set_state_frames(0, "a", "b", 0, 1, store);
    });
    oa::test::expect_abort("animation sequence name full\n", [&] {
        label.set_frames({std::string(255, 'a'), "b"}, store);
    });
    oa::test::expect_abort("animation sequence name full\n", [&] {
        label.animation.window.state_count = 0;
        label.set_frames({std::string(256, 'a'), "b"}, store);
    });
}

void check_names() {
    const std::string files[] = {"foo.bar.gaf", "none", "dotless", std::string(254, 'z')};
    const std::string sequences[] = {
        "foo.bar0",
        "foo.bar1",
        "foo.bar2",
        "dotless0",
        std::string(254, 'z') + "0",
        std::string(254, 'z') + "1",
        std::string(254, 'z') + "2",
        std::string(254, 'z') + "3",
        std::string(254, 'z') + "4",
        std::string(254, 'z') + "5",
        std::string(254, 'z') + "6",
        std::string(254, 'z') + "7",
        std::string(254, 'z') + "8",
        std::string(254, 'z') + "9"
    };
    size_t index = 0;
    for (const auto& c : names_cases) {
        Trace t{};
        Slots slots{};
        auto store = slots.storage(10);
        AnimStatic label{};
        label.animation.window.state_count = c.widget_count;
        label.animation.sequences.begin = 256;
        label.animation.sequences.end = 416;
        for (size_t i = 0; i < 10; ++i) {
            slots.rows[i].begin = slots.buffers[i].base;
            slots.rows[i].end = slots.rows[i].begin;
            slots.rows[i].capacity = slots.rows[i].begin + 4;
        }
        window_hooks(t);
        t.images.frame_count = [](void* p, const char* file, const char* sequence, int32_t flags) {
            OA_CHECK(flags == 0);
            trace(p).sequences.emplace_back(file);
            trace(p).sequences.emplace_back(sequence);
            return 1;
        };
        t.images.load = [](void*, const char*, const char*, int32_t frame, int32_t options) {
            OA_CHECK(frame == 0);
            return options;
        };
        PictureInfo picture{files[index++], "unused", c.index, c.options};
        OA_CHECK(label.set_frames(picture, store) == c.result);
        OA_CHECK(t.sequences.size() == c.call_count * 2);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = names_calls[c.first_call + i];
            const auto slot = static_cast<size_t>(call.arguments[1].offset);
            OA_CHECK(slots.ids[slot] == call.arguments[4].offset);
            OA_CHECK(slots.flags[slot] == call.arguments[5].offset);
            if (i * 2 + 1 < t.sequences.size()) {
                OA_CHECK(t.sequences[i * 2] == picture.file);
                OA_CHECK(t.sequences[i * 2 + 1] == sequences[c.first_call + i]);
            }
        }
    }
}

AnimHooks construction_hooks(Trace& t) {
    auto h = window_hooks(t);
    h.button_calls = 23;
    h.static_calls = 29;
    h.button_init = [](void* p, KingdomsWindow& w) {
        trace(p).next("button", {trace(p).object(w)});
        w.state_index = 2;
        w.state_count = 3;
    };
    h.static_init = [](void* p, KingdomsWindow& w) {
        trace(p).next("static", {trace(p).object(w)});
        w.state_index = 1;
        w.state_count = 2;
    };
    h.resize_states = [](void* p, KingdomsWindow& w, int32_t n) {
        trace(p).next("resize", {trace(p).object(w), n});
        w.state_count = n;
    };
    h.set_state = [](void* p, KingdomsWindow& w, int32_t state) {
        trace(p).next("set_state", {trace(p).object(w), state});
        w.state_index = state;
    };
    h.widget_type = [](void* p, KingdomsWindow& w) {
        trace(p).next("write", {{-2, 0}, trace(p).object(w)});
        return 4;
    };
    h.write_fields = [](void* p, KingdomsWindow& w, std::ostream& out) {
        OA_CHECK(&trace(p).source == &w);
        out << 42;
    };
    h.load_button = [](void* p, KingdomsWindow& w, std::istream& in) {
        trace(p).next("load", {trace(p).object(w), {-2, 0}});
        int version{};
        in >> version;
        OA_CHECK(version == 42);
    };
    h.focus = [](void* p, KingdomsWindow& w) { trace(p).next("focus", {trace(p).object(w)}); };
    h.set_name = [](void* p, KingdomsWindow& w, oa_ref32 id) {
        trace(p).next("name", {trace(p).object(w), {static_cast<int>(id), 0}});
        w.name = id;
    };
    h.set_parent = [](void* p, KingdomsWindow& w, oa_ref32 parent) {
        trace(p).next("parent", {trace(p).object(w), {static_cast<int>(parent), 0}});
        w.parent = parent;
    };
    h.acquire = [](void* p) -> const KingdomsUi& {
        auto lock = trace(p).next("lock");
        trace(p).next("acquire", {lock});
        trace(p).ui.image_handler = 33;
        return trace(p).ui;
    };
    h.images.context = &t;
    h.images.copy_indexed_strings = [](void* p,
                                       oa_ref32 handler,
                                       int32_t id,
                                       oa_ref32& file,
                                       oa_ref32& sequence,
                                       uint32_t& index,
                                       uint32_t& options) {
        OA_CHECK(handler == 33);
        trace(p).next("info", {{copy_button_resources, 0}, id, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}});
        file = copy_button_file;
        sequence = copy_button_sequence;
        index = 21;
        options = 23;
    };
    h.take_name = [](void*, oa_ref32 id) {
        OA_CHECK(id == copy_button_file || id == copy_button_sequence);
        return std::string(id == copy_button_file ? "ready.gaf" : "Rest");
    };
    h.button_frames = [](void* p, AnimButton& b, AnimStore store, const PictureInfo& info) {
        OA_CHECK(info.file == "ready.gaf" && info.sequence == "Rest");
        OA_CHECK(store.sequences.entries.size() == 8);
        trace(p).next(
            "set_frames",
            {trace(p).object(b.animation.window),
             {copy_button_file, 0},
             {copy_button_sequence, 0},
             info.index,
             info.options}
        );
    };
    t.images.release = [](void*, int32_t id) { OA_CHECK(id == -1); };
    t.images.frame_count = [](void* p, const char* file, const char* seq, int32_t flags) {
        OA_CHECK(std::string_view(file) == "ready.gaf");
        OA_CHECK(flags == 0);
        trace(p).sequences.emplace_back(seq);
        return 0;
    };
    h.label = [](void* p, const KingdomsUi& owner, int32_t id) {
        OA_CHECK(&owner == &trace(p).ui);
        trace(p).next("label", {{copy_button_resources, 0}, id, {-2, 0}});
        return std::string("Play");
    };
    h.state_text = [](void* p, KingdomsWindow& w, int32_t state, const char* text, int32_t style) {
        OA_CHECK(std::string_view(text) == "Play");
        trace(p).next("caption", {trace(p).object(w), state, {copy_button_title, 0}, style});
    };
    h.state_sound = [](void* p, KingdomsWindow& w, int32_t state, int32_t id) {
        trace(p).next("sound", {trace(p).object(w), state, id});
    };
    h.retain_sound = [](void* p, int32_t id) { trace(p).next("retain", {id}); };
    h.unlock = [](void* p) {
        OA_CHECK(trace(p).source.close == 1);
        auto lock = trace(p).next("lock");
        trace(p).next("unlock", {lock});
    };
    return h;
}

template <class Widget, class Case, class Change>
void check_construction(Trace& t, const Case& c, const Change* changes) {
    constexpr bool button = std::is_same_v<Widget, AnimButton>;
    constexpr bool copy = requires { c.original; };
    Widget widget{};
    auto& a = widget.animation;
    a.interval = c.widget_period;
    a.elapsed = c.widget_elapsed;
    a.frame = c.widget_index;
    a.last_state = c.widget_last;
    if constexpr (button)
        widget.pressed = c.widget_pressed;
    t.target = &a.window;
    auto& source = t.source;
    if constexpr (copy) {
        source.left = c.source_x;
        source.top = c.source_y;
        source.width = c.source_w;
        source.height = c.source_h;
        source.hittable = c.source_accept;
        source.active = c.source_active;
        source.name = c.source_label.buffer;
        source.parent = c.source_parent.buffer;
        source.state_count = c.source_count;
        source.frame_begin = 1 + static_cast<uint32_t>(c.source_frames.offset / 4);
        source.text_begin = 1 + static_cast<uint32_t>(c.source_texts.offset / 4);
        source.sound_begin = 1 + static_cast<uint32_t>(c.source_sounds.offset / 4);
        t.ids = c.handles_ids;
    }
    auto expected = edited(widget, c, changes, c.self.buffer);
    auto expected_source = edited(source, c, changes, copy_button_source);
    auto fill = edited(int32_t{}, c, changes, make_button_fill);
    const auto h = construction_hooks(t);
    Slots slots{};
    auto store = slots.storage(t.state_slots);
    if constexpr (!copy) {
        OA_CHECK(&widget.construct(store, h) == &widget);
    } else if constexpr (button) {
        OA_CHECK(&widget.construct(source, store, h) == &widget);
    } else {
        OA_CHECK(&gui_load_progress_widget(widget, source, store, h) == &widget);
        OA_CHECK(t.sequences.size() == static_cast<size_t>(c.source_count));
        constexpr std::string_view names[] = {"ready0", "ready1", "ready2"};
        OA_CHECK(std::ranges::equal(t.sequences, std::span(names, t.state_slots)));
        expected.animation.window.width = c.source_w;
        expected.animation.window.height = c.source_h;
        expected.animation.window.name = source.name;
    }
    if constexpr (copy)
        expected.animation.window.parent = source.parent;
    same(source, expected_source);
    OA_CHECK(t.cursor == t.calls.size());
    OA_CHECK(c.result.buffer == c.self.buffer);
    // The host supplies the dispatch slots and storage. Check each list separately.
    expected.animation.window.calls = button ? 23 : 29;
    expected.animation.sequences = {};
    expected.animation.flags = {};
    expected.animation.sequences.begin = 256;
    expected.animation.sequences.capacity = expected.animation.sequences.end =
        256 + t.state_slots * 16;
    expected.animation.flags.begin = 512;
    expected.animation.flags.capacity = expected.animation.flags.end = 512 + t.flag_slots * 4;
    same(widget, expected);
    for (int32_t i = 0; i < t.state_slots; ++i) {
        OA_CHECK(slots.ids[i] == fill);
        OA_CHECK(slots.flags[i] == (copy && !button ? 1u : 0u));
        OA_CHECK(slots.rows[i].begin == slots.buffers[i].base);
        OA_CHECK(slots.rows[i].end == slots.buffers[i].base + 4);
        OA_CHECK(slots.rows[i].capacity == slots.rows[i].end);
    }
    if (t.state_slots < 8) {
        OA_CHECK(slots.ids[t.state_slots] == 43);
        OA_CHECK(slots.flags[t.state_slots] == 75);
    }
}

void check_constructors() {
    for (const auto& c : make_static_cases) {
        Trace t{};
        t.read(c, make_static_calls, {"static", "resize", "", "pictures", "delays", ""});
        check_construction<AnimStatic>(t, c, make_static_changes);
    }
    for (const auto& c : make_button_cases) {
        Trace t{};
        t.read(c, make_button_calls, {"button", "resize", "", "pictures", "delays", ""});
        check_construction<AnimButton>(t, c, make_button_changes);
    }
    for (const auto& c : copy_static_cases) {
        Trace t{};
        t.read(c, copy_static_calls, {"static",    "resize",     "",       "pictures", "delays",
                                      "",          "set_state",  "parent", "lock",     "acquire",
                                      "info",      "",           "label",  "caption",  "unlock",
                                      "set_width", "set_height", "shown",  "focus",    "name"});
        check_construction<AnimStatic>(t, c, copy_static_changes);
    }
    for (const auto& c : copy_button_cases) {
        Trace t{};
        t.read(c, copy_button_calls, {"button", "resize",     "",       "pictures", "delays",
                                      "",       "set_state",  "parent", "lock",     "acquire",
                                      "info",   "set_frames", "label",  "caption",  "unlock",
                                      "",       "",           "write",  "",         "load",
                                      "sound",  "retain",     "",       ""});
        check_construction<AnimButton>(t, c, copy_button_changes);
    }
}

void check_chat() {
    for (const auto& c : chat_cases) {
        Trace t{};
        KingdomsWindow panel{};
        t.target = &panel;
        t.read(
            c, chat_calls, {"seek", "factory", "find", "caption", "set_width", "insert", "select"}
        );
        t.player.width = c.player_width;
        t.message.left = c.message_x;
        t.message.width = c.message_width;
        t.list.item_count = c.listbox_count;
        const auto message = edited(t.message, c, chat_changes, chat_message);
        const auto list = edited(t.list, c, chat_changes, chat_listbox);
        std::istringstream rows("row");
        rows.seekg(2);
        if (c.widget_status & 1)
            rows.setstate(std::ios::eofbit);
        if (c.widget_status & 2)
            rows.setstate(std::ios::failbit);
        if (c.widget_status & 4)
            rows.setstate(std::ios::badbit);
        auto h = window_hooks(t);
        h.read_row = [](void* p, std::istream& stream) -> KingdomsWindow& {
            auto& log = trace(p);
            if (stream.rdbuf()->sgetc() == 'r')
                log.next("seek", {{chat_stream, 0}, {-2, 0}, 0, 0, 1});
            log.next("factory", {{chat_widget, 284}, {-2, 0}});
            return log.row;
        };
        h.find =
            [](void* p, KingdomsWindow& w, const char* name, const char* type) -> KingdomsWindow* {
            auto& log = trace(p);
            auto result = log.next("find", {log.object(w), {-3, 0}, {-3, 0}});
            if (std::string_view(type) == "ListBox") {
                OA_CHECK(std::string_view(name) == "UserChat");
                return result.buffer == chat_listbox ? &log.list.window : nullptr;
            }
            OA_CHECK(std::string_view(type) == "Static");
            if (std::string_view(name) == "ChatPlayerName")
                return result.buffer == chat_player ? &log.player : nullptr;
            OA_CHECK(std::string_view(name) == "Message");
            return result.buffer == chat_message ? &log.message : nullptr;
        };
        h.caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            const std::string_view value = text;
            OA_CHECK(value == "Name" || value == "Text" || value.empty());
            trace(p).next(
                "caption",
                {trace(p).object(w),
                 {value.empty()     ? -3
                  : value == "Name" ? chat_who
                                    : chat_what,
                  0},
                 style}
            );
        };
        h.insert = [](void* p, KingdomsListBox& list, KingdomsWindow& row) {
            trace(p).next("insert", {trace(p).object(list.window), trace(p).object(row)});
            ++list.item_count;
        };
        h.select = [](void* p, KingdomsListBox& list, int32_t index) {
            trace(p).next("select", {trace(p).object(list.window), index});
        };
        gui_bind_user_chat(
            panel,
            rows,
            c.author.buffer < 0 ? nullptr : "Name",
            c.content.buffer < 0 ? nullptr : "Text",
            c.span,
            h
        );
        OA_CHECK(t.cursor == t.calls.size());
        OA_CHECK(t.message.left == message.left);
        same(t.list, list);
    }
}
} // namespace

void check_anim_controls() {
    check_playback();
    check_simple();
    for (const auto& c : button_draw_cases)
        check_draw<AnimButton>(c, button_draw_calls, button_draw_changes);
    for (const auto& c : static_draw_cases)
        check_draw<AnimStatic>(c, static_draw_calls, static_draw_changes);
    check_sequences();
    check_names();
    check_constructors();
    check_chat();
    check_limits();
}
