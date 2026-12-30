// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Font, brush, cursor and picture forwarding, anchor layers, panel loading,
// gadget and panel paints, and slider construction.

#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/gadget_panel_test.txt"
};
} // namespace

enum LoadFontStreamBuffer : int8_t { load_font_stream_handler, load_font_stream_table };

struct LoadFontStreamCase {
    const char* name{};
    uint32_t stream{};
    oa::test::Ref handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_font_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadFontStreamCalled : uint8_t { load_font_stream_calls_load };

inline const auto& load_font_stream_cases =
    reference_file.cases<LoadFontStreamCase, 3>("load_font_stream");
inline const auto& load_font_stream_calls =
    reference_file.calls<LoadFontStreamCalled, 2, 2>("load_font_stream");

enum LoadColorStreamBuffer : int8_t { load_color_stream_handler, load_color_stream_table };

struct LoadColorStreamCase {
    const char* name{};
    uint32_t stream{};
    oa::test::Ref handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_color_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadColorStreamCalled : uint8_t { load_color_stream_calls_load };

inline const auto& load_color_stream_cases =
    reference_file.cases<LoadColorStreamCase, 3>("load_color_stream");
inline const auto& load_color_stream_calls =
    reference_file.calls<LoadColorStreamCalled, 2, 2>("load_color_stream");

enum LoadCursorByNameBuffer : int8_t { load_cursor_by_name_handler, load_cursor_by_name_table };

struct LoadCursorByNameCase {
    const char* name{};
    uint32_t cursor_name{};
    oa::test::Ref handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_cursor_by_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadCursorByNameCalled : uint8_t { load_cursor_by_name_calls_load };

inline const auto& load_cursor_by_name_cases =
    reference_file.cases<LoadCursorByNameCase, 3>("load_cursor_by_name");
inline const auto& load_cursor_by_name_calls =
    reference_file.calls<LoadCursorByNameCalled, 2, 2>("load_cursor_by_name");

enum LoadCursorStreamBuffer : int8_t { load_cursor_stream_handler, load_cursor_stream_table };

struct LoadCursorStreamCase {
    const char* name{};
    uint32_t stream{};
    oa::test::Ref handler_calls{};
    uint32_t table_load{};
    uint32_t result{};
    /// Index into load_cursor_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadCursorStreamCalled : uint8_t { load_cursor_stream_calls_load };

inline const auto& load_cursor_stream_cases =
    reference_file.cases<LoadCursorStreamCase, 3>("load_cursor_stream");
inline const auto& load_cursor_stream_calls =
    reference_file.calls<LoadCursorStreamCalled, 2, 2>("load_cursor_stream");

enum PanelLoadFromStreamBuffer : int8_t { panel_load_from_stream_panel_store };

struct PanelLoadFromStreamCase {
    const char* name{};
    oa::test::Ref panel{};
    uint32_t stream{};
    oa::test::Ref result{};
    /// Index into panel_load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PanelLoadFromStreamCalled : uint8_t {
    panel_load_from_stream_calls_extract_int,
    panel_load_from_stream_calls_load_window
};

inline const auto& panel_load_from_stream_cases =
    reference_file.cases<PanelLoadFromStreamCase, 2>("panel_load_from_stream");
inline const auto& panel_load_from_stream_calls =
    reference_file.calls<PanelLoadFromStreamCalled, 2, 4>("panel_load_from_stream");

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

enum SliderConstructCalled : uint8_t {
    slider_construct_calls_base,
    slider_construct_calls_states,
    slider_construct_calls_index
};

using SliderConstructCall = oa::test::Call<SliderConstructCalled, 2>;

inline const auto& slider_construct_cases =
    reference_file.cases<SliderConstructCase, 1>("slider_construct");
inline const auto& slider_construct_changes = reference_file.changes<10>("slider_construct");
inline const auto& slider_construct_calls =
    reference_file.calls<SliderConstructCalled, 2, 3>("slider_construct");

namespace {

using oa::kingdoms::ui::gui::BrushCalls;
using oa::kingdoms::ui::gui::CursorCalls;
using oa::kingdoms::ui::gui::FontCalls;
using oa::kingdoms::ui::gui::PanelLoadHooks;
using oa::kingdoms::ui::gui::PanelLoadStream;

struct IdSeen {
    const void* handler = nullptr;
    uint64_t arg = 0;
    int calls = 0;
    int32_t result = 0;
};

IdSeen g_id{};

template <typename Handler, typename Arg>
int32_t id_body(Handler* handler, Arg arg) {
    g_id.handler = handler;
    g_id.arg = reinterpret_cast<uintptr_t>(arg);
    g_id.calls += 1;
    return g_id.result;
}

PanelLoadStream* g_loaded = nullptr;
oa::kingdoms::KingdomsPanel* g_loaded_panel = nullptr;
int g_load_calls = 0;

void load_window(void*, oa::kingdoms::KingdomsPanel* panel, PanelLoadStream* stream) {
    g_loaded_panel = panel;
    g_loaded = stream;
    g_load_calls += 1;
}

const void* word_pointer(int64_t word) {
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(word));
}

template <typename Case, typename Call, typename Invoke>
void check_id(const Case& item, const Call* calls, Invoke invoke) {
    g_id = {};
    if (item.call_count != 0) {
        g_id.result = static_cast<int32_t>(calls[item.first_call].result.offset);
    }
    const uint32_t got = static_cast<uint32_t>(invoke(item));
    OA_CHECK(got == item.result);
    OA_CHECK(g_id.calls == static_cast<int>(item.call_count));
    if (item.call_count != 0) {
        const Call& call = calls[item.first_call];
        OA_CHECK(g_id.arg == static_cast<uint64_t>(call.arguments[1].offset));
        OA_CHECK(g_id.handler != nullptr);
    }
}

void check_fonts() {
    for (const LoadFontStreamCase& item : load_font_stream_cases) {
        check_id(item, load_font_stream_calls, [&](const LoadFontStreamCase& row) {
            FontCalls fonts{};
            FontCalls* handler = nullptr;
            if (row.call_count != 0) {
                fonts.load_stream = id_body<FontCalls, const void*>;
                handler = &fonts;
            }
            return oa::kingdoms::ui::gui::gui_load_font_stream(handler, word_pointer(row.stream));
        });
    }
}

void check_colors() {
    for (const LoadColorStreamCase& item : load_color_stream_cases) {
        check_id(item, load_color_stream_calls, [&](const LoadColorStreamCase& row) {
            BrushCalls brushes{};
            BrushCalls* handler = nullptr;
            if (row.call_count != 0) {
                brushes.load_stream = id_body<BrushCalls, const void*>;
                handler = &brushes;
            }
            return oa::kingdoms::ui::gui::gui_load_color_stream(handler, word_pointer(row.stream));
        });
    }
}

void check_cursor_names() {
    for (const LoadCursorByNameCase& item : load_cursor_by_name_cases) {
        check_id(item, load_cursor_by_name_calls, [&](const LoadCursorByNameCase& row) {
            CursorCalls cursors{};
            CursorCalls* handler = nullptr;
            if (row.call_count != 0) {
                cursors.load_name = id_body<CursorCalls, const char*>;
                handler = &cursors;
            }
            return oa::kingdoms::ui::gui::gui_load_cursor_by_name(
                handler, static_cast<const char*>(word_pointer(row.cursor_name))
            );
        });
    }
}

void check_cursor_streams() {
    for (const LoadCursorStreamCase& item : load_cursor_stream_cases) {
        check_id(item, load_cursor_stream_calls, [&](const LoadCursorStreamCase& row) {
            CursorCalls cursors{};
            CursorCalls* handler = nullptr;
            if (row.call_count != 0) {
                cursors.load_stream = id_body<CursorCalls, const void*>;
                handler = &cursors;
            }
            return oa::kingdoms::ui::gui::gui_load_cursor_stream(handler, word_pointer(row.stream));
        });
    }
}

// ---------------------------------------------------------------------------
// The owner's records for the paints and the slider: one arena, a reference
// being a byte address in it.

using oa::kingdoms::KingdomsSlider;
using oa::kingdoms::ui::gui::GadgetPanelHooks;
using oa::kingdoms::ui::gui::ToolkitHooks;
using oa::kingdoms::ui::gui::ToolkitStore;
using oa::kingdoms::ui::gui::WindowMessage;
using Ref = oa::kingdoms::oa_ref32;

constexpr Ref k_arena_base = 0x10000;
constexpr uint32_t k_arena_bytes = 0x2000;

struct Arena {
    alignas(16) uint8_t bytes[k_arena_bytes]{};
    uint32_t used = 16;
};

Arena g_arena;

void reset_arena() {
    std::memset(g_arena.bytes, 0, sizeof g_arena.bytes);
    g_arena.used = 16;
}

uint8_t* arena_byte(void*, Ref reference) {
    if (reference < k_arena_base || reference >= k_arena_base + k_arena_bytes) {
        std::fprintf(stderr, "a reference outside the arena: %08x\n", reference);
        std::abort();
    }
    return g_arena.bytes + (reference - k_arena_base);
}

Ref arena_reference(void*, const void* byte) {
    const auto* at = static_cast<const uint8_t*>(byte);
    if (at < g_arena.bytes || at >= g_arena.bytes + k_arena_bytes) {
        std::fprintf(stderr, "a record outside the arena\n");
        std::abort();
    }
    return k_arena_base + static_cast<Ref>(at - g_arena.bytes);
}

Ref arena_allocate(void*, uint32_t bytes) {
    const uint32_t start = (g_arena.used + 15u) & ~15u;
    if (start + bytes > k_arena_bytes) {
        return 0;
    }
    g_arena.used = start + bytes;
    return k_arena_base + start;
}

void arena_release(void*, Ref) {
}

Ref place(uint32_t bytes) {
    return arena_allocate(nullptr, bytes);
}

template <class R>
R& record(Ref reference) {
    return *reinterpret_cast<R*>(arena_byte(nullptr, reference));
}

// The screen's routines: each call is noted, in order.
enum class Seen : uint8_t { draw_image, fill_color, child_draw, construct_window };

struct Note {
    Seen what{};
    int64_t words[5]{};
};

constexpr int32_t k_note_room = 8;

struct Notes {
    Note items[k_note_room]{};
    int32_t count = 0;
    bool overflow = false;
};

Notes g_notes;

KingdomsSlider* g_built = nullptr;

void note(Seen what, int64_t a, int64_t b = 0, int64_t c = 0, int64_t d = 0, int64_t e = 0) {
    if (g_notes.count >= k_note_room) {
        g_notes.overflow = true;
        return;
    }
    g_notes.items[g_notes.count++] = Note{what, {a, b, c, d, e}};
}

ToolkitHooks screen_hooks() {
    ToolkitHooks h;
    h.draw_image = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t image) {
        note(Seen::draw_image, x, y, w, ht, image);
    };
    h.fill_color = [](void*, int32_t x, int32_t y, int32_t w, int32_t ht, int32_t brush) {
        note(Seen::fill_color, x, y, w, ht, brush);
    };
    h.handle = [](void*, Ref window, int32_t code, const WindowMessage*) {
        note(Seen::child_draw, window, code);
        return true;
    };
    h.construct_window = [](void*, Ref window) { note(Seen::construct_window, window); };
    return h;
}

GadgetPanelHooks arena_hooks(const ToolkitHooks& services) {
    GadgetPanelHooks hooks;
    hooks.records.bytes = arena_byte;
    hooks.records.reference_of = arena_reference;
    hooks.records.allocate = arena_allocate;
    hooks.records.release = arena_release;
    hooks.services = &services;
    return hooks;
}

void check_slider() {
    for (const SliderConstructCase& item : slider_construct_cases) {
        reset_arena();
        g_notes = Notes{};
        const Ref self = place(sizeof(KingdomsSlider));
        auto& slider = record<KingdomsSlider>(self);
        slider.maximum = item.store_maximum;
        slider.value = item.store_value;
        slider.step = item.store_step;
        slider.track_start = item.store_track_start;
        slider.track_end = item.store_track_end;
        slider.repeat_count = item.store_repeat_count;
        slider.repeat_delay = item.store_repeat_delay;
        uint8_t after[sizeof(KingdomsSlider)] = {};
        std::memcpy(after, &slider, sizeof after);
        for (uint32_t index = item.first_change; index < item.first_change + item.change_count;
             ++index) {
            const oa::test::Change& change = slider_construct_changes[index];
            OA_CHECK(change.offset < sizeof after);
            if (change.offset < sizeof after) {
                after[change.offset] = change.value;
            }
        }
        const ToolkitHooks services = screen_hooks();
        GadgetPanelHooks hooks = arena_hooks(services);
        // The call table the program stored is the first word the case changed.
        std::memcpy(&hooks.slider_calls, after, sizeof hooks.slider_calls);
        KingdomsSlider* returned = oa::kingdoms::ui::gui::slider_construct(&slider, hooks);
        OA_CHECK(returned == &slider);

        // The gadget part is built first, on the slider itself; the state count
        // and the state are what the program passed to its own routines.
        int32_t states = -1;
        int32_t state = -1;
        int32_t bases = 0;
        for (uint32_t index = item.first_call; index < item.first_call + item.call_count; ++index) {
            const SliderConstructCall& call = slider_construct_calls[index];
            if (call.called == slider_construct_calls_base) {
                OA_CHECK(call.arguments[0].buffer == slider_construct_store);
                bases += 1;
            } else if (call.called == slider_construct_calls_states) {
                states = static_cast<int32_t>(call.arguments[1].offset);
            } else {
                state = static_cast<int32_t>(call.arguments[1].offset);
            }
        }
        OA_CHECK(bases == 1);
        OA_CHECK(g_notes.count == 1);
        OA_CHECK(g_notes.items[0].what == Seen::construct_window);
        OA_CHECK(g_notes.items[0].words[0] == self);
        OA_CHECK(slider.window.state_count == states);
        OA_CHECK(slider.window.state_index == state);
        // The rows hold three missing handles each, in blocks of this store.
        for (int32_t index = 0; index < states; ++index) {
            int32_t picture = 0;
            std::memcpy(
                &picture,
                arena_byte(nullptr, slider.window.frame_begin + 4 * static_cast<Ref>(index)),
                4
            );
            OA_CHECK(picture == -1);
        }

        // Every other byte is the program's: the call table, the slider's own
        // fields, and the window bytes the construction leaves alone.
        uint8_t now[sizeof(KingdomsSlider)] = {};
        std::memcpy(now, &slider, sizeof now);
        KingdomsSlider expected{};
        std::memcpy(&expected, after, sizeof expected);
        expected.window.state_count = slider.window.state_count;
        expected.window.state_index = slider.window.state_index;
        expected.window.frame_begin = slider.window.frame_begin;
        expected.window.frame_end = slider.window.frame_end;
        expected.window.frame_cap = slider.window.frame_cap;
        expected.window.text_begin = slider.window.text_begin;
        expected.window.text_end = slider.window.text_end;
        expected.window.text_cap = slider.window.text_cap;
        expected.window.sound_begin = slider.window.sound_begin;
        expected.window.sound_end = slider.window.sound_end;
        expected.window.sound_cap = slider.window.sound_cap;
        OA_CHECK(std::memcmp(now, &expected, sizeof now) == 0);
        OA_CHECK(std::memcmp(now, after, 4) == 0);
        OA_CHECK(slider.maximum == 100);
        OA_CHECK(slider.value == 50);
        OA_CHECK(slider.step == 1);
        OA_CHECK(slider.track_start == 0);
        OA_CHECK(slider.track_end == 0);
        OA_CHECK(slider.repeat_count == 0);
        OA_CHECK(slider.repeat_delay == 30);
        OA_CHECK(slider.window.state_count == 3);
        OA_CHECK(slider.window.state_index == 2);
    }
}

void check_panel() {
    PanelLoadHooks hooks{};
    hooks.load_window = load_window;
    oa::kingdoms::KingdomsPanel panel{};
    g_load_calls = 0;
    g_loaded = reinterpret_cast<PanelLoadStream*>(1);
    oa::kingdoms::KingdomsPanel* returned =
        oa::kingdoms::ui::gui::panel_load_from_stream(&panel, nullptr, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(g_loaded_panel == &panel);
    OA_CHECK(g_loaded == nullptr);
    OA_CHECK(g_load_calls == 1);
    OA_CHECK(panel_load_from_stream_cases[0].stream == 0u);
    OA_CHECK(panel_load_from_stream_calls[1].arguments[1].offset == 0);

    int32_t values[] = {4, 5, 6};
    PanelLoadStream stream{values, 3, 0};
    returned = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, &stream, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(g_loaded == &stream);
    OA_CHECK(stream.index == 1);
    OA_CHECK(panel_load_from_stream_cases[1].stream == 3735928559u);
    OA_CHECK(panel_load_from_stream_calls[3].arguments[1].offset == 3735928559);

    PanelLoadStream done{values, 3, 3};
    returned = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, &done, hooks);
    OA_CHECK(returned == &panel);
    OA_CHECK(done.index == 3);
}

void check_unset() {
    oa::test::expect_not_implemented("load font from stream", [] {
        FontCalls fonts;
        g_id.result = oa::kingdoms::ui::gui::gui_load_font_stream(&fonts, nullptr);
    });
    oa::test::expect_not_implemented("load color from stream", [] {
        BrushCalls brushes;
        g_id.result = oa::kingdoms::ui::gui::gui_load_color_stream(&brushes, nullptr);
    });
    oa::test::expect_not_implemented("load cursor by name", [] {
        CursorCalls cursors;
        g_id.result = oa::kingdoms::ui::gui::gui_load_cursor_by_name(&cursors, nullptr);
    });
    oa::test::expect_not_implemented("load cursor from stream", [] {
        CursorCalls cursors;
        g_id.result = oa::kingdoms::ui::gui::gui_load_cursor_stream(&cursors, nullptr);
    });
    oa::test::expect_not_implemented("load window from stream", [] {
        oa::kingdoms::KingdomsPanel panel;
        g_loaded_panel = oa::kingdoms::ui::gui::panel_load_from_stream(&panel, nullptr, {});
    });
    oa::test::expect_not_implemented("construct_window", [] {
        reset_arena();
        const ToolkitHooks services{};
        const Ref self = place(sizeof(KingdomsSlider));
        g_built = oa::kingdoms::ui::gui::slider_construct(
            &record<KingdomsSlider>(self), arena_hooks(services)
        );
    });
}

} // namespace

int main() {
    check_fonts();
    check_colors();
    check_cursor_names();
    check_cursor_streams();
    check_slider();
    check_panel();
    check_unset();
    return oa::test::check_exit_status();
}
