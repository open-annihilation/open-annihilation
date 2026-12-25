// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the toolkit's shared bodies through ToolkitAccess over core records
// kept in a store of 32-bit references, and checks each against cases
// recorded from the Kingdoms program. A case's buffers become blocks of the
// store; its calls to other routines become the order in which the hooks
// must be asked, and what each answers.
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;
namespace ops = oa::boneyards::ops;

namespace {

// ---------------------------------------------------------------------------
// The owner: blocks in one arena, a reference being a byte address in it.

constexpr oa_ref32 arena_base = 0x10000;
constexpr uint32_t arena_bytes = 0x10000;
constexpr int32_t name_slots = 8;
constexpr oa_ref32 name_base = 0x7f000000;

struct Arena {
    alignas(16) uint8_t bytes[arena_bytes]{};
    uint32_t used{};
    int32_t released{};
    char* names[name_slots]{};
};

Arena g_arena;

void reset_arena() {
    for (char*& name : g_arena.names) {
        std::free(name);
        name = nullptr;
    }
    std::memset(g_arena.bytes, 0, sizeof g_arena.bytes);
    g_arena.used = 16;
    g_arena.released = 0;
}

uint8_t* arena_byte(void*, oa_ref32 reference) {
    if (reference < arena_base || reference >= arena_base + arena_bytes) {
        std::fprintf(stderr, "a reference outside the arena: %08x\n", reference);
        std::abort();
    }
    return g_arena.bytes + (reference - arena_base);
}

oa_ref32 arena_reference(void*, const void* byte) {
    const auto* at = static_cast<const uint8_t*>(byte);
    if (at < g_arena.bytes || at >= g_arena.bytes + arena_bytes) {
        std::fprintf(stderr, "a record outside the arena\n");
        std::abort();
    }
    return arena_base + static_cast<oa_ref32>(at - g_arena.bytes);
}

oa_ref32 arena_allocate(void*, uint32_t bytes) {
    const uint32_t start = (g_arena.used + 15u) & ~15u;
    if (start + bytes > arena_bytes) {
        return 0;
    }
    g_arena.used = start + bytes;
    return arena_base + start;
}

void arena_release(void*, oa_ref32) {
    ++g_arena.released;
}

char* arena_name(void*, oa_ref32 name) {
    const auto slot = static_cast<int32_t>(name - name_base);
    return slot >= 0 && slot < name_slots ? g_arena.names[slot] : nullptr;
}

oa_ref32 arena_adopt_name(void*, char* text, oa_ref32 previous) {
    if (previous != 0) {
        g_arena.names[previous - name_base] = nullptr;
    }
    if (text == nullptr) {
        return 0;
    }
    for (int32_t slot = 0; slot < name_slots; ++slot) {
        if (g_arena.names[slot] == nullptr) {
            g_arena.names[slot] = text;
            return name_base + static_cast<oa_ref32>(slot);
        }
    }
    std::abort();
}

ToolkitStore arena_store() {
    ToolkitStore store;
    store.bytes = arena_byte;
    store.reference_of = arena_reference;
    store.allocate = arena_allocate;
    store.release = arena_release;
    store.name_text = arena_name;
    store.adopt_name = arena_adopt_name;
    return store;
}

// The blocks of one case: one per buffer of the recorded case.
struct Blocks {
    oa_ref32 at[12];
};

Blocks make_blocks(const uint32_t* sizes, int32_t count) {
    Blocks blocks{};
    for (int32_t i = 0; i < count; ++i) {
        blocks.at[i] = arena_allocate(nullptr, sizes[i]);
    }
    return blocks;
}

template <class R>
R& record(oa_ref32 reference) {
    return *reinterpret_cast<R*>(arena_byte(nullptr, reference));
}

void put_ref(oa_ref32 at, oa_ref32 value) {
    std::memcpy(arena_byte(nullptr, at), &value, sizeof value);
}

// A recorded reference: a buffer and an offset, -1 a plain number, -2 the
// caller's stack (any value), -3 the game's own data.
constexpr int64_t any_value = INT64_MIN;

template <class Ref>
int64_t value_of(const Blocks& blocks, const Ref& ref) {
    if (ref.buffer >= 0) {
        return blocks.at[ref.buffer] + ref.offset;
    }
    if (ref.buffer == -1) {
        return ref.offset;
    }
    return any_value;
}

template <class Ref>
oa_ref32 ref_of(const Blocks& blocks, const Ref& ref) {
    return ref.buffer >= 0 ? static_cast<oa_ref32>(blocks.at[ref.buffer] + ref.offset)
                           : static_cast<oa_ref32>(ref.offset);
}

// ---------------------------------------------------------------------------
// The hooks: each call is checked against the next expected one and answers
// what the recorded case answered.

enum class Hook : uint8_t {
    dispatch,
    handle,
    focus_target,
    contains,
    hit_test,
    child_hit,
    notify,
    mouse_enter,
    mouse_leave,
    pulse_tree,
    tick,
    destroy_window,
    construct_window,
    refresh,
    box_insert_key,
    default_key_down,
    draw_image,
    fill_color,
    create_text,
    release_text,
    text_width,
    play_sound,
    beep,
    key_is_down,
    slider_set_value,
    edit_erase_selection,
    edit_insert_character,
    edit_changed,
    edit_erase_character,
    edit_move_end,
    edit_move_home,
    edit_move_left,
    edit_move_right,
    edit_move_word_left,
    edit_move_word_right,
    box_delete_character,
};

struct Expect {
    Hook hook{};
    int32_t argument_count{};
    int64_t arguments[5]{};
    int64_t result{};
};

struct Script {
    const char* name = "";
    Expect items[16]{};
    int32_t count = 0;
    int32_t next = 0;
    bool open = false; // an unscripted call answers 0 without failing
};

Script g_script;

void expect(bool ok, const char* name, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "case \"%s\": %s\n", name, what);
    }
    OA_CHECK(ok);
}

void begin_script(const char* name) {
    g_script = Script{};
    g_script.name = name;
}

void push(Hook hook, int32_t argument_count, const int64_t* arguments, int64_t result) {
    Expect& e = g_script.items[g_script.count++];
    e.hook = hook;
    e.argument_count = argument_count;
    for (int32_t i = 0; i < argument_count; ++i) {
        e.arguments[i] = arguments[i];
    }
    e.result = result;
}

int64_t take(Hook hook, int32_t argument_count, const int64_t* arguments) {
    if (g_script.open) {
        return 0;
    }
    if (g_script.next >= g_script.count) {
        expect(false, g_script.name, "a hook was asked after the last recorded call");
        return 0;
    }
    const Expect& e = g_script.items[g_script.next++];
    expect(e.hook == hook, g_script.name, "the hooks were asked in the recorded order");
    for (int32_t i = 0; i < argument_count && i < e.argument_count; ++i) {
        if (e.arguments[i] != any_value && arguments[i] != any_value) {
            expect(
                e.arguments[i] == arguments[i],
                g_script.name,
                "a hook's argument is the recorded one"
            );
        }
    }
    return e.result;
}

void end_script() {
    expect(g_script.next == g_script.count, g_script.name, "every recorded call was made");
}

int64_t take0(Hook hook) {
    return take(hook, 0, nullptr);
}

int64_t take1(Hook hook, int64_t a) {
    const int64_t args[] = {a};
    return take(hook, 1, args);
}

int64_t take2(Hook hook, int64_t a, int64_t b) {
    const int64_t args[] = {a, b};
    return take(hook, 2, args);
}

int64_t take3(Hook hook, int64_t a, int64_t b, int64_t c) {
    const int64_t args[] = {a, b, c};
    return take(hook, 3, args);
}

int64_t take5(Hook hook, int64_t a, int64_t b, int64_t c, int64_t d, int64_t e) {
    const int64_t args[] = {a, b, c, d, e};
    return take(hook, 5, args);
}

// What a fake does besides answering, as the recorded stub did.
int32_t g_measured_width = 0;     // text_width answers this
int32_t g_delete_sets_width = -1; // box_delete_character stores this width, when not -1
oa_ref32 g_drop_from = 0;         // destroy_window takes the window off this desktop
oa_ref32 g_note_source = 0;       // notify checks the event names this source, when not 0

// True when a record lies in the arena (a message on the stack does not).
bool in_arena(const void* record) {
    const auto* at = static_cast<const uint8_t*>(record);
    return at >= g_arena.bytes && at < g_arena.bytes + arena_bytes;
}

ToolkitHooks scripted_hooks() {
    ToolkitHooks h;
    h.dispatch = [](void*, oa_ref32 w, const WindowMessage* m) {
        return take2(Hook::dispatch, w, in_arena(m) ? arena_reference(nullptr, m) : any_value) != 0;
    };
    h.handle = [](void*, oa_ref32 w, int32_t code, const WindowMessage*) {
        return take2(Hook::handle, w, code) != 0;
    };
    h.focus_target = [](void*, oa_ref32 w, oa_ref32 from, bool back) {
        return static_cast<oa_ref32>(take3(Hook::focus_target, w, from, back ? 1 : 0));
    };
    h.contains = [](void*, oa_ref32 w, int32_t x, int32_t y) {
        return take3(Hook::contains, w, x, y) != 0;
    };
    h.hit_test = [](void*, oa_ref32 w, int32_t x, int32_t y) {
        return static_cast<oa_ref32>(take3(Hook::hit_test, w, x, y));
    };
    h.child_hit = [](void*, oa_ref32 w, int32_t x, int32_t y) {
        return static_cast<oa_ref32>(take3(Hook::child_hit, w, x, y));
    };
    h.notify = [](void*, oa_ref32 w, const WindowNotify* note) {
        take2(Hook::notify, w, any_value);
        if (g_note_source != 0) {
            // The event the program sent: code 1, the button, value 0 (the
            // twelve bytes the recorded release's notify call carried).
            expect(
                note->code == 1 && note->source == g_note_source && note->value == 0,
                g_script.name,
                "the event the parent hears"
            );
        }
    };
    h.mouse_enter = [](void*, oa_ref32 w) { take1(Hook::mouse_enter, w); };
    h.mouse_leave = [](void*, oa_ref32 w) { take1(Hook::mouse_leave, w); };
    h.pulse_tree = [](void*, oa_ref32 w) { take1(Hook::pulse_tree, w); };
    h.tick = [](void*, oa_ref32 w) { take1(Hook::tick, w); };
    h.destroy_window = [](void*, oa_ref32 w) {
        take1(Hook::destroy_window, w);
        if (g_drop_from != 0) {
            auto& desk = record<KingdomsUiBlock>(g_drop_from);
            const int32_t count = static_cast<int32_t>((desk.end - desk.begin) / 4);
            for (int32_t i = 0; i < count; ++i) {
                oa_ref32 entry = 0;
                std::memcpy(
                    &entry, arena_byte(nullptr, desk.begin + 4 * static_cast<oa_ref32>(i)), 4
                );
                if (entry == w) {
                    for (int32_t j = i; j < count - 1; ++j) {
                        std::memcpy(
                            arena_byte(nullptr, desk.begin + 4 * static_cast<oa_ref32>(j)),
                            arena_byte(nullptr, desk.begin + 4 * static_cast<oa_ref32>(j + 1)),
                            4
                        );
                    }
                    desk.end -= 4;
                    break;
                }
            }
        }
    };
    h.construct_window = [](void*, oa_ref32 w) { take1(Hook::construct_window, w); };
    h.refresh = [](void*, oa_ref32 w) { take1(Hook::refresh, w); };
    h.box_insert_key = [](void*, oa_ref32 b, int32_t key) { take2(Hook::box_insert_key, b, key); };
    h.default_key_down = [](void*, oa_ref32 w, const WindowMessage*) {
        return take2(Hook::default_key_down, w, any_value) != 0;
    };
    h.draw_image = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t image) {
        take5(Hook::draw_image, x, y, w, ht, image);
    };
    h.fill_color = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t brush) {
        take5(Hook::fill_color, x, y, w, ht, brush);
    };
    h.create_text = [](void*, const char* text, int32_t style) {
        return static_cast<int32_t>(
            take2(Hook::create_text, arena_reference(nullptr, text), style)
        );
    };
    h.release_text = [](void*, int32_t text) { take1(Hook::release_text, text); };
    h.text_width = [](void*, int32_t, const char*) {
        take0(Hook::text_width);
        return g_measured_width;
    };
    h.play_sound = [](void*, int32_t sound) { take1(Hook::play_sound, sound); };
    h.beep = [](void*) { take0(Hook::beep); };
    h.key_is_down = [](void*, int32_t key) { return take1(Hook::key_is_down, key) != 0; };
    h.slider_set_value = [](void*, oa_ref32 s, int32_t value) {
        take2(Hook::slider_set_value, s, value);
    };
    h.edit_erase_selection = [](void*, oa_ref32 e) { take1(Hook::edit_erase_selection, e); };
    h.edit_insert_character = [](void*, oa_ref32 e, int32_t key) {
        take2(Hook::edit_insert_character, e, key);
    };
    h.edit_changed = [](void*, oa_ref32 e) { take1(Hook::edit_changed, e); };
    h.edit_erase_character = [](void*, oa_ref32 e, bool f) {
        take2(Hook::edit_erase_character, e, f ? 1 : 0);
    };
    h.edit_move_end = [](void*, oa_ref32 e, bool x) { take2(Hook::edit_move_end, e, x ? 1 : 0); };
    h.edit_move_home = [](void*, oa_ref32 e, bool x) { take2(Hook::edit_move_home, e, x ? 1 : 0); };
    h.edit_move_left = [](void*, oa_ref32 e, bool x) { take2(Hook::edit_move_left, e, x ? 1 : 0); };
    h.edit_move_right = [](void*, oa_ref32 e, bool x) {
        take2(Hook::edit_move_right, e, x ? 1 : 0);
    };
    h.edit_move_word_left = [](void*, oa_ref32 e, bool x) {
        take2(Hook::edit_move_word_left, e, x ? 1 : 0);
    };
    h.edit_move_word_right = [](void*, oa_ref32 e, bool x) {
        take2(Hook::edit_move_word_right, e, x ? 1 : 0);
    };
    h.box_delete_character = [](void*, oa_ref32 b, bool f) {
        take2(Hook::box_delete_character, b, f ? 1 : 0);
        if (g_delete_sets_width >= 0) {
            record<KingdomsEditBox>(b).window.width = g_delete_sets_width;
        }
    };
    return h;
}

// The desktop's words as the program reads them: its width and height at
// bytes 8 and 12, and the windows holding the focus, the capture and the
// pointer at bytes 16, 20 and 24 (the recorded descriptions' fields).
constexpr int32_t recorded_width_word = 2;
constexpr int32_t recorded_height_word = 3;
constexpr int32_t recorded_focus_word = 4;
constexpr int32_t recorded_capture_word = 5;
constexpr int32_t recorded_hover_word = 6;

// A desktop record in the store, with its capture set so a release shows.
constexpr oa_ref32 capture_mark = arena_base + 8;

oa_ref32 make_desktop() {
    const oa_ref32 desk = arena_allocate(nullptr, sizeof(KingdomsUiBlock));
    record<KingdomsUiBlock>(desk).leading[recorded_capture_word] =
        static_cast<int32_t>(capture_mark);
    return desk;
}

bool capture_released(oa_ref32 desk) {
    return record<KingdomsUiBlock>(desk).leading[recorded_capture_word] == 0;
}

// Copies of a record's bytes, to compare with the recorded changes.
struct Image {
    uint8_t bytes[256]{};
};

Image snapshot(oa_ref32 at, uint32_t size) {
    Image image{};
    std::memcpy(image.bytes, arena_byte(nullptr, at), size);
    return image;
}

// Applies a case's recorded changes to one buffer's image.
template <class Change, std::size_t N>
void apply_changes(
    Image& image, const Change (&changes)[N], uint32_t first, uint32_t count, int32_t buffer
) {
    for (uint32_t i = first; i < first + count; ++i) {
        if (changes[i].buffer == buffer) {
            image.bytes[changes[i].offset] = changes[i].value;
        }
    }
}

bool same_bytes(oa_ref32 at, const Image& image, uint32_t size) {
    return std::memcmp(arena_byte(nullptr, at), image.bytes, size) == 0;
}

// ===========================================================================
// Recorded cases

// clang-format off
// Reference cases, generated: set kgywmwtxhv, 6 cases. Do not edit by hand.
enum SelectStateBuffer : int8_t { select_state_window };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectStateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectStateCase {
    SelectStateRef self{};
    int32_t index{};
    int32_t window_current{};
    int32_t window_count{};
    /// Index into select_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SelectStateCase select_state_cases[] = {
    {{select_state_window, 0}, -1, 7, 3, 0, 0},
    {{select_state_window, 0}, 0, 7, 3, 0, 1},
    {{select_state_window, 0}, 2, 7, 3, 1, 1},
    {{select_state_window, 0}, 3, 7, 3, 2, 0},
    {{select_state_window, 0}, 0, 7, 0, 2, 0},
    {{select_state_window, 0}, 1, 7, -1, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectStateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SelectStateChange select_state_changes[] = {
    {select_state_window, 60, 0x00},
    {select_state_window, 60, 0x02},
};
// End of reference cases kgywmwtxhv.
// Reference cases, generated: set kvyktyxxzm, 8 cases. Do not edit by hand.
enum ShownBuffer : int8_t { shown_window, shown_parent, shown_root };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShownCase {
    ShownRef self{};
    uint8_t window_visible{};
    ShownRef window_parent{};
    uint8_t parent_visible{};
    ShownRef parent_parent{};
    uint8_t root_visible{};
    uint8_t result{};
};
inline constexpr ShownCase shown_cases[] = {
    {{shown_window, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {-1, 0}, 0u, {-1, 0}, 0u, 1u},
    {{shown_window, 0}, 2u, {-1, 0}, 0u, {-1, 0}, 0u, 2u},
    {{shown_window, 0}, 0u, {shown_parent, 0}, 1u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 0u, {-1, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 1u, {shown_root, 0}, 0u, 0u},
    {{shown_window, 0}, 1u, {shown_parent, 0}, 1u, {shown_root, 0}, 1u, 1u},
    {{shown_window, 0}, 2u, {shown_parent, 0}, 2u, {shown_root, 0}, 1u, 1u},
};
// End of reference cases kvyktyxxzm.
// Reference cases, generated: set ythrqysjkm, 6 cases. Do not edit by hand.
enum StateTextBuffer : int8_t { state_text_window, state_text_row, state_text_src };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateTextRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StateTextCase {
    const char* name{};
    StateTextRef self{};
    int32_t state{};
    StateTextRef text{};
    int32_t style{};
    int32_t window_count{};
    StateTextRef window_texts{};
    int32_t row_handles[3]{};
    /// Index into state_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into state_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StateTextCase state_text_cases[] = {
    {"replaces a text", {state_text_window, 0}, 1, {state_text_src, 0}, 3, 3, {state_text_row, 0}, {4, 5, 6}, 0, 1, 0, 2},
    {"an empty text stores none", {state_text_window, 0}, 0, {state_text_src, 0}, 3, 3, {state_text_row, 0}, {4, 5, 6}, 1, 4, 2, 1},
    {"no old text", {state_text_window, 0}, 2, {state_text_src, 0}, 3, 3, {state_text_row, 0}, {4, 5, -1}, 5, 4, 3, 1},
    {"no text releases the old one", {state_text_window, 0}, 1, {-1, 0}, 3, 3, {state_text_row, 0}, {4, 5, 6}, 9, 4, 4, 1},
    {"state past the count", {state_text_window, 0}, 3, {state_text_src, 0}, 3, 3, {state_text_row, 0}, {4, 5, 6}, 13, 0, 5, 0},
    {"negative state", {state_text_window, 0}, -1, {state_text_src, 0}, 3, 3, {state_text_row, 0}, {4, 5, 6}, 13, 0, 5, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StateTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StateTextChange state_text_changes[] = {
    {state_text_row, 4, 0x09},
    {state_text_row, 0, 0xff},
    {state_text_row, 1, 0xff},
    {state_text_row, 2, 0xff},
    {state_text_row, 3, 0xff},
    {state_text_row, 8, 0x09},
    {state_text_row, 9, 0x00},
    {state_text_row, 10, 0x00},
    {state_text_row, 11, 0x00},
    {state_text_row, 4, 0xff},
    {state_text_row, 5, 0xff},
    {state_text_row, 6, 0xff},
    {state_text_row, 7, 0xff},
};
enum StateTextCalled : uint8_t { state_text_calls_release_text, state_text_calls_create_text };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StateTextCall {
    StateTextCalled called{};
    uint8_t argument_count{};
    StateTextRef arguments[2]{};
    StateTextRef result{};
};
inline constexpr StateTextCall state_text_calls[] = {
    {state_text_calls_release_text, 1, {{-1, 5}}, {-1, 0}},
    {state_text_calls_create_text, 2, {{state_text_src, 0}, {-1, 3}}, {-1, 9}},
    {state_text_calls_release_text, 1, {{-1, 4}}, {-1, 0}},
    {state_text_calls_create_text, 2, {{state_text_src, 0}, {-1, 3}}, {-1, 9}},
    {state_text_calls_release_text, 1, {{-1, 5}}, {-1, 0}},
};
// End of reference cases ythrqysjkm.
// Reference cases, generated: set xpmhwtnpqp, 4 cases. Do not edit by hand.
enum DrawBackgroundBuffer : int8_t { draw_background_window, draw_background_frames, draw_background_parent };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawBackgroundRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawBackgroundCase {
    const char* name{};
    DrawBackgroundRef self{};
    uint8_t window_visible{};
    int32_t window_brush{};
    int32_t window_count{};
    DrawBackgroundRef window_images{};
    DrawBackgroundRef window_parent{};
    int32_t frames_id{};
    uint8_t parent_visible{};
    uint8_t result{};
    /// Index into draw_background_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawBackgroundCase draw_background_cases[] = {
    {"hidden parent, shown child does not paint", {draw_background_window, 0}, 1u, 7, 1, {draw_background_frames, 0}, {draw_background_parent, 0}, 4, 0u, 1u, 0, 0},
    {"shown parent, image", {draw_background_window, 0}, 1u, 7, 1, {draw_background_frames, 0}, {draw_background_parent, 0}, 4, 1u, 1u, 0, 1},
    {"shown parent, no image, brush", {draw_background_window, 0}, 1u, 7, 1, {draw_background_frames, 0}, {draw_background_parent, 0}, -1, 1u, 1u, 1, 1},
    {"shown parent, hidden child", {draw_background_window, 0}, 0u, 7, 1, {draw_background_frames, 0}, {draw_background_parent, 0}, 4, 1u, 1u, 2, 0},
};
enum DrawBackgroundCalled : uint8_t { draw_background_calls_draw, draw_background_calls_fill };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawBackgroundCall {
    DrawBackgroundCalled called{};
    uint8_t argument_count{};
    DrawBackgroundRef arguments[5]{};
    DrawBackgroundRef result{};
};
inline constexpr DrawBackgroundCall draw_background_calls[] = {
    {draw_background_calls_draw, 5, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {draw_background_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases xpmhwtnpqp.
// Reference cases, generated: set jyvztsgnwn, 5 cases. Do not edit by hand.
enum AnimButtonReleaseBuffer : int8_t { anim_button_release_button, anim_button_release_table, anim_button_release_parent, anim_button_release_ptable, anim_button_release_sounds, anim_button_release_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnimButtonReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AnimButtonReleaseCase {
    const char* name{};
    AnimButtonReleaseRef self{};
    AnimButtonReleaseRef msg_ref{};
    AnimButtonReleaseRef button_calls{};
    AnimButtonReleaseRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    AnimButtonReleaseRef button_sounds{};
    uint32_t table_contains{};
    AnimButtonReleaseRef parent_calls{};
    uint32_t ptable_notify{};
    int32_t sounds_handles[4]{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint32_t result{};
    /// Index into anim_button_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into anim_button_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AnimButtonReleaseCase anim_button_release_cases[] = {
    {"pressed 1, released inside", {anim_button_release_button, 0}, {anim_button_release_msg, 0}, {anim_button_release_table, 0}, {anim_button_release_parent, 0}, 1, 5, {anim_button_release_sounds, 0}, 8900624u, {anim_button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 0, 1, 0, 4},
    {"pressed 3, released outside", {anim_button_release_button, 0}, {anim_button_release_msg, 0}, {anim_button_release_table, 0}, {anim_button_release_parent, 0}, 3, 5, {anim_button_release_sounds, 0}, 8900624u, {anim_button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 1, 1, 4, 2},
    {"state 2 is not pressed", {anim_button_release_button, 0}, {anim_button_release_msg, 0}, {anim_button_release_table, 0}, {anim_button_release_parent, 0}, 2, 5, {anim_button_release_sounds, 0}, 8900624u, {anim_button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 2, 0, 6, 1},
    {"state 4 is not pressed", {anim_button_release_button, 0}, {anim_button_release_msg, 0}, {anim_button_release_table, 0}, {anim_button_release_parent, 0}, 4, 5, {anim_button_release_sounds, 0}, 8900624u, {anim_button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 2, 0, 7, 1},
    {"no message", {anim_button_release_button, 0}, {-1, 0}, {anim_button_release_table, 0}, {anim_button_release_parent, 0}, 1, 5, {anim_button_release_sounds, 0}, 8900624u, {anim_button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 2863267840u, 2, 0, 8, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnimButtonReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AnimButtonReleaseChange anim_button_release_changes[] = {
    {anim_button_release_button, 60, 0x04},
    {anim_button_release_button, 60, 0x04},
};
enum AnimButtonReleaseCalled : uint8_t { anim_button_release_calls_release_capture, anim_button_release_calls_contains, anim_button_release_calls_play_sound, anim_button_release_calls_parent_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnimButtonReleaseCall {
    AnimButtonReleaseCalled called{};
    uint8_t argument_count{};
    AnimButtonReleaseRef arguments[3]{};
    AnimButtonReleaseRef result{};
};
inline constexpr AnimButtonReleaseCall anim_button_release_calls[] = {
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains, 3, {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 1}},
    {anim_button_release_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {anim_button_release_calls_parent_notify, 2, {{anim_button_release_parent, 0}, {-2, 0}}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains, 3, {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
};
// End of reference cases jyvztsgnwn.
// Reference cases, generated: set qpyzpmkwpg, 3 cases. Do not edit by hand.
enum ButtonReleaseBuffer : int8_t { button_release_button, button_release_table, button_release_parent, button_release_ptable, button_release_sounds, button_release_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ButtonReleaseCase {
    const char* name{};
    ButtonReleaseRef self{};
    ButtonReleaseRef msg_ref{};
    ButtonReleaseRef button_calls{};
    ButtonReleaseRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    ButtonReleaseRef button_sounds{};
    uint32_t table_contains{};
    ButtonReleaseRef parent_calls{};
    uint32_t ptable_notify{};
    int32_t sounds_handles[4]{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint32_t result{};
    /// Index into button_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ButtonReleaseCase button_release_cases[] = {
    {"pressed 1, released inside", {button_release_button, 0}, {button_release_msg, 0}, {button_release_table, 0}, {button_release_parent, 0}, 1, 5, {button_release_sounds, 0}, 8900624u, {button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 0, 1, 0, 4},
    {"state 3 is not pressed", {button_release_button, 0}, {button_release_msg, 0}, {button_release_table, 0}, {button_release_parent, 0}, 3, 5, {button_release_sounds, 0}, 8900624u, {button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 1, 0, 4, 1},
    {"pressed 1, released outside", {button_release_button, 0}, {button_release_msg, 0}, {button_release_table, 0}, {button_release_parent, 0}, 1, 5, {button_release_sounds, 0}, 8900624u, {button_release_ptable, 0}, 15416336u, {70, 71, 72, 73}, 11, 12, 1u, 1, 1, 5, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ButtonReleaseChange button_release_changes[] = {
    {button_release_button, 60, 0x02},
    {button_release_button, 60, 0x02},
};
enum ButtonReleaseCalled : uint8_t { button_release_calls_release_capture, button_release_calls_contains, button_release_calls_play_sound, button_release_calls_parent_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonReleaseCall {
    ButtonReleaseCalled called{};
    uint8_t argument_count{};
    ButtonReleaseRef arguments[3]{};
    ButtonReleaseRef result{};
};
inline constexpr ButtonReleaseCall button_release_calls[] = {
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_contains, 3, {{button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 1}},
    {button_release_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {button_release_calls_parent_notify, 2, {{button_release_parent, 0}, {-2, 0}}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_release_capture, 0, {}, {-1, 0}},
    {button_release_calls_contains, 3, {{button_release_button, 0}, {-1, 11}, {-1, 12}}, {-1, 0}},
};
// End of reference cases qpyzpmkwpg.
// Reference cases, generated: set tthywtzkwx, 1 case. Do not edit by hand.
enum SliderConstructBuffer : int8_t { slider_construct_store };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SliderConstructRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SliderConstructCase {
    const char* name{};
    SliderConstructRef slider{};
    int32_t store_maximum{};
    int32_t store_value{};
    int32_t store_step{};
    int32_t store_track_start{};
    int32_t store_track_end{};
    int32_t store_repeat_count{};
    int32_t store_repeat_delay{};
    uint32_t result{};
    /// Index into slider_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into slider_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SliderConstructCase slider_construct_cases[] = {
    {"fresh", {slider_construct_store, 0}, 9, 9, 9, 9, 9, 9, 9, 939528192u, 0, 10, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SliderConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SliderConstructChange slider_construct_changes[] = {
    {slider_construct_store, 0, 0x10},
    {slider_construct_store, 1, 0xf7},
    {slider_construct_store, 2, 0xc2},
    {slider_construct_store, 121, 0x64},
    {slider_construct_store, 125, 0x32},
    {slider_construct_store, 129, 0x01},
    {slider_construct_store, 133, 0x00},
    {slider_construct_store, 137, 0x00},
    {slider_construct_store, 141, 0x00},
    {slider_construct_store, 145, 0x1e},
};
enum SliderConstructCalled : uint8_t { slider_construct_calls_base, slider_construct_calls_states, slider_construct_calls_index };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SliderConstructCall {
    SliderConstructCalled called{};
    uint8_t argument_count{};
    SliderConstructRef arguments[2]{};
    SliderConstructRef result{};
};
inline constexpr SliderConstructCall slider_construct_calls[] = {
    {slider_construct_calls_base, 1, {{slider_construct_store, 0}}, {-1, 0}},
    {slider_construct_calls_states, 2, {{slider_construct_store, 0}, {-1, 3}}, {-1, 0}},
    {slider_construct_calls_index, 2, {{slider_construct_store, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases tthywtzkwx.
// Reference cases, generated: set hgmprsvqmz, 6 cases. Do not edit by hand.
enum KeyDownBuffer : int8_t { key_down_box, key_down_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeyDownCase {
    KeyDownRef self{};
    KeyDownRef event{};
    int32_t box_state{};
    int32_t box_states{};
    int32_t box_maximum{};
    int32_t box_value{};
    int32_t box_step{};
    int32_t box_press{};
    int32_t box_count{};
    int32_t box_delay{};
    int32_t msg_code{};
    int32_t msg_key{};
    int32_t msg_x{};
    int32_t msg_y{};
    int32_t msg_buttons{};
    uint32_t result{};
    /// Index into key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KeyDownCase key_down_cases[] = {
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 401, 0, 0, 0, 1u, 0, 1},
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 402, 0, 0, 0, 1u, 1, 1},
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 403, 0, 0, 0, 1u, 2, 1},
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 404, 0, 0, 0, 1u, 3, 1},
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 405, 0, 0, 0, 1u, 4, 1},
    {{key_down_box, 0}, {key_down_msg, 0}, 2, 0, 0, 10, 4, 0, 0, 0, 6, 406, 0, 0, 0, 1u, 5, 1},
};
enum KeyDownCalled : uint8_t { key_down_calls_set };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KeyDownCall {
    KeyDownCalled called{};
    uint8_t argument_count{};
    KeyDownRef arguments[2]{};
    KeyDownRef result{};
};
inline constexpr KeyDownCall key_down_calls[] = {
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 14}}, {-1, 0}},
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 6}}, {-1, 0}},
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 9}}, {-1, 0}},
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 11}}, {-1, 0}},
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 11}}, {-1, 0}},
    {key_down_calls_set, 2, {{key_down_box, 0}, {-1, 9}}, {-1, 0}},
};
// End of reference cases hgmprsvqmz.
// Reference cases, generated: set rwgqvgzsth, 12 cases. Do not edit by hand.
enum SingleEditKeyBuffer : int8_t { single_edit_key_edit, single_edit_key_table, single_edit_key_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SingleEditKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SingleEditKeyCase {
    const char* name{};
    SingleEditKeyRef self{};
    SingleEditKeyRef msg_ref{};
    SingleEditKeyRef edit_calls{};
    int32_t edit_selection_start{};
    int32_t edit_selection_end{};
    uint8_t edit_notifies_typing{};
    uint32_t table_changed{};
    uint32_t table_takes{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into single_edit_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SingleEditKeyCase single_edit_key_cases[] = {
    {"letter over a selection, typing noticed", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 1, 3, 1u, 15416336u, 8900624u, 6, 65, 1u, 0, 4},
    {"letter, nothing selected", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 2, 2, 0u, 15416336u, 8900624u, 6, 66, 1u, 4, 2},
    {"end with shift", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 400, 1u, 6, 3},
    {"left with control", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 403, 1u, 9, 4},
    {"right without control", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 405, 1u, 13, 4},
    {"backspace, nothing selected", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 2, 2, 0u, 15416336u, 8900624u, 6, 8, 1u, 17, 2},
    {"delete over a selection", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 2, 0u, 15416336u, 8900624u, 6, 398, 1u, 19, 2},
    {"home without shift", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 399, 1u, 21, 3},
    {"a key the edit leaves", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 31, 0u, 24, 2},
    {"left without control", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 403, 1u, 26, 4},
    {"right with control", {single_edit_key_edit, 0}, {single_edit_key_msg, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 405, 1u, 30, 4},
    {"no message", {single_edit_key_edit, 0}, {-1, 0}, {single_edit_key_table, 0}, 0, 0, 0u, 15416336u, 8900624u, 6, 65, 2863267840u, 34, 0},
};
enum SingleEditKeyCalled : uint8_t { single_edit_key_calls_takes, single_edit_key_calls_changed, single_edit_key_calls_erase_selection, single_edit_key_calls_insert, single_edit_key_calls_key_is_down, single_edit_key_calls_move_end, single_edit_key_calls_erase_char, single_edit_key_calls_move_home, single_edit_key_calls_move_left, single_edit_key_calls_move_word_left, single_edit_key_calls_move_right, single_edit_key_calls_move_word_right, single_edit_key_calls_default_key };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SingleEditKeyCall {
    SingleEditKeyCalled called{};
    uint8_t argument_count{};
    SingleEditKeyRef arguments[2]{};
    SingleEditKeyRef result{};
};
inline constexpr SingleEditKeyCall single_edit_key_calls[] = {
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 65}}, {-1, 1}},
    {single_edit_key_calls_erase_selection, 1, {{single_edit_key_edit, 0}}, {-1, 0}},
    {single_edit_key_calls_insert, 2, {{single_edit_key_edit, 0}, {-1, 65}}, {-1, 0}},
    {single_edit_key_calls_changed, 1, {{single_edit_key_edit, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 66}}, {-1, 1}},
    {single_edit_key_calls_insert, 2, {{single_edit_key_edit, 0}, {-1, 66}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 400}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {single_edit_key_calls_move_end, 2, {{single_edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 403}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 1}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {single_edit_key_calls_move_word_left, 2, {{single_edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 405}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {single_edit_key_calls_move_right, 2, {{single_edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 8}}, {-1, 0}},
    {single_edit_key_calls_erase_char, 2, {{single_edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 398}}, {-1, 0}},
    {single_edit_key_calls_erase_selection, 1, {{single_edit_key_edit, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 399}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {single_edit_key_calls_move_home, 2, {{single_edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 31}}, {-1, 0}},
    {single_edit_key_calls_default_key, 2, {{single_edit_key_edit, 0}, {single_edit_key_msg, 0}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 403}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {single_edit_key_calls_move_left, 2, {{single_edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {single_edit_key_calls_takes, 2, {{single_edit_key_edit, 0}, {-1, 405}}, {-1, 0}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 1}},
    {single_edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {single_edit_key_calls_move_word_right, 2, {{single_edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rwgqvgzsth.
// Reference cases, generated: set qhpqkmvvyw, 4 cases. Do not edit by hand.
enum EditBoxCaptionBuffer : int8_t { edit_box_caption_box, edit_box_caption_src, edit_box_caption_dst };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EditBoxCaptionCase {
    const char* name{};
    EditBoxCaptionRef self{};
    EditBoxCaptionRef text{};
    int32_t box_width{};
    EditBoxCaptionRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    /// Index into edit_box_caption_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_box_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EditBoxCaptionCase edit_box_caption_cases[] = {
    {"two-byte character then x", {edit_box_caption_box, 0}, {edit_box_caption_src, 0}, 200, {edit_box_caption_dst, 0}, 0, 0, 0, 0, 130, 0, 1},
    {"empty text that does not fit", {edit_box_caption_box, 0}, {edit_box_caption_src, 0}, 50, {edit_box_caption_dst, 0}, 0, 0, 0, 130, 3, 1, 3},
    {"null text", {edit_box_caption_box, 0}, {-1, 0}, 200, {edit_box_caption_dst, 0}, 0, 0, 0, 133, 0, 4, 0},
    {"fits with the inset on both sides", {edit_box_caption_box, 0}, {edit_box_caption_src, 0}, 170, {edit_box_caption_dst, 0}, 0, 0, 30, 133, 130, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditBoxCaptionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EditBoxCaptionChange edit_box_caption_changes[] = {
    {edit_box_caption_box, 125, 0x03},
    {edit_box_caption_box, 129, 0x03},
    {edit_box_caption_dst, 0, 0xc3},
    {edit_box_caption_dst, 1, 0xa9},
    {edit_box_caption_dst, 2, 0x78},
    {edit_box_caption_dst, 3, 0x00},
    {edit_box_caption_dst, 4, 0x00},
    {edit_box_caption_dst, 5, 0x00},
    {edit_box_caption_dst, 6, 0x00},
    {edit_box_caption_dst, 7, 0x00},
    {edit_box_caption_dst, 8, 0x00},
    {edit_box_caption_dst, 9, 0x00},
    {edit_box_caption_dst, 10, 0x00},
    {edit_box_caption_dst, 11, 0x00},
    {edit_box_caption_dst, 12, 0x00},
    {edit_box_caption_dst, 13, 0x00},
    {edit_box_caption_dst, 14, 0x00},
    {edit_box_caption_dst, 15, 0x00},
    {edit_box_caption_dst, 16, 0x00},
    {edit_box_caption_dst, 17, 0x00},
    {edit_box_caption_dst, 18, 0x00},
    {edit_box_caption_dst, 19, 0x00},
    {edit_box_caption_dst, 20, 0x00},
    {edit_box_caption_dst, 21, 0x00},
    {edit_box_caption_dst, 22, 0x00},
    {edit_box_caption_dst, 23, 0x00},
    {edit_box_caption_dst, 24, 0x00},
    {edit_box_caption_dst, 25, 0x00},
    {edit_box_caption_dst, 26, 0x00},
    {edit_box_caption_dst, 27, 0x00},
    {edit_box_caption_dst, 28, 0x00},
    {edit_box_caption_dst, 29, 0x00},
    {edit_box_caption_dst, 30, 0x00},
    {edit_box_caption_dst, 31, 0x00},
    {edit_box_caption_dst, 32, 0x00},
    {edit_box_caption_dst, 33, 0x00},
    {edit_box_caption_dst, 34, 0x00},
    {edit_box_caption_dst, 35, 0x00},
    {edit_box_caption_dst, 36, 0x00},
    {edit_box_caption_dst, 37, 0x00},
    {edit_box_caption_dst, 38, 0x00},
    {edit_box_caption_dst, 39, 0x00},
    {edit_box_caption_dst, 40, 0x00},
    {edit_box_caption_dst, 41, 0x00},
    {edit_box_caption_dst, 42, 0x00},
    {edit_box_caption_dst, 43, 0x00},
    {edit_box_caption_dst, 44, 0x00},
    {edit_box_caption_dst, 45, 0x00},
    {edit_box_caption_dst, 46, 0x00},
    {edit_box_caption_dst, 47, 0x00},
    {edit_box_caption_dst, 48, 0x00},
    {edit_box_caption_dst, 49, 0x00},
    {edit_box_caption_dst, 50, 0x00},
    {edit_box_caption_dst, 51, 0x00},
    {edit_box_caption_dst, 52, 0x00},
    {edit_box_caption_dst, 53, 0x00},
    {edit_box_caption_dst, 54, 0x00},
    {edit_box_caption_dst, 55, 0x00},
    {edit_box_caption_dst, 56, 0x00},
    {edit_box_caption_dst, 57, 0x00},
    {edit_box_caption_dst, 58, 0x00},
    {edit_box_caption_dst, 59, 0x00},
    {edit_box_caption_dst, 60, 0x00},
    {edit_box_caption_dst, 61, 0x00},
    {edit_box_caption_dst, 62, 0x00},
    {edit_box_caption_dst, 63, 0x00},
    {edit_box_caption_dst, 64, 0x00},
    {edit_box_caption_dst, 65, 0x00},
    {edit_box_caption_dst, 66, 0x00},
    {edit_box_caption_dst, 67, 0x00},
    {edit_box_caption_dst, 68, 0x00},
    {edit_box_caption_dst, 69, 0x00},
    {edit_box_caption_dst, 70, 0x00},
    {edit_box_caption_dst, 71, 0x00},
    {edit_box_caption_dst, 72, 0x00},
    {edit_box_caption_dst, 73, 0x00},
    {edit_box_caption_dst, 74, 0x00},
    {edit_box_caption_dst, 75, 0x00},
    {edit_box_caption_dst, 76, 0x00},
    {edit_box_caption_dst, 77, 0x00},
    {edit_box_caption_dst, 78, 0x00},
    {edit_box_caption_dst, 79, 0x00},
    {edit_box_caption_dst, 80, 0x00},
    {edit_box_caption_dst, 81, 0x00},
    {edit_box_caption_dst, 82, 0x00},
    {edit_box_caption_dst, 83, 0x00},
    {edit_box_caption_dst, 84, 0x00},
    {edit_box_caption_dst, 85, 0x00},
    {edit_box_caption_dst, 86, 0x00},
    {edit_box_caption_dst, 87, 0x00},
    {edit_box_caption_dst, 88, 0x00},
    {edit_box_caption_dst, 89, 0x00},
    {edit_box_caption_dst, 90, 0x00},
    {edit_box_caption_dst, 91, 0x00},
    {edit_box_caption_dst, 92, 0x00},
    {edit_box_caption_dst, 93, 0x00},
    {edit_box_caption_dst, 94, 0x00},
    {edit_box_caption_dst, 95, 0x00},
    {edit_box_caption_dst, 96, 0x00},
    {edit_box_caption_dst, 97, 0x00},
    {edit_box_caption_dst, 98, 0x00},
    {edit_box_caption_dst, 99, 0x00},
    {edit_box_caption_dst, 100, 0x00},
    {edit_box_caption_dst, 101, 0x00},
    {edit_box_caption_dst, 102, 0x00},
    {edit_box_caption_dst, 103, 0x00},
    {edit_box_caption_dst, 104, 0x00},
    {edit_box_caption_dst, 105, 0x00},
    {edit_box_caption_dst, 106, 0x00},
    {edit_box_caption_dst, 107, 0x00},
    {edit_box_caption_dst, 108, 0x00},
    {edit_box_caption_dst, 109, 0x00},
    {edit_box_caption_dst, 110, 0x00},
    {edit_box_caption_dst, 111, 0x00},
    {edit_box_caption_dst, 112, 0x00},
    {edit_box_caption_dst, 113, 0x00},
    {edit_box_caption_dst, 114, 0x00},
    {edit_box_caption_dst, 115, 0x00},
    {edit_box_caption_dst, 116, 0x00},
    {edit_box_caption_dst, 117, 0x00},
    {edit_box_caption_dst, 118, 0x00},
    {edit_box_caption_dst, 119, 0x00},
    {edit_box_caption_dst, 120, 0x00},
    {edit_box_caption_dst, 121, 0x00},
    {edit_box_caption_dst, 122, 0x00},
    {edit_box_caption_dst, 123, 0x00},
    {edit_box_caption_dst, 124, 0x00},
    {edit_box_caption_dst, 125, 0x00},
    {edit_box_caption_dst, 126, 0x00},
    {edit_box_caption_dst, 127, 0x00},
    {edit_box_caption_box, 12, 0xe8},
    {edit_box_caption_box, 13, 0x03},
    {edit_box_caption_dst, 0, 0x00},
    {edit_box_caption_box, 125, 0x04},
    {edit_box_caption_box, 129, 0x04},
    {edit_box_caption_dst, 0, 0x61},
    {edit_box_caption_dst, 1, 0x62},
    {edit_box_caption_dst, 2, 0x63},
    {edit_box_caption_dst, 3, 0x64},
    {edit_box_caption_dst, 4, 0x00},
    {edit_box_caption_dst, 5, 0x00},
    {edit_box_caption_dst, 6, 0x00},
    {edit_box_caption_dst, 7, 0x00},
    {edit_box_caption_dst, 8, 0x00},
    {edit_box_caption_dst, 9, 0x00},
    {edit_box_caption_dst, 10, 0x00},
    {edit_box_caption_dst, 11, 0x00},
    {edit_box_caption_dst, 12, 0x00},
    {edit_box_caption_dst, 13, 0x00},
    {edit_box_caption_dst, 14, 0x00},
    {edit_box_caption_dst, 15, 0x00},
    {edit_box_caption_dst, 16, 0x00},
    {edit_box_caption_dst, 17, 0x00},
    {edit_box_caption_dst, 18, 0x00},
    {edit_box_caption_dst, 19, 0x00},
    {edit_box_caption_dst, 20, 0x00},
    {edit_box_caption_dst, 21, 0x00},
    {edit_box_caption_dst, 22, 0x00},
    {edit_box_caption_dst, 23, 0x00},
    {edit_box_caption_dst, 24, 0x00},
    {edit_box_caption_dst, 25, 0x00},
    {edit_box_caption_dst, 26, 0x00},
    {edit_box_caption_dst, 27, 0x00},
    {edit_box_caption_dst, 28, 0x00},
    {edit_box_caption_dst, 29, 0x00},
    {edit_box_caption_dst, 30, 0x00},
    {edit_box_caption_dst, 31, 0x00},
    {edit_box_caption_dst, 32, 0x00},
    {edit_box_caption_dst, 33, 0x00},
    {edit_box_caption_dst, 34, 0x00},
    {edit_box_caption_dst, 35, 0x00},
    {edit_box_caption_dst, 36, 0x00},
    {edit_box_caption_dst, 37, 0x00},
    {edit_box_caption_dst, 38, 0x00},
    {edit_box_caption_dst, 39, 0x00},
    {edit_box_caption_dst, 40, 0x00},
    {edit_box_caption_dst, 41, 0x00},
    {edit_box_caption_dst, 42, 0x00},
    {edit_box_caption_dst, 43, 0x00},
    {edit_box_caption_dst, 44, 0x00},
    {edit_box_caption_dst, 45, 0x00},
    {edit_box_caption_dst, 46, 0x00},
    {edit_box_caption_dst, 47, 0x00},
    {edit_box_caption_dst, 48, 0x00},
    {edit_box_caption_dst, 49, 0x00},
    {edit_box_caption_dst, 50, 0x00},
    {edit_box_caption_dst, 51, 0x00},
    {edit_box_caption_dst, 52, 0x00},
    {edit_box_caption_dst, 53, 0x00},
    {edit_box_caption_dst, 54, 0x00},
    {edit_box_caption_dst, 55, 0x00},
    {edit_box_caption_dst, 56, 0x00},
    {edit_box_caption_dst, 57, 0x00},
    {edit_box_caption_dst, 58, 0x00},
    {edit_box_caption_dst, 59, 0x00},
    {edit_box_caption_dst, 60, 0x00},
    {edit_box_caption_dst, 61, 0x00},
    {edit_box_caption_dst, 62, 0x00},
    {edit_box_caption_dst, 63, 0x00},
    {edit_box_caption_dst, 64, 0x00},
    {edit_box_caption_dst, 65, 0x00},
    {edit_box_caption_dst, 66, 0x00},
    {edit_box_caption_dst, 67, 0x00},
    {edit_box_caption_dst, 68, 0x00},
    {edit_box_caption_dst, 69, 0x00},
    {edit_box_caption_dst, 70, 0x00},
    {edit_box_caption_dst, 71, 0x00},
    {edit_box_caption_dst, 72, 0x00},
    {edit_box_caption_dst, 73, 0x00},
    {edit_box_caption_dst, 74, 0x00},
    {edit_box_caption_dst, 75, 0x00},
    {edit_box_caption_dst, 76, 0x00},
    {edit_box_caption_dst, 77, 0x00},
    {edit_box_caption_dst, 78, 0x00},
    {edit_box_caption_dst, 79, 0x00},
    {edit_box_caption_dst, 80, 0x00},
    {edit_box_caption_dst, 81, 0x00},
    {edit_box_caption_dst, 82, 0x00},
    {edit_box_caption_dst, 83, 0x00},
    {edit_box_caption_dst, 84, 0x00},
    {edit_box_caption_dst, 85, 0x00},
    {edit_box_caption_dst, 86, 0x00},
    {edit_box_caption_dst, 87, 0x00},
    {edit_box_caption_dst, 88, 0x00},
    {edit_box_caption_dst, 89, 0x00},
    {edit_box_caption_dst, 90, 0x00},
    {edit_box_caption_dst, 91, 0x00},
    {edit_box_caption_dst, 92, 0x00},
    {edit_box_caption_dst, 93, 0x00},
    {edit_box_caption_dst, 94, 0x00},
    {edit_box_caption_dst, 95, 0x00},
    {edit_box_caption_dst, 96, 0x00},
    {edit_box_caption_dst, 97, 0x00},
    {edit_box_caption_dst, 98, 0x00},
    {edit_box_caption_dst, 99, 0x00},
    {edit_box_caption_dst, 100, 0x00},
    {edit_box_caption_dst, 101, 0x00},
    {edit_box_caption_dst, 102, 0x00},
    {edit_box_caption_dst, 103, 0x00},
    {edit_box_caption_dst, 104, 0x00},
    {edit_box_caption_dst, 105, 0x00},
    {edit_box_caption_dst, 106, 0x00},
    {edit_box_caption_dst, 107, 0x00},
    {edit_box_caption_dst, 108, 0x00},
    {edit_box_caption_dst, 109, 0x00},
    {edit_box_caption_dst, 110, 0x00},
    {edit_box_caption_dst, 111, 0x00},
    {edit_box_caption_dst, 112, 0x00},
    {edit_box_caption_dst, 113, 0x00},
    {edit_box_caption_dst, 114, 0x00},
    {edit_box_caption_dst, 115, 0x00},
    {edit_box_caption_dst, 116, 0x00},
    {edit_box_caption_dst, 117, 0x00},
    {edit_box_caption_dst, 118, 0x00},
    {edit_box_caption_dst, 119, 0x00},
    {edit_box_caption_dst, 120, 0x00},
    {edit_box_caption_dst, 121, 0x00},
    {edit_box_caption_dst, 122, 0x00},
    {edit_box_caption_dst, 123, 0x00},
    {edit_box_caption_dst, 124, 0x00},
    {edit_box_caption_dst, 125, 0x00},
    {edit_box_caption_dst, 126, 0x00},
    {edit_box_caption_dst, 127, 0x00},
};
enum EditBoxCaptionCalled : uint8_t { edit_box_caption_calls_measure, edit_box_caption_calls_delete_char };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxCaptionCall {
    EditBoxCaptionCalled called{};
    uint8_t argument_count{};
    EditBoxCaptionRef arguments[4]{};
    EditBoxCaptionRef result{};
};
inline constexpr EditBoxCaptionCall edit_box_caption_calls[] = {
    {edit_box_caption_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_caption_dst, 0}}, {-1, 0}},
    {edit_box_caption_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_caption_dst, 0}}, {-1, 0}},
    {edit_box_caption_calls_delete_char, 2, {{edit_box_caption_box, 0}, {-1, 0}}, {-1, 0}},
    {edit_box_caption_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_caption_dst, 0}}, {-1, 0}},
    {edit_box_caption_calls_measure, 4, {{-1, 0}, {-2, 0}, {-2, 0}, {edit_box_caption_dst, 0}}, {-1, 0}},
};
// End of reference cases qhpqkmvvyw.
// Reference cases, generated: set nxjktthvwq, 6 cases. Do not edit by hand.
enum EditBoxKeyBuffer : int8_t { edit_box_key_box, edit_box_key_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EditBoxKeyCase {
    const char* name{};
    EditBoxKeyRef self{};
    EditBoxKeyRef msg_ref{};
    int32_t box_width{};
    EditBoxKeyRef box_text{};
    int32_t box_length{};
    int32_t box_caret{};
    int32_t box_inset{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint8_t result{};
    /// Index into edit_box_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EditBoxKeyCase edit_box_key_cases[] = {
    {"byte e9", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 233, 1u, 0, 1},
    {"letter A", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 65, 1u, 1, 1},
    {"space", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 32, 1u, 2, 1},
    {"below space", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 31, 7u, 3, 1},
    {"top byte", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 256, 1u, 4, 1},
    {"above byte", {edit_box_key_box, 0}, {edit_box_key_msg, 0}, 0, {-1, 0}, 4, 2, 0, 0, 257, 7u, 5, 1},
};
enum EditBoxKeyCalled : uint8_t { edit_box_key_calls_insert_key, edit_box_key_calls_delete_char, edit_box_key_calls_beep, edit_box_key_calls_default_key };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditBoxKeyCall {
    EditBoxKeyCalled called{};
    uint8_t argument_count{};
    EditBoxKeyRef arguments[2]{};
    EditBoxKeyRef result{};
};
inline constexpr EditBoxKeyCall edit_box_key_calls[] = {
    {edit_box_key_calls_insert_key, 2, {{edit_box_key_box, 0}, {-1, 233}}, {-1, 0}},
    {edit_box_key_calls_insert_key, 2, {{edit_box_key_box, 0}, {-1, 65}}, {-1, 0}},
    {edit_box_key_calls_insert_key, 2, {{edit_box_key_box, 0}, {-1, 32}}, {-1, 0}},
    {edit_box_key_calls_default_key, 2, {{edit_box_key_box, 0}, {edit_box_key_msg, 0}}, {-1, 7}},
    {edit_box_key_calls_insert_key, 2, {{edit_box_key_box, 0}, {-1, 256}}, {-1, 0}},
    {edit_box_key_calls_default_key, 2, {{edit_box_key_box, 0}, {edit_box_key_msg, 0}}, {-1, 7}},
};
// End of reference cases nxjktthvwq.
// Reference cases, generated: set vjxxrywzwx, 6 cases. Do not edit by hand.
enum DialogFocusTargetBuffer : int8_t { dialog_focus_target_dialog, dialog_focus_target_kids, dialog_focus_target_a, dialog_focus_target_b, dialog_focus_target_c, dialog_focus_target_parent, dialog_focus_target_atable, dialog_focus_target_btable, dialog_focus_target_ctable, dialog_focus_target_ptable };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogFocusTargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DialogFocusTargetCase {
    const char* name{};
    DialogFocusTargetRef self{};
    DialogFocusTargetRef from{};
    uint32_t backwards{};
    DialogFocusTargetRef dialog_calls{};
    uint8_t dialog_enabled{};
    uint8_t dialog_hittable{};
    DialogFocusTargetRef dialog_parent{};
    DialogFocusTargetRef dialog_children_begin{};
    DialogFocusTargetRef dialog_children_end{};
    DialogFocusTargetRef kids_entries[3]{};
    DialogFocusTargetRef a_calls{};
    DialogFocusTargetRef b_calls{};
    DialogFocusTargetRef c_calls{};
    DialogFocusTargetRef parent_calls{};
    uint8_t parent_enabled{};
    uint32_t atable_focus{};
    uint32_t btable_focus{};
    uint32_t ctable_focus{};
    uint32_t ptable_focus{};
    DialogFocusTargetRef result{};
    /// Index into dialog_focus_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DialogFocusTargetCase dialog_focus_target_cases[] = {
    {"shown, forwards from the second child", {dialog_focus_target_dialog, 0}, {dialog_focus_target_b, 0}, 0u, {-1, 0}, 1u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_c, 0}, 0, 1},
    {"shown, backwards from the second child", {dialog_focus_target_dialog, 0}, {dialog_focus_target_b, 0}, 1u, {-1, 0}, 1u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_a, 0}, 1, 1},
    {"shown, wraps forwards to the first child", {dialog_focus_target_dialog, 0}, {dialog_focus_target_b, 0}, 0u, {-1, 0}, 1u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_a, 0}, 2, 2},
    {"shown, no child answers", {dialog_focus_target_dialog, 0}, {dialog_focus_target_b, 0}, 0u, {-1, 0}, 1u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_dialog, 0}, 4, 3},
    {"shown, from no child, backwards", {dialog_focus_target_dialog, 0}, {-1, 0}, 1u, {-1, 0}, 1u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_b, 0}, 7, 2},
    {"hidden, asks the parent forwards", {dialog_focus_target_dialog, 0}, {dialog_focus_target_b, 0}, 1u, {-1, 0}, 0u, 1u, {dialog_focus_target_parent, 0}, {dialog_focus_target_kids, 0}, {-1, 939528460}, {{dialog_focus_target_a, 0}, {dialog_focus_target_b, 0}, {dialog_focus_target_c, 0}}, {dialog_focus_target_atable, 0}, {dialog_focus_target_btable, 0}, {dialog_focus_target_ctable, 0}, {dialog_focus_target_ptable, 0}, 1u, 8900624u, 15416336u, 10342672u, 10615824u, {dialog_focus_target_parent, 0}, 9, 1},
};
enum DialogFocusTargetCalled : uint8_t { dialog_focus_target_calls_a_focus, dialog_focus_target_calls_b_focus, dialog_focus_target_calls_c_focus, dialog_focus_target_calls_parent_focus };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogFocusTargetCall {
    DialogFocusTargetCalled called{};
    uint8_t argument_count{};
    DialogFocusTargetRef arguments[3]{};
    DialogFocusTargetRef result{};
};
inline constexpr DialogFocusTargetCall dialog_focus_target_calls[] = {
    {dialog_focus_target_calls_c_focus, 3, {{dialog_focus_target_c, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {dialog_focus_target_c, 0}},
    {dialog_focus_target_calls_a_focus, 3, {{dialog_focus_target_a, 0}, {dialog_focus_target_dialog, 0}, {-1, 1}}, {dialog_focus_target_a, 0}},
    {dialog_focus_target_calls_c_focus, 3, {{dialog_focus_target_c, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {-1, 0}},
    {dialog_focus_target_calls_a_focus, 3, {{dialog_focus_target_a, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {dialog_focus_target_a, 0}},
    {dialog_focus_target_calls_c_focus, 3, {{dialog_focus_target_c, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {-1, 0}},
    {dialog_focus_target_calls_a_focus, 3, {{dialog_focus_target_a, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {-1, 0}},
    {dialog_focus_target_calls_b_focus, 3, {{dialog_focus_target_b, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {-1, 0}},
    {dialog_focus_target_calls_c_focus, 3, {{dialog_focus_target_c, 0}, {dialog_focus_target_dialog, 0}, {-1, 1}}, {-1, 0}},
    {dialog_focus_target_calls_b_focus, 3, {{dialog_focus_target_b, 0}, {dialog_focus_target_dialog, 0}, {-1, 1}}, {dialog_focus_target_b, 0}},
    {dialog_focus_target_calls_parent_focus, 3, {{dialog_focus_target_parent, 0}, {dialog_focus_target_dialog, 0}, {-1, 0}}, {dialog_focus_target_parent, 0}},
};
// End of reference cases vjxxrywzwx.
// Reference cases, generated: set mjxgpwkzjs, 2 cases. Do not edit by hand.
enum DialogClickBuffer : int8_t { dialog_click_dialog, dialog_click_table, dialog_click_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogClickRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DialogClickCase {
    const char* name{};
    DialogClickRef self{};
    DialogClickRef msg_ref{};
    DialogClickRef dialog_calls{};
    uint32_t table_contains{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint32_t result{};
    /// Index into dialog_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DialogClickCase dialog_click_cases[] = {
    {"inside", {dialog_click_dialog, 0}, {dialog_click_msg, 0}, {dialog_click_table, 0}, 8900624u, 5, 6, 1u, 0, 1},
    {"outside beeps", {dialog_click_dialog, 0}, {dialog_click_msg, 0}, {dialog_click_table, 0}, 8900624u, 500, 600, 1u, 1, 2},
};
enum DialogClickCalled : uint8_t { dialog_click_calls_contains, dialog_click_calls_beep };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogClickCall {
    DialogClickCalled called{};
    uint8_t argument_count{};
    DialogClickRef arguments[3]{};
    DialogClickRef result{};
};
inline constexpr DialogClickCall dialog_click_calls[] = {
    {dialog_click_calls_contains, 3, {{dialog_click_dialog, 0}, {-1, 5}, {-1, 6}}, {-1, 1}},
    {dialog_click_calls_contains, 3, {{dialog_click_dialog, 0}, {-1, 500}, {-1, 600}}, {-1, 0}},
    {dialog_click_calls_beep, 0, {}, {-1, 0}},
};
// End of reference cases mjxgpwkzjs.
// Reference cases, generated: set tvttmzpmqq, 5 cases. Do not edit by hand.
enum DesktopRouteBuffer : int8_t { desktop_route_desk, desktop_route_msg, desktop_route_wa, desktop_route_wb, desktop_route_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopRouteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopRouteCase {
    const char* name{};
    DesktopRouteRef self{};
    DesktopRouteRef message{};
    DesktopRouteRef desk_focus{};
    DesktopRouteRef desk_capture{};
    DesktopRouteRef desk_hover{};
    uint32_t msg_code{};
    uint32_t msg_key{};
    int32_t msg_x{};
    int32_t msg_y{};
    DesktopRouteRef wa_table{};
    DesktopRouteRef wb_table{};
    uint32_t table_focus_slot{};
    uint32_t table_enter_slot{};
    uint32_t table_leave_slot{};
    uint8_t result{};
    /// Index into desktop_route_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_route_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopRouteCase desktop_route_cases[] = {
    {"key down, focus does not take it", {desktop_route_desk, 0}, {desktop_route_msg, 0}, {desktop_route_wa, 0}, {-1, 0}, {-1, 0}, 6u, 406u, 0, 0, {desktop_route_table, 0}, {desktop_route_table, 0}, 9805072u, 8523280u, 9531152u, 0u, 0, 0, 0, 1},
    {"key up, focus takes it", {desktop_route_desk, 0}, {desktop_route_msg, 0}, {desktop_route_wa, 0}, {-1, 0}, {-1, 0}, 7u, 406u, 0, 0, {desktop_route_table, 0}, {desktop_route_table, 0}, 9805072u, 8523280u, 9531152u, 1u, 0, 0, 1, 1},
    {"move onto a new window", {desktop_route_desk, 0}, {desktop_route_msg, 0}, {-1, 0}, {-1, 0}, {desktop_route_wb, 0}, 512u, 0u, 5, 6, {desktop_route_table, 0}, {desktop_route_table, 0}, 9805072u, 8523280u, 9531152u, 1u, 0, 1, 2, 4},
    {"press gives the focus to the target", {desktop_route_desk, 0}, {desktop_route_msg, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 513u, 0u, 7, 8, {desktop_route_table, 0}, {desktop_route_table, 0}, 9805072u, 8523280u, 9531152u, 1u, 1, 0, 6, 4},
    {"press on the focus", {desktop_route_desk, 0}, {desktop_route_msg, 0}, {desktop_route_wa, 0}, {-1, 0}, {-1, 0}, 514u, 0u, 7, 8, {desktop_route_table, 0}, {desktop_route_table, 0}, 9805072u, 8523280u, 9531152u, 1u, 1, 0, 10, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopRouteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DesktopRouteChange desktop_route_changes[] = {
    {desktop_route_desk, 25, 0x12},
};
enum DesktopRouteCalled : uint8_t { desktop_route_calls_dispatch, desktop_route_calls_deepest, desktop_route_calls_window_at, desktop_route_calls_set_focus, desktop_route_calls_focus_target, desktop_route_calls_enter, desktop_route_calls_leave };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopRouteCall {
    DesktopRouteCalled called{};
    uint8_t argument_count{};
    DesktopRouteRef arguments[3]{};
    DesktopRouteRef result{};
};
inline constexpr DesktopRouteCall desktop_route_calls[] = {
    {desktop_route_calls_dispatch, 2, {{desktop_route_wa, 0}, {desktop_route_msg, 0}}, {-1, 0}},
    {desktop_route_calls_dispatch, 2, {{desktop_route_wa, 0}, {desktop_route_msg, 0}}, {-1, 1}},
    {desktop_route_calls_deepest, 3, {{desktop_route_desk, 0}, {-1, 5}, {-1, 6}}, {desktop_route_wa, 0}},
    {desktop_route_calls_leave, 1, {{desktop_route_wb, 0}}, {-1, 0}},
    {desktop_route_calls_dispatch, 2, {{desktop_route_wa, 0}, {desktop_route_msg, 0}}, {-1, 1}},
    {desktop_route_calls_enter, 1, {{desktop_route_wa, 0}}, {-1, 0}},
    {desktop_route_calls_window_at, 3, {{desktop_route_desk, 0}, {-1, 7}, {-1, 8}}, {desktop_route_wa, 0}},
    {desktop_route_calls_focus_target, 3, {{desktop_route_wa, 0}, {-1, 0}, {-1, 0}}, {desktop_route_wa, 0}},
    {desktop_route_calls_set_focus, 2, {{desktop_route_desk, 0}, {desktop_route_wa, 0}}, {-1, 0}},
    {desktop_route_calls_dispatch, 2, {{desktop_route_wa, 0}, {desktop_route_msg, 0}}, {-1, 1}},
    {desktop_route_calls_window_at, 3, {{desktop_route_desk, 0}, {-1, 7}, {-1, 8}}, {desktop_route_wa, 0}},
    {desktop_route_calls_dispatch, 2, {{desktop_route_wa, 0}, {desktop_route_msg, 0}}, {-1, 1}},
};
// End of reference cases tvttmzpmqq.
// Reference cases, generated: set jwqynktzjj, 5 cases. Do not edit by hand.
enum DesktopSetFocusBuffer : int8_t { desktop_set_focus_desk, desktop_set_focus_wa, desktop_set_focus_wb };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopSetFocusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopSetFocusCase {
    const char* name{};
    DesktopSetFocusRef self{};
    DesktopSetFocusRef window{};
    DesktopSetFocusRef desk_focus{};
    DesktopSetFocusRef desk_capture{};
    DesktopSetFocusRef desk_hover{};
    /// Index into desktop_set_focus_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_set_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopSetFocusCase desktop_set_focus_cases[] = {
    {"focus to a window", {desktop_set_focus_desk, 0}, {desktop_set_focus_wa, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 2, 0, 1},
    {"focus moves", {desktop_set_focus_desk, 0}, {desktop_set_focus_wa, 0}, {desktop_set_focus_wb, 0}, {-1, 0}, {-1, 0}, 2, 1, 1, 2},
    {"focus cleared", {desktop_set_focus_desk, 0}, {-1, 0}, {desktop_set_focus_wb, 0}, {-1, 0}, {-1, 0}, 3, 2, 3, 1},
    {"focus already there", {desktop_set_focus_desk, 0}, {desktop_set_focus_wa, 0}, {desktop_set_focus_wa, 0}, {-1, 0}, {-1, 0}, 5, 0, 4, 0},
    {"nothing to nothing", {desktop_set_focus_desk, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 5, 0, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopSetFocusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DesktopSetFocusChange desktop_set_focus_changes[] = {
    {desktop_set_focus_desk, 17, 0x11},
    {desktop_set_focus_desk, 19, 0x38},
    {desktop_set_focus_desk, 17, 0x11},
    {desktop_set_focus_desk, 17, 0x00},
    {desktop_set_focus_desk, 19, 0x00},
};
enum DesktopSetFocusCalled : uint8_t { desktop_set_focus_calls_dispatch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopSetFocusCall {
    DesktopSetFocusCalled called{};
    uint8_t argument_count{};
    DesktopSetFocusRef arguments[2]{};
    DesktopSetFocusRef result{};
};
inline constexpr DesktopSetFocusCall desktop_set_focus_calls[] = {
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wa, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wb, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wa, 0}, {-2, 0}}, {-1, 1}},
    {desktop_set_focus_calls_dispatch, 2, {{desktop_set_focus_wb, 0}, {-2, 0}}, {-1, 1}},
};
// End of reference cases jwqynktzjj.
// Reference cases, generated: set pwvqmjtysm, 4 cases. Do not edit by hand.
enum DesktopDestroyOwnedBuffer : int8_t { desktop_destroy_owned_desk, desktop_destroy_owned_tops, desktop_destroy_owned_wa, desktop_destroy_owned_wb, desktop_destroy_owned_wc, desktop_destroy_owned_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopDestroyOwnedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopDestroyOwnedCase {
    const char* name{};
    DesktopDestroyOwnedRef self{};
    DesktopDestroyOwnedRef desk_begin{};
    DesktopDestroyOwnedRef desk_end{};
    DesktopDestroyOwnedRef tops_items[3]{};
    DesktopDestroyOwnedRef wa_table{};
    uint8_t wa_owned{};
    DesktopDestroyOwnedRef wb_table{};
    uint8_t wb_owned{};
    DesktopDestroyOwnedRef wc_table{};
    uint8_t wc_owned{};
    uint32_t table_destroy_slot{};
    /// Index into desktop_destroy_owned_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_destroy_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopDestroyOwnedCase desktop_destroy_owned_cases[] = {
    {"the last window is owned", {desktop_destroy_owned_desk, 0}, {desktop_destroy_owned_tops, 0}, {desktop_destroy_owned_tops, 12}, {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}}, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 1u, 8523280u, 0, 1, 0, 4},
    {"no window is owned", {desktop_destroy_owned_desk, 0}, {desktop_destroy_owned_tops, 0}, {desktop_destroy_owned_tops, 12}, {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}}, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 0u, 8523280u, 1, 0, 4, 3},
    {"one window, owned", {desktop_destroy_owned_desk, 0}, {desktop_destroy_owned_tops, 0}, {desktop_destroy_owned_tops, 4}, {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}}, {desktop_destroy_owned_table, 0}, 1u, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 0u, 8523280u, 1, 1, 7, 2},
    {"two windows, the second owned", {desktop_destroy_owned_desk, 0}, {desktop_destroy_owned_tops, 0}, {desktop_destroy_owned_tops, 8}, {{desktop_destroy_owned_wa, 0}, {desktop_destroy_owned_wb, 0}, {desktop_destroy_owned_wc, 0}}, {desktop_destroy_owned_table, 0}, 0u, {desktop_destroy_owned_table, 0}, 1u, {desktop_destroy_owned_table, 0}, 0u, 8523280u, 2, 1, 9, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopDestroyOwnedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DesktopDestroyOwnedChange desktop_destroy_owned_changes[] = {
    {desktop_destroy_owned_desk, 36, 0x08},
    {desktop_destroy_owned_desk, 36, 0x00},
    {desktop_destroy_owned_desk, 36, 0x04},
};
enum DesktopDestroyOwnedCalled : uint8_t { desktop_destroy_owned_calls_teardown, desktop_destroy_owned_calls_delete_window, desktop_destroy_owned_calls_clean_children };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopDestroyOwnedCall {
    DesktopDestroyOwnedCalled called{};
    uint8_t argument_count{};
    DesktopDestroyOwnedRef arguments[2]{};
    DesktopDestroyOwnedRef result{};
};
inline constexpr DesktopDestroyOwnedCall desktop_destroy_owned_calls[] = {
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wc, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window, 2, {{desktop_destroy_owned_wc, 0}, {-1, 1}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wc, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window, 2, {{desktop_destroy_owned_wa, 0}, {-1, 1}}, {-1, 0}},
    {desktop_destroy_owned_calls_teardown, 1, {{desktop_destroy_owned_wb, 0}}, {-1, 0}},
    {desktop_destroy_owned_calls_delete_window, 2, {{desktop_destroy_owned_wb, 0}, {-1, 1}}, {-1, 0}},
    {desktop_destroy_owned_calls_clean_children, 1, {{desktop_destroy_owned_wa, 0}}, {-1, 0}},
};
// End of reference cases pwvqmjtysm.
// Reference cases, generated: set gpxjqnrqgz, 1 case. Do not edit by hand.
enum CheckBoxRightUpBuffer : int8_t { check_box_right_up_widget, check_box_right_up_table, check_box_right_up_event };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxRightUpRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CheckBoxRightUpCase {
    const char* name{};
    CheckBoxRightUpRef box{};
    CheckBoxRightUpRef message{};
    CheckBoxRightUpRef widget_calls{};
    uint32_t table_release{};
    /// Index into check_box_right_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CheckBoxRightUpCase check_box_right_up_cases[] = {
    {"forwards the event", {check_box_right_up_widget, 0}, {check_box_right_up_event, 0}, {check_box_right_up_table, 0}, 10742032u, 0, 1},
};
enum CheckBoxRightUpCalled : uint8_t { check_box_right_up_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxRightUpCall {
    CheckBoxRightUpCalled called{};
    uint8_t argument_count{};
    CheckBoxRightUpRef arguments[2]{};
    CheckBoxRightUpRef result{};
};
inline constexpr CheckBoxRightUpCall check_box_right_up_calls[] = {
    {check_box_right_up_calls_release, 2, {{check_box_right_up_widget, 0}, {check_box_right_up_event, 0}}, {-1, 7}},
};
// End of reference cases gpxjqnrqgz.
// Reference cases, generated: set gpnwjwwjvz, 8 cases. Do not edit by hand.
enum DialogClassNameBuffer : int8_t { dialog_class_name_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DialogClassNameCase {
    const char* name{};
    DialogClassNameRef class_name{};
    uint32_t result{};
};
inline constexpr DialogClassNameCase dialog_class_name_cases[] = {
    {"exact", {dialog_class_name_text, 0}, 1u},
    {"longer", {dialog_class_name_text, 0}, 4294967040u},
    {"shorter", {dialog_class_name_text, 0}, 0u},
    {"lower", {dialog_class_name_text, 0}, 4294967040u},
    {"empty", {dialog_class_name_text, 0}, 0u},
    {"after", {dialog_class_name_text, 0}, 4294967040u},
    {"before", {dialog_class_name_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};
// End of reference cases gpnwjwwjvz.
// Reference cases, generated: set hqmpptjxpj, 2 cases. Do not edit by hand.
enum FrameReleaseBuffer : int8_t { frame_release_frame };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameReleaseCase {
    const char* name{};
    FrameReleaseRef self{};
    uint8_t frame_dragging{};
    int32_t frame_anchor_x{};
    uint8_t result{};
    /// Index into frame_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameReleaseCase frame_release_cases[] = {
    {"dragging", {frame_release_frame, 0}, 1u, 40, 1u, 0, 1, 0, 1},
    {"not dragging", {frame_release_frame, 0}, 0u, 40, 1u, 1, 0, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FrameReleaseChange frame_release_changes[] = {
    {frame_release_frame, 154, 0x00},
};
enum FrameReleaseCalled : uint8_t { frame_release_calls_release_capture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameReleaseCall {
    FrameReleaseCalled called{};
    uint8_t argument_count{};
    FrameReleaseRef arguments[1]{};
    FrameReleaseRef result{};
};
inline constexpr FrameReleaseCall frame_release_calls[] = {
    {frame_release_calls_release_capture, 0, {}, {-1, 0}},
    {frame_release_calls_release_capture, 0, {}, {-1, 0}},
};
// End of reference cases hqmpptjxpj.
// Reference cases, generated: set mwzyqxhgsy, 2 cases. Do not edit by hand.
enum FrameMinimizeBuffer : int8_t { frame_minimize_frame };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameMinimizeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameMinimizeCase {
    const char* name{};
    FrameMinimizeRef self{};
    int32_t frame_left{};
    int32_t frame_top{};
    int32_t frame_width{};
    int32_t frame_height{};
    int32_t frame_state{};
    int32_t frame_count{};
    int32_t frame_stored[8]{};
    uint8_t frame_filled{};
    /// Index into frame_minimize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_minimize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameMinimizeCase frame_minimize_cases[] = {
    {"open", {frame_minimize_frame, 0}, 100, 110, 120, 130, 1, 3, {11, 12, 13, 14, 21, 22, 23, 24}, 0u, 0, 8, 0, 3},
    {"already minimised", {frame_minimize_frame, 0}, 100, 110, 120, 130, 2, 3, {11, 12, 13, 14, 21, 22, 23, 24}, 1u, 8, 0, 3, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameMinimizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FrameMinimizeChange frame_minimize_changes[] = {
    {frame_minimize_frame, 4, 0x15},
    {frame_minimize_frame, 8, 0x16},
    {frame_minimize_frame, 60, 0x02},
    {frame_minimize_frame, 121, 0x64},
    {frame_minimize_frame, 125, 0x6e},
    {frame_minimize_frame, 129, 0x78},
    {frame_minimize_frame, 133, 0x82},
    {frame_minimize_frame, 153, 0x01},
};
enum FrameMinimizeCalled : uint8_t { frame_minimize_calls_set_width, frame_minimize_calls_set_height, frame_minimize_calls_children };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameMinimizeCall {
    FrameMinimizeCalled called{};
    uint8_t argument_count{};
    FrameMinimizeRef arguments[2]{};
    FrameMinimizeRef result{};
};
inline constexpr FrameMinimizeCall frame_minimize_calls[] = {
    {frame_minimize_calls_set_width, 2, {{frame_minimize_frame, 0}, {-1, 23}}, {-1, 0}},
    {frame_minimize_calls_set_height, 2, {{frame_minimize_frame, 0}, {-1, 24}}, {-1, 0}},
    {frame_minimize_calls_children, 1, {{frame_minimize_frame, 0}}, {-1, 0}},
};
// End of reference cases mwzyqxhgsy.
// Reference cases, generated: set qgrqstzgws, 2 cases. Do not edit by hand.
enum FrameRestoreBuffer : int8_t { frame_restore_frame };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameRestoreRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameRestoreCase {
    const char* name{};
    FrameRestoreRef self{};
    int32_t frame_left{};
    int32_t frame_top{};
    int32_t frame_width{};
    int32_t frame_height{};
    int32_t frame_state{};
    int32_t frame_count{};
    int32_t frame_stored[8]{};
    uint8_t frame_filled{};
    /// Index into frame_restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_restore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameRestoreCase frame_restore_cases[] = {
    {"minimised", {frame_restore_frame, 0}, 100, 110, 120, 130, 2, 3, {11, 12, 13, 14, 21, 22, 23, 24}, 1u, 0, 8, 0, 3},
    {"already open", {frame_restore_frame, 0}, 100, 110, 120, 130, 1, 3, {11, 12, 13, 14, 21, 22, 23, 24}, 0u, 8, 0, 3, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameRestoreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FrameRestoreChange frame_restore_changes[] = {
    {frame_restore_frame, 4, 0x0b},
    {frame_restore_frame, 8, 0x0c},
    {frame_restore_frame, 60, 0x01},
    {frame_restore_frame, 137, 0x64},
    {frame_restore_frame, 141, 0x6e},
    {frame_restore_frame, 145, 0x78},
    {frame_restore_frame, 149, 0x82},
    {frame_restore_frame, 153, 0x00},
};
enum FrameRestoreCalled : uint8_t { frame_restore_calls_set_width, frame_restore_calls_set_height, frame_restore_calls_children };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameRestoreCall {
    FrameRestoreCalled called{};
    uint8_t argument_count{};
    FrameRestoreRef arguments[2]{};
    FrameRestoreRef result{};
};
inline constexpr FrameRestoreCall frame_restore_calls[] = {
    {frame_restore_calls_set_width, 2, {{frame_restore_frame, 0}, {-1, 13}}, {-1, 0}},
    {frame_restore_calls_set_height, 2, {{frame_restore_frame, 0}, {-1, 14}}, {-1, 0}},
    {frame_restore_calls_children, 1, {{frame_restore_frame, 0}}, {-1, 0}},
};
// End of reference cases qgrqstzgws.
// Reference cases, generated: set yqtvthmyrm, 3 cases. Do not edit by hand.
enum FrameDragBuffer : int8_t { frame_drag_frame, frame_drag_table, frame_drag_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameDragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameDragCase {
    const char* name{};
    FrameDragRef self{};
    FrameDragRef msg_ref{};
    FrameDragRef frame_calls{};
    uint8_t frame_dragging{};
    int32_t frame_anchor_x{};
    int32_t frame_anchor_y{};
    uint32_t table_contains{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into frame_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into frame_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameDragCase frame_drag_cases[] = {
    {"press inside", {frame_drag_frame, 0}, {frame_drag_msg, 0}, {frame_drag_table, 0}, 0u, 3, 4, 8900624u, 31, 41, 1u, 0, 3, 0, 2},
    {"press outside", {frame_drag_frame, 0}, {frame_drag_msg, 0}, {frame_drag_table, 0}, 0u, 3, 4, 8900624u, 31, 41, 1u, 3, 0, 2, 1},
    {"no message", {frame_drag_frame, 0}, {-1, 0}, {frame_drag_table, 0}, 0u, 0, 0, 8900624u, 0, 0, 0u, 3, 0, 3, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FrameDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FrameDragChange frame_drag_changes[] = {
    {frame_drag_frame, 154, 0x01},
    {frame_drag_frame, 155, 0x1f},
    {frame_drag_frame, 159, 0x29},
};
enum FrameDragCalled : uint8_t { frame_drag_calls_contains, frame_drag_calls_capture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameDragCall {
    FrameDragCalled called{};
    uint8_t argument_count{};
    FrameDragRef arguments[3]{};
    FrameDragRef result{};
};
inline constexpr FrameDragCall frame_drag_calls[] = {
    {frame_drag_calls_contains, 3, {{frame_drag_frame, 0}, {-1, 31}, {-1, 41}}, {-1, 1}},
    {frame_drag_calls_capture, 1, {{frame_drag_frame, 0}}, {-1, 0}},
    {frame_drag_calls_contains, 3, {{frame_drag_frame, 0}, {-1, 31}, {-1, 41}}, {-1, 0}},
};
// End of reference cases yqtvthmyrm.
// Reference cases, generated: set ptrnnqjkqv, 22 cases. Do not edit by hand.
enum WindowDispatchBuffer : int8_t { window_dispatch_window, window_dispatch_message, window_dispatch_ops };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowDispatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WindowDispatchCase {
    const char* name{};
    WindowDispatchRef self{};
    WindowDispatchRef event{};
    WindowDispatchRef window_table{};
    int32_t message_code{};
    uint32_t ops_draw{};
    uint32_t ops_reserved_2{};
    uint32_t ops_reserved_3{};
    uint32_t ops_focus_gained{};
    uint32_t ops_focus_lost{};
    uint32_t ops_key_down{};
    uint32_t ops_key_up{};
    uint32_t ops_mouse_move{};
    uint32_t ops_left_down{};
    uint32_t ops_left_up{};
    uint32_t ops_left_double{};
    uint32_t ops_right_down{};
    uint32_t ops_right_up{};
    uint32_t ops_right_double{};
    uint32_t ops_middle_down{};
    uint32_t ops_middle_up{};
    uint32_t ops_middle_double{};
    uint32_t ops_wheel{};
    uint8_t result{};
    /// Index into window_dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WindowDispatchCase window_dispatch_cases[] = {
    {"code 1", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 1, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 0, 1},
    {"code 2", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 2, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 1, 1},
    {"code 3", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 3, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 2, 1},
    {"code 4", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 4, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 3, 1},
    {"code 5", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 5, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 4, 1},
    {"code 6", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 6, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 5, 1},
    {"code 7", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 7, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 6, 1},
    {"code 512", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 512, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 7, 1},
    {"code 513", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 513, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 8, 1},
    {"code 514", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 514, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 9, 1},
    {"code 515", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 515, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 10, 1},
    {"code 516", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 516, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 11, 1},
    {"code 517", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 517, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 12, 1},
    {"code 518", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 518, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 13, 1},
    {"code 519", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 519, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 14, 1},
    {"code 520", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 520, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 15, 1},
    {"code 521", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 521, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 16, 1},
    {"code 522", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 522, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 1u, 17, 1},
    {"code 0", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 0, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 0u, 18, 0},
    {"code 8", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 8, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 0u, 18, 0},
    {"code 511", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 511, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 0u, 18, 0},
    {"code 523", {window_dispatch_window, 0}, {window_dispatch_message, 0}, {window_dispatch_ops, 0}, 523, 8900624u, 15416336u, 10342672u, 10615824u, 9348112u, 10551056u, 11516176u, 9720336u, 9111312u, 16726288u, 9564432u, 14372880u, 11035408u, 14123536u, 16581392u, 8862736u, 12852496u, 15656976u, 0u, 18, 0},
};
enum WindowDispatchCalled : uint8_t { window_dispatch_calls_draw, window_dispatch_calls_reserved_2, window_dispatch_calls_reserved_3, window_dispatch_calls_focus_gained, window_dispatch_calls_focus_lost, window_dispatch_calls_key_down, window_dispatch_calls_key_up, window_dispatch_calls_mouse_move, window_dispatch_calls_left_down, window_dispatch_calls_left_up, window_dispatch_calls_left_double, window_dispatch_calls_right_down, window_dispatch_calls_right_up, window_dispatch_calls_right_double, window_dispatch_calls_middle_down, window_dispatch_calls_middle_up, window_dispatch_calls_middle_double, window_dispatch_calls_wheel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowDispatchCall {
    WindowDispatchCalled called{};
    uint8_t argument_count{};
    WindowDispatchRef arguments[2]{};
    WindowDispatchRef result{};
};
inline constexpr WindowDispatchCall window_dispatch_calls[] = {
    {window_dispatch_calls_draw, 1, {{window_dispatch_window, 0}}, {-1, 1}},
    {window_dispatch_calls_reserved_2, 1, {{window_dispatch_window, 0}}, {-1, 1}},
    {window_dispatch_calls_reserved_3, 1, {{window_dispatch_window, 0}}, {-1, 1}},
    {window_dispatch_calls_focus_gained, 1, {{window_dispatch_window, 0}}, {-1, 1}},
    {window_dispatch_calls_focus_lost, 1, {{window_dispatch_window, 0}}, {-1, 1}},
    {window_dispatch_calls_key_down, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_key_up, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_mouse_move, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_left_down, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_left_up, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_left_double, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_right_down, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_right_up, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_right_double, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_middle_down, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_middle_up, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_middle_double, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
    {window_dispatch_calls_wheel, 2, {{window_dispatch_window, 0}, {window_dispatch_message, 0}}, {-1, 1}},
};
// End of reference cases ptrnnqjkqv.
// Reference cases, generated: set hxnvsgzwgp, 3 cases. Do not edit by hand.
enum PanelFocusBuffer : int8_t { panel_focus_panel, panel_focus_kids, panel_focus_first, panel_focus_second, panel_focus_third, panel_focus_table, panel_focus_other };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelFocusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PanelFocusCase {
    const char* name{};
    PanelFocusRef self{};
    PanelFocusRef from{};
    uint32_t backwards{};
    PanelFocusRef panel_begin{};
    PanelFocusRef panel_end{};
    PanelFocusRef kids_items[3]{};
    PanelFocusRef first_table{};
    PanelFocusRef second_table{};
    PanelFocusRef third_table{};
    uint32_t table_focus_slot{};
    PanelFocusRef result{};
    /// Index into panel_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PanelFocusCase panel_focus_cases[] = {
    {"forwards wraps to the first", {panel_focus_panel, 0}, {panel_focus_third, 0}, 0u, {panel_focus_kids, 0}, {panel_focus_kids, 12}, {{panel_focus_first, 0}, {panel_focus_second, 0}, {panel_focus_third, 0}}, {panel_focus_table, 0}, {panel_focus_table, 0}, {panel_focus_table, 0}, 9805072u, {panel_focus_first, 0}, 0, 1},
    {"backwards before the second", {panel_focus_panel, 0}, {panel_focus_second, 0}, 1u, {panel_focus_kids, 0}, {panel_focus_kids, 12}, {{panel_focus_first, 0}, {panel_focus_second, 0}, {panel_focus_third, 0}}, {panel_focus_table, 0}, {panel_focus_table, 0}, {panel_focus_table, 0}, 9805072u, {panel_focus_first, 0}, 1, 1},
    {"nobody takes it, forwards", {panel_focus_panel, 0}, {panel_focus_second, 0}, 0u, {panel_focus_kids, 0}, {panel_focus_kids, 12}, {{panel_focus_first, 0}, {panel_focus_second, 0}, {panel_focus_third, 0}}, {panel_focus_table, 0}, {panel_focus_table, 0}, {panel_focus_table, 0}, 9805072u, {panel_focus_other, 0}, 2, 4},
};
enum PanelFocusCalled : uint8_t { panel_focus_calls_child_focus, panel_focus_calls_fallback };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelFocusCall {
    PanelFocusCalled called{};
    uint8_t argument_count{};
    PanelFocusRef arguments[3]{};
    PanelFocusRef result{};
};
inline constexpr PanelFocusCall panel_focus_calls[] = {
    {panel_focus_calls_child_focus, 3, {{panel_focus_first, 0}, {panel_focus_panel, 0}, {-1, 0}}, {panel_focus_first, 0}},
    {panel_focus_calls_child_focus, 3, {{panel_focus_first, 0}, {panel_focus_panel, 0}, {-1, 1}}, {panel_focus_first, 0}},
    {panel_focus_calls_child_focus, 3, {{panel_focus_third, 0}, {panel_focus_panel, 0}, {-1, 0}}, {-1, 0}},
    {panel_focus_calls_child_focus, 3, {{panel_focus_first, 0}, {panel_focus_panel, 0}, {-1, 0}}, {-1, 0}},
    {panel_focus_calls_child_focus, 3, {{panel_focus_second, 0}, {panel_focus_panel, 0}, {-1, 0}}, {-1, 0}},
    {panel_focus_calls_fallback, 3, {{panel_focus_panel, 0}, {panel_focus_second, 0}, {-1, 0}}, {panel_focus_other, 0}},
};
// End of reference cases hxnvsgzwgp.
// Reference cases, generated: set rgrkgggpnz, 3 cases. Do not edit by hand.
enum SelectPageBuffer : int8_t { select_page_pages, select_page_first, select_page_second };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectPageCase {
    SelectPageRef self{};
    SelectPageRef new_page{};
    SelectPageRef pages_selected{};
    uint8_t first_visible{};
    uint8_t second_visible{};
    /// Index into select_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SelectPageCase select_page_cases[] = {
    {{select_page_pages, 0}, {select_page_second, 0}, {select_page_first, 0}, 1u, 0u, 0, 3},
    {{select_page_pages, 0}, {-1, 0}, {select_page_first, 0}, 1u, 0u, 3, 3},
    {{select_page_pages, 0}, {select_page_first, 0}, {select_page_first, 0}, 1u, 0u, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SelectPageChange select_page_changes[] = {
    {select_page_pages, 122, 0x12},
    {select_page_first, 20, 0x00},
    {select_page_second, 20, 0x01},
    {select_page_pages, 122, 0x00},
    {select_page_pages, 124, 0x00},
    {select_page_first, 20, 0x00},
};
// End of reference cases rgrkgggpnz.
// Reference cases, generated: set vjwqyynhnr, 6 cases. Do not edit by hand.
enum PageForBuffer : int8_t { page_for_pages, page_for_slots, page_for_pairs, page_for_p1, page_for_t1, page_for_p2, page_for_t2 };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageForRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageForCase {
    const char* name{};
    PageForRef self{};
    PageForRef tab{};
    PageForRef pages_begin{};
    PageForRef pages_end{};
    PageForRef slots_pairs[3]{};
    PageForRef pairs_links[4]{};
    PageForRef result{};
};
inline constexpr PageForCase page_for_cases[] = {
    {"the first tab", {page_for_pages, 0}, {page_for_t1, 0}, {page_for_slots, 0}, {page_for_slots, 12}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {page_for_p1, 0}},
    {"the third entry's tab", {page_for_pages, 0}, {page_for_t2, 0}, {page_for_slots, 0}, {page_for_slots, 12}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {page_for_p2, 0}},
    {"no tab", {page_for_pages, 0}, {-1, 0}, {page_for_slots, 0}, {page_for_slots, 12}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {-1, 0}},
    {"a page is not a tab", {page_for_pages, 0}, {page_for_p1, 0}, {page_for_slots, 0}, {page_for_slots, 12}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {-1, 0}},
    {"past the end", {page_for_pages, 0}, {page_for_t2, 0}, {page_for_slots, 0}, {page_for_slots, 8}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {-1, 0}},
    {"an empty list", {page_for_pages, 0}, {page_for_t1, 0}, {page_for_slots, 0}, {page_for_slots, 0}, {{page_for_pairs, 0}, {-1, 0}, {page_for_pairs, 8}}, {{page_for_p1, 0}, {page_for_t1, 0}, {page_for_p2, 0}, {page_for_t2, 0}}, {-1, 0}},
};
// End of reference cases vjwqyynhnr.
// Reference cases, generated: set mxrzxgrkmz, 5 cases. Do not edit by hand.
struct SingleEditTakesCase {
    const char* name{};
    uint32_t self{};
    int32_t key{};
    uint8_t result{};
};
inline constexpr SingleEditTakesCase single_edit_takes_cases[] = {
    {"below space", 0u, 31, 0u},
    {"space", 0u, 32, 1u},
    {"top byte", 0u, 255, 1u},
    {"one past the byte", 0u, 256, 0u},
    {"delete", 0u, 398, 0u},
};
// End of reference cases mxrzxgrkmz.
// Reference cases, generated: set jgzsqtswkq, 3 cases. Do not edit by hand.
enum WindowDefaultKeyBuffer : int8_t { window_default_key_window, window_default_key_parent, window_default_key_table, window_default_key_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowDefaultKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WindowDefaultKeyCase {
    const char* name{};
    WindowDefaultKeyRef self{};
    WindowDefaultKeyRef msg_ref{};
    WindowDefaultKeyRef window_calls{};
    WindowDefaultKeyRef window_parent{};
    WindowDefaultKeyRef parent_calls{};
    uint32_t table_focus{};
    uint32_t table_key_down{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into window_default_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WindowDefaultKeyCase window_default_key_cases[] = {
    {"code 0x197 with a parent", {window_default_key_window, 0}, {window_default_key_msg, 0}, {window_default_key_table, 0}, {window_default_key_parent, 0}, {window_default_key_table, 0}, 15416336u, 8900624u, 6, 407, 5u, 0, 1},
    {"code 13 with a parent", {window_default_key_window, 0}, {window_default_key_msg, 0}, {window_default_key_table, 0}, {window_default_key_parent, 0}, {window_default_key_table, 0}, 15416336u, 8900624u, 6, 13, 5u, 1, 1},
    {"code 0x197 without a parent", {window_default_key_window, 0}, {window_default_key_msg, 0}, {window_default_key_table, 0}, {-1, 0}, {-1, 0}, 15416336u, 8900624u, 6, 407, 939528960u, 2, 0},
};
enum WindowDefaultKeyCalled : uint8_t { window_default_key_calls_parent_key_down, window_default_key_calls_focus_target, window_default_key_calls_key_is_down, window_default_key_calls_set_focus };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowDefaultKeyCall {
    WindowDefaultKeyCalled called{};
    uint8_t argument_count{};
    WindowDefaultKeyRef arguments[2]{};
    WindowDefaultKeyRef result{};
};
inline constexpr WindowDefaultKeyCall window_default_key_calls[] = {
    {window_default_key_calls_parent_key_down, 2, {{window_default_key_parent, 0}, {window_default_key_msg, 0}}, {-1, 5}},
    {window_default_key_calls_parent_key_down, 2, {{window_default_key_parent, 0}, {window_default_key_msg, 0}}, {-1, 5}},
};
// End of reference cases jgzsqtswkq.
// clang-format on

// ===========================================================================
// Window state, shown and text

void check_window_state(const ToolkitAccess& access) {
    for (const SelectStateCase& c : select_state_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow)};
        const Blocks b = make_blocks(sizes, 1);
        auto& window = record<KingdomsWindow>(b.at[select_state_window]);
        window.state_index = c.window_current;
        window.state_count = c.window_count;
        Image after = snapshot(b.at[0], sizeof(KingdomsWindow));
        apply_changes(
            after, select_state_changes, c.first_change, c.change_count, select_state_window
        );
        ops::window_set_state(&window, c.index, access);
        expect(
            same_bytes(b.at[0], after, sizeof(KingdomsWindow)), "set state", "the window's bytes"
        );
    }
}

void check_window_shown(const ToolkitAccess& access) {
    for (const ShownCase& c : shown_cases) {
        reset_arena();
        const uint32_t sizes[] = {
            sizeof(KingdomsWindow), sizeof(KingdomsWindow), sizeof(KingdomsWindow)
        };
        const Blocks b = make_blocks(sizes, 3);
        auto& window = record<KingdomsWindow>(b.at[shown_window]);
        auto& parent = record<KingdomsWindow>(b.at[shown_parent]);
        auto& root = record<KingdomsWindow>(b.at[shown_root]);
        window.enabled = c.window_visible;
        window.parent = ref_of(b, c.window_parent);
        parent.enabled = c.parent_visible;
        parent.parent = ref_of(b, c.parent_parent);
        root.enabled = c.root_visible;
        expect(ops::window_is_shown(&window, access) == (c.result != 0), "shown", "the answer");
    }
}

void check_state_text(const ToolkitAccess& access) {
    // The texts the recorded cases passed.
    const char* const sources[] = {"Hi", "", "A", nullptr, "Hi", "Hi"};
    static_assert(
        sizeof sources / sizeof sources[0] == sizeof state_text_cases / sizeof state_text_cases[0]
    );
    for (std::size_t n = 0; n < sizeof state_text_cases / sizeof state_text_cases[0]; ++n) {
        const StateTextCase& c = state_text_cases[n];
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow), 12, 8};
        const Blocks b = make_blocks(sizes, 3);
        auto& window = record<KingdomsWindow>(b.at[state_text_window]);
        window.state_count = c.window_count;
        window.text_begin = ref_of(b, c.window_texts);
        window.text_end = window.text_begin + 12;
        std::memcpy(arena_byte(nullptr, b.at[state_text_row]), c.row_handles, 12);
        char* text = nullptr;
        if (c.text.buffer >= 0) {
            text = reinterpret_cast<char*>(arena_byte(nullptr, b.at[state_text_src]));
            std::memcpy(text, sources[n], std::strlen(sources[n]) + 1);
        }
        Image after = snapshot(b.at[state_text_row], 12);
        apply_changes(after, state_text_changes, c.first_change, c.change_count, state_text_row);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const StateTextCall& call = state_text_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            push(
                call.called == state_text_calls_release_text ? Hook::release_text
                                                             : Hook::create_text,
                call.argument_count,
                args,
                value_of(b, call.result)
            );
        }
        ops::window_set_state_text(&window, c.state, text, c.style, access);
        end_script();
        expect(same_bytes(b.at[state_text_row], after, 12), c.name, "the text row");
    }
}

void check_draw_background(const ToolkitAccess& access) {
    for (const DrawBackgroundCase& c : draw_background_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow), 4, sizeof(KingdomsWindow)};
        const Blocks b = make_blocks(sizes, 3);
        auto& window = record<KingdomsWindow>(b.at[draw_background_window]);
        window.enabled = c.window_visible;
        window.brush_id = c.window_brush;
        window.state_count = c.window_count;
        window.frame_begin = ref_of(b, c.window_images);
        window.frame_end = window.frame_begin + 4;
        window.parent = ref_of(b, c.window_parent);
        std::memcpy(arena_byte(nullptr, b.at[draw_background_frames]), &c.frames_id, 4);
        record<KingdomsWindow>(b.at[draw_background_parent]).enabled = c.parent_visible;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DrawBackgroundCall& call = draw_background_calls[k];
            int64_t args[5];
            for (int32_t i = 0; i < 5; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            push(
                call.called == draw_background_calls_draw ? Hook::draw_image : Hook::fill_color,
                5,
                args,
                0
            );
        }
        const bool drawn = ops::window_draw_background(&window, ToolkitAccess::codes(), access);
        end_script();
        expect(drawn == (c.result != 0), c.name, "the draw's answer");
    }
}

// ===========================================================================
// Buttons

template <class Case, std::size_t N, class Call, std::size_t M, class Change, std::size_t K>
void replay_release(
    const ToolkitAccess& base,
    const Case (&cases)[N],
    const Call (&calls)[M],
    const Change (&changes)[K],
    const oa::boneyards::PressRule& rule
) {
    for (const Case& c : cases) {
        reset_arena();
        const uint32_t sizes[] = {
            sizeof(KingdomsWindow), 64, sizeof(KingdomsWindow), 64, 16, sizeof(WindowMessage)
        };
        const Blocks b = make_blocks(sizes, 6);
        const oa_ref32 desk = make_desktop();
        ToolkitAccess access(base.store(), scripted_hooks(), desk);
        auto& button = record<KingdomsWindow>(b.at[0]);
        button.parent = ref_of(b, c.button_parent);
        button.state_index = c.button_state;
        button.state_count = c.button_count;
        button.sound_begin = ref_of(b, c.button_sounds);
        button.sound_end = button.sound_begin + 16;
        std::memcpy(arena_byte(nullptr, b.at[4]), c.sounds_handles, 16);
        auto& msg = record<WindowMessage>(b.at[5]);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        Image after = snapshot(b.at[0], sizeof(KingdomsWindow));
        apply_changes(after, changes, c.first_change, c.change_count, 0);
        begin_script(c.name);
        bool released = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const Call& call = calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            switch (static_cast<int32_t>(call.called)) {
            case 0: // the capture's release
                released = true;
                break;
            case 1:
                push(Hook::contains, 3, args, value_of(b, call.result));
                break;
            case 2:
                push(Hook::play_sound, 1, args, 0);
                break;
            default:
                push(Hook::notify, 1, args, 0);
                break;
            }
        }
        const WindowMessage* message = c.msg_ref.buffer < 0 ? nullptr : &msg;
        g_note_source = b.at[0];
        const bool handled = ops::button_left_up(&button, message, rule, access);
        g_note_source = 0;
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the release's answer");
        expect(capture_released(desk) == released, c.name, "the capture's release");
        expect(same_bytes(b.at[0], after, sizeof(KingdomsWindow)), c.name, "the button's bytes");
    }
}

void check_button_release(const ToolkitAccess& access) {
    replay_release(
        access,
        anim_button_release_cases,
        anim_button_release_calls,
        anim_button_release_changes,
        toolkit_rules::anim_button_press_rule
    );
    replay_release(
        access,
        button_release_cases,
        button_release_calls,
        button_release_changes,
        toolkit_rules::button_press_rule
    );
}

// ===========================================================================
// Sliders

void check_slider_init(const ToolkitAccess& base) {
    for (const SliderConstructCase& c : slider_construct_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsSlider)};
        const Blocks b = make_blocks(sizes, 1);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& slider = record<KingdomsSlider>(b.at[0]);
        slider.maximum = c.store_maximum;
        slider.value = c.store_value;
        slider.step = c.store_step;
        slider.track_start = c.store_track_start;
        slider.track_end = c.store_track_end;
        slider.repeat_count = c.store_repeat_count;
        slider.repeat_delay = c.store_repeat_delay;
        Image after = snapshot(b.at[0], sizeof(KingdomsSlider));
        apply_changes(after, slider_construct_changes, c.first_change, c.change_count, 0);
        // The call table the program stored is the first word the case changed.
        CallTable table{};
        std::memcpy(&table.table, after.bytes, sizeof table.table);
        begin_script(c.name);
        int32_t states = -1;
        int32_t state = -1;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const SliderConstructCall& call = slider_construct_calls[k];
            if (call.called == slider_construct_calls_base) {
                const int64_t args[] = {value_of(b, call.arguments[0])};
                push(Hook::construct_window, 1, args, 0);
            } else if (call.called == slider_construct_calls_states) {
                states = static_cast<int32_t>(call.arguments[1].offset);
            } else {
                state = static_cast<int32_t>(call.arguments[1].offset);
            }
        }
        ops::slider_init(
            &slider,
            &table,
            toolkit_rules::slider_initial_range,
            toolkit_rules::slider_initial_index,
            toolkit_rules::slider_initial_page_step,
            toolkit_rules::slider_repeat_delay,
            toolkit_rules::slider_state_count,
            toolkit_rules::slider_initial_state,
            access
        );
        end_script();
        // The state count and state the program set through its own routines.
        expect(slider.window.state_count == states, c.name, "the state count");
        expect(slider.window.state_index == state, c.name, "the state");
        // The bytes past the window are the program's; the window's own state
        // rows hold references of this store.
        Image now = snapshot(b.at[0], sizeof(KingdomsSlider));
        expect(std::memcmp(now.bytes, after.bytes, 4) == 0, c.name, "the call table");
        expect(
            std::memcmp(
                now.bytes + sizeof(KingdomsWindow),
                after.bytes + sizeof(KingdomsWindow),
                sizeof(KingdomsSlider) - sizeof(KingdomsWindow)
            ) == 0,
            c.name,
            "the slider's fields"
        );
    }
}

void check_slider_key(const ToolkitAccess& base) {
    for (const KeyDownCase& c : key_down_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsSlider), sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 2);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& slider = record<KingdomsSlider>(b.at[0]);
        slider.window.state_index = c.box_state;
        slider.window.state_count = c.box_states;
        slider.maximum = c.box_maximum;
        slider.value = c.box_value;
        slider.step = c.box_step;
        slider.track_start = c.box_press;
        slider.repeat_count = c.box_count;
        slider.repeat_delay = c.box_delay;
        const WindowMessage msg{
            c.msg_code, c.msg_key, c.msg_x, c.msg_y, static_cast<uint32_t>(c.msg_buttons)
        };
        begin_script("slider key");
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const KeyDownCall& call = key_down_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            push(Hook::slider_set_value, 2, args, 0);
        }
        const bool handled = ops::slider_key_down(
            &slider,
            &msg,
            toolkit_rules::keys(),
            toolkit_rules::slider_disabled_state,
            ToolkitAccess::codes().key_down,
            access
        );
        end_script();
        expect(handled == ((c.result & 0xff) != 0), "slider key", "the key's answer");
    }
}

// ===========================================================================
// Edits

void check_single_edit_key(const ToolkitAccess& base) {
    // The single edit's own typed-key test, recorded unstubbed.
    for (const SingleEditTakesCase& c : single_edit_takes_cases) {
        const ToolkitSingleEditAccess access(base.store(), ToolkitHooks{});
        expect(access.character_taken(c.key) == (c.result != 0), c.name, "the typed-key test");
    }
    for (const SingleEditKeyCase& c : single_edit_key_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsSingleEdit), 176, sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 3);
        ToolkitSingleEditAccess access(base.store(), scripted_hooks());
        auto& edit = record<KingdomsSingleEdit>(b.at[0]);
        edit.selection_start = c.edit_selection_start;
        edit.selection_end = c.edit_selection_end;
        edit.notifies_typing = c.edit_notifies_typing;
        auto& msg = record<WindowMessage>(b.at[2]);
        msg.code = c.msg_code;
        msg.key = c.msg_key;
        begin_script(c.name);
        bool left_to_default = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const SingleEditKeyCall& call = single_edit_key_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case single_edit_key_calls_takes:
                // The shared body tests the key itself; the program asked the
                // edit, and the access must answer as the edit did.
                expect(
                    access.character_taken(static_cast<int32_t>(args[1])) == (result != 0),
                    c.name,
                    "the typed-key test"
                );
                break;
            case single_edit_key_calls_changed:
                push(Hook::edit_changed, 1, args, 0);
                break;
            case single_edit_key_calls_erase_selection:
                push(Hook::edit_erase_selection, 1, args, 0);
                break;
            case single_edit_key_calls_insert:
                push(Hook::edit_insert_character, 2, args, 0);
                break;
            case single_edit_key_calls_key_is_down:
                push(Hook::key_is_down, 1, args, result);
                break;
            case single_edit_key_calls_move_end:
                push(Hook::edit_move_end, 2, args, 0);
                break;
            case single_edit_key_calls_erase_char:
                push(Hook::edit_erase_character, 2, args, 0);
                break;
            case single_edit_key_calls_move_home:
                push(Hook::edit_move_home, 2, args, 0);
                break;
            case single_edit_key_calls_move_left:
                push(Hook::edit_move_left, 2, args, 0);
                break;
            case single_edit_key_calls_move_word_left:
                push(Hook::edit_move_word_left, 2, args, 0);
                break;
            case single_edit_key_calls_move_right:
                push(Hook::edit_move_right, 2, args, 0);
                break;
            case single_edit_key_calls_move_word_right:
                push(Hook::edit_move_word_right, 2, args, 0);
                break;
            case single_edit_key_calls_default_key:
                // The window's default key handling runs in the shared body; a
                // control with no parent passes the key on unhandled.
                left_to_default = true;
                expect(result == 0, c.name, "the default handling's recorded answer");
                break;
            }
        }
        const WindowMessage* message = c.msg_ref.buffer < 0 ? nullptr : &msg;
        const bool handled = ops::single_edit_key_down(
            &edit,
            message,
            toolkit_rules::keys(),
            toolkit_rules::single_edit_no_disabled_state,
            toolkit_rules::single_edit_key_rules,
            access
        );
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the key's answer");
        expect(!left_to_default || !handled, c.name, "a key left to the default is not handled");
    }
}

void check_edit_box_caption(const ToolkitAccess& base) {
    // The texts the recorded cases passed: the first is two bytes of one
    // character, then x.
    const char* const sources[] = {"\xc3\xa9x", "", nullptr, "abcd"};
    static_assert(
        sizeof sources / sizeof sources[0] ==
        sizeof edit_box_caption_cases / sizeof edit_box_caption_cases[0]
    );
    for (std::size_t n = 0; n < sizeof edit_box_caption_cases / sizeof edit_box_caption_cases[0];
         ++n) {
        const EditBoxCaptionCase& c = edit_box_caption_cases[n];
        reset_arena();
        const uint32_t sizes[] = {160, 256, 128};
        const Blocks b = make_blocks(sizes, 3);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& box = record<KingdomsEditBox>(b.at[edit_box_caption_box]);
        box.window.width = c.box_width;
        box.text = ref_of(b, c.box_text);
        box.limit_index = c.box_length;
        box.moving_index = c.box_caret;
        box.inset = c.box_inset;
        std::memset(arena_byte(nullptr, b.at[edit_box_caption_dst]), 0xee, 128);
        Image box_after = snapshot(b.at[edit_box_caption_box], 160);
        Image text_after = snapshot(b.at[edit_box_caption_dst], 128);
        apply_changes(
            box_after,
            edit_box_caption_changes,
            c.first_change,
            c.change_count,
            edit_box_caption_box
        );
        apply_changes(
            text_after,
            edit_box_caption_changes,
            c.first_change,
            c.change_count,
            edit_box_caption_dst
        );
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const EditBoxCaptionCall& call = edit_box_caption_calls[k];
            if (call.called == edit_box_caption_calls_measure) {
                push(Hook::text_width, 0, nullptr, 0);
            } else {
                const int64_t args[] = {
                    value_of(b, call.arguments[0]), value_of(b, call.arguments[1])
                };
                push(Hook::box_delete_character, 2, args, 0);
            }
        }
        // As the recorded stubs did: every measure is 100 pixels, and a
        // deletion widens the box to 1000.
        g_measured_width = 100;
        g_delete_sets_width = 1000;
        const char* text = c.text.buffer < 0 ? nullptr : sources[n];
        ops::edit_box_set_caption(
            &box,
            text,
            toolkit_rules::edit_box_text_bytes,
            toolkit_rules::edit_box_text_limit,
            toolkit_rules::edit_box_trim_stop,
            access
        );
        g_delete_sets_width = -1;
        end_script();
        expect(same_bytes(b.at[edit_box_caption_box], box_after, 160), c.name, "the box's bytes");
        expect(same_bytes(b.at[edit_box_caption_dst], text_after, 128), c.name, "the text buffer");
    }
}

// A window's default key handling: every key but Tab goes to the parent,
// 0x197 included; with no parent the key is not handled.
void check_default_key(const ToolkitAccess& base) {
    for (const WindowDefaultKeyCase& c : window_default_key_cases) {
        reset_arena();
        const uint32_t sizes[] = {
            sizeof(KingdomsWindow), sizeof(KingdomsWindow), 176, sizeof(WindowMessage)
        };
        const Blocks b = make_blocks(sizes, 4);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& window = record<KingdomsWindow>(b.at[window_default_key_window]);
        window.parent = ref_of(b, c.window_parent);
        auto& msg = record<WindowMessage>(b.at[window_default_key_msg]);
        msg.code = c.msg_code;
        msg.key = c.msg_key;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const WindowDefaultKeyCall& call = window_default_key_calls[k];
            // The parent's key slot is its handler of message 6.
            const int64_t args[] = {value_of(b, call.arguments[0]), 6};
            push(Hook::handle, 2, args, value_of(b, call.result));
        }
        const bool handled =
            ops::window_default_key_down(&window, &msg, toolkit_rules::keys(), access);
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the key's answer");
    }
}

// ===========================================================================
// Dialogs

void check_dialog_focus(const ToolkitAccess& base) {
    for (const DialogFocusTargetCase& c : dialog_focus_target_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {w, 12, w, w, w, w, 32, 32, 32, 32};
        const Blocks b = make_blocks(sizes, 10);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& dialog = record<KingdomsWindow>(b.at[dialog_focus_target_dialog]);
        dialog.enabled = c.dialog_enabled;
        dialog.hittable = c.dialog_hittable;
        dialog.parent = ref_of(b, c.dialog_parent);
        dialog.children_begin = ref_of(b, c.dialog_children_begin);
        dialog.children_end = dialog.children_begin + 12;
        for (int32_t i = 0; i < 3; ++i) {
            put_ref(
                b.at[dialog_focus_target_kids] + 4 * static_cast<oa_ref32>(i),
                ref_of(b, c.kids_entries[i])
            );
        }
        record<KingdomsWindow>(b.at[dialog_focus_target_parent]).enabled = c.parent_enabled;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DialogFocusTargetCall& call = dialog_focus_target_calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            push(Hook::focus_target, 3, args, value_of(b, call.result));
        }
        auto* from = access.resolve<KingdomsWindow>(ref_of(b, c.from));
        KingdomsWindow* target = ops::dialog_focus_target(
            &dialog, from, c.backwards != 0, toolkit_rules::focus_parent_ask, access
        );
        end_script();
        expect(access.reference(target) == ref_of(b, c.result), c.name, "the focus target");
    }
}

void check_dialog_click(const ToolkitAccess& base) {
    for (const DialogClickCase& c : dialog_click_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow), 64, sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 3);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& dialog = record<KingdomsWindow>(b.at[0]);
        auto& msg = record<WindowMessage>(b.at[2]);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DialogClickCall& call = dialog_click_calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            push(
                call.called == dialog_click_calls_contains ? Hook::contains : Hook::beep,
                call.argument_count,
                args,
                value_of(b, call.result)
            );
        }
        const bool handled = ops::dialog_click(&dialog, &msg, access);
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the click's answer");
    }
}

// ===========================================================================
// The desktop

void check_desktop_route(const ToolkitAccess& base) {
    for (const DesktopRouteCase& c : desktop_route_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsUiBlock), sizeof(WindowMessage), 128, 128, 256};
        const Blocks b = make_blocks(sizes, 5);
        const oa_ref32 desk_ref = b.at[desktop_route_desk];
        ToolkitAccess access(base.store(), scripted_hooks(), desk_ref);
        auto& desk = record<KingdomsUiBlock>(desk_ref);
        desk.leading[recorded_focus_word] = static_cast<int32_t>(ref_of(b, c.desk_focus));
        desk.leading[recorded_capture_word] = static_cast<int32_t>(ref_of(b, c.desk_capture));
        desk.leading[recorded_hover_word] = static_cast<int32_t>(ref_of(b, c.desk_hover));
        // The desktop's one window is wa: its hit tests answer what the
        // desktop's walks answered in the recorded case.
        const oa_ref32 wa = b.at[desktop_route_wa];
        const oa_ref32 windows = arena_allocate(nullptr, 4);
        put_ref(windows, wa);
        desk.begin = windows;
        desk.end = desk.cap = windows + 4;
        auto& msg = record<WindowMessage>(b.at[desktop_route_msg]);
        msg.code = static_cast<int32_t>(c.msg_code);
        msg.key = static_cast<int32_t>(c.msg_key);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        oa_ref32 focus_after = ref_of(b, c.desk_focus);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DesktopRouteCall& call = desktop_route_calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case desktop_route_calls_dispatch:
                push(Hook::dispatch, 2, args, result);
                break;
            case desktop_route_calls_deepest: {
                const int64_t asked[] = {wa, args[1], args[2]};
                push(Hook::hit_test, 3, asked, result);
                break;
            }
            case desktop_route_calls_window_at: {
                const int64_t asked[] = {wa, args[1], args[2]};
                push(Hook::child_hit, 3, asked, result);
                break;
            }
            case desktop_route_calls_set_focus: {
                // The focus change: the new window hears it gained the focus.
                const int64_t asked[] = {args[1], any_value};
                push(Hook::dispatch, 2, asked, 1);
                focus_after = static_cast<oa_ref32>(args[1]);
                break;
            }
            case desktop_route_calls_focus_target:
                push(Hook::focus_target, 3, args, result);
                break;
            case desktop_route_calls_enter:
                push(Hook::mouse_enter, 1, args, 0);
                break;
            case desktop_route_calls_leave:
                push(Hook::mouse_leave, 1, args, 0);
                break;
            }
        }
        const bool routed = ops::desktop_route(&desk, &msg, ToolkitAccess::codes(), access);
        end_script();
        expect(routed == (c.result != 0), c.name, "the route's answer");
        expect(
            static_cast<oa_ref32>(desk.leading[recorded_focus_word]) == focus_after,
            c.name,
            "the focus"
        );
        // A change to the hover word made the window under the pointer the hover.
        bool hover_changed = false;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const uint32_t offset = desktop_route_changes[i].offset;
            hover_changed = hover_changed || (offset >= 24 && offset < 28);
        }
        const oa_ref32 hover = static_cast<oa_ref32>(desk.leading[recorded_hover_word]);
        expect(hover == (hover_changed ? wa : ref_of(b, c.desk_hover)), c.name, "the hover");
    }
}

void check_desktop_set_focus(const ToolkitAccess& base) {
    for (const DesktopSetFocusCase& c : desktop_set_focus_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsUiBlock), 128, 128};
        const Blocks b = make_blocks(sizes, 3);
        const oa_ref32 desk_ref = b.at[desktop_set_focus_desk];
        ToolkitAccess access(base.store(), scripted_hooks(), desk_ref);
        auto& desk = record<KingdomsUiBlock>(desk_ref);
        desk.leading[recorded_focus_word] = static_cast<int32_t>(ref_of(b, c.desk_focus));
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DesktopSetFocusCall& call = desktop_set_focus_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), any_value};
            push(Hook::dispatch, 2, args, value_of(b, call.result));
        }
        // A change to the focus word stores the window asked for.
        bool focus_changed = false;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const uint32_t offset = desktop_set_focus_changes[i].offset;
            focus_changed = focus_changed || (offset >= 16 && offset < 20);
        }
        auto* window = access.resolve<KingdomsWindow>(ref_of(b, c.window));
        access.desktop_focus(window);
        end_script();
        const oa_ref32 focus = static_cast<oa_ref32>(desk.leading[recorded_focus_word]);
        expect(
            focus == (focus_changed ? ref_of(b, c.window) : ref_of(b, c.desk_focus)),
            c.name,
            "the focus"
        );
    }
}

void check_destroy_owned(const ToolkitAccess& base) {
    for (const DesktopDestroyOwnedCase& c : desktop_destroy_owned_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {sizeof(KingdomsUiBlock), 16, w, w, w, 16};
        const Blocks b = make_blocks(sizes, 6);
        const oa_ref32 desk_ref = b.at[desktop_destroy_owned_desk];
        ToolkitAccess access(base.store(), scripted_hooks(), desk_ref);
        auto& desk = record<KingdomsUiBlock>(desk_ref);
        desk.begin = ref_of(b, c.desk_begin);
        desk.end = ref_of(b, c.desk_end);
        for (int32_t i = 0; i < 3; ++i) {
            put_ref(
                b.at[desktop_destroy_owned_tops] + 4 * static_cast<oa_ref32>(i),
                ref_of(b, c.tops_items[i])
            );
        }
        record<KingdomsWindow>(b.at[desktop_destroy_owned_wa]).close = c.wa_owned;
        record<KingdomsWindow>(b.at[desktop_destroy_owned_wb]).close = c.wb_owned;
        record<KingdomsWindow>(b.at[desktop_destroy_owned_wc]).close = c.wc_owned;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DesktopDestroyOwnedCall& call = desktop_destroy_owned_calls[k];
            // The teardown and the delete are one destroy; the children's
            // clean-up runs in the shared body over windows with no children.
            if (call.called == desktop_destroy_owned_calls_teardown) {
                const int64_t args[] = {value_of(b, call.arguments[0])};
                push(Hook::destroy_window, 1, args, 0);
            }
        }
        // The destroy takes the window off the desktop, as the recorded
        // teardown did: the walk reads the window count again.
        g_drop_from = desk_ref;
        ops::desktop_destroy_owned(&desk, access);
        g_drop_from = 0;
        end_script();
        // The recorded buffers start on 256-byte boundaries, so a change to
        // the end's low byte gives the bytes the desktop's list still uses.
        const int32_t count_after = static_cast<int32_t>((desk.end - desk.begin) / 4);
        int32_t recorded_after = static_cast<int32_t>(c.desk_end.offset / 4);
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            recorded_after = desktop_destroy_owned_changes[i].value / 4;
        }
        expect(count_after == recorded_after, c.name, "the desktop's window count");
    }
}

// ===========================================================================
// Forward handlers, class tests, frames, the panel scan, page controls

void check_forward(const ToolkitAccess& base) {
    for (const CheckBoxRightUpCase& c : check_box_right_up_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow), 128, sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 3);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& box = record<KingdomsWindow>(b.at[0]);
        const auto* msg = &record<WindowMessage>(b.at[2]);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const CheckBoxRightUpCall& call = check_box_right_up_calls[k];
            // The release the event goes to is the window's own handler of the
            // left release, message 0x202.
            const int64_t args[] = {value_of(b, call.arguments[0]), 0x202};
            push(Hook::handle, 2, args, value_of(b, call.result));
        }
        const bool handled = ops::forward_left_up(&box, msg, access);
        end_script();
        expect(handled, c.name, "the release's answer");
    }
}

void check_class_test() {
    // The names the recorded cases asked about.
    const char* const names[] = {"Dialog", "DialogX", "Dialo", "dialog", "", "E", "C", nullptr};
    static_assert(
        sizeof names / sizeof names[0] ==
        sizeof dialog_class_name_cases / sizeof dialog_class_name_cases[0]
    );
    for (std::size_t n = 0; n < sizeof names / sizeof names[0]; ++n) {
        const DialogClassNameCase& c = dialog_class_name_cases[n];
        const char* asked = c.class_name.buffer < 0 ? nullptr : names[n];
        expect(
            ops::is_class_named(asked, "Dialog") == ((c.result & 0xff) == 1),
            c.name,
            "the class test"
        );
    }
}

void check_frame_release(const ToolkitAccess& base) {
    for (const FrameReleaseCase& c : frame_release_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsIWnd)};
        const Blocks b = make_blocks(sizes, 1);
        const oa_ref32 desk = make_desktop();
        ToolkitAccess access(base.store(), scripted_hooks(), desk);
        auto& frame = record<KingdomsIWnd>(b.at[0]);
        frame.dragging = c.frame_dragging;
        frame.anchor_x = c.frame_anchor_x;
        Image after = snapshot(b.at[0], sizeof(KingdomsIWnd));
        apply_changes(after, frame_release_changes, c.first_change, c.change_count, 0);
        begin_script(c.name);
        const bool handled =
            ops::iwnd_left_up(&frame, static_cast<const WindowMessage*>(nullptr), access);
        end_script();
        expect(handled == (c.result != 0), c.name, "the release's answer");
        bool released = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            released =
                released || frame_release_calls[k].called == frame_release_calls_release_capture;
        }
        expect(capture_released(desk) == released, c.name, "the capture's release");
        expect(same_bytes(b.at[0], after, sizeof(KingdomsIWnd)), c.name, "the frame's bytes");
    }
}

void check_panel_focus(const ToolkitAccess& base) {
    for (const PanelFocusCase& c : panel_focus_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {w, 12, w, w, w, 64, w};
        const Blocks b = make_blocks(sizes, 7);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& panel = record<KingdomsWindow>(b.at[panel_focus_panel]);
        panel.children_begin = ref_of(b, c.panel_begin);
        panel.children_end = ref_of(b, c.panel_end);
        for (int32_t i = 0; i < 3; ++i) {
            put_ref(
                b.at[panel_focus_kids] + 4 * static_cast<oa_ref32>(i), ref_of(b, c.kids_items[i])
            );
        }
        // The default target the panel falls back on: a hidden panel asks its
        // parent forwards, so the parent "other" is asked and answers itself.
        panel.parent = b.at[panel_focus_other];
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PanelFocusCall& call = panel_focus_calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            if (call.called == panel_focus_calls_child_focus) {
                push(Hook::focus_target, 3, args, value_of(b, call.result));
            } else {
                const int64_t asked[] = {b.at[panel_focus_other], b.at[panel_focus_panel], 0};
                push(Hook::focus_target, 3, asked, value_of(b, call.result));
            }
        }
        auto* from = access.resolve<KingdomsWindow>(ref_of(b, c.from));
        KingdomsWindow* target = ops::panel_focus_target(
            &panel, from, c.backwards != 0, toolkit_rules::focus_parent_ask, access
        );
        end_script();
        expect(access.reference(target) == ref_of(b, c.result), c.name, "the focus target");
    }
}

void check_page_select(const ToolkitAccess& access) {
    for (const SelectPageCase& c : select_page_cases) {
        reset_arena();
        const uint32_t sizes[] = {
            sizeof(KingdomsPageControl), sizeof(KingdomsWindow), sizeof(KingdomsWindow)
        };
        const Blocks b = make_blocks(sizes, 3);
        auto& pages = record<KingdomsPageControl>(b.at[select_page_pages]);
        auto& first = record<KingdomsWindow>(b.at[select_page_first]);
        auto& second = record<KingdomsWindow>(b.at[select_page_second]);
        pages.current_page = ref_of(b, c.pages_selected);
        first.enabled = c.first_visible;
        second.enabled = c.second_visible;
        Image first_after = snapshot(b.at[select_page_first], sizeof(KingdomsWindow));
        Image second_after = snapshot(b.at[select_page_second], sizeof(KingdomsWindow));
        apply_changes(
            first_after, select_page_changes, c.first_change, c.change_count, select_page_first
        );
        apply_changes(
            second_after, select_page_changes, c.first_change, c.change_count, select_page_second
        );
        bool selected_changed = false;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            selected_changed =
                selected_changed || select_page_changes[i].buffer == select_page_pages;
        }
        auto* page = access.resolve<KingdomsWindow>(ref_of(b, c.new_page));
        ops::page_control_select(&pages, page, access);
        expect(
            same_bytes(b.at[select_page_first], first_after, sizeof(KingdomsWindow)),
            "select page",
            "the first page"
        );
        expect(
            same_bytes(b.at[select_page_second], second_after, sizeof(KingdomsWindow)),
            "select page",
            "the second page"
        );
        const oa_ref32 expected =
            selected_changed ? ref_of(b, c.new_page) : ref_of(b, c.pages_selected);
        expect(pages.current_page == expected, "select page", "the shown page");
    }
}

// ===========================================================================
// A walk whose count changes under it

void check_walk_with_removal(const ToolkitAccess& base) {
    // Three desktop windows; pulsing the first takes the third off the
    // desktop, so the walk stops after the second.
    reset_arena();
    const oa_ref32 desk_ref = arena_allocate(nullptr, sizeof(KingdomsUiBlock));
    oa_ref32 windows[3];
    for (oa_ref32& w : windows) {
        w = arena_allocate(nullptr, sizeof(KingdomsWindow));
    }
    const oa_ref32 list = arena_allocate(nullptr, 12);
    for (int32_t i = 0; i < 3; ++i) {
        put_ref(list + 4 * static_cast<oa_ref32>(i), windows[i]);
    }
    auto& desk = record<KingdomsUiBlock>(desk_ref);
    desk.begin = list;
    desk.end = desk.cap = list + 12;
    ToolkitHooks hooks{};
    static oa_ref32 s_desk = 0;
    static oa_ref32 s_pulsed[4];
    static int32_t s_pulse_count = 0;
    s_desk = desk_ref;
    s_pulse_count = 0;
    hooks.pulse_tree = [](void*, oa_ref32 w) {
        s_pulsed[s_pulse_count++] = w;
        if (s_pulse_count == 1) {
            record<KingdomsUiBlock>(s_desk).end -= 4;
        }
    };
    ToolkitAccess access(base.store(), hooks, desk_ref);
    ops::desktop_pulse(&desk, access);
    expect(
        s_pulse_count == 2, "walk with removal", "a window removed during the walk is not visited"
    );
    expect(
        s_pulsed[0] == windows[0] && s_pulsed[1] == windows[1], "walk with removal", "the order"
    );

    // A child removed from its parent's vector during a children walk.
    reset_arena();
    const oa_ref32 parent_ref = arena_allocate(nullptr, sizeof(KingdomsWindow));
    auto& parent = record<KingdomsWindow>(parent_ref);
    parent.enabled = 1;
    oa_ref32 kids[3];
    for (oa_ref32& kid : kids) {
        kid = arena_allocate(nullptr, sizeof(KingdomsWindow));
        record<KingdomsWindow>(kid).parent = parent_ref;
        record<KingdomsWindow>(kid).enabled = 1;
    }
    ToolkitAccess builder(base.store(), ToolkitHooks{});
    for (oa_ref32 kid : kids) {
        builder.add_child(&parent, &record<KingdomsWindow>(kid));
    }
    expect(builder.child_count(&parent) == 3, "children", "three children added");
    static oa_ref32 s_parent = 0;
    static int32_t s_draws = 0;
    s_parent = parent_ref;
    s_draws = 0;
    ToolkitHooks draw_hooks{};
    draw_hooks.handle = [](void*, oa_ref32 w, int32_t, const WindowMessage*) {
        ++s_draws;
        if (s_draws == 1) {
            ToolkitAccess remover(arena_store(), ToolkitHooks{});
            remover.remove_child(&record<KingdomsWindow>(s_parent), &record<KingdomsWindow>(w));
        }
        return true;
    };
    ToolkitAccess drawer(base.store(), draw_hooks);
    ops::window_draw_children(&parent, ToolkitAccess::codes(), drawer);
    // Removing the first child moves the others down: the walk reads the
    // count again and draws the third child at the second index.
    expect(s_draws == 2, "children", "the walk reads the child count on every pass");
    expect(drawer.child_count(&parent) == 2, "children", "the removed child is gone");
}

// A hidden parent with a shown child: the child does not paint.
void check_hidden_parent(const ToolkitAccess& base) {
    reset_arena();
    const oa_ref32 parent_ref = arena_allocate(nullptr, sizeof(KingdomsWindow));
    const oa_ref32 child_ref = arena_allocate(nullptr, sizeof(KingdomsWindow));
    auto& parent = record<KingdomsWindow>(parent_ref);
    auto& child = record<KingdomsWindow>(child_ref);
    child.enabled = 1;
    child.brush_id = 7;
    child.parent = parent_ref;
    ToolkitHooks hooks{};
    static int32_t s_fills = 0;
    s_fills = 0;
    hooks.fill_color = [](void*, int32_t, int32_t, int32_t, int32_t, int32_t) { ++s_fills; };
    ToolkitAccess access(base.store(), hooks);
    parent.enabled = 0;
    (void)ops::window_draw_background(&child, ToolkitAccess::codes(), access);
    expect(s_fills == 0, "hidden parent", "a shown child of a hidden parent paints nothing");
    parent.enabled = 1;
    (void)ops::window_draw_background(&child, ToolkitAccess::codes(), access);
    expect(s_fills == 1, "hidden parent", "the same child paints once its parent is shown");
}

// ===========================================================================
// More recorded routines: the dispatch, frames, the page lookup, an edit box's typing

void check_window_dispatch(const ToolkitAccess& base) {
    for (const WindowDispatchCase& c : window_dispatch_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsWindow), sizeof(WindowMessage), 160};
        const Blocks b = make_blocks(sizes, 3);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& window = record<KingdomsWindow>(b.at[0]);
        auto& msg = record<WindowMessage>(b.at[1]);
        msg.code = c.message_code;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            // Each slot is the window's handler for the message's own code.
            const int64_t args[] = {
                value_of(b, window_dispatch_calls[k].arguments[0]), c.message_code
            };
            push(Hook::handle, 2, args, value_of(b, window_dispatch_calls[k].result));
        }
        const bool handled = ops::window_dispatch(&window, &msg, ToolkitAccess::codes(), access);
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the dispatch's answer");
    }
}

template <class Case, std::size_t N, class Call, std::size_t M, class Change, std::size_t K>
void replay_frame_toggle(
    const ToolkitAccess& base,
    const Case (&cases)[N],
    const Call (&calls)[M],
    const Change (&changes)[K],
    bool minimize
) {
    for (const Case& c : cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsIWnd)};
        const Blocks b = make_blocks(sizes, 1);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& frame = record<KingdomsIWnd>(b.at[0]);
        KingdomsWindow& window = frame.window.window;
        window.left = c.frame_left;
        window.top = c.frame_top;
        window.width = c.frame_width;
        window.height = c.frame_height;
        window.state_index = c.frame_state;
        window.state_count = c.frame_count;
        std::memcpy(
            reinterpret_cast<uint8_t*>(&frame.window) + offsetof(KingdomsIWindow, stored),
            c.frame_stored,
            sizeof c.frame_stored
        );
        frame.window.filled = c.frame_filled;
        Image after = snapshot(b.at[0], sizeof(KingdomsIWnd));
        apply_changes(after, changes, c.first_change, c.change_count, 0);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const Call& call = calls[k];
            const int32_t value = static_cast<int32_t>(call.arguments[1].offset);
            const int64_t args[] = {b.at[0]};
            // The width and height go through the window's setters, which
            // store the size and ask the window to lay itself out again.
            if (call.called == 0) {
                push(Hook::refresh, 1, args, 0);
                std::memcpy(after.bytes + offsetof(KingdomsWindow, width), &value, 4);
            } else if (call.called == 1) {
                push(Hook::refresh, 1, args, 0);
                std::memcpy(after.bytes + offsetof(KingdomsWindow, height), &value, 4);
            }
            // The children's change runs in the shared body; the frame has none.
        }
        if (minimize) {
            ops::iwindow_minimize(&frame, toolkit_rules::frame_icon_state, access);
        } else {
            ops::iwindow_restore(&frame, toolkit_rules::frame_open_state, access);
        }
        end_script();
        expect(same_bytes(b.at[0], after, sizeof(KingdomsIWnd)), c.name, "the frame's bytes");
    }
}

void check_frame_toggle(const ToolkitAccess& access) {
    replay_frame_toggle(
        access, frame_minimize_cases, frame_minimize_calls, frame_minimize_changes, true
    );
    replay_frame_toggle(
        access, frame_restore_cases, frame_restore_calls, frame_restore_changes, false
    );
}

void check_frame_drag(const ToolkitAccess& base) {
    for (const FrameDragCase& c : frame_drag_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsIWnd), 64, sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 3);
        const oa_ref32 desk = make_desktop();
        ToolkitAccess access(base.store(), scripted_hooks(), desk);
        auto& frame = record<KingdomsIWnd>(b.at[0]);
        frame.dragging = c.frame_dragging;
        frame.anchor_x = c.frame_anchor_x;
        frame.anchor_y = c.frame_anchor_y;
        auto& msg = record<WindowMessage>(b.at[2]);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        Image after = snapshot(b.at[0], sizeof(KingdomsIWnd));
        apply_changes(after, frame_drag_changes, c.first_change, c.change_count, 0);
        oa_ref32 captured = capture_mark;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const FrameDragCall& call = frame_drag_calls[k];
            int64_t args[3];
            for (int32_t i = 0; i < 3; ++i) {
                args[i] = value_of(b, call.arguments[i]);
            }
            if (call.called == frame_drag_calls_contains) {
                push(Hook::contains, 3, args, value_of(b, call.result));
            } else {
                captured = static_cast<oa_ref32>(args[0]);
            }
        }
        const WindowMessage* message = c.msg_ref.buffer < 0 ? nullptr : &msg;
        const bool handled = ops::iwnd_left_down(&frame, message, access);
        end_script();
        expect(handled == (c.result != 0), c.name, "the press's answer");
        expect(
            static_cast<oa_ref32>(record<KingdomsUiBlock>(desk).leading[recorded_capture_word]) ==
                captured,
            c.name,
            "the capture"
        );
        expect(same_bytes(b.at[0], after, sizeof(KingdomsIWnd)), c.name, "the frame's bytes");
    }
}

void check_page_for(const ToolkitAccess& access) {
    for (const PageForCase& c : page_for_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsPageControl), 16, 16, 16, 16, 16, 16};
        const Blocks b = make_blocks(sizes, 7);
        auto& pages = record<KingdomsPageControl>(b.at[page_for_pages]);
        pages.pages_begin = ref_of(b, c.pages_begin);
        pages.pages_end = ref_of(b, c.pages_end);
        for (int32_t i = 0; i < 3; ++i) {
            put_ref(
                b.at[page_for_slots] + 4 * static_cast<oa_ref32>(i), ref_of(b, c.slots_pairs[i])
            );
        }
        for (int32_t i = 0; i < 4; ++i) {
            put_ref(
                b.at[page_for_pairs] + 4 * static_cast<oa_ref32>(i), ref_of(b, c.pairs_links[i])
            );
        }
        auto* tab = access.resolve<KingdomsWindow>(ref_of(b, c.tab));
        KingdomsWindow* page = ops::page_control_page_for(&pages, tab, access);
        expect(access.reference(page) == ref_of(b, c.result), c.name, "the page");
    }
}

void check_edit_box_key(const ToolkitAccess& base) {
    for (const EditBoxKeyCase& c : edit_box_key_cases) {
        reset_arena();
        const uint32_t sizes[] = {160, sizeof(WindowMessage)};
        const Blocks b = make_blocks(sizes, 2);
        ToolkitAccess access(base.store(), scripted_hooks());
        auto& box = record<KingdomsEditBox>(b.at[0]);
        box.window.width = c.box_width;
        box.limit_index = c.box_length;
        box.moving_index = c.box_caret;
        box.inset = c.box_inset;
        auto& msg = record<WindowMessage>(b.at[1]);
        msg.code = c.msg_code;
        msg.key = c.msg_key;
        begin_script(c.name);
        bool typed = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const EditBoxKeyCall& call = edit_box_key_calls[k];
            if (call.called == edit_box_key_calls_insert_key) {
                const int64_t args[] = {
                    value_of(b, call.arguments[0]), value_of(b, call.arguments[1])
                };
                push(Hook::box_insert_key, 2, args, 0);
                typed = true;
            }
            // The default key handling runs in the shared body and asks no hook
            // for a box with no parent.
        }
        const bool handled = ops::edit_box_key_down(&box, &msg, toolkit_rules::keys(), access);
        end_script();
        expect(!typed || handled == (c.result != 0), c.name, "a typed key is handled");
    }
}

// ===========================================================================
// The access's own storage and services: vectors, rows, the desktop

struct Seen {
    int32_t images[8]{};
    int32_t image_count{};
    int32_t added[4]{};
    int32_t added_count{};
    int32_t texts[8]{};
    int32_t text_count{};
    int32_t sounds[8]{};
    int32_t sound_count{};
    int32_t cursor{};
    int32_t fills{};
    int32_t focus_codes[4]{};
    int32_t focus_count{};
};

Seen g_seen;

ToolkitHooks counting_hooks() {
    ToolkitHooks h;
    h.release_image = [](void*, int32_t image) { g_seen.images[g_seen.image_count++] = image; };
    h.add_image = [](void*, int32_t image) { g_seen.added[g_seen.added_count++] = image; };
    h.release_text = [](void*, int32_t text) { g_seen.texts[g_seen.text_count++] = text; };
    h.release_sound = [](void*, int32_t sound) { g_seen.sounds[g_seen.sound_count++] = sound; };
    h.apply_cursor = [](void*, int32_t cursor) { g_seen.cursor = cursor; };
    h.fill_color = [](void*, int32_t, int32_t, int32_t, int32_t, int32_t) { ++g_seen.fills; };
    h.contains = [](void*, oa_ref32, int32_t, int32_t) { return false; };
    h.handle = [](void*, oa_ref32, int32_t, const WindowMessage*) { return true; };
    h.dispatch = [](void*, oa_ref32, const WindowMessage* m) {
        g_seen.focus_codes[g_seen.focus_count++] = m->code;
        return true;
    };
    return h;
}

void check_storage(const ToolkitAccess& base) {
    // Children: five added grow the vector past its first block; the entries
    // keep their order, an insert at the front moves them up, and removing a
    // child twice finds it only once.
    reset_arena();
    ToolkitAccess access(base.store(), counting_hooks());
    const oa_ref32 parent_ref = arena_allocate(nullptr, sizeof(KingdomsWindow));
    auto& parent = record<KingdomsWindow>(parent_ref);
    oa_ref32 kids[6];
    for (oa_ref32& kid : kids) {
        kid = arena_allocate(nullptr, sizeof(KingdomsWindow));
    }
    for (int32_t i = 0; i < 5; ++i) {
        access.add_child(&parent, &record<KingdomsWindow>(kids[i]));
    }
    const oa_ref32 guard = arena_allocate(nullptr, 4);
    put_ref(guard, 0x5a5a5a5a);
    access.insert_child(&parent, &record<KingdomsWindow>(kids[5]), 0);
    expect(access.child_count(&parent) == 6, "children", "six children");
    expect(
        access.reference(access.child_at(&parent, 0)) == kids[5], "children", "the front insert"
    );
    for (int32_t i = 0; i < 5; ++i) {
        expect(
            access.reference(access.child_at(&parent, i + 1)) == kids[i],
            "children",
            "the order kept"
        );
    }
    oa_ref32 guard_value = 0;
    std::memcpy(&guard_value, arena_byte(nullptr, guard), 4);
    expect(guard_value == 0x5a5a5a5a, "children", "a grown vector writes only its own block");
    expect(
        parent.children_cap - parent.children_begin >= 6 * 4, "children", "the capacity holds them"
    );
    expect(
        access.remove_child(&parent, &record<KingdomsWindow>(kids[4])),
        "children",
        "a child is removed"
    );
    expect(
        !access.remove_child(&parent, &record<KingdomsWindow>(kids[4])), "children", "only once"
    );
    access.remove_child_at(&parent, 9);
    expect(access.child_count(&parent) == 5, "children", "an index past the end removes nothing");

    // State rows: a new count keeps the first handles, releases every old
    // handle first, and fills new entries with the empty handle.
    reset_arena();
    g_seen = Seen{};
    const oa_ref32 window_ref = arena_allocate(nullptr, sizeof(KingdomsWindow));
    auto& window = record<KingdomsWindow>(window_ref);
    ops::window_set_state_count(&window, 2, access);
    expect(g_arena.released == 0, "rows", "an empty row frees nothing");
    access.set_image_at(window, 0, 11);
    access.set_image_at(window, 1, 12);
    access.set_text_at(window, 1, 21);
    access.set_sound_at(window, 0, 31);
    ops::window_set_state_count(&window, 3, access);
    expect(
        g_seen.image_count == 2 && g_seen.images[0] == 11 && g_seen.images[1] == 12,
        "rows",
        "the images released"
    );
    expect(g_seen.text_count == 1 && g_seen.texts[0] == 21, "rows", "the text released");
    expect(g_seen.sound_count == 1 && g_seen.sounds[0] == 31, "rows", "the sound released");
    expect(g_arena.released == 3, "rows", "the three old rows freed");
    for (int32_t i = 0; i < 3; ++i) {
        expect(
            access.image_at(window, i) == -1 && access.text_at(window, i) == -1,
            "rows",
            "released entries empty"
        );
    }
    access.set_image_at(window, 0, 41);
    ops::window_set_state_image(&window, 0, 42, access);
    expect(
        g_seen.images[2] == 41 && g_seen.added_count == 1 && g_seen.added[0] == 42,
        "rows",
        "an image replaced"
    );
    expect(access.image_at(window, 0) == 42, "rows", "the new image stored");
    ops::window_set_state_count(&window, 0, access);
    expect(
        window.frame_begin == 0 && window.text_begin == 0 && window.sound_begin == 0,
        "rows",
        "a count of 0 frees the rows"
    );

    // A window with states but no image row fills with its brush.
    window.state_count = 1;
    window.brush_id = 3;
    window.enabled = 1;
    (void)ops::window_draw_background(&window, ToolkitAccess::codes(), access);
    expect(g_seen.fills == 1, "rows", "no image row draws the brush");

    // The desktop: none answers zero sizes and no capture; one answers its words.
    expect(access.desktop_width() == 0 && access.desktop_height() == 0, "desktop", "no desktop");
    expect(access.captured() == nullptr, "desktop", "no desktop holds no capture");
    const oa_ref32 desk_ref = arena_allocate(nullptr, sizeof(KingdomsUiBlock));
    auto& desk = record<KingdomsUiBlock>(desk_ref);
    desk.leading[recorded_width_word] = 640;
    desk.leading[recorded_height_word] = 480;
    ToolkitAccess on_desk(base.store(), counting_hooks(), desk_ref);
    expect(
        on_desk.desktop_width() == 640 && on_desk.desktop_height() == 480,
        "desktop",
        "the desktop's size"
    );
    // Clearing the focus tells the old window it lost the focus.
    desk.leading[recorded_focus_word] = static_cast<int32_t>(window_ref);
    g_seen.focus_count = 0;
    on_desk.desktop_focus(nullptr);
    expect(desk.leading[recorded_focus_word] == 0, "desktop", "the focus cleared");
    expect(
        g_seen.focus_count == 1 && g_seen.focus_codes[0] == 5,
        "desktop",
        "the old window lost the focus"
    );
    // A captured window takes the pointer and shows its cursor.
    window.cursor_id = 9;
    desk.leading[recorded_capture_word] = static_cast<int32_t>(window_ref);
    const WindowMessage move{0x200, 0, 1, 1, 0};
    expect(
        ops::window_default_mouse_move(&window, &move, on_desk),
        "desktop",
        "the captured window takes the move"
    );
    expect(g_seen.cursor == 9, "desktop", "its cursor shown");
}

#ifndef _WIN32
/// Runs a call in a child process and reports whether it ended the program.
bool ends_program(void (*call)()) {
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (std::freopen("/dev/null", "w", stderr) == nullptr) {
            _exit(0);
        }
        call();
        _exit(0);
    }
    int status = 0;
    if (child < 0 || waitpid(child, &status, 0) != child) {
        return false;
    }
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}
#endif

void check_missing() {
#ifndef _WIN32
    expect(
        ends_program([] {
            reset_arena();
            const ToolkitAccess access(arena_store(), ToolkitHooks{});
            access.beep();
        }),
        "missing",
        "an unset hook ends the program"
    );
    expect(
        ends_program([] {
            reset_arena();
            ToolkitStore store = arena_store();
            store.allocate = [](void*, uint32_t) { return oa_ref32{}; };
            const ToolkitAccess access(store, ToolkitHooks{});
            const oa_ref32 a = arena_allocate(nullptr, sizeof(KingdomsWindow));
            const oa_ref32 b = arena_allocate(nullptr, sizeof(KingdomsWindow));
            access.add_child(&record<KingdomsWindow>(a), &record<KingdomsWindow>(b));
        }),
        "missing",
        "a store with no block left ends the program"
    );
#endif
}

// clang-format off
// Reference cases, generated: set yxkhkkqkpj, 2 cases. Do not edit by hand.
enum GuiDesktopWidthBuffer : int8_t { gui_desktop_width_desktop };
struct GuiDesktopWidthCase {
    const char* name{};
    uint32_t desktop_x{};
    uint32_t desktop_y{};
    uint32_t desktop_width{};
    uint32_t desktop_height{};
    uint32_t desktop_focus{};
    uint32_t desktop_capture{};
    uint32_t desktop_hover{};
    uint32_t result{};
};
inline constexpr GuiDesktopWidthCase gui_desktop_width_cases[] = {
    {"absent", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0u},
    {"present", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 1280u},
};
// End of reference cases yxkhkkqkpj.

// Reference cases, generated: set ykvszrskgm, 2 cases. Do not edit by hand.
enum GuiDesktopHeightBuffer : int8_t { gui_desktop_height_desktop };
struct GuiDesktopHeightCase {
    const char* name{};
    uint32_t desktop_x{};
    uint32_t desktop_y{};
    uint32_t desktop_width{};
    uint32_t desktop_height{};
    uint32_t desktop_focus{};
    uint32_t desktop_capture{};
    uint32_t desktop_hover{};
    uint32_t result{};
};
inline constexpr GuiDesktopHeightCase gui_desktop_height_cases[] = {
    {"absent", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0u},
    {"present", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 720u},
};
// End of reference cases ykvszrskgm.

// Reference cases, generated: set nkjywvvvwy, 2 cases. Do not edit by hand.
enum GuiDesktopCapturedWindowBuffer : int8_t { gui_desktop_captured_window_desktop };
struct GuiDesktopCapturedWindowCase {
    const char* name{};
    uint32_t desktop_x{};
    uint32_t desktop_y{};
    uint32_t desktop_width{};
    uint32_t desktop_height{};
    uint32_t desktop_focus{};
    uint32_t desktop_capture{};
    uint32_t desktop_hover{};
    uint32_t result{};
};
inline constexpr GuiDesktopCapturedWindowCase gui_desktop_captured_window_cases[] = {
    {"absent", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0u},
    {"present", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 305432421u},
};
// End of reference cases nkjywvvvwy.

// Reference cases, generated: set tzpqmmrmqn, 2 cases. Do not edit by hand.
enum GuiDesktopHoverWindowBuffer : int8_t { gui_desktop_hover_window_desktop };
struct GuiDesktopHoverWindowCase {
    const char* name{};
    uint32_t desktop_x{};
    uint32_t desktop_y{};
    uint32_t desktop_width{};
    uint32_t desktop_height{};
    uint32_t desktop_focus{};
    uint32_t desktop_capture{};
    uint32_t desktop_hover{};
    uint32_t result{};
};
inline constexpr GuiDesktopHoverWindowCase gui_desktop_hover_window_cases[] = {
    {"absent", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0u},
    {"present", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 1366460772u},
};
// End of reference cases tzpqmmrmqn.

// Reference cases, generated: set wwgvsqjthj, 2 cases. Do not edit by hand.
enum GuiDesktopReleaseCaptureBuffer : int8_t { gui_desktop_release_capture_desktop };
struct GuiDesktopReleaseCaptureCase {
    const char* name{};
    uint32_t desktop_x{};
    uint32_t desktop_y{};
    uint32_t desktop_width{};
    uint32_t desktop_height{};
    uint32_t desktop_focus{};
    uint32_t desktop_capture{};
    uint32_t desktop_hover{};
    /// Index into gui_desktop_release_capture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GuiDesktopReleaseCaptureCase gui_desktop_release_capture_cases[] = {
    {"absent", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0, 0},
    {"present", 4294967260u, 17u, 1280u, 720u, 2271560481u, 305432421u, 1366460772u, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GuiDesktopReleaseCaptureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GuiDesktopReleaseCaptureChange gui_desktop_release_capture_changes[] = {
    {gui_desktop_release_capture_desktop, 20, 0x00},
    {gui_desktop_release_capture_desktop, 21, 0x00},
    {gui_desktop_release_capture_desktop, 22, 0x00},
    {gui_desktop_release_capture_desktop, 23, 0x00},
};
// End of reference cases wwgvsqjthj.

// Reference cases, generated: set tvwvjzrpvy, 3 cases. Do not edit by hand.
enum DesktopCaptureBuffer : int8_t { desktop_capture_desktop };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopCaptureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopCaptureCase {
    const char* name{};
    uint32_t window{};
    /// Index into desktop_capture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopCaptureCase desktop_capture_cases[] = {
    {"absent", 2270577441u, 0, 0},
    {"present", 2270577441u, 0, 1},
    {"zero arguments", 0u, 1, 1},
};
enum DesktopCaptureCalled : uint8_t { desktop_capture_calls_capture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopCaptureCall {
    DesktopCaptureCalled called{};
    uint8_t argument_count{};
    DesktopCaptureRef arguments[2]{};
    DesktopCaptureRef result{};
};
inline constexpr DesktopCaptureCall desktop_capture_calls[] = {
    {desktop_capture_calls_capture, 2, {{desktop_capture_desktop, 0}, {-1, 2270577441}}, {-1, 0}},
    {desktop_capture_calls_capture, 2, {{desktop_capture_desktop, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tvwvjzrpvy.
// clang-format on

// The three window references in a desktop snapshot are distinct. Give each
// its own live window so that a query returning the wrong one is observable.
template <class Case>
void check_desktop_query(const Case& c) {
    reset_arena();
    const oa_ref32 at = arena_allocate(nullptr, sizeof(KingdomsUiBlock));
    auto& desk = record<KingdomsUiBlock>(at);
    const oa_ref32 focus = arena_allocate(nullptr, sizeof(KingdomsWindow));
    const oa_ref32 capture = arena_allocate(nullptr, sizeof(KingdomsWindow));
    const oa_ref32 hover = arena_allocate(nullptr, sizeof(KingdomsWindow));
    desk.leading[0] = static_cast<int32_t>(c.desktop_x);
    desk.leading[1] = static_cast<int32_t>(c.desktop_y);
    desk.leading[recorded_width_word] = static_cast<int32_t>(c.desktop_width);
    desk.leading[recorded_height_word] = static_cast<int32_t>(c.desktop_height);
    desk.leading[recorded_focus_word] = static_cast<int32_t>(focus);
    desk.leading[recorded_capture_word] = static_cast<int32_t>(capture);
    desk.leading[recorded_hover_word] = static_cast<int32_t>(hover);
    const DesktopRecords records{
        arena_store(), scripted_hooks(), std::strcmp(c.name, "absent") == 0 ? 0u : at
    };
    const ToolkitAccess access(records.store, records.hooks, records.desktop);
    Image expected = snapshot(at, sizeof desk);
    if constexpr (std::is_same_v<Case, GuiDesktopWidthCase>) {
        expect(access.desktop_width() == static_cast<int32_t>(c.result), c.name, "desktop width");
    } else if constexpr (std::is_same_v<Case, GuiDesktopHeightCase>) {
        expect(access.desktop_height() == static_cast<int32_t>(c.result), c.name, "desktop height");
    } else if constexpr (std::is_same_v<Case, GuiDesktopReleaseCaptureCase>) {
        apply_changes(
            expected,
            gui_desktop_release_capture_changes,
            c.first_change,
            c.change_count,
            gui_desktop_release_capture_desktop
        );
        desktop_capture(records, nullptr);
    } else {
        const auto* got = std::is_same_v<Case, GuiDesktopHoverWindowCase>
                              ? desktop_hover(records)
                              : desktop_captured(records);
        const oa_ref32 ref = access.reference(got);
        expect(ref == 0 || ref == focus || ref == capture || ref == hover, c.name, "known window");
        const uint32_t id = ref == hover     ? c.desktop_hover
                            : ref == capture ? c.desktop_capture
                            : ref == focus   ? c.desktop_focus
                                             : 0u;
        expect(id == c.result, c.name, "desktop window");
    }
    expect(same_bytes(at, expected, sizeof desk), c.name, "desktop bytes");
}

void check_desktop_services() {
    for (const auto& c : gui_desktop_width_cases)
        check_desktop_query(c);
    for (const auto& c : gui_desktop_height_cases)
        check_desktop_query(c);
    for (const auto& c : gui_desktop_captured_window_cases)
        check_desktop_query(c);
    for (const auto& c : gui_desktop_hover_window_cases)
        check_desktop_query(c);
    for (const auto& c : gui_desktop_release_capture_cases)
        check_desktop_query(c);

    for (const auto& c : desktop_capture_cases) {
        reset_arena();
        const oa_ref32 at = make_desktop();
        const oa_ref32 target = arena_allocate(nullptr, sizeof(KingdomsWindow));
        const DesktopRecords records{
            arena_store(), scripted_hooks(), std::strcmp(c.name, "absent") == 0 ? 0u : at
        };
        auto* window = c.window == 0 ? nullptr : &record<KingdomsWindow>(target);
        desktop_capture(records, window);
        const auto& desk = record<KingdomsUiBlock>(at);
        const auto actual = static_cast<oa_ref32>(desk.leading[recorded_capture_word]);
        if (c.call_count == 0) {
            expect(actual == capture_mark, c.name, "absent desktop leaves capture alone");
        } else {
            const auto& call = desktop_capture_calls[c.first_call];
            expect(
                actual == (call.arguments[1].offset == 0 ? 0u : target), c.name, "capture target"
            );
        }
    }
}

// clang-format off
// Reference cases, generated: set qkpxsmhmmz, 3 cases. Do not edit by hand.
enum DesktopFocusBuffer : int8_t { desktop_focus_desktop };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopFocusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopFocusCase {
    const char* name{};
    uint32_t window{};
    /// Index into desktop_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopFocusCase desktop_focus_cases[] = {
    {"absent", 2270577441u, 0, 0},
    {"present", 2270577441u, 0, 1},
    {"zero arguments", 0u, 1, 1},
};
enum DesktopFocusCalled : uint8_t { desktop_focus_calls_focus };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopFocusCall {
    DesktopFocusCalled called{};
    uint8_t argument_count{};
    DesktopFocusRef arguments[2]{};
    DesktopFocusRef result{};
};
inline constexpr DesktopFocusCall desktop_focus_calls[] = {
    {desktop_focus_calls_focus, 2, {{desktop_focus_desktop, 0}, {-1, 2270577441}}, {-1, 0}},
    {desktop_focus_calls_focus, 2, {{desktop_focus_desktop, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qkpxsmhmmz.

// Reference cases, generated: set jznhjrqymp, 3 cases. Do not edit by hand.
enum IndexReadBuffer : int8_t { index_read_slider };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IndexReadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IndexReadCase {
    IndexReadRef self{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t result{};
};
inline constexpr IndexReadCase index_read_cases[] = {
    {{index_read_slider, 0}, 99, 16, 16},
    {{index_read_slider, 0}, 71, 0, 0},
    {{index_read_slider, 0}, 1, -1, -1},
};
// End of reference cases jznhjrqymp.

// Reference cases, generated: set gmvywxkpzn, 6 cases. Do not edit by hand.
enum SliderNameBuffer : int8_t { slider_name_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SliderNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SliderNameCase {
    SliderNameRef text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};
inline constexpr SliderNameCase slider_name_cases[] = {
    {{slider_name_label, 0}, {83u, 108u, 105u, 100u, 101u, 114u, 0u, 0u, 0u}, 1u},
    {{slider_name_label, 0}, {115u, 108u, 105u, 100u, 101u, 114u, 0u, 0u, 0u}, 0u},
    {{slider_name_label, 0}, {83u, 108u, 105u, 100u, 101u, 0u, 0u, 0u, 0u}, 0u},
    {{slider_name_label, 0}, {83u, 108u, 105u, 100u, 101u, 114u, 115u, 0u, 0u}, 0u},
    {{slider_name_label, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases gmvywxkpzn.

// Reference cases, generated: set twzvjrhrmw, 6 cases. Do not edit by hand.
enum ListboxNameBuffer : int8_t { listbox_name_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListboxNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ListboxNameCase {
    ListboxNameRef text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};
inline constexpr ListboxNameCase listbox_name_cases[] = {
    {{listbox_name_label, 0}, {76u, 105u, 115u, 116u, 66u, 111u, 120u, 0u, 0u}, 1u},
    {{listbox_name_label, 0}, {108u, 105u, 115u, 116u, 98u, 111u, 120u, 0u, 0u}, 0u},
    {{listbox_name_label, 0}, {76u, 105u, 115u, 116u, 66u, 111u, 0u, 0u, 0u}, 0u},
    {{listbox_name_label, 0}, {76u, 105u, 115u, 116u, 66u, 111u, 120u, 115u, 0u}, 0u},
    {{listbox_name_label, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases twzvjrhrmw.

// Reference cases, generated: set gtrqtynwjx, 2 cases. Do not edit by hand.
enum SendNoticeBuffer : int8_t { send_notice_box, send_notice_parent };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendNoticeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SendNoticeCase {
    SendNoticeRef self{};
    SendNoticeRef box_parent{};
    uint32_t parent_calls{};
    /// Index into send_notice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SendNoticeCase send_notice_cases[] = {
    {{send_notice_box, 0}, {send_notice_parent, 0}, 16465168u, 0, 1},
    {{send_notice_box, 0}, {-1, 0}, 0u, 1, 0},
};
enum SendNoticeCalled : uint8_t { send_notice_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendNoticeCall {
    SendNoticeCalled called{};
    uint8_t argument_count{};
    SendNoticeRef arguments[2]{};
    SendNoticeRef result{};
};
inline constexpr SendNoticeCall send_notice_calls[] = {
    {send_notice_calls_notify, 2, {{send_notice_parent, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases gtrqtynwjx.

// Reference cases, generated: set rzsstmrkjg, 1 case. Do not edit by hand.
enum DesktopTickBuffer : int8_t { desktop_tick_desktop, desktop_tick_list, desktop_tick_first, desktop_tick_last, desktop_tick_ops };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopTickRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopTickCase {
    DesktopTickRef self{};
    DesktopTickRef desktop_first{};
    DesktopTickRef desktop_last{};
    DesktopTickRef list_first{};
    DesktopTickRef list_last{};
    DesktopTickRef first_ops{};
    DesktopTickRef last_ops{};
    uint32_t ops_tick{};
    /// Index into desktop_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopTickCase desktop_tick_cases[] = {
    {{desktop_tick_desktop, 0}, {desktop_tick_list, 0}, {-1, 939528460}, {desktop_tick_first, 0}, {desktop_tick_last, 0}, {desktop_tick_ops, 0}, {desktop_tick_ops, 0}, 10574608u, 0, 2},
};
enum DesktopTickCalled : uint8_t { desktop_tick_calls_tick };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopTickCall {
    DesktopTickCalled called{};
    uint8_t argument_count{};
    DesktopTickRef arguments[1]{};
    DesktopTickRef result{};
};
inline constexpr DesktopTickCall desktop_tick_calls[] = {
    {desktop_tick_calls_tick, 1, {{desktop_tick_first, 0}}, {-1, 0}},
    {desktop_tick_calls_tick, 1, {{desktop_tick_last, 0}}, {-1, 0}},
};
// End of reference cases rzsstmrkjg.

// Reference cases, generated: set mxwnnrqwrm, 1 case. Do not edit by hand.
enum DesktopPulseBuffer : int8_t { desktop_pulse_desktop, desktop_pulse_list, desktop_pulse_first, desktop_pulse_last, desktop_pulse_ops };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopPulseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DesktopPulseCase {
    DesktopPulseRef self{};
    DesktopPulseRef desktop_first{};
    DesktopPulseRef desktop_last{};
    DesktopPulseRef list_first{};
    DesktopPulseRef list_last{};
    DesktopPulseRef first_ops{};
    DesktopPulseRef last_ops{};
    uint32_t ops_tick{};
    /// Index into desktop_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DesktopPulseCase desktop_pulse_cases[] = {
    {{desktop_pulse_desktop, 0}, {desktop_pulse_list, 0}, {-1, 939528460}, {desktop_pulse_first, 0}, {desktop_pulse_last, 0}, {desktop_pulse_ops, 0}, {desktop_pulse_ops, 0}, 10574608u, 0, 2},
};
enum DesktopPulseCalled : uint8_t { desktop_pulse_calls_pulse };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopPulseCall {
    DesktopPulseCalled called{};
    uint8_t argument_count{};
    DesktopPulseRef arguments[1]{};
    DesktopPulseRef result{};
};
inline constexpr DesktopPulseCall desktop_pulse_calls[] = {
    {desktop_pulse_calls_pulse, 1, {{desktop_pulse_first, 0}}, {-1, 0}},
    {desktop_pulse_calls_pulse, 1, {{desktop_pulse_last, 0}}, {-1, 0}},
};
// End of reference cases mxwnnrqwrm.

// Reference cases, generated: set trphghvxzq, 6 cases. Do not edit by hand.
enum PressedBuffer : int8_t { pressed_window };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PressedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PressedCase {
    PressedRef self{};
    int32_t window_state{};
    uint8_t result{};
};
inline constexpr PressedCase pressed_cases[] = {
    {{pressed_window, 0}, 0, 0u},
    {{pressed_window, 0}, 1, 1u},
    {{pressed_window, 0}, 2, 0u},
    {{pressed_window, 0}, -1, 0u},
    {{pressed_window, 0}, 256, 0u},
    {{pressed_window, 0}, (-2147483647 - 1), 0u},
};
// End of reference cases trphghvxzq.

// Reference cases, generated: set nkkpppyxwn, 5 cases. Do not edit by hand.
enum ScrollClassBuffer : int8_t { scroll_class_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScrollClassRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScrollClassCase {
    ScrollClassRef key{};
    uint8_t text_chars[9]{};
    uint8_t result{};
};
inline constexpr ScrollClassCase scroll_class_cases[] = {
    {{scroll_class_text, 0}, {83u, 66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u}, 1u},
    {{scroll_class_text, 0}, {83u, 116u, 97u, 103u, 101u, 66u, 116u, 110u, 0u}, 0u},
    {{scroll_class_text, 0}, {115u, 98u, 117u, 116u, 116u, 111u, 110u, 0u, 0u}, 0u},
    {{scroll_class_text, 0}, {83u, 116u, 97u, 103u, 101u, 98u, 116u, 110u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases nkkpppyxwn.

// Reference cases, generated: set srgsggtkmt, 6 cases. Do not edit by hand.
enum EditBoxLabelBuffer : int8_t { edit_box_label_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditBoxLabelRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EditBoxLabelCase {
    EditBoxLabelRef text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};
inline constexpr EditBoxLabelCase edit_box_label_cases[] = {
    {{edit_box_label_label, 0}, {69u, 100u, 105u, 116u, 66u, 111u, 120u, 0u, 0u}, 1u},
    {{edit_box_label_label, 0}, {101u, 100u, 105u, 116u, 98u, 111u, 120u, 0u, 0u}, 0u},
    {{edit_box_label_label, 0}, {69u, 100u, 105u, 116u, 66u, 111u, 0u, 0u, 0u}, 0u},
    {{edit_box_label_label, 0}, {69u, 100u, 105u, 116u, 66u, 111u, 120u, 115u, 0u}, 0u},
    {{edit_box_label_label, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases srgsggtkmt.

// Reference cases, generated: set mzkqvztnnq, 6 cases. Do not edit by hand.
enum IwindowLabelBuffer : int8_t { iwindow_label_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwindowLabelRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwindowLabelCase {
    IwindowLabelRef text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};
inline constexpr IwindowLabelCase iwindow_label_cases[] = {
    {{iwindow_label_label, 0}, {73u, 87u, 105u, 110u, 100u, 111u, 119u, 0u, 0u}, 1u},
    {{iwindow_label_label, 0}, {105u, 119u, 105u, 110u, 100u, 111u, 119u, 0u, 0u}, 0u},
    {{iwindow_label_label, 0}, {73u, 87u, 105u, 110u, 100u, 111u, 0u, 0u, 0u}, 0u},
    {{iwindow_label_label, 0}, {73u, 87u, 105u, 110u, 100u, 111u, 119u, 115u, 0u}, 0u},
    {{iwindow_label_label, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases mzkqvztnnq.

// Reference cases, generated: set gymqvhqqnw, 6 cases. Do not edit by hand.
enum PanelLabelBuffer : int8_t { panel_label_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelLabelRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PanelLabelCase {
    PanelLabelRef text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};
inline constexpr PanelLabelCase panel_label_cases[] = {
    {{panel_label_label, 0}, {80u, 97u, 110u, 101u, 108u, 0u, 0u, 0u, 0u}, 1u},
    {{panel_label_label, 0}, {112u, 97u, 110u, 101u, 108u, 0u, 0u, 0u, 0u}, 0u},
    {{panel_label_label, 0}, {80u, 97u, 110u, 101u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{panel_label_label, 0}, {80u, 97u, 110u, 101u, 108u, 115u, 0u, 0u, 0u}, 0u},
    {{panel_label_label, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases gymqvhqqnw.
// clang-format on

void check_control_queries(const ToolkitAccess& access) {
    for (const auto& c : index_read_cases) {
        KingdomsSlider slider{};
        slider.maximum = c.slider_maximum;
        slider.value = c.slider_value;
        expect(access.slider_index(&slider) == c.result, "slider", "current index");
    }
    for (const auto& c : pressed_cases) {
        KingdomsWindow window{};
        window.state_index = c.window_state;
        expect(
            ops::window_is_pressed(&window, toolkit_rules::button_pressed_states[0], access) ==
                (c.result != 0),
            "button",
            "pressed state"
        );
    }
    const auto check_label = [](const auto& cases, const char* label) {
        for (const auto& c : cases) {
            const auto* text =
                c.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.label_letters);
            expect(ops::is_class_named(text, label) == (c.result != 0), label, "class name");
        }
    };
    check_label(slider_name_cases, "Slider");
    check_label(listbox_name_cases, "ListBox");
    check_label(panel_label_cases, "Panel");
    check_label(edit_box_label_cases, "EditBox");
    check_label(iwindow_label_cases, "IWindow");
    for (const auto& c : scroll_class_cases) {
        const auto* text = c.key.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.text_chars);
        expect(ops::is_class_named(text, "SButton") == (c.result != 0), "SButton", "class name");
    }
}

void check_parent_notice(const ToolkitAccess& access) {
    for (const auto& c : send_notice_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsListBox), sizeof(KingdomsWindow)};
        const Blocks b = make_blocks(sizes, 2);
        auto& window = record<KingdomsWindow>(ref_of(b, c.self));
        window.parent = ref_of(b, c.box_parent);
        record<KingdomsWindow>(b.at[send_notice_parent]).calls = c.parent_calls;
        begin_script("list notification");
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = send_notice_calls[i];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            push(Hook::notify, 2, args, 0);
        }
        g_note_source = b.at[send_notice_box];
        ops::window_notify_parent(&window, toolkit_rules::activated_code, 0, access);
        g_note_source = 0;
        end_script();
    }
}

void check_focus_installation() {
    for (const auto& c : desktop_focus_cases) {
        reset_arena();
        const oa_ref32 desk = make_desktop();
        const oa_ref32 target = arena_allocate(nullptr, sizeof(KingdomsWindow));
        ToolkitAccess access(
            arena_store(), scripted_hooks(), std::strcmp(c.name, "absent") == 0 ? 0u : desk
        );
        begin_script(c.name);
        oa_ref32 expected = 0;
        if (c.call_count != 0 && desktop_focus_calls[c.first_call].arguments[1].offset != 0) {
            expected = target;
            const int64_t args[] = {target, any_value};
            push(Hook::dispatch, 2, args, 0);
        }
        access.desktop_focus(c.window == 0 ? nullptr : &record<KingdomsWindow>(target));
        end_script();
        const auto& desktop = record<KingdomsUiBlock>(desk);
        expect(
            static_cast<oa_ref32>(desktop.leading[recorded_focus_word]) == expected,
            c.name,
            "installed focus"
        );
    }
}

template <class Cases, class Calls>
void check_desktop_walk(const Cases& cases, const Calls& calls, Hook hook) {
    for (const auto& c : cases) {
        reset_arena();
        // The list holds two windows separated by a vacant slot.
        const uint32_t sizes[] = {
            sizeof(KingdomsUiBlock), 12, sizeof(KingdomsWindow), sizeof(KingdomsWindow), 72
        };
        const Blocks b = make_blocks(sizes, 5);
        auto& desk = record<KingdomsUiBlock>(ref_of(b, c.self));
        desk.begin = ref_of(b, c.desktop_first);
        desk.end = desk.begin + 12;
        put_ref(desk.begin, ref_of(b, c.list_first));
        put_ref(desk.begin + 8, ref_of(b, c.list_last));
        record<KingdomsWindow>(ref_of(b, c.list_first)).calls = ref_of(b, c.first_ops);
        record<KingdomsWindow>(ref_of(b, c.list_last)).calls = ref_of(b, c.last_ops);
        const ToolkitAccess access(arena_store(), scripted_hooks(), ref_of(b, c.self));
        begin_script("desktop walk");
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const int64_t args[] = {value_of(b, calls[i].arguments[0])};
            push(hook, 1, args, 0);
        }
        if (hook == Hook::tick)
            ops::desktop_tick(&desk, access);
        else
            ops::desktop_pulse(&desk, access);
        end_script();
    }
}

} // namespace

int main() {
    check_desktop_services();
    reset_arena();
    const ToolkitAccess access(arena_store(), scripted_hooks());
    check_control_queries(access);
    check_parent_notice(access);
    check_focus_installation();
    check_desktop_walk(desktop_tick_cases, desktop_tick_calls, Hook::tick);
    check_desktop_walk(desktop_pulse_cases, desktop_pulse_calls, Hook::pulse_tree);
    check_window_state(access);
    check_window_shown(access);
    check_state_text(access);
    check_draw_background(access);
    check_hidden_parent(access);
    check_button_release(access);
    check_slider_init(access);
    check_slider_key(access);
    check_single_edit_key(access);
    check_default_key(access);
    check_edit_box_caption(access);
    check_dialog_focus(access);
    check_dialog_click(access);
    check_desktop_route(access);
    check_desktop_set_focus(access);
    check_destroy_owned(access);
    check_forward(access);
    check_class_test();
    check_frame_release(access);
    check_panel_focus(access);
    check_page_select(access);
    check_walk_with_removal(access);
    check_window_dispatch(access);
    check_frame_toggle(access);
    check_frame_drag(access);
    check_page_for(access);
    check_edit_box_key(access);
    check_storage(access);
    check_missing();
    reset_arena();
    return oa::test::check_exit_status();
}
