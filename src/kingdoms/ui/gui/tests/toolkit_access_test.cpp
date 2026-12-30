// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs the toolkit's shared bodies through ToolkitAccess over core records
// kept in a store of 32-bit references, and checks each against
// reference cases. A case's buffers become blocks of the
// store; its calls to other routines become the order in which the hooks
// must be asked, and what each answers.
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <source_location>
#include <type_traits>

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;
namespace ops = oa::ui::toolkit::ops;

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

/// Where a message or an event lies, any value for one on the stack.
int64_t place_of(const void* record) {
    return in_arena(record) ? arena_reference(nullptr, record) : any_value;
}

ToolkitHooks scripted_hooks() {
    ToolkitHooks h;
    h.dispatch = [](void*, oa_ref32 w, const WindowMessage* m) {
        return take2(Hook::dispatch, w, place_of(m)) != 0;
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
        take2(Hook::notify, w, place_of(note));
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
    h.default_key_down = [](void*, oa_ref32 w, const WindowMessage* m) {
        return take2(Hook::default_key_down, w, place_of(m)) != 0;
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

// The blocks of a case that stores references: each begins 256 bytes after the
// one before, as the recorded bytes of a stored reference count them.
Blocks make_spaced_blocks(const uint32_t* sizes, int32_t count) {
    constexpr uint32_t first = 0x1000;
    constexpr uint32_t apart = 0x100;
    Blocks blocks{};
    for (int32_t i = 0; i < count; ++i) {
        OA_CHECK(sizes[i] <= apart);
        blocks.at[i] = arena_base + first + apart * static_cast<uint32_t>(i);
    }
    g_arena.used = first + apart * static_cast<uint32_t>(count);
    return blocks;
}

// The whole store as it was before a call, to find any byte that changed.
uint8_t g_before[arena_bytes];

void keep_store() {
    std::memcpy(g_before, g_arena.bytes, sizeof g_before);
}

void expect_store_kept(const char* name) {
    expect(std::memcmp(g_arena.bytes, g_before, sizeof g_before) == 0, name, "the store's bytes");
}

/// The store holds the kept bytes with a case's recorded changes, and no other.
template <class Change, std::size_t N>
void expect_changes(
    const Blocks& blocks,
    const Change (&changes)[N],
    uint32_t first,
    uint32_t count,
    const char* name
) {
    for (uint32_t i = first; i < first + count; ++i) {
        g_before[blocks.at[changes[i].buffer] - arena_base + changes[i].offset] = changes[i].value;
    }
    expect_store_kept(name);
}

/// Expects one focus question of a case: the window asked, who asks and the direction.
template <class Call>
void push_focus(const Blocks& blocks, const Call& call) {
    int64_t args[3];
    for (int32_t i = 0; i < 3; ++i) {
        args[i] = value_of(blocks, call.arguments[i]);
    }
    push(Hook::focus_target, 3, args, value_of(blocks, call.result));
}

// ===========================================================================
// Recorded cases

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/gui/tests/cases/toolkit_access_test.txt"};

enum SelectStateBuffer : int8_t { select_state_window };

struct SelectStateCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t window_current{};
    int32_t window_count{};
    /// Index into select_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& select_state_cases = reference_file.cases<SelectStateCase, 6>("select_state");
inline const auto& select_state_changes = reference_file.changes<2>("select_state");

enum ShownBuffer : int8_t { shown_window, shown_parent, shown_root };

struct ShownCase {
    oa::test::Ref self{};
    uint8_t window_visible{};
    oa::test::Ref window_parent{};
    uint8_t parent_visible{};
    oa::test::Ref parent_parent{};
    uint8_t root_visible{};
    uint8_t result{};
};

inline const auto& shown_cases = reference_file.cases<ShownCase, 8>("shown");

enum StateTextBuffer : int8_t { state_text_window, state_text_row, state_text_src };

struct StateTextCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t state{};
    oa::test::Ref text{};
    int32_t style{};
    int32_t window_count{};
    oa::test::Ref window_texts{};
    int32_t row_handles[3]{};
    /// Index into state_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into state_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StateTextCalled : uint8_t { state_text_calls_release_text, state_text_calls_create_text };
using StateTextCall = oa::test::Call<StateTextCalled, 2>;

inline const auto& state_text_cases = reference_file.cases<StateTextCase, 6>("state_text");
inline const auto& state_text_changes = reference_file.changes<13>("state_text");
inline const auto& state_text_calls = reference_file.calls<StateTextCalled, 2, 5>("state_text");

enum DrawBackgroundBuffer : int8_t { draw_background_window, draw_background_frames, draw_background_parent };

struct DrawBackgroundCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t window_visible{};
    int32_t window_brush{};
    int32_t window_count{};
    oa::test::Ref window_images{};
    oa::test::Ref window_parent{};
    int32_t frames_id{};
    uint8_t parent_visible{};
    uint8_t result{};
    /// Index into draw_background_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawBackgroundCalled : uint8_t { draw_background_calls_draw, draw_background_calls_fill };
using DrawBackgroundCall = oa::test::Call<DrawBackgroundCalled, 5>;

inline const auto& draw_background_cases = reference_file.cases<DrawBackgroundCase, 4>("draw_background");
inline const auto& draw_background_calls = reference_file.calls<DrawBackgroundCalled, 5, 2>("draw_background");

enum AnimButtonReleaseBuffer : int8_t { anim_button_release_button, anim_button_release_table, anim_button_release_parent, anim_button_release_ptable, anim_button_release_sounds, anim_button_release_msg };

struct AnimButtonReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref button_calls{};
    oa::test::Ref button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    oa::test::Ref button_sounds{};
    uint32_t table_contains{};
    oa::test::Ref parent_calls{};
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

enum AnimButtonReleaseCalled : uint8_t { anim_button_release_calls_release_capture, anim_button_release_calls_contains, anim_button_release_calls_play_sound, anim_button_release_calls_parent_notify };

inline const auto& anim_button_release_cases = reference_file.cases<AnimButtonReleaseCase, 5>("anim_button_release");
inline const auto& anim_button_release_changes = reference_file.changes<2>("anim_button_release");
inline const auto& anim_button_release_calls = reference_file.calls<AnimButtonReleaseCalled, 3, 8>("anim_button_release");

enum ButtonReleaseBuffer : int8_t { button_release_button, button_release_table, button_release_parent, button_release_ptable, button_release_sounds, button_release_msg };

struct ButtonReleaseCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref button_calls{};
    oa::test::Ref button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    oa::test::Ref button_sounds{};
    uint32_t table_contains{};
    oa::test::Ref parent_calls{};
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

enum ButtonReleaseCalled : uint8_t { button_release_calls_release_capture, button_release_calls_contains, button_release_calls_play_sound, button_release_calls_parent_notify };

inline const auto& button_release_cases = reference_file.cases<ButtonReleaseCase, 3>("button_release");
inline const auto& button_release_changes = reference_file.changes<2>("button_release");
inline const auto& button_release_calls = reference_file.calls<ButtonReleaseCalled, 3, 7>("button_release");

enum SliderConstructBuffer : int8_t { slider_construct_store };

struct SliderConstructCase {
    const char* name{};
    oa::test::Ref slider{};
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

enum SliderConstructCalled : uint8_t { slider_construct_calls_base, slider_construct_calls_states, slider_construct_calls_index };
using SliderConstructCall = oa::test::Call<SliderConstructCalled, 2>;

inline const auto& slider_construct_cases = reference_file.cases<SliderConstructCase, 1>("slider_construct");
inline const auto& slider_construct_changes = reference_file.changes<10>("slider_construct");
inline const auto& slider_construct_calls = reference_file.calls<SliderConstructCalled, 2, 3>("slider_construct");

enum KeyDownBuffer : int8_t { key_down_box, key_down_msg };

struct KeyDownCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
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

enum KeyDownCalled : uint8_t { key_down_calls_set };
using KeyDownCall = oa::test::Call<KeyDownCalled, 2>;

inline const auto& key_down_cases = reference_file.cases<KeyDownCase, 6>("key_down");
inline const auto& key_down_calls = reference_file.calls<KeyDownCalled, 2, 6>("key_down");

enum SingleEditKeyBuffer : int8_t { single_edit_key_edit, single_edit_key_table, single_edit_key_msg };

struct SingleEditKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref edit_calls{};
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

enum SingleEditKeyCalled : uint8_t { single_edit_key_calls_takes, single_edit_key_calls_changed, single_edit_key_calls_erase_selection, single_edit_key_calls_insert, single_edit_key_calls_key_is_down, single_edit_key_calls_move_end, single_edit_key_calls_erase_char, single_edit_key_calls_move_home, single_edit_key_calls_move_left, single_edit_key_calls_move_word_left, single_edit_key_calls_move_right, single_edit_key_calls_move_word_right, single_edit_key_calls_default_key };
using SingleEditKeyCall = oa::test::Call<SingleEditKeyCalled, 2>;

inline const auto& single_edit_key_cases = reference_file.cases<SingleEditKeyCase, 12>("single_edit_key");
inline const auto& single_edit_key_calls = reference_file.calls<SingleEditKeyCalled, 2, 34>("single_edit_key");

enum EditBoxCaptionBuffer : int8_t { edit_box_caption_box, edit_box_caption_src, edit_box_caption_dst };

struct EditBoxCaptionCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t box_width{};
    oa::test::Ref box_text{};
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

enum EditBoxCaptionCalled : uint8_t { edit_box_caption_calls_measure, edit_box_caption_calls_delete_char };
using EditBoxCaptionCall = oa::test::Call<EditBoxCaptionCalled, 4>;

inline const auto& edit_box_caption_cases = reference_file.cases<EditBoxCaptionCase, 4>("edit_box_caption");
inline const auto& edit_box_caption_changes = reference_file.changes<263>("edit_box_caption");
inline const auto& edit_box_caption_calls = reference_file.calls<EditBoxCaptionCalled, 4, 5>("edit_box_caption");

enum EditBoxKeyBuffer : int8_t { edit_box_key_box, edit_box_key_msg };

struct EditBoxKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    int32_t box_width{};
    oa::test::Ref box_text{};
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

enum EditBoxKeyCalled : uint8_t { edit_box_key_calls_insert_key, edit_box_key_calls_delete_char, edit_box_key_calls_beep, edit_box_key_calls_default_key };
using EditBoxKeyCall = oa::test::Call<EditBoxKeyCalled, 2>;

inline const auto& edit_box_key_cases = reference_file.cases<EditBoxKeyCase, 6>("edit_box_key");
inline const auto& edit_box_key_calls = reference_file.calls<EditBoxKeyCalled, 2, 6>("edit_box_key");

enum DialogFocusTargetBuffer : int8_t { dialog_focus_target_dialog, dialog_focus_target_kids, dialog_focus_target_a, dialog_focus_target_b, dialog_focus_target_c, dialog_focus_target_parent, dialog_focus_target_atable, dialog_focus_target_btable, dialog_focus_target_ctable, dialog_focus_target_ptable };

struct DialogFocusTargetCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref from{};
    uint32_t backwards{};
    oa::test::Ref dialog_calls{};
    uint8_t dialog_enabled{};
    uint8_t dialog_hittable{};
    oa::test::Ref dialog_parent{};
    oa::test::Ref dialog_children_begin{};
    oa::test::Ref dialog_children_end{};
    oa::test::Ref kids_entries[3]{};
    oa::test::Ref a_calls{};
    oa::test::Ref b_calls{};
    oa::test::Ref c_calls{};
    oa::test::Ref parent_calls{};
    uint8_t parent_enabled{};
    uint32_t atable_focus{};
    uint32_t btable_focus{};
    uint32_t ctable_focus{};
    uint32_t ptable_focus{};
    oa::test::Ref result{};
    /// Index into dialog_focus_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogFocusTargetCalled : uint8_t { dialog_focus_target_calls_a_focus, dialog_focus_target_calls_b_focus, dialog_focus_target_calls_c_focus, dialog_focus_target_calls_parent_focus };
using DialogFocusTargetCall = oa::test::Call<DialogFocusTargetCalled, 3>;

inline const auto& dialog_focus_target_cases = reference_file.cases<DialogFocusTargetCase, 6>("dialog_focus_target");
inline const auto& dialog_focus_target_calls = reference_file.calls<DialogFocusTargetCalled, 3, 10>("dialog_focus_target");

enum DialogClickBuffer : int8_t { dialog_click_dialog, dialog_click_table, dialog_click_msg };

struct DialogClickCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref dialog_calls{};
    uint32_t table_contains{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint32_t result{};
    /// Index into dialog_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogClickCalled : uint8_t { dialog_click_calls_contains, dialog_click_calls_beep };
using DialogClickCall = oa::test::Call<DialogClickCalled, 3>;

inline const auto& dialog_click_cases = reference_file.cases<DialogClickCase, 2>("dialog_click");
inline const auto& dialog_click_calls = reference_file.calls<DialogClickCalled, 3, 3>("dialog_click");

enum DesktopRouteBuffer : int8_t { desktop_route_desk, desktop_route_msg, desktop_route_wa, desktop_route_wb, desktop_route_table };

struct DesktopRouteCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref message{};
    oa::test::Ref desk_focus{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desk_hover{};
    uint32_t msg_code{};
    uint32_t msg_key{};
    int32_t msg_x{};
    int32_t msg_y{};
    oa::test::Ref wa_table{};
    oa::test::Ref wb_table{};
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

enum DesktopRouteCalled : uint8_t { desktop_route_calls_dispatch, desktop_route_calls_deepest, desktop_route_calls_window_at, desktop_route_calls_set_focus, desktop_route_calls_focus_target, desktop_route_calls_enter, desktop_route_calls_leave };
using DesktopRouteCall = oa::test::Call<DesktopRouteCalled, 3>;

inline const auto& desktop_route_cases = reference_file.cases<DesktopRouteCase, 5>("desktop_route");
inline const auto& desktop_route_changes = reference_file.changes<1>("desktop_route");
inline const auto& desktop_route_calls = reference_file.calls<DesktopRouteCalled, 3, 12>("desktop_route");

enum DesktopSetFocusBuffer : int8_t { desktop_set_focus_desk, desktop_set_focus_wa, desktop_set_focus_wb };

struct DesktopSetFocusCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref window{};
    oa::test::Ref desk_focus{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desk_hover{};
    /// Index into desktop_set_focus_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_set_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopSetFocusCalled : uint8_t { desktop_set_focus_calls_dispatch };
using DesktopSetFocusCall = oa::test::Call<DesktopSetFocusCalled, 2>;

inline const auto& desktop_set_focus_cases = reference_file.cases<DesktopSetFocusCase, 5>("desktop_set_focus");
inline const auto& desktop_set_focus_changes = reference_file.changes<5>("desktop_set_focus");
inline const auto& desktop_set_focus_calls = reference_file.calls<DesktopSetFocusCalled, 2, 4>("desktop_set_focus");

enum DesktopDestroyOwnedBuffer : int8_t { desktop_destroy_owned_desk, desktop_destroy_owned_tops, desktop_destroy_owned_wa, desktop_destroy_owned_wb, desktop_destroy_owned_wc, desktop_destroy_owned_table };

struct DesktopDestroyOwnedCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref desk_begin{};
    oa::test::Ref desk_end{};
    oa::test::Ref tops_items[3]{};
    oa::test::Ref wa_table{};
    uint8_t wa_owned{};
    oa::test::Ref wb_table{};
    uint8_t wb_owned{};
    oa::test::Ref wc_table{};
    uint8_t wc_owned{};
    uint32_t table_destroy_slot{};
    /// Index into desktop_destroy_owned_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_destroy_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopDestroyOwnedCalled : uint8_t { desktop_destroy_owned_calls_teardown, desktop_destroy_owned_calls_delete_window, desktop_destroy_owned_calls_clean_children };
using DesktopDestroyOwnedCall = oa::test::Call<DesktopDestroyOwnedCalled, 2>;

inline const auto& desktop_destroy_owned_cases = reference_file.cases<DesktopDestroyOwnedCase, 4>("desktop_destroy_owned");
inline const auto& desktop_destroy_owned_changes = reference_file.changes<3>("desktop_destroy_owned");
inline const auto& desktop_destroy_owned_calls = reference_file.calls<DesktopDestroyOwnedCalled, 2, 12>("desktop_destroy_owned");

enum CheckBoxRightUpBuffer : int8_t { check_box_right_up_widget, check_box_right_up_table, check_box_right_up_event };

struct CheckBoxRightUpCase {
    const char* name{};
    oa::test::Ref box{};
    oa::test::Ref message{};
    oa::test::Ref widget_calls{};
    uint32_t table_release{};
    /// Index into check_box_right_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CheckBoxRightUpCalled : uint8_t { check_box_right_up_calls_release };
using CheckBoxRightUpCall = oa::test::Call<CheckBoxRightUpCalled, 2>;

inline const auto& check_box_right_up_cases = reference_file.cases<CheckBoxRightUpCase, 1>("check_box_right_up");
inline const auto& check_box_right_up_calls = reference_file.calls<CheckBoxRightUpCalled, 2, 1>("check_box_right_up");

enum DialogClassNameBuffer : int8_t { dialog_class_name_text };

struct DialogClassNameCase {
    const char* name{};
    oa::test::Ref class_name{};
    uint32_t result{};
};

inline const auto& dialog_class_name_cases = reference_file.cases<DialogClassNameCase, 8>("dialog_class_name");

enum FrameReleaseBuffer : int8_t { frame_release_frame };

struct FrameReleaseCase {
    const char* name{};
    oa::test::Ref self{};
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

enum FrameReleaseCalled : uint8_t { frame_release_calls_release_capture };

inline const auto& frame_release_cases = reference_file.cases<FrameReleaseCase, 2>("frame_release");
inline const auto& frame_release_changes = reference_file.changes<1>("frame_release");
inline const auto& frame_release_calls = reference_file.calls<FrameReleaseCalled, 1, 2>("frame_release");

enum FrameMinimizeBuffer : int8_t { frame_minimize_frame };

struct FrameMinimizeCase {
    const char* name{};
    oa::test::Ref self{};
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

enum FrameMinimizeCalled : uint8_t { frame_minimize_calls_set_width, frame_minimize_calls_set_height, frame_minimize_calls_children };

inline const auto& frame_minimize_cases = reference_file.cases<FrameMinimizeCase, 2>("frame_minimize");
inline const auto& frame_minimize_changes = reference_file.changes<8>("frame_minimize");
inline const auto& frame_minimize_calls = reference_file.calls<FrameMinimizeCalled, 2, 3>("frame_minimize");

enum FrameRestoreBuffer : int8_t { frame_restore_frame };

struct FrameRestoreCase {
    const char* name{};
    oa::test::Ref self{};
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

enum FrameRestoreCalled : uint8_t { frame_restore_calls_set_width, frame_restore_calls_set_height, frame_restore_calls_children };

inline const auto& frame_restore_cases = reference_file.cases<FrameRestoreCase, 2>("frame_restore");
inline const auto& frame_restore_changes = reference_file.changes<8>("frame_restore");
inline const auto& frame_restore_calls = reference_file.calls<FrameRestoreCalled, 2, 3>("frame_restore");

enum FrameDragBuffer : int8_t { frame_drag_frame, frame_drag_table, frame_drag_msg };

struct FrameDragCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref frame_calls{};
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

enum FrameDragCalled : uint8_t { frame_drag_calls_contains, frame_drag_calls_capture };
using FrameDragCall = oa::test::Call<FrameDragCalled, 3>;

inline const auto& frame_drag_cases = reference_file.cases<FrameDragCase, 3>("frame_drag");
inline const auto& frame_drag_changes = reference_file.changes<3>("frame_drag");
inline const auto& frame_drag_calls = reference_file.calls<FrameDragCalled, 3, 3>("frame_drag");

enum WindowDispatchBuffer : int8_t { window_dispatch_window, window_dispatch_message, window_dispatch_ops };

struct WindowDispatchCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_table{};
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

enum WindowDispatchCalled : uint8_t { window_dispatch_calls_draw, window_dispatch_calls_reserved_2, window_dispatch_calls_reserved_3, window_dispatch_calls_focus_gained, window_dispatch_calls_focus_lost, window_dispatch_calls_key_down, window_dispatch_calls_key_up, window_dispatch_calls_mouse_move, window_dispatch_calls_left_down, window_dispatch_calls_left_up, window_dispatch_calls_left_double, window_dispatch_calls_right_down, window_dispatch_calls_right_up, window_dispatch_calls_right_double, window_dispatch_calls_middle_down, window_dispatch_calls_middle_up, window_dispatch_calls_middle_double, window_dispatch_calls_wheel };

inline const auto& window_dispatch_cases = reference_file.cases<WindowDispatchCase, 22>("window_dispatch");
inline const auto& window_dispatch_calls = reference_file.calls<WindowDispatchCalled, 2, 18>("window_dispatch");

enum PanelFocusBuffer : int8_t { panel_focus_panel, panel_focus_kids, panel_focus_first, panel_focus_second, panel_focus_third, panel_focus_table, panel_focus_other };

struct PanelFocusCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref from{};
    uint32_t backwards{};
    oa::test::Ref panel_begin{};
    oa::test::Ref panel_end{};
    oa::test::Ref kids_items[3]{};
    oa::test::Ref first_table{};
    oa::test::Ref second_table{};
    oa::test::Ref third_table{};
    uint32_t table_focus_slot{};
    oa::test::Ref result{};
    /// Index into panel_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PanelFocusCalled : uint8_t { panel_focus_calls_child_focus, panel_focus_calls_fallback };
using PanelFocusCall = oa::test::Call<PanelFocusCalled, 3>;

inline const auto& panel_focus_cases = reference_file.cases<PanelFocusCase, 3>("panel_focus");
inline const auto& panel_focus_calls = reference_file.calls<PanelFocusCalled, 3, 6>("panel_focus");

enum SelectPageBuffer : int8_t { select_page_pages, select_page_first, select_page_second };

struct SelectPageCase {
    oa::test::Ref self{};
    oa::test::Ref new_page{};
    oa::test::Ref pages_selected{};
    uint8_t first_visible{};
    uint8_t second_visible{};
    /// Index into select_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& select_page_cases = reference_file.cases<SelectPageCase, 3>("select_page");
inline const auto& select_page_changes = reference_file.changes<6>("select_page");

enum PageForBuffer : int8_t { page_for_pages, page_for_slots, page_for_pairs, page_for_p1, page_for_t1, page_for_p2, page_for_t2 };

struct PageForCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref tab{};
    oa::test::Ref pages_begin{};
    oa::test::Ref pages_end{};
    oa::test::Ref slots_pairs[3]{};
    oa::test::Ref pairs_links[4]{};
    oa::test::Ref result{};
};

inline const auto& page_for_cases = reference_file.cases<PageForCase, 6>("page_for");

struct SingleEditTakesCase {
    const char* name{};
    uint32_t self{};
    int32_t key{};
    uint8_t result{};
};

inline const auto& single_edit_takes_cases = reference_file.cases<SingleEditTakesCase, 5>("single_edit_takes");

enum WindowDefaultKeyBuffer : int8_t { window_default_key_window, window_default_key_parent, window_default_key_table, window_default_key_msg };

struct WindowDefaultKeyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    oa::test::Ref window_calls{};
    oa::test::Ref window_parent{};
    oa::test::Ref parent_calls{};
    uint32_t table_focus{};
    uint32_t table_key_down{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into window_default_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WindowDefaultKeyCalled : uint8_t { window_default_key_calls_parent_key_down, window_default_key_calls_focus_target, window_default_key_calls_key_is_down, window_default_key_calls_set_focus };
using WindowDefaultKeyCall = oa::test::Call<WindowDefaultKeyCalled, 2>;

inline const auto& window_default_key_cases = reference_file.cases<WindowDefaultKeyCase, 3>("window_default_key");
inline const auto& window_default_key_calls = reference_file.calls<WindowDefaultKeyCalled, 2, 2>("window_default_key");

enum PageNotifyBuffer : int8_t { page_notify_control, page_notify_slots, page_notify_pair, page_notify_page_a, page_notify_page_b, page_notify_tab, page_notify_note, page_notify_parent_obj, page_notify_table };

struct PageNotifyCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref note_ref{};
    oa::test::Ref control_parent{};
    oa::test::Ref control_current_page{};
    oa::test::Ref control_pages_begin{};
    oa::test::Ref control_pages_end{};
    oa::test::Ref slots_entries[2]{};
    oa::test::Ref pair_page{};
    oa::test::Ref pair_tab{};
    uint8_t page_a_shown{};
    uint8_t page_b_shown{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    oa::test::Ref parent_obj_calls{};
    uint32_t table_notify{};
    /// Index into page_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PageNotifyCalled : uint8_t { page_notify_calls_notify };
using PageNotifyCall = oa::test::Call<PageNotifyCalled, 2>;

inline const auto& page_notify_cases = reference_file.cases<PageNotifyCase, 5>("page_notify");
inline const auto& page_notify_changes = reference_file.changes<3>("page_notify");
inline const auto& page_notify_calls = reference_file.calls<PageNotifyCalled, 2, 1>("page_notify");

enum IwndFocusBuffer : int8_t { iwnd_focus_frame, iwnd_focus_slots, iwnd_focus_kid_a, iwnd_focus_kid_b, iwnd_focus_parent_obj, iwnd_focus_table };

struct IwndFocusCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref from{};
    uint32_t flag{};
    uint8_t frame_shown{};
    uint8_t frame_focusable{};
    oa::test::Ref frame_parent{};
    oa::test::Ref frame_children_begin{};
    oa::test::Ref frame_children_end{};
    uint8_t frame_minimized{};
    oa::test::Ref slots_entries[2]{};
    oa::test::Ref kid_a_calls{};
    oa::test::Ref kid_b_calls{};
    oa::test::Ref parent_obj_calls{};
    uint32_t table_focus{};
    oa::test::Ref result{};
    /// Index into iwnd_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IwndFocusCalled : uint8_t { iwnd_focus_calls_focus };
using IwndFocusCall = oa::test::Call<IwndFocusCalled, 3>;

inline const auto& iwnd_focus_cases = reference_file.cases<IwndFocusCase, 6>("iwnd_focus");
inline const auto& iwnd_focus_calls = reference_file.calls<IwndFocusCalled, 3, 6>("iwnd_focus");

enum IwndMinimizeBuffer : int8_t { iwnd_minimize_frame, iwnd_minimize_source, iwnd_minimize_text, iwnd_minimize_note };

struct IwndMinimizeCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref note_ref{};
    uint8_t frame_minimized{};
    oa::test::Ref source_name{};
    int32_t note_code{};
    oa::test::Ref note_source{};
    /// Index into iwnd_minimize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IwndMinimizeCalled : uint8_t { iwnd_minimize_calls_minimize };

inline const auto& iwnd_minimize_cases = reference_file.cases<IwndMinimizeCase, 5>("iwnd_minimize");
inline const auto& iwnd_minimize_calls = reference_file.calls<IwndMinimizeCalled, 1, 1>("iwnd_minimize");

enum DragBuffer : int8_t { drag_frame, drag_msg };

struct DragCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    int32_t frame_left{};
    int32_t frame_top{};
    int32_t frame_width{};
    int32_t frame_height{};
    uint8_t frame_minimized{};
    uint8_t frame_dragging{};
    int32_t frame_anchor_x{};
    int32_t frame_anchor_y{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DragCalled : uint8_t { drag_calls_desktop_width, drag_calls_desktop_height };

inline const auto& drag_cases = reference_file.cases<DragCase, 6>("drag");
inline const auto& drag_changes = reference_file.changes<27>("drag");
inline const auto& drag_calls = reference_file.calls<DragCalled, 1, 8>("drag");

enum HandleEnterBuffer : int8_t { handle_enter_frame, handle_enter_msg };

struct HandleEnterCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref msg_ref{};
    uint8_t frame_minimized{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into handle_enter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HandleEnterCalled : uint8_t { handle_enter_calls_default_key, handle_enter_calls_restore };
using HandleEnterCall = oa::test::Call<HandleEnterCalled, 2>;

inline const auto& handle_enter_cases = reference_file.cases<HandleEnterCase, 5>("handle_enter");
inline const auto& handle_enter_calls = reference_file.calls<HandleEnterCalled, 2, 3>("handle_enter");

enum GroupCycleBuffer : int8_t {
    group_cycle_box,
    group_cycle_parent,
    group_cycle_first,
    group_cycle_middle,
    group_cycle_last,
    group_cycle_target,
    group_cycle_slots,
    group_cycle_table
};

struct GroupCycleCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref origin{};
    uint8_t backwards{};
    oa::test::Ref box_parent{};
    oa::test::Ref box_begin{};
    oa::test::Ref box_end{};
    oa::test::Ref parent_calls{};
    oa::test::Ref first_calls{};
    oa::test::Ref middle_calls{};
    oa::test::Ref last_calls{};
    oa::test::Ref slots_children[4]{};
    oa::test::Ref result{};
    /// Index into group_cycle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroupCycleCalled : uint8_t { group_cycle_calls_focus };

inline const auto& group_cycle_cases = reference_file.cases<GroupCycleCase, 10>("group_cycle");
inline const auto& group_cycle_calls = reference_file.calls<GroupCycleCalled, 3, 14>("group_cycle");

enum DrawAllBuffer : int8_t {
    draw_all_desk,
    draw_all_slots,
    draw_all_window_a,
    draw_all_window_b,
    draw_all_table,
    draw_all_msg
};

struct DrawAllCase {
    const char* name{};
    oa::test::Ref desktop{};
    oa::test::Ref desk_focus{};
    oa::test::Ref desk_capture{};
    oa::test::Ref desk_hover{};
    oa::test::Ref desk_begin{};
    oa::test::Ref desk_end{};
    oa::test::Ref slots_items[3]{};
    int32_t msg_code{};
    int32_t msg_x{};
    int32_t msg_y{};
    /// Index into draw_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawAllCalled : uint8_t { draw_all_calls_dispatch };

using DrawAllCall = oa::test::Call<DrawAllCalled, 2>;

inline const auto& draw_all_cases = reference_file.cases<DrawAllCase, 3>("draw_all");
inline const auto& draw_all_calls = reference_file.calls<DrawAllCalled, 2, 3>("draw_all");

enum CycleChildBuffer : int8_t {
    cycle_child_dialog,
    cycle_child_slots,
    cycle_child_table,
    cycle_child_first,
    cycle_child_second,
    cycle_child_third,
    cycle_child_parent
};

struct CycleChildCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref from_window{};
    uint8_t backwards{};
    uint8_t dialog_shown{};
    oa::test::Ref dialog_parent{};
    oa::test::Ref dialog_begin{};
    oa::test::Ref dialog_end{};
    oa::test::Ref slots_a{};
    oa::test::Ref slots_b{};
    oa::test::Ref slots_c{};
    uint32_t table_focus{};
    oa::test::Ref first_calls{};
    uint8_t first_shown{};
    oa::test::Ref second_calls{};
    uint8_t second_shown{};
    oa::test::Ref third_calls{};
    uint8_t third_shown{};
    oa::test::Ref parent_calls{};
    uint8_t parent_shown{};
    oa::test::Ref result{};
    /// Index into cycle_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CycleChildCalled : uint8_t { cycle_child_calls_target };

inline const auto& cycle_child_cases = reference_file.cases<CycleChildCase, 15>("cycle_child");
inline const auto& cycle_child_calls = reference_file.calls<CycleChildCalled, 3, 17>("cycle_child");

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
    const oa::ui::toolkit::PressRule& rule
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
// A page control's events, a frame's events, focus, moves and keys, the focus of
// a group and a dialog, and the desktop's drawing

void check_page_notify(const ToolkitAccess& access) {
    for (const PageNotifyCase& c : page_notify_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {
            sizeof(KingdomsPageControl), 8, 8, w, w, w, sizeof(WindowNotify), w, 64
        };
        const Blocks b = make_spaced_blocks(sizes, 9);
        auto& control = record<KingdomsPageControl>(b.at[page_notify_control]);
        control.window.parent = ref_of(b, c.control_parent);
        control.current_page = ref_of(b, c.control_current_page);
        control.pages_begin = ref_of(b, c.control_pages_begin);
        control.pages_end = ref_of(b, c.control_pages_end);
        put_ref(b.at[page_notify_slots], ref_of(b, c.slots_entries[0]));
        put_ref(b.at[page_notify_slots] + 4, ref_of(b, c.slots_entries[1]));
        put_ref(b.at[page_notify_pair], ref_of(b, c.pair_page));
        put_ref(b.at[page_notify_pair] + 4, ref_of(b, c.pair_tab));
        record<KingdomsWindow>(b.at[page_notify_page_a]).enabled = c.page_a_shown;
        record<KingdomsWindow>(b.at[page_notify_page_b]).enabled = c.page_b_shown;
        auto& note = record<WindowNotify>(b.at[page_notify_note]);
        note.code = c.note_code;
        note.source = ref_of(b, c.note_source);
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageNotifyCall& call = page_notify_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            push(Hook::notify, 2, args, 0);
        }
        const WindowNotify* event = c.note_ref.buffer < 0 ? nullptr : &note;
        ops::page_control_on_notify(&control, event, toolkit_rules::activated_code, access);
        end_script();
        expect_changes(b, page_notify_changes, c.first_change, c.change_count, c.name);
    }
}

void check_iwnd_focus(const ToolkitAccess& access) {
    for (const IwndFocusCase& c : iwnd_focus_cases) {
        reset_arena();
        const uint32_t f = sizeof(KingdomsIWnd);
        const uint32_t sizes[] = {f, 8, f, f, f, 64};
        const Blocks b = make_spaced_blocks(sizes, 6);
        auto& frame = record<KingdomsIWnd>(b.at[iwnd_focus_frame]);
        KingdomsWindow& window = frame.window.window;
        window.enabled = c.frame_shown;
        window.hittable = c.frame_focusable;
        window.parent = ref_of(b, c.frame_parent);
        window.children_begin = ref_of(b, c.frame_children_begin);
        window.children_end = ref_of(b, c.frame_children_end);
        frame.window.filled = c.frame_minimized;
        put_ref(b.at[iwnd_focus_slots], ref_of(b, c.slots_entries[0]));
        put_ref(b.at[iwnd_focus_slots] + 4, ref_of(b, c.slots_entries[1]));
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            push_focus(b, iwnd_focus_calls[k]);
        }
        auto* from = access.resolve<KingdomsIWnd>(ref_of(b, c.from));
        KingdomsIWnd* target = ops::iwnd_focus_target(
            &frame, from, (c.flag & 0xff) != 0, toolkit_rules::focus_parent_ask, access
        );
        end_script();
        expect(access.reference(target) == ref_of(b, c.result), c.name, "the focus target");
        expect_store_kept(c.name);
    }
}

/// A frame reads the sender of an event as a frame.
struct FrameNoteAccess : ToolkitAccess {
    using ToolkitAccess::ToolkitAccess;

    [[nodiscard]] KingdomsIWnd* notify_source(const WindowNotify* note) const {
        return resolve<KingdomsIWnd>(note->source);
    }
};

void check_iwnd_minimize(const ToolkitAccess& base) {
    // The names the recorded cases gave the sender.
    const char* const names[] = {
        "", "MINIMIZE_BUTTON", "MINIMIZE_BUTTON", "MINIMIZE_BUTTON", "CLOSE_BUTTON"
    };
    static_assert(std::size(names) == oa::test::row_count<decltype(iwnd_minimize_cases)>);
    for (std::size_t n = 0; n < std::size(names); ++n) {
        const IwndMinimizeCase& c = iwnd_minimize_cases[n];
        reset_arena();
        const uint32_t sizes[] = {
            sizeof(KingdomsIWnd), sizeof(KingdomsIWnd), 16, sizeof(WindowNotify)
        };
        const Blocks b = make_spaced_blocks(sizes, 4);
        // The store gives a name by its text's place, not by a slot.
        ToolkitStore store = base.store();
        store.name_text = [](void*, oa_ref32 name) {
            return reinterpret_cast<char*>(arena_byte(nullptr, name));
        };
        const FrameNoteAccess access(store, scripted_hooks());
        std::memcpy(
            arena_byte(nullptr, b.at[iwnd_minimize_text]), names[n], std::strlen(names[n]) + 1
        );
        auto& frame = record<KingdomsIWnd>(b.at[iwnd_minimize_frame]);
        frame.window.filled = c.frame_minimized;
        frame.window.window.state_count = 3;
        record<KingdomsIWnd>(b.at[iwnd_minimize_source]).window.window.name =
            ref_of(b, c.source_name);
        auto& note = record<WindowNotify>(b.at[iwnd_minimize_note]);
        note.code = c.note_code;
        note.source = ref_of(b, c.note_source);
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            // Minimising has cases of its own (check_frame_toggle). It sets the
            // width and the height, and the frame is laid out again after each.
            const int64_t args[] = {value_of(b, iwnd_minimize_calls[k].arguments[0])};
            push(Hook::refresh, 1, args, 0);
            push(Hook::refresh, 1, args, 0);
        }
        ops::iwnd_on_notify(
            &frame,
            c.note_ref.buffer < 0 ? nullptr : &note,
            toolkit_rules::activated_code,
            "MINIMIZE_BUTTON",
            toolkit_rules::frame_icon_state,
            access
        );
        end_script();
        if (c.call_count == 0) {
            expect_store_kept(c.name);
        } else {
            expect(frame.window.filled == 1, c.name, "the frame is minimised");
        }
    }
}

void check_iwnd_move(const ToolkitAccess& base) {
    constexpr int32_t desktop_width = 640;
    constexpr int32_t desktop_height = 480;
    constexpr int32_t margin = 5; // pixels of an open frame that stay on the desktop
    for (const DragCase& c : drag_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsIWnd), sizeof(WindowMessage)};
        const Blocks b = make_spaced_blocks(sizes, 2);
        const oa_ref32 desk = make_desktop();
        auto& desktop = record<KingdomsUiBlock>(desk);
        desktop.leading[recorded_width_word] = desktop_width;
        desktop.leading[recorded_height_word] = desktop_height;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const bool width = drag_calls[k].called == drag_calls_desktop_width;
            expect(
                drag_calls[k].result.offset == (width ? desktop_width : desktop_height),
                c.name,
                "the desktop's size"
            );
        }
        const ToolkitAccess access(base.store(), scripted_hooks(), desk);
        auto& frame = record<KingdomsIWnd>(b.at[drag_frame]);
        KingdomsWindow& window = frame.window.window;
        window.left = c.frame_left;
        window.top = c.frame_top;
        window.width = c.frame_width;
        window.height = c.frame_height;
        frame.window.filled = c.frame_minimized;
        frame.dragging = c.frame_dragging;
        frame.anchor_x = c.frame_anchor_x;
        frame.anchor_y = c.frame_anchor_y;
        auto& msg = record<WindowMessage>(b.at[drag_msg]);
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        keep_store();
        begin_script(c.name);
        const WindowMessage* message = c.msg_ref.buffer < 0 ? nullptr : &msg;
        const bool handled = ops::iwnd_mouse_move(&frame, message, margin, access);
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the move's answer");
        expect_changes(b, drag_changes, c.first_change, c.change_count, c.name);
    }
}

void check_iwnd_key(const ToolkitAccess& access) {
    for (const HandleEnterCase& c : handle_enter_cases) {
        reset_arena();
        const uint32_t sizes[] = {sizeof(KingdomsIWnd), sizeof(WindowMessage)};
        const Blocks b = make_spaced_blocks(sizes, 2);
        auto& frame = record<KingdomsIWnd>(b.at[handle_enter_frame]);
        frame.window.filled = c.frame_minimized;
        frame.window.window.state_count = 3;
        auto& msg = record<WindowMessage>(b.at[handle_enter_msg]);
        msg.key = c.msg_key;
        keep_store();
        begin_script(c.name);
        bool restored = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const HandleEnterCall& call = handle_enter_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            if (call.called == handle_enter_calls_default_key) {
                push(Hook::default_key_down, 2, args, value_of(b, call.result));
            } else {
                // Restoring has cases of its own, as minimising does.
                push(Hook::refresh, 1, args, 0);
                push(Hook::refresh, 1, args, 0);
                restored = true;
            }
        }
        const WindowMessage* message = c.msg_ref.buffer < 0 ? nullptr : &msg;
        const bool handled = ops::iwnd_key_down(
            &frame, message, toolkit_rules::keys(), toolkit_rules::frame_open_state, access
        );
        end_script();
        expect(handled == ((c.result & 0xff) != 0), c.name, "the key's answer");
        if (restored) {
            expect(frame.window.filled == 0, c.name, "the frame is restored");
        } else {
            expect_store_kept(c.name);
        }
    }
}

void check_group_focus(const ToolkitAccess& access) {
    for (const GroupCycleCase& c : group_cycle_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {w, w, w, w, w, w, 16, 64};
        const Blocks b = make_spaced_blocks(sizes, 8);
        auto& box = record<KingdomsWindow>(b.at[group_cycle_box]);
        box.parent = ref_of(b, c.box_parent);
        box.children_begin = ref_of(b, c.box_begin);
        box.children_end = ref_of(b, c.box_end);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b.at[group_cycle_slots] + 4 * i, ref_of(b, c.slots_children[i]));
        }
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            push_focus(b, group_cycle_calls[k]);
        }
        auto* from = access.resolve<KingdomsWindow>(ref_of(b, c.origin));
        KingdomsWindow* target = ops::group_box_focus_target(&box, from, c.backwards != 0, access);
        end_script();
        expect(access.reference(target) == ref_of(b, c.result), c.name, "the focus target");
        expect_store_kept(c.name);
    }
}

void check_dialog_cycle(const ToolkitAccess& access) {
    for (const CycleChildCase& c : cycle_child_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {w, 12, 64, w, w, w, w};
        const Blocks b = make_spaced_blocks(sizes, 7);
        auto& dialog = record<KingdomsWindow>(b.at[cycle_child_dialog]);
        dialog.enabled = c.dialog_shown;
        dialog.parent = ref_of(b, c.dialog_parent);
        dialog.children_begin = ref_of(b, c.dialog_begin);
        dialog.children_end = ref_of(b, c.dialog_end);
        put_ref(b.at[cycle_child_slots], ref_of(b, c.slots_a));
        put_ref(b.at[cycle_child_slots] + 4, ref_of(b, c.slots_b));
        put_ref(b.at[cycle_child_slots] + 8, ref_of(b, c.slots_c));
        record<KingdomsWindow>(b.at[cycle_child_first]).enabled = c.first_shown;
        record<KingdomsWindow>(b.at[cycle_child_second]).enabled = c.second_shown;
        record<KingdomsWindow>(b.at[cycle_child_third]).enabled = c.third_shown;
        record<KingdomsWindow>(b.at[cycle_child_parent]).enabled = c.parent_shown;
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            push_focus(b, cycle_child_calls[k]);
        }
        auto* from = access.resolve<KingdomsWindow>(ref_of(b, c.from_window));
        KingdomsWindow* target = ops::dialog_focus_target(
            &dialog, from, c.backwards != 0, toolkit_rules::focus_parent_ask, access
        );
        end_script();
        expect(access.reference(target) == ref_of(b, c.result), c.name, "the focus target");
        expect_store_kept(c.name);
    }
}

void check_desktop_draw(const ToolkitAccess& base) {
    for (const DrawAllCase& c : draw_all_cases) {
        reset_arena();
        const uint32_t w = sizeof(KingdomsWindow);
        const uint32_t sizes[] = {sizeof(KingdomsUiBlock), 12, w, w, 64, sizeof(WindowMessage)};
        const Blocks b = make_spaced_blocks(sizes, 6);
        auto& desk = record<KingdomsUiBlock>(b.at[draw_all_desk]);
        desk.leading[recorded_focus_word] = static_cast<int32_t>(ref_of(b, c.desk_focus));
        desk.leading[recorded_capture_word] = static_cast<int32_t>(ref_of(b, c.desk_capture));
        desk.leading[recorded_hover_word] = static_cast<int32_t>(ref_of(b, c.desk_hover));
        desk.begin = ref_of(b, c.desk_begin);
        desk.end = ref_of(b, c.desk_end);
        for (uint32_t i = 0; i < 3; ++i) {
            put_ref(b.at[draw_all_slots] + 4 * i, ref_of(b, c.slots_items[i]));
        }
        ToolkitHooks hooks = scripted_hooks();
        hooks.dispatch = [](void*, oa_ref32 window, const WindowMessage* m) {
            expect(m->code == ToolkitAccess::codes().draw, g_script.name, "the message draws");
            expect(!in_arena(m), g_script.name, "the message is the desktop's own");
            return take2(Hook::dispatch, window, any_value) != 0;
        };
        const ToolkitAccess access(base.store(), hooks, ref_of(b, c.desktop));
        keep_store();
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DrawAllCall& call = draw_all_calls[k];
            const int64_t args[] = {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])};
            push(Hook::dispatch, 2, args, value_of(b, call.result));
        }
        ops::desktop_draw(&desk, ToolkitAccess::codes(), access);
        end_script();
        expect_store_kept(c.name);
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

/// Runs a call in a process of its own and tells whether it ended the program;
/// prints what it did when it did not.
bool ends_program(void (*call)(), std::source_location where = std::source_location::current()) {
    const auto end = oa::test::run_apart(call, where);
    if (end.ending == oa::test::Ending::aborted)
        return true;
    std::fprintf(stderr, "%s\n", oa::test::describe(end).c_str());
    return false;
}

void check_missing() {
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
}

// clang-format off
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

inline const auto& gui_desktop_width_cases = reference_file.cases<GuiDesktopWidthCase, 2>("gui_desktop_width");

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

inline const auto& gui_desktop_height_cases = reference_file.cases<GuiDesktopHeightCase, 2>("gui_desktop_height");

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

inline const auto& gui_desktop_captured_window_cases = reference_file.cases<GuiDesktopCapturedWindowCase, 2>("gui_desktop_captured_window");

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

inline const auto& gui_desktop_hover_window_cases = reference_file.cases<GuiDesktopHoverWindowCase, 2>("gui_desktop_hover_window");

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

inline const auto& gui_desktop_release_capture_cases = reference_file.cases<GuiDesktopReleaseCaptureCase, 2>("gui_desktop_release_capture");
inline const auto& gui_desktop_release_capture_changes = reference_file.changes<4>("gui_desktop_release_capture");

enum DesktopCaptureBuffer : int8_t { desktop_capture_desktop };

struct DesktopCaptureCase {
    const char* name{};
    uint32_t window{};
    /// Index into desktop_capture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopCaptureCalled : uint8_t { desktop_capture_calls_capture };

inline const auto& desktop_capture_cases = reference_file.cases<DesktopCaptureCase, 3>("desktop_capture");
inline const auto& desktop_capture_calls = reference_file.calls<DesktopCaptureCalled, 2, 2>("desktop_capture");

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
enum DesktopFocusBuffer : int8_t { desktop_focus_desktop };

struct DesktopFocusCase {
    const char* name{};
    uint32_t window{};
    /// Index into desktop_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopFocusCalled : uint8_t { desktop_focus_calls_focus };

inline const auto& desktop_focus_cases = reference_file.cases<DesktopFocusCase, 3>("desktop_focus");
inline const auto& desktop_focus_calls = reference_file.calls<DesktopFocusCalled, 2, 2>("desktop_focus");

enum IndexReadBuffer : int8_t { index_read_slider };

struct IndexReadCase {
    oa::test::Ref self{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    int32_t result{};
};

inline const auto& index_read_cases = reference_file.cases<IndexReadCase, 3>("index_read");

enum SliderNameBuffer : int8_t { slider_name_label };

struct SliderNameCase {
    oa::test::Ref text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};

inline const auto& slider_name_cases = reference_file.cases<SliderNameCase, 6>("slider_name");

enum ListboxNameBuffer : int8_t { listbox_name_label };

struct ListboxNameCase {
    oa::test::Ref text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};

inline const auto& listbox_name_cases = reference_file.cases<ListboxNameCase, 6>("listbox_name");

enum SendNoticeBuffer : int8_t { send_notice_box, send_notice_parent };

struct SendNoticeCase {
    oa::test::Ref self{};
    oa::test::Ref box_parent{};
    uint32_t parent_calls{};
    /// Index into send_notice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SendNoticeCalled : uint8_t { send_notice_calls_notify };

inline const auto& send_notice_cases = reference_file.cases<SendNoticeCase, 2>("send_notice");
inline const auto& send_notice_calls = reference_file.calls<SendNoticeCalled, 2, 1>("send_notice");

enum DesktopTickBuffer : int8_t { desktop_tick_desktop, desktop_tick_list, desktop_tick_first, desktop_tick_last, desktop_tick_ops };

struct DesktopTickCase {
    oa::test::Ref self{};
    oa::test::Ref desktop_first{};
    oa::test::Ref desktop_last{};
    oa::test::Ref list_first{};
    oa::test::Ref list_last{};
    oa::test::Ref first_ops{};
    oa::test::Ref last_ops{};
    uint32_t ops_tick{};
    /// Index into desktop_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopTickCalled : uint8_t { desktop_tick_calls_tick };

inline const auto& desktop_tick_cases = reference_file.cases<DesktopTickCase, 1>("desktop_tick");
inline const auto& desktop_tick_calls = reference_file.calls<DesktopTickCalled, 1, 2>("desktop_tick");

enum DesktopPulseBuffer : int8_t { desktop_pulse_desktop, desktop_pulse_list, desktop_pulse_first, desktop_pulse_last, desktop_pulse_ops };

struct DesktopPulseCase {
    oa::test::Ref self{};
    oa::test::Ref desktop_first{};
    oa::test::Ref desktop_last{};
    oa::test::Ref list_first{};
    oa::test::Ref list_last{};
    oa::test::Ref first_ops{};
    oa::test::Ref last_ops{};
    uint32_t ops_tick{};
    /// Index into desktop_pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopPulseCalled : uint8_t { desktop_pulse_calls_pulse };

inline const auto& desktop_pulse_cases = reference_file.cases<DesktopPulseCase, 1>("desktop_pulse");
inline const auto& desktop_pulse_calls = reference_file.calls<DesktopPulseCalled, 1, 2>("desktop_pulse");

enum PressedBuffer : int8_t { pressed_window };

struct PressedCase {
    oa::test::Ref self{};
    int32_t window_state{};
    uint8_t result{};
};

inline const auto& pressed_cases = reference_file.cases<PressedCase, 6>("pressed");

enum ScrollClassBuffer : int8_t { scroll_class_text };

struct ScrollClassCase {
    oa::test::Ref key{};
    uint8_t text_chars[9]{};
    uint8_t result{};
};

inline const auto& scroll_class_cases = reference_file.cases<ScrollClassCase, 5>("scroll_class");

enum EditBoxLabelBuffer : int8_t { edit_box_label_label };

struct EditBoxLabelCase {
    oa::test::Ref text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};

inline const auto& edit_box_label_cases = reference_file.cases<EditBoxLabelCase, 6>("edit_box_label");

enum IwindowLabelBuffer : int8_t { iwindow_label_label };

struct IwindowLabelCase {
    oa::test::Ref text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};

inline const auto& iwindow_label_cases = reference_file.cases<IwindowLabelCase, 6>("iwindow_label");

enum PanelLabelBuffer : int8_t { panel_label_label };

struct PanelLabelCase {
    oa::test::Ref text{};
    uint8_t label_letters[9]{};
    uint8_t result{};
};

inline const auto& panel_label_cases = reference_file.cases<PanelLabelCase, 6>("panel_label");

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
    check_page_notify(access);
    check_iwnd_focus(access);
    check_iwnd_minimize(access);
    check_iwnd_move(access);
    check_iwnd_key(access);
    check_group_focus(access);
    check_dialog_cycle(access);
    check_desktop_draw(access);
    check_storage(access);
    check_missing();
    reset_arena();
    return oa::test::check_exit_status();
}
