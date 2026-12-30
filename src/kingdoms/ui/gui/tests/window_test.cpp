// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window construction, pointer events, descendants and per-state images.
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace gui = oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/window_test.txt"
};

enum ImageInfoBuffer : int8_t { image_info_ui, image_info_handler, image_info_outputs };

struct ImageInfoCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref file{};
    oa::test::Ref label{};
    oa::test::Ref tag{};
    oa::test::Ref kind{};
    oa::test::Ref ui_images{};
    uint32_t outputs_words[4]{};
    /// Index into image_info_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_info_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ImageInfoCalled : uint8_t { image_info_calls_copy };

inline const auto& image_info_cases = reference_file.cases<ImageInfoCase, 2>("image_info");
inline const auto& image_info_changes = reference_file.changes<6>("image_info");
inline const auto& image_info_calls = reference_file.calls<ImageInfoCalled, 6, 2>("image_info");

enum DialogBuffer : int8_t { dialog_window, dialog_images, dialog_labels, dialog_sounds };

struct DialogCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into dialog_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dialog_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DialogCalled : uint8_t { dialog_calls_allocate, dialog_calls_free, dialog_calls_color };

inline const auto& dialog_cases = reference_file.cases<DialogCase, 1>("dialog");
inline const auto& dialog_changes = reference_file.changes<129>("dialog");
inline const auto& dialog_calls = reference_file.calls<DialogCalled, 4, 7>("dialog");

enum MotionBuffer : int8_t { motion_window, motion_message, motion_ops, motion_other };

struct MotionCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_table{};
    int32_t window_cursor{};
    int32_t message_x{};
    int32_t message_y{};
    uint8_t result{};
    /// Index into motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MotionCalled : uint8_t { motion_calls_captured, motion_calls_hit, motion_calls_cursor };

using MotionCall = oa::test::Call<MotionCalled, 3>;

inline const auto& motion_cases = reference_file.cases<MotionCase, 5>("motion");
inline const auto& motion_calls = reference_file.calls<MotionCalled, 3, 10>("motion");

/// Gives each case buffer a distinct nonzero reference.
oa_ref32 token(auto ref) {
    return ref.buffer < 0 ? 0 : static_cast<oa_ref32>((ref.buffer + 1) * 256 + ref.offset);
}

/// Applies the recorded byte changes to a copy, leaving every other byte intact.
template <class T>
T changed(T before, const auto& c, const auto& changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(edit.buffer == buffer);
        bytes[edit.offset] = static_cast<std::byte>(edit.value);
    }
    return before;
}

void check_image_info() {
    for (const auto& c : image_info_cases) {
        KingdomsUi ui{};
        ui.image_handler = token(c.ui_images);

        struct Copy {
            const ImageInfoCase& input;
            std::array<uint32_t, 4> outputs;
            unsigned calls{};
        } copy{c, std::to_array(c.outputs_words)};

        const auto expected = changed(copy.outputs, c, image_info_changes, image_info_outputs);
        gui::ImageInfoHooks hooks{&copy};
        hooks.copy_indexed_strings = [](void* context,
                                        oa_ref32 handler,
                                        int32_t index,
                                        oa_ref32& file,
                                        oa_ref32& label,
                                        uint32_t& tag,
                                        uint32_t& kind) {
            auto& state = *static_cast<Copy*>(context);
            const auto& call = image_info_calls[state.input.first_call];
            ++state.calls;
            OA_CHECK(call.called == image_info_calls_copy && call.argument_count == 6);
            OA_CHECK(handler == token(call.arguments[0]));
            OA_CHECK(static_cast<uint32_t>(index) == call.arguments[1].offset);
            uint32_t* outputs[]{&file, &label, &tag, &kind};
            for (int i = 0; i < 4; ++i) {
                const auto ref = call.arguments[i + 2];
                OA_CHECK(ref.buffer == image_info_outputs);
                OA_CHECK(outputs[i] == state.outputs.data() + ref.offset / 4);
            }
            if (index == -1) {
                file = 31;
                label = 32;
            } else {
                file = 33;
                label = 34;
                tag = 35;
                kind = 36;
            }
        };
        auto output = [&](oa::test::Ref ref) -> uint32_t& {
            return copy.outputs.at(static_cast<size_t>(ref.offset) / 4);
        };
        gui::gui_copy_image_info(
            ui, c.index, output(c.file), output(c.label), output(c.tag), output(c.kind), hooks
        );
        OA_CHECK(copy.calls == c.call_count);
        OA_CHECK(copy.outputs == expected);
    }
}

/// Matches calls in order and returns the answer supplied for each one.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    const Call& take(decltype(Call::called) kind) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty()) {
            static const Call missing{};
            return missing;
        }
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

enum PlainWindowBuffer : int8_t {
    plain_window_window,
    plain_window_images,
    plain_window_labels,
    plain_window_sounds
};

struct PlainWindowCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into plain_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into plain_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlainWindowCalled : uint8_t {
    plain_window_calls_allocate,
    plain_window_calls_free,
    plain_window_calls_color
};

inline const auto& plain_window_cases = reference_file.cases<PlainWindowCase, 3>("plain_window");
inline const auto& plain_window_changes = reference_file.changes<387>("plain_window");
inline const auto& plain_window_calls =
    reference_file.calls<PlainWindowCalled, 4, 21>("plain_window");

/// Checks every state row and the window bytes, including padding left between the rows.
template <auto first_row, auto allocate, auto free_row, auto color, class Call, size_t N>
void check_construction(
    const auto& cases, const auto& changes, const Call (&calls)[N], auto construct
) {
    using Rows = std::array<std::array<uint8_t, 12>, 3>;

    struct Storage {
        Calls<Call> calls;
        std::array<oa_ref32, 3> blocks{};
        Rows rows{};
    };

    for (const auto& c : cases) {
        KingdomsWindow window;
        std::memset(&window, 0xa5, sizeof window);
        constexpr oa_ref32 window_calls = 93;
        auto expected = window;
        expected.calls = window_calls;
        Rows rows{};
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count)) {
            if (edit.buffer == c.self.buffer)
                bytes[edit.offset] = static_cast<std::byte>(edit.value);
            else
                rows.at(static_cast<size_t>(edit.buffer - first_row)).at(edit.offset) = edit.value;
        }
        // Issue the same storage references so the entire record can be compared.
        Storage storage{
            {std::span(calls).subspan(c.first_call, c.call_count)},
            {expected.frame_begin, expected.text_begin, expected.sound_begin}
        };
        gui::DesktopRecords records{};
        records.store.context = &storage;
        records.store.allocate = [](void* context, uint32_t size) {
            auto& s = *static_cast<Storage*>(context);
            const auto& allocation = s.calls.take(allocate);
            OA_CHECK(size == allocation.arguments[0].offset);
            // All three rows start empty. The store ignores a release of null.
            const auto& release = s.calls.take(free_row);
            OA_CHECK(release.arguments[0].buffer == -1 && release.arguments[0].offset == 0);
            return s.blocks.at(static_cast<size_t>(allocation.result.buffer - first_row));
        };
        records.store.bytes = [](void* context, oa_ref32 address) -> uint8_t* {
            auto& s = *static_cast<Storage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i) {
                const auto offset = address - s.blocks[i];
                if (offset < s.rows[i].size())
                    return s.rows[i].data() + offset;
            }
            std::abort();
        };
        records.hooks.context = &storage;
        records.hooks.create_color = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            const auto& call = static_cast<Storage*>(context)->calls.take(color);
            OA_CHECK(r == call.arguments[0].offset && g == call.arguments[1].offset);
            OA_CHECK(b == call.arguments[2].offset && a == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        auto& result = construct(window, window_calls, records);
        OA_CHECK(c.result.buffer == c.self.buffer && c.result.offset == 0);
        OA_CHECK(&result == &window);
        OA_CHECK(storage.calls.remaining.empty());
        OA_CHECK(storage.rows == rows);
        OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
    }
}

void check_windows() {
    check_construction<
        plain_window_images,
        plain_window_calls_allocate,
        plain_window_calls_free,
        plain_window_calls_color>(
        plain_window_cases, plain_window_changes, plain_window_calls, gui::Window::construct
    );
    check_construction<dialog_images, dialog_calls_allocate, dialog_calls_free, dialog_calls_color>(
        dialog_cases,
        dialog_changes,
        dialog_calls,
        [](KingdomsDialog& dialog, oa_ref32 calls, const gui::DesktopRecords& records)
            -> KingdomsDialog& { return gui::Dialog::construct(dialog, calls, 72, records); }
    );
}

/// Keep the recorded spacing so changes to individual reference bytes can be checked.
oa_ref32 window_block(int buffer) {
    return static_cast<oa_ref32>(4096 + buffer * 256);
}

oa_ref32 window_ref(auto ref) {
    return ref.buffer < 0 ? static_cast<oa_ref32>(ref.offset)
                          : window_block(ref.buffer) + static_cast<oa_ref32>(ref.offset);
}

/// Binds the test's records and arrays to their buffer numbers and checks all their bytes.
template <class Call>
struct WindowStorage {
    Calls<Call> calls;
    std::array<std::span<uint8_t>, 9> blocks{};
    std::array<std::vector<uint8_t>, 9> expected{};

    char* title{};

    void bind(size_t buffer, auto& object) {
        auto* start = reinterpret_cast<uint8_t*>(&object);
        blocks.at(buffer) = {start, sizeof object};
        expected.at(buffer).assign(start, start + sizeof object);
    }

    void check(const auto& c, const auto& changes) {
        for (const auto& edit : std::span(changes).subspan(c.first_change, c.change_count))
            expected.at(static_cast<size_t>(edit.buffer)).at(edit.offset) = edit.value;
        for (size_t i = 0; i < blocks.size(); ++i)
            if (!blocks[i].empty())
                OA_CHECK(std::memcmp(blocks[i].data(), expected[i].data(), blocks[i].size()) == 0);
        OA_CHECK(calls.remaining.empty());
    }

    const Call& receive(decltype(Call::called) kind, oa_ref32 ref) {
        const auto& call = calls.take(kind);
        OA_CHECK(window_ref(call.arguments[0]) == ref);
        return call;
    }

    template <auto notify, auto remove, auto destroy>
    gui::DesktopRecords services() {
        gui::DesktopRecords records{};
        records.store.context = this;
        records.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<WindowStorage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i) {
                const auto offset = ref - window_block(static_cast<int>(i));
                if (offset < s.blocks[i].size())
                    return s.blocks[i].data() + offset;
            }
            std::abort();
        };
        records.store.reference_of = [](void* context, const void* record) {
            auto& s = *static_cast<WindowStorage*>(context);
            for (size_t i = 0; i < s.blocks.size(); ++i)
                if (record == s.blocks[i].data())
                    return window_block(static_cast<int>(i));
            std::abort();
        };
        records.hooks.context = this;
        records.hooks.on_destroy = [](void* context, oa_ref32 ref) {
            static_cast<WindowStorage*>(context)->receive(notify, ref);
        };
        records.hooks.desktop_remove = [](void* context, oa_ref32 ref) {
            static_cast<WindowStorage*>(context)->receive(remove, ref);
        };
        records.hooks.delete_window = [](void* context, oa_ref32 ref, int32_t flag) {
            const auto& call = static_cast<WindowStorage*>(context)->receive(destroy, ref);
            OA_CHECK(flag == call.arguments[1].offset);
        };
        return records;
    }
};

void set_children(KingdomsWindow& window, const auto& kids) {
    window.children_begin = window_ref(kids[0]);
    window.children_end = window_ref(kids[1]);
    window.children_cap = window_ref(kids[2]);
}

enum ReleaseWindowBuffer : int8_t {
    release_window_window,
    release_window_images,
    release_window_labels,
    release_window_sounds,
    release_window_children,
    release_window_first,
    release_window_last,
    release_window_table,
    release_window_title
};

struct ReleaseWindowCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t window_color{};
    int32_t window_font{};
    int32_t window_help{};
    oa::test::Ref window_name_ref{};
    oa::test::Ref window_kids[3]{};
    int32_t window_state{};
    int32_t window_states{};
    oa::test::Ref window_frames[3]{};
    oa::test::Ref window_texts[3]{};
    oa::test::Ref window_audio[3]{};
    int32_t images_handles[3]{};
    int32_t labels_handles[3]{};
    int32_t sounds_handles[3]{};
    oa::test::Ref children_elements[3]{};
    /// Index into release_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseWindowCalled : uint8_t {
    release_window_calls_color,
    release_window_calls_font,
    release_window_calls_help,
    release_window_calls_free,
    release_window_calls_frame,
    release_window_calls_sound,
    release_window_calls_free_name,
    release_window_calls_destroy,
    release_window_calls_notify,
    release_window_calls_remove
};

using ReleaseWindowCall = oa::test::Call<ReleaseWindowCalled, 2>;

inline const auto& release_window_cases =
    reference_file.cases<ReleaseWindowCase, 4>("release_window");
inline const auto& release_window_changes = reference_file.changes<145>("release_window");
inline const auto& release_window_calls =
    reference_file.calls<ReleaseWindowCalled, 2, 44>("release_window");

template <ReleaseWindowCalled kind>
void drop_handle(void* context, int32_t handle) {
    static_cast<WindowStorage<ReleaseWindowCall>*>(context)->receive(
        kind, static_cast<oa_ref32>(handle)
    );
}

void check_release() {
    using Storage = WindowStorage<ReleaseWindowCall>;
    for (const auto& c : release_window_cases) {
        KingdomsWindow window{}, first{}, last{};
        constexpr oa_ref32 object_calls = 71;
        constexpr oa_ref32 window_calls = 93;
        window.calls = object_calls;
        window.brush_id = c.window_color;
        window.font_id = c.window_font;
        window.help_text = c.window_help;
        window.name = window_ref(c.window_name_ref);
        window.state_index = c.window_state;
        window.state_count = c.window_states;
        set_children(window, c.window_kids);
        window.frame_begin = window_ref(c.window_frames[0]);
        window.frame_end = window_ref(c.window_frames[1]);
        window.frame_cap = window_ref(c.window_frames[2]);
        window.text_begin = window_ref(c.window_texts[0]);
        window.text_end = window_ref(c.window_texts[1]);
        window.text_cap = window_ref(c.window_texts[2]);
        window.sound_begin = window_ref(c.window_audio[0]);
        window.sound_end = window_ref(c.window_audio[1]);
        window.sound_cap = window_ref(c.window_audio[2]);
        auto images = std::to_array(c.images_handles);
        auto labels = std::to_array(c.labels_handles);
        auto sounds = std::to_array(c.sounds_handles);
        std::array<oa_ref32, 3> children{};
        for (size_t i = 0; i < children.size(); ++i)
            children[i] = window_ref(c.children_elements[i]);
        // The record store receives only non-null block releases.
        std::vector<ReleaseWindowCall> calls;
        for (const auto& call :
             std::span(release_window_calls).subspan(c.first_call, c.call_count)) {
            if (call.called != release_window_calls_free || window_ref(call.arguments[0]) != 0)
                calls.push_back(call);
        }
        Storage storage{{calls}};
        storage.bind(release_window_window, window);
        storage.bind(release_window_first, first);
        storage.bind(release_window_last, last);
        storage.bind(release_window_children, children);
        storage.bind(release_window_images, images);
        storage.bind(release_window_labels, labels);
        storage.bind(release_window_sounds, sounds);
        auto records = storage.services<
            release_window_calls_notify,
            release_window_calls_remove,
            release_window_calls_destroy>();
        if (window.name)
            storage.title = static_cast<char*>(std::calloc(4, 1));
        records.store.name_text = [](void* context, oa_ref32 name) {
            auto& s = *static_cast<Storage*>(context);
            const auto& current =
                *reinterpret_cast<const KingdomsWindow*>(s.blocks[release_window_window].data());
            OA_CHECK(
                current.calls == window_calls && current.children_begin == current.children_end
            );
            s.receive(release_window_calls_free_name, name);
            return s.title;
        };
        records.store.adopt_name = [](void* context, char* name, oa_ref32 previous) -> oa_ref32 {
            OA_CHECK(!name && previous == window_block(release_window_title));
            static_cast<Storage*>(context)->title = nullptr;
            return 0;
        };
        records.store.release = [](void* context, oa_ref32 block) {
            static_cast<Storage*>(context)->receive(release_window_calls_free, block);
        };
        records.hooks.release_color = drop_handle<release_window_calls_color>;
        records.hooks.release_font = drop_handle<release_window_calls_font>;
        records.hooks.release_image = drop_handle<release_window_calls_frame>;
        records.hooks.release_text = drop_handle<release_window_calls_help>;
        records.hooks.release_sound = drop_handle<release_window_calls_sound>;
        gui::Window::destroy(window, window_calls, object_calls, records);
        OA_CHECK(storage.title == nullptr);
        storage.check(c, release_window_changes);
    }
}

void check_motion() {
    for (const auto& c : motion_cases) {
        struct Desktop {
            Calls<MotionCall> calls;
            KingdomsWindow window{};
            KingdomsWindow other{};
        } desktop{{std::span(motion_calls).subspan(c.first_call, c.call_count)}};

        desktop.window.calls = token(c.window_table);
        desktop.window.cursor_id = c.window_cursor;
        const auto before = desktop.window;
        gui::WindowHooks hooks{&desktop};
        hooks.captured = [](void* context) -> const KingdomsWindow* {
            auto& d = *static_cast<Desktop*>(context);
            const auto& call = d.calls.take(motion_calls_captured);
            OA_CHECK(call.argument_count == 0);
            if (call.result.buffer == motion_window)
                return &d.window;
            return call.result.buffer == motion_other ? &d.other : nullptr;
        };
        hooks.hit = [](void* context, KingdomsWindow& window, int32_t x, int32_t y) {
            auto& d = *static_cast<Desktop*>(context);
            const auto& call = d.calls.take(motion_calls_hit);
            OA_CHECK(call.arguments[0].buffer == motion_window && &window == &d.window);
            OA_CHECK(static_cast<uint32_t>(x) == call.arguments[1].offset);
            OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        hooks.set_cursor = [](void* context, int32_t id) {
            const auto& call = static_cast<Desktop*>(context)->calls.take(motion_calls_cursor);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        const gui::WindowMessage event{0, 0, c.message_x, c.message_y, 0};
        const auto* message = c.event.buffer == motion_message ? &event : nullptr;
        OA_CHECK(
            static_cast<int>(gui::gui_is_hit_or_manager(desktop.window, message, hooks)) == c.result
        );
        OA_CHECK(desktop.calls.remaining.empty());
        OA_CHECK(std::memcmp(&before, &desktop.window, sizeof before) == 0);
    }
}

namespace kit = oa::boneyards;

enum EqualBuffer : int8_t { equal_first, equal_second };

struct EqualCase {
    oa::test::Ref left{};
    oa::test::Ref right{};
    uint8_t first_text[4]{};
    uint8_t second_text[4]{};
    uint8_t result{};
};

inline const auto& equal_cases = reference_file.cases<EqualCase, 12>("equal");

enum NamedBuffer : int8_t { named_window, named_first, named_second };

struct NamedCase {
    oa::test::Ref self{};
    oa::test::Ref right{};
    oa::test::Ref window_label{};
    uint8_t first_text[4]{};
    uint8_t second_text[4]{};
    uint8_t result{};
};

inline const auto& named_cases = reference_file.cases<NamedCase, 12>("named");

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

enum StateIndexBuffer : int8_t { state_index_window, state_index_text };

struct StateIndexCase {
    oa::test::Ref self{};
    oa::test::Ref label{};
    int32_t window_count{};
    uint8_t text_text[9]{};
    int32_t result{};
};

inline const auto& state_index_cases = reference_file.cases<StateIndexCase, 6>("state_index");

enum StateNameBuffer : int8_t { state_name_window };

struct StateNameCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t window_count{};
    oa::test::Ref result{};
};

inline const auto& state_name_cases = reference_file.cases<StateNameCase, 6>("state_name");

struct PlainDrawCase {
    uint8_t result{};
};

inline const auto& plain_draw_cases = reference_file.cases<PlainDrawCase, 1>("plain_draw");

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

enum WidthBuffer : int8_t { width_window, width_ops };

struct WidthCase {
    oa::test::Ref self{};
    int32_t wide{};
    oa::test::Ref window_table{};
    /// Index into width_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WidthCalled : uint8_t { width_calls_refresh };

inline const auto& width_cases = reference_file.cases<WidthCase, 2>("width");
inline const auto& width_changes = reference_file.changes<5>("width");
inline const auto& width_calls = reference_file.calls<WidthCalled, 1, 2>("width");

enum HeightBuffer : int8_t { height_window, height_ops };

struct HeightCase {
    oa::test::Ref self{};
    int32_t high{};
    oa::test::Ref window_table{};
    /// Index into height_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into height_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HeightCalled : uint8_t { height_calls_refresh };

inline const auto& height_cases = reference_file.cases<HeightCase, 2>("height");
inline const auto& height_changes = reference_file.changes<1>("height");
inline const auto& height_calls = reference_file.calls<HeightCalled, 1, 2>("height");

enum SizeBuffer : int8_t { size_window, size_ops };

struct SizeCase {
    oa::test::Ref self{};
    int32_t wide{};
    int32_t high{};
    oa::test::Ref window_table{};
    /// Index into size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into size_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SizeCalled : uint8_t { size_calls_refresh };

inline const auto& size_cases = reference_file.cases<SizeCase, 2>("size");
inline const auto& size_changes = reference_file.changes<6>("size");
inline const auto& size_calls = reference_file.calls<SizeCalled, 1, 2>("size");

enum RectBuffer : int8_t { rect_window, rect_ops, rect_edges };

struct RectCase {
    oa::test::Ref self{};
    oa::test::Ref bounds{};
    oa::test::Ref window_table{};
    int32_t edges_xy[4]{};
    /// Index into rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RectCalled : uint8_t { rect_calls_refresh };

inline const auto& rect_cases = reference_file.cases<RectCase, 2>("rect");
inline const auto& rect_changes = reference_file.changes<14>("rect");
inline const auto& rect_calls = reference_file.calls<RectCalled, 1, 2>("rect");

enum MoveBuffer : int8_t { move_window, move_parent };

struct MoveCase {
    oa::test::Ref self{};
    int32_t dx{};
    int32_t dy{};
    int32_t window_box[4]{};
    oa::test::Ref window_parent{};
    int32_t parent_box[4]{};
    /// Index into move_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MoveCalled : uint8_t { move_calls_wide, move_calls_high };

inline const auto& move_cases = reference_file.cases<MoveCase, 6>("move");
inline const auto& move_changes = reference_file.changes<20>("move");
inline const auto& move_calls = reference_file.calls<MoveCalled, 1, 6>("move");

enum ClearFlagBuffer : int8_t { clear_flag_ui, clear_flag_draw };

struct ClearFlagCase {
    oa::test::Ref self{};
    oa::test::Ref ui_handler{};
    uint8_t draw_flag{};
    /// Index into clear_flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_flag_cases = reference_file.cases<ClearFlagCase, 1>("clear_flag");
inline const auto& clear_flag_changes = reference_file.changes<1>("clear_flag");

enum SetFlagBuffer : int8_t { set_flag_ui, set_flag_draw };

struct SetFlagCase {
    oa::test::Ref self{};
    oa::test::Ref ui_handler{};
    uint8_t draw_flag{};
    /// Index into set_flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_flag_cases = reference_file.cases<SetFlagCase, 1>("set_flag");
inline const auto& set_flag_changes = reference_file.changes<1>("set_flag");

enum ImageBuffer : int8_t { image_window, image_slots };

struct ImageCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t handle{};
    int32_t window_count{};
    oa::test::Ref window_begin{};
    int32_t slots_ids[2]{};
    /// Index into image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ImageCalled : uint8_t { image_calls_release, image_calls_add };

using ImageCall = oa::test::Call<ImageCalled, 1>;

inline const auto& image_cases = reference_file.cases<ImageCase, 4>("image");
inline const auto& image_changes = reference_file.changes<5>("image");
inline const auto& image_calls = reference_file.calls<ImageCalled, 1, 3>("image");

enum SoundBuffer : int8_t { sound_window, sound_slots };

struct SoundCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t handle{};
    int32_t window_count{};
    oa::test::Ref window_begin{};
    int32_t slots_ids[2]{};
    /// Index into sound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SoundCalled : uint8_t { sound_calls_release };

using SoundCall = oa::test::Call<SoundCalled, 1>;

inline const auto& sound_cases = reference_file.cases<SoundCase, 4>("sound");
inline const auto& sound_changes = reference_file.changes<5>("sound");
inline const auto& sound_calls = reference_file.calls<SoundCalled, 1, 1>("sound");

enum BackgroundBuffer : int8_t { background_window, background_frames };

struct BackgroundCase {
    oa::test::Ref self{};
    uint8_t window_visible{};
    int32_t window_brush{};
    int32_t window_count{};
    oa::test::Ref window_images{};
    int32_t frames_id{};
    uint8_t result{};
    /// Index into background_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BackgroundCalled : uint8_t { background_calls_draw, background_calls_fill };

using BackgroundCall = oa::test::Call<BackgroundCalled, 5>;

inline const auto& background_cases = reference_file.cases<BackgroundCase, 4>("background");
inline const auto& background_calls = reference_file.calls<BackgroundCalled, 5, 2>("background");

enum PulseBuffer : int8_t { pulse_window, pulse_child, pulse_sibling, pulse_slots, pulse_ops };

struct PulseCase {
    oa::test::Ref self{};
    oa::test::Ref window_table{};
    oa::test::Ref window_begin{};
    oa::test::Ref window_end{};
    oa::test::Ref child_table{};
    oa::test::Ref sibling_table{};
    oa::test::Ref slots_items[3]{};
    /// Index into pulse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PulseCalled : uint8_t { pulse_calls_visit };

inline const auto& pulse_cases = reference_file.cases<PulseCase, 1>("pulse");
inline const auto& pulse_calls = reference_file.calls<PulseCalled, 1, 3>("pulse");

enum DrawChildrenBuffer : int8_t {
    draw_children_window,
    draw_children_child,
    draw_children_sibling,
    draw_children_slots,
    draw_children_ops
};

struct DrawChildrenCase {
    oa::test::Ref self{};
    oa::test::Ref window_table{};
    oa::test::Ref window_begin{};
    oa::test::Ref window_end{};
    oa::test::Ref child_table{};
    oa::test::Ref sibling_table{};
    oa::test::Ref slots_items[3]{};
    /// Index into draw_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawChildrenCalled : uint8_t { draw_children_calls_visit };

using DrawChildrenCall = oa::test::Call<DrawChildrenCalled, 1>;

inline const auto& draw_children_cases = reference_file.cases<DrawChildrenCase, 1>("draw_children");
inline const auto& draw_children_calls =
    reference_file.calls<DrawChildrenCalled, 1, 2>("draw_children");

enum DispatchBuffer : int8_t { dispatch_window, dispatch_message, dispatch_ops };

struct DispatchCase {
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref window_table{};
    int32_t message_code{};
    uint8_t result{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchCalled : uint8_t { dispatch_calls_draw };

inline const auto& dispatch_cases = reference_file.cases<DispatchCase, 5>("dispatch");
inline const auto& dispatch_calls = reference_file.calls<DispatchCalled, 1, 1>("dispatch");

enum InitializeBuffer : int8_t { initialize_window };

struct InitializeCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into initialize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into initialize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InitializeCalled : uint8_t { initialize_calls_grow, initialize_calls_color };

using InitializeCall = oa::test::Call<InitializeCalled, 4>;

inline const auto& initialize_cases = reference_file.cases<InitializeCase, 1>("initialize");
inline const auto& initialize_changes = reference_file.changes<17>("initialize");
inline const auto& initialize_calls = reference_file.calls<InitializeCalled, 4, 4>("initialize");

enum ResizeBuffer : int8_t { resize_window };

struct ResizeCase {
    oa::test::Ref self{};
    int32_t count{};
    int32_t window_count{};
    /// Index into resize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResizeCalled : uint8_t { resize_calls_grow };

using ResizeCall = oa::test::Call<ResizeCalled, 4>;

inline const auto& resize_cases = reference_file.cases<ResizeCase, 3>("resize");
inline const auto& resize_changes = reference_file.changes<2>("resize");
inline const auto& resize_calls = reference_file.calls<ResizeCalled, 4, 6>("resize");

enum ReleaseBuffer : int8_t { release_window };

struct ReleaseCase {
    oa::test::Ref self{};
    int32_t window_color{};
    int32_t window_font{};
    int32_t window_help{};
    /// Index into release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseCalled : uint8_t {
    release_calls_color,
    release_calls_font,
    release_calls_help,
    release_calls_free
};

using ReleaseCall = oa::test::Call<ReleaseCalled, 1>;

inline const auto& release_cases = reference_file.cases<ReleaseCase, 1>("release");
inline const auto& release_changes = reference_file.changes<12>("release");
inline const auto& release_calls = reference_file.calls<ReleaseCalled, 1, 7>("release");

enum DetachBuffer : int8_t { detach_window, detach_ops };

struct DetachCase {
    oa::test::Ref self{};
    oa::test::Ref window_table{};
    /// Index into detach_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DetachCalled : uint8_t { detach_calls_notify, detach_calls_remove };

inline const auto& detach_cases = reference_file.cases<DetachCase, 1>("detach");
inline const auto& detach_calls = reference_file.calls<DetachCalled, 1, 2>("detach");

enum CloseOwnedBuffer : int8_t {
    close_owned_window,
    close_owned_slots,
    close_owned_child,
    close_owned_ops
};

struct CloseOwnedCase {
    oa::test::Ref self{};
    oa::test::Ref window_begin{};
    oa::test::Ref window_end{};
    oa::test::Ref slots_first{};
    oa::test::Ref child_table{};
    uint8_t child_close{};
    /// Index into close_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CloseOwnedCalled : uint8_t { close_owned_calls_detach, close_owned_calls_destroy };

using CloseOwnedCall = oa::test::Call<CloseOwnedCalled, 2>;

inline const auto& close_owned_cases = reference_file.cases<CloseOwnedCase, 2>("close_owned");
inline const auto& close_owned_calls = reference_file.calls<CloseOwnedCalled, 2, 2>("close_owned");

enum RenameBuffer : int8_t { rename_window, rename_text, rename_copy };

struct RenameCase {
    oa::test::Ref self{};
    oa::test::Ref label{};
    oa::test::Ref window_label{};
    uint8_t text_text[4]{};
    uint8_t copy_text[4]{};
    /// Index into rename_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rename_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RenameCalled : uint8_t { rename_calls_release, rename_calls_allocate };

inline const auto& rename_cases = reference_file.cases<RenameCase, 3>("rename");
inline const auto& rename_changes = reference_file.changes<4>("rename");
inline const auto& rename_calls = reference_file.calls<RenameCalled, 1, 4>("rename");

const char* text(auto ref, const uint8_t* bytes) {
    return ref.buffer < 0 ? nullptr : reinterpret_cast<const char*>(bytes);
}

/// Menu names share the lifetime of their store, including after a rename or close.
void check_menu_names() {
    for (const auto& c : rename_cases) {
        struct Arena {
            std::array<char, 1 + sizeof(c.copy_text) + sizeof(c.text_text)> bytes{};
            oa_ref32 next{1};
        } arena;

        gui::DesktopRecords records{};
        records.store.context = &arena;
        records.store.copy_name = [](void* context, const char* value) {
            auto& storage = *static_cast<Arena*>(context);
            const auto start = storage.next;
            const auto length = std::strlen(value) + 1;
            if (start + length > storage.bytes.size())
                std::abort();
            std::memcpy(storage.bytes.data() + start, value, length);
            storage.next += static_cast<oa_ref32>(length);
            return start;
        };
        records.store.name_text = [](void* context, oa_ref32 slot) {
            return &static_cast<Arena*>(context)->bytes.at(slot);
        };
        const gui::ToolkitAccess access(records.store, records.hooks);
        KingdomsWindow window{};
        window.brush_id = window.font_id = window.help_text = -1;
        const auto* original = reinterpret_cast<const char*>(c.copy_text);
        kit::ops::window_set_name(&window, original, access);
        const char* previous = access.name(window);
        kit::ops::window_set_name(&window, text(c.label, c.text_text), access);
        const auto expected = changed(std::to_array(c.copy_text), c, rename_changes, rename_copy);
        const char* current = access.name(window);
        OA_CHECK(
            current && std::strcmp(current, reinterpret_cast<const char*>(expected.data())) == 0
        );
        OA_CHECK((current != previous) == (c.call_count != 0));
        const auto before = arena.bytes;
        gui::Window::destroy(window, 93, 71, records);
        OA_CHECK(window.name == 0 && before == arena.bytes);
        OA_CHECK(previous && std::strcmp(previous, original) == 0);
    }
}

void check_names() {
    char* stored = nullptr;
    gui::ToolkitStore store{};
    store.context = &stored;
    store.name_text = [](void* context, oa_ref32 slot) {
        OA_CHECK(slot == 1);
        return *static_cast<char**>(context);
    };
    store.adopt_name = [](void* context, char* value, oa_ref32) -> oa_ref32 {
        *static_cast<char**>(context) = value;
        return value ? 1u : 0u;
    };
    const gui::ToolkitAccess access(store, {});
    for (const auto& c : equal_cases) {
        const int equal =
            kit::names_equal(text(c.left, c.first_text), text(c.right, c.second_text));
        OA_CHECK(equal == c.result);
        OA_CHECK(
            kit::ops::names_equal(text(c.left, c.first_text), text(c.right, c.second_text)) ==
            (c.result != 0)
        );
    }
    for (const auto& c : named_cases) {
        kit::Window w{};
        auto name = std::to_array(c.first_text);
        w.name =
            c.window_label.buffer == named_first ? reinterpret_cast<char*>(name.data()) : nullptr;
        KingdomsWindow window{};
        stored = w.name;
        window.name = stored ? 1u : 0u;
        OA_CHECK(
            kit::ops::window_is_named(&window, text(c.right, c.second_text), access) ==
            (c.result != 0)
        );
        stored = nullptr;
        OA_CHECK(
            static_cast<int>(kit::window_is_named(&w, text(c.right, c.second_text))) == c.result
        );
    }
    for (const auto& c : rename_cases) {
        kit::Window w{};
        kit::window_set_name(&w, reinterpret_cast<const char*>(c.copy_text));
        auto* old = w.name;
        const auto* label = text(c.label, c.text_text);
        kit::window_set_name(&w, label);
        const auto expected = changed(std::to_array(c.copy_text), c, rename_changes, rename_copy);
        KingdomsWindow window{};
        kit::ops::window_set_name(&window, reinterpret_cast<const char*>(c.copy_text), access);
        kit::ops::window_set_name(&window, label, access);
        OA_CHECK(
            stored != nullptr && stored != label &&
            std::strcmp(stored, reinterpret_cast<const char*>(expected.data())) == 0
        );
        std::free(stored);
        stored = nullptr;
        OA_CHECK(std::strcmp(w.name, reinterpret_cast<const char*>(expected.data())) == 0);
        if (c.call_count) {
            OA_CHECK(w.name != label && rename_calls[c.first_call].called == rename_calls_release);
            const auto& allocation = rename_calls[c.first_call + 1];
            OA_CHECK(allocation.called == rename_calls_allocate);
            OA_CHECK(
                std::strlen(w.name) + 1 == static_cast<size_t>(allocation.arguments[0].offset)
            );
        } else {
            OA_CHECK(w.name == old);
        }
        std::free(w.name);
    }
    for (const auto& c : shown_cases) {
        kit::Window w{}, parent{}, root{};
        w.visible = c.window_visible;
        parent.visible = c.parent_visible;
        root.visible = c.root_visible;
        w.parent = c.window_parent.buffer == shown_parent ? &parent : nullptr;
        parent.parent = c.parent_parent.buffer == shown_root ? &root : nullptr;
        const bool shown = kit::window_is_shown(&w);
        OA_CHECK(shown == (c.result != 0));
        if (c.result == 2) {
            // A root can return its flag verbatim. The toolkit exposes a boolean.
            OA_CHECK(static_cast<uint8_t>(shown) != c.result);
        }
    }
}

/// Reads the state count and sets the current state of the Kingdoms window record.
struct StateAccess {
    int32_t state_count(const KingdomsWindow& window) const { return window.state_count; }

    void set_state(KingdomsWindow& window, int32_t state) const { window.state_index = state; }
};

constexpr StateAccess state_access{};

void check_states() {
    const gui::ToolkitAccess access({}, {});
    const char* names[] = {"Disabled", "Normal"};
    for (const auto& c : select_state_cases) {
        KingdomsWindow w{};
        w.state_count = c.window_count;
        w.state_index = c.window_current;
        const auto expected = changed(w, c, select_state_changes, select_state_window);
        KingdomsWindow routed = w;
        kit::ops::window_set_state(&routed, c.index, access);
        OA_CHECK(std::memcmp(&routed, &expected, sizeof routed) == 0);
        kit::store_state_index(w, c.index, state_access);
        OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
    }
    for (const auto& c : state_index_cases) {
        KingdomsWindow window{};
        window.state_count = c.window_count;
        OA_CHECK(
            kit::ops::window_plain_state_index(
                &window, text(c.label, c.text_text), names, 2, access
            ) == c.result
        );
        kit::Window w{};
        w.states.count = c.window_count;
        OA_CHECK(kit::k_window_ops.state_index(&w, text(c.label, c.text_text)) == c.result);
    }
    for (const auto& c : state_name_cases) {
        KingdomsWindow window{};
        window.state_count = c.window_count;
        const auto* label = kit::ops::window_plain_state_name(&window, c.index, names, 2, access);
        OA_CHECK(label == (c.result.buffer == -3 ? names[c.index] : nullptr));
        kit::Window w{};
        w.states.count = c.window_count;
        const char* name = kit::k_window_ops.state_name(&w, c.index);
        OA_CHECK((name != nullptr) == (c.result.buffer == -3));
        if (name)
            OA_CHECK(kit::k_window_ops.state_index(&w, name) == c.index);
    }
}

/// Stores the position and size fields of the Kingdoms window record.
struct GeometryAccess {
    void set_x(KingdomsWindow& window, int32_t value) const { window.left = value; }

    void set_y(KingdomsWindow& window, int32_t value) const { window.top = value; }

    void set_width(KingdomsWindow& window, int32_t value) const { window.width = value; }

    void set_height(KingdomsWindow& window, int32_t value) const { window.height = value; }
};

constexpr GeometryAccess geometry{};

/// Tracks the geometry seen by the refresh handler.
struct ResizedWindow : kit::Window {
    unsigned refreshes{};

    static bool refresh(kit::Window* self) {
        ++static_cast<ResizedWindow*>(self)->refreshes;
        return true;
    }
};

// The refresh hook must see all four updated fields on the requested window.
void check_record_geometry() {
    const auto resize = [](const auto& cases, const auto& changes, const auto& calls, auto apply) {
        for (const auto& c : cases) {
            KingdomsWindow window{};
            window.calls = token(c.window_table);
            const auto expected = changed(window, c, changes, c.self.buffer);
            struct Refresh {
                const KingdomsWindow* actual;
                const KingdomsWindow* expected;
                oa_ref32 self;
                oa_ref32 target;
                unsigned count{};
            };
            Refresh refresh{
                &window, &expected, token(c.self), token(calls[c.first_call].arguments[0])
            };
            gui::ToolkitStore store{};
            store.context = &refresh;
            store.reference_of = [](void* context, const void* byte) {
                const auto& r = *static_cast<Refresh*>(context);
                OA_CHECK(byte == r.actual);
                return r.self;
            };
            gui::ToolkitHooks hooks{};
            hooks.context = &refresh;
            hooks.refresh = [](void* context, oa_ref32 target) {
                auto& r = *static_cast<Refresh*>(context);
                OA_CHECK(target == r.target);
                OA_CHECK(std::memcmp(r.actual, r.expected, sizeof(KingdomsWindow)) == 0);
                ++r.count;
            };
            apply(window, c, gui::ToolkitAccess(store, hooks));
            OA_CHECK(refresh.count == c.call_count);
            OA_CHECK(std::memcmp(&window, &expected, sizeof window) == 0);
        }
    };
    resize(width_cases, width_changes, width_calls, [](auto& w, const auto& c, const auto& access) {
        kit::ops::window_set_width(&w, c.wide, access);
    });
    resize(
        height_cases, height_changes, height_calls, [](auto& w, const auto& c, const auto& access) {
            kit::ops::window_set_height(&w, c.high, access);
        }
    );
    resize(size_cases, size_changes, size_calls, [](auto& w, const auto& c, const auto& access) {
        kit::ops::window_set_size(&w, c.wide, c.high, access);
    });
    resize(rect_cases, rect_changes, rect_calls, [](auto& w, const auto& c, const auto& access) {
        const auto& e = c.edges_xy;
        kit::ops::window_set_rect(
            &w, e[0], e[1], e[2], e[3], gui::toolkit_rules::rect_span, access
        );
    });
}

void check_geometry() {
    kit::WindowOps ops{};
    ops.refresh = ResizedWindow::refresh;
    auto check =
        [&](const auto& c, const auto& changes, const auto& calls, auto store, auto resize) {
            KingdomsWindow w{};
            w.calls = token(c.window_table);
            const auto expected = changed(w, c, changes, c.self.buffer);
            store(w);
            OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
            ResizedWindow native{};
            native.ops = &ops;
            resize(&native);
            OA_CHECK(native.refreshes == c.call_count);
            OA_CHECK(token(calls[c.first_call].arguments[0]) == token(c.self));
            OA_CHECK(native.width == expected.width && native.height == expected.height);
        };
    for (const auto& c : width_cases) {
        check(
            c,
            width_changes,
            width_calls,
            [&](auto& w) { kit::store_width(w, c.wide, geometry); },
            [&](auto* w) { kit::window_set_width(w, c.wide); }
        );
    }
    for (const auto& c : height_cases) {
        check(
            c,
            height_changes,
            height_calls,
            [&](auto& w) { kit::store_height(w, c.high, geometry); },
            [&](auto* w) { kit::window_set_height(w, c.high); }
        );
    }
    for (const auto& c : size_cases) {
        check(
            c,
            size_changes,
            size_calls,
            [&](auto& w) { kit::store_size(w, c.wide, c.high, geometry); },
            [&](auto* w) { kit::window_set_size(w, c.wide, c.high); }
        );
    }
    for (const auto& c : rect_cases) {
        KingdomsWindow w{};
        w.calls = token(c.window_table);
        const auto expected = changed(w, c, rect_changes, rect_window);
        const auto& e = c.edges_xy;
        kit::store_rect(w, e[0], e[1], e[2], e[3], 0, geometry);
        OA_CHECK(std::memcmp(&w, &expected, sizeof w) == 0);
        ResizedWindow native{};
        native.ops = &ops;
        kit::window_set_rect(&native, {e[0], e[1], e[2], e[3]});
        OA_CHECK(native.refreshes == c.call_count);
        OA_CHECK(rect_calls[c.first_call].called == rect_calls_refresh);
        OA_CHECK(native.x == expected.left && native.y == expected.top);
        OA_CHECK(native.width == expected.width + 1 && native.height == expected.height + 1);
    }
    for (const auto& c : move_cases) {
        kit::Desktop desktop{};
        kit::Services services{};
        services.desktop = &desktop;
        const auto saved = kit::services_install(services);
        kit::Window w{}, parent{};
        auto place = [](kit::Window& window, const auto& box) {
            window.x = box[0];
            window.y = box[1];
            window.width = box[2];
            window.height = box[3];
        };
        place(w, c.window_box);
        place(parent, c.parent_box);
        if (c.window_parent.buffer == move_parent) {
            OA_CHECK(c.call_count == 0);
            w.parent = &parent;
        } else {
            OA_CHECK(c.call_count == 2);
            desktop.width = static_cast<int32_t>(move_calls[c.first_call].result.offset);
            desktop.height = static_cast<int32_t>(move_calls[c.first_call + 1].result.offset);
        }
        KingdomsWindow before{};
        before.left = w.x;
        before.top = w.y;
        const auto expected = changed(before, c, move_changes, move_window);
        KingdomsUiBlock screen{};
        screen.leading[2] = desktop.width;
        screen.leading[3] = desktop.height;
        KingdomsWindow bounds{};
        bounds.left = parent.x;
        bounds.top = parent.y;
        bounds.width = parent.width;
        bounds.height = parent.height;

        struct Scene {
            KingdomsUiBlock* screen;
            KingdomsWindow* parent;
        } scene{&screen, &bounds};

        gui::ToolkitStore store{};
        store.context = &scene;
        store.bytes = [](void* opaque, oa_ref32 id) {
            auto& data = *static_cast<Scene*>(opaque);
            OA_CHECK(id == 1 || id == 2);
            return id == 1 ? reinterpret_cast<uint8_t*>(data.screen)
                           : reinterpret_cast<uint8_t*>(data.parent);
        };
        KingdomsWindow moved = before;
        moved.width = w.width;
        moved.height = w.height;
        moved.parent = w.parent ? 2u : 0u;
        kit::ops::window_move_by(
            &moved, c.dx, c.dy, gui::toolkit_rules::desktop_margin, gui::ToolkitAccess(store, {}, 1)
        );
        OA_CHECK(moved.left == expected.left && moved.top == expected.top);
        kit::window_move_by(&w, c.dx, c.dy);
        OA_CHECK(w.x == expected.left && w.y == expected.top);
        kit::services_install(saved);
    }
}

// A row has two four-byte handles. A reference may name either one.
gui::ToolkitStore handle_store(std::array<int32_t, 2>& handles) {
    gui::ToolkitStore store{};
    store.context = handles.data();
    store.bytes = [](void* context, oa_ref32 slot) {
        OA_CHECK(slot == 1 || slot == 5);
        return static_cast<uint8_t*>(context) + (slot == 5 ? 4 : 0);
    };
    return store;
}

void check_services() {
    kit::DrawService draw{};
    kit::ImageService images{};
    kit::SoundService sounds{};
    kit::ColorService colors{};
    kit::Services services{};
    services.draw = &draw;
    services.images = &images;
    services.sounds = &sounds;
    services.colors = &colors;
    const auto saved = kit::services_install(services);
    for (const auto& c : clear_flag_cases) {
        draw.box_close_flag = c.draw_flag;
        kit::services_clear_draw_flag();
        OA_CHECK(draw.box_close_flag == clear_flag_changes[c.first_change].value);
    }
    for (const auto& c : set_flag_cases) {
        draw.box_close_flag = c.draw_flag;
        kit::services_set_draw_flag();
        OA_CHECK(draw.box_close_flag == set_flag_changes[c.first_change].value);
    }
    images.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ImageCall>*>(context)
                ->take(image_calls_release)
                .arguments[0]
                .offset == id
        );
    };
    images.add_ref = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ImageCall>*>(context)->take(image_calls_add).arguments[0].offset == id
        );
    };
    for (const auto& c : image_cases) {
        Calls<ImageCall> calls{std::span(image_calls).subspan(c.first_call, c.call_count)};
        images.self = &calls;
        auto ids = std::to_array(c.slots_ids);
        const auto expected = changed(ids, c, image_changes, image_slots);
        kit::Window w{};
        w.states.count = c.window_count;
        w.states.images = ids.data();
        kit::window_set_state_image(&w, c.index, c.handle);
        OA_CHECK(ids == expected && calls.remaining.empty());
        calls.remaining = std::span(image_calls).subspan(c.first_call, c.call_count);
        ids = std::to_array(c.slots_ids);
        KingdomsWindow window{};
        window.state_count = c.window_count;
        window.frame_begin = 1;
        gui::ToolkitHooks hooks{};
        hooks.context = &calls;
        hooks.release_image = images.release;
        hooks.add_image = images.add_ref;
        kit::ops::window_set_state_image(
            &window, c.index, c.handle, gui::ToolkitAccess(handle_store(ids), hooks)
        );
        OA_CHECK(ids == expected && calls.remaining.empty());
    }
    sounds.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<SoundCall>*>(context)
                ->take(sound_calls_release)
                .arguments[0]
                .offset == id
        );
    };
    for (const auto& c : sound_cases) {
        Calls<SoundCall> calls{std::span(sound_calls).subspan(c.first_call, c.call_count)};
        sounds.self = &calls;
        auto ids = std::to_array(c.slots_ids);
        const auto expected = changed(ids, c, sound_changes, sound_slots);
        kit::Window w{};
        w.states.count = c.window_count;
        w.states.sounds = ids.data();
        kit::window_set_state_sound(&w, c.index, c.handle);
        OA_CHECK(ids == expected && calls.remaining.empty());
        calls.remaining = std::span(sound_calls).subspan(c.first_call, c.call_count);
        ids = std::to_array(c.slots_ids);
        KingdomsWindow window{};
        window.state_count = c.window_count;
        window.sound_begin = 1;
        gui::ToolkitHooks hooks{};
        hooks.context = &calls;
        hooks.release_sound = sounds.release;
        kit::ops::window_set_state_sound(
            &window, c.index, c.handle, gui::ToolkitAccess(handle_store(ids), hooks)
        );
        OA_CHECK(ids == expected && calls.remaining.empty());
    }
    images.draw =
        [](void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t id) {
            const auto& call =
                static_cast<Calls<BackgroundCall>*>(context)->take(background_calls_draw);
            OA_CHECK(x == call.arguments[0].offset && y == call.arguments[1].offset);
            OA_CHECK(width == call.arguments[2].offset && height == call.arguments[3].offset);
            OA_CHECK(id == call.arguments[4].offset);
        };
    colors.fill =
        [](void* context, int32_t x, int32_t y, int32_t width, int32_t height, int32_t id) {
            const auto& call =
                static_cast<Calls<BackgroundCall>*>(context)->take(background_calls_fill);
            OA_CHECK(x == call.arguments[0].offset && y == call.arguments[1].offset);
            OA_CHECK(width == call.arguments[2].offset && height == call.arguments[3].offset);
            OA_CHECK(id == call.arguments[4].offset);
        };
    for (const auto& c : background_cases) {
        Calls<BackgroundCall> calls{
            std::span(background_calls).subspan(c.first_call, c.call_count)
        };
        images.self = colors.self = &calls;
        kit::Window w{};
        w.visible = c.window_visible;
        w.color = c.window_brush;
        w.states.count = c.window_count;
        auto frame = c.frames_id;
        w.states.images = &frame;
        OA_CHECK(static_cast<int>(kit::window_draw_background(&w)) == c.result);
        OA_CHECK(calls.remaining.empty());
    }
    kit::services_install(saved);
}

struct VisitedWindow : kit::Window {
    std::vector<kit::Window*>* visited{};

    static void visit(kit::Window* self) {
        static_cast<VisitedWindow*>(self)->visited->push_back(self);
    }

    static bool draw(kit::Window* self) {
        visit(self);
        return true;
    }
};

// The child walk uses a three-slot list. Destruction removes its child
// before the next visit, as the window owner does.
void check_record_children() {
    struct Family {
        KingdomsWindow root{};
        KingdomsWindow first{};
        KingdomsWindow last{};
        oa_ref32 slots[3]{};
        oa_ref32 first_ref{};
        oa_ref32 last_ref{};
        std::span<const DrawChildrenCall> draws{};
        std::span<const CloseOwnedCall> closes{};
    } family;

    gui::ToolkitStore store{};
    store.context = &family;
    store.bytes = [](void* context, oa_ref32 id) -> uint8_t* {
        auto& f = *static_cast<Family*>(context);
        if (id == f.first_ref)
            return reinterpret_cast<uint8_t*>(&f.first);
        if (id == f.last_ref)
            return reinterpret_cast<uint8_t*>(&f.last);
        const auto offset = id - f.root.children_begin;
        OA_CHECK(offset < sizeof f.slots);
        return reinterpret_cast<uint8_t*>(f.slots) + offset;
    };
    store.reference_of = [](void* context, const void* record) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(record == &f.first || record == &f.last);
        return record == &f.first ? f.first_ref : f.last_ref;
    };
    gui::ToolkitHooks hooks{};
    hooks.context = &family;
    hooks.handle = [](void* context, oa_ref32 ref, int32_t code, const gui::WindowMessage*) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(!f.draws.empty());
        if (f.draws.empty())
            return false;
        const auto& call = f.draws.front();
        OA_CHECK(code == 1 && ref == token(call.arguments[0]));
        f.draws = f.draws.subspan(1);
        return call.result.offset != 0;
    };
    hooks.destroy_window = [](void* context, oa_ref32 ref) {
        auto& f = *static_cast<Family*>(context);
        OA_CHECK(f.closes.size() == 2);
        for (const auto& call : f.closes)
            OA_CHECK(ref == token(call.arguments[0]));
        f.closes = {};
        f.root.children_end = f.root.children_begin;
    };
    const gui::ToolkitAccess access(store, hooks);
    for (const auto& c : draw_children_cases) {
        family.root.children_begin = token(c.window_begin);
        family.root.children_end = token(c.window_end);
        family.first_ref = token(c.slots_items[0]);
        family.last_ref = token(c.slots_items[2]);
        for (size_t index = 0; index < 3; ++index)
            family.slots[index] = token(c.slots_items[index]);
        family.draws = std::span(draw_children_calls).subspan(c.first_call, c.call_count);
        kit::ops::window_draw_children(&family.root, gui::ToolkitAccess::codes(), access);
        OA_CHECK(family.draws.empty());
    }
    for (const auto& c : close_owned_cases) {
        family = {};
        family.root.children_begin = token(c.window_begin);
        family.root.children_end = token(c.window_end);
        family.slots[0] = family.first_ref = token(c.slots_first);
        family.first.close = c.child_close;
        family.closes = std::span(close_owned_calls).subspan(c.first_call, c.call_count);
        kit::ops::destroy_owned_children(&family.root, access);
        OA_CHECK(family.closes.empty());
        OA_CHECK(access.child_count(&family.root) == (c.call_count ? 0 : 1));
    }
}

void check_record_rows() {
    for (const auto& c : resize_cases) {
        struct Rows {
            uint8_t data[3 * 5 * sizeof(int32_t)]{};
            uint32_t used{};
            std::span<const ResizeCall> requests{};
        } rows;

        rows.requests = std::span(resize_calls).subspan(c.first_call, c.call_count);
        gui::ToolkitStore store{};
        store.context = &rows;
        store.allocate = [](void* context, uint32_t bytes) -> oa_ref32 {
            auto& state = *static_cast<Rows*>(context);
            OA_CHECK(!state.requests.empty() && bytes <= sizeof state.data - state.used);
            if (state.requests.empty() || bytes > sizeof state.data - state.used)
                return 0;
            OA_CHECK(bytes == 4 * state.requests.front().arguments[2].offset);
            state.requests = state.requests.subspan(1);
            const auto start = state.used;
            state.used += bytes;
            return start + 1;
        };
        store.bytes = [](void* context, oa_ref32 ref) {
            auto& state = *static_cast<Rows*>(context);
            OA_CHECK(ref > 0 && ref <= state.used);
            return state.data + (ref - 1);
        };
        KingdomsWindow window{};
        window.state_count = c.window_count;
        const auto expected = changed(window, c, resize_changes, resize_window);
        kit::ops::window_set_state_count(&window, c.count, gui::ToolkitAccess(store, {}));
        OA_CHECK(window.state_count == expected.state_count);
        OA_CHECK(rows.requests.empty());
    }
}

void check_walks() {
    kit::WindowOps ops{};
    ops.draw = VisitedWindow::draw;
    ops.pulse = VisitedWindow::visit;
    std::vector<kit::Window*> visited;
    VisitedWindow windows[3]{};
    for (auto& w : windows) {
        w.ops = &ops;
        w.visited = &visited;
    }
    auto& root = windows[0];
    for (const auto& c : plain_draw_cases) {
        KingdomsWindow window{};
        OA_CHECK(static_cast<int>(kit::ops::window_plain_draw(&window)) == c.result);
        OA_CHECK(static_cast<int>(kit::k_window_ops.draw(&root)) == c.result);
    }
    for (const auto& c : dispatch_cases) {
        visited.clear();
        kit::Message event{};
        event.code = static_cast<kit::MessageCode>(c.message_code);
        OA_CHECK(static_cast<int>(kit::window_dispatch(&root, &event)) == c.result);
        OA_CHECK(visited.size() == c.call_count);
        if (c.call_count) {
            OA_CHECK(visited.at(0) == &windows[dispatch_calls[c.first_call].arguments[0].buffer]);
        }
    }
    auto walk = [&](const auto& c, const auto& calls, auto run) {
        visited.clear();
        kit::Window* items[3]{};
        for (size_t i = 0; i < 3; ++i) {
            const auto index = c.slots_items[i].buffer;
            items[i] = index < 0 ? nullptr : &windows[index];
        }
        root.children = {items, 3, 3};
        run(&root);
        root.children = {};
        OA_CHECK(visited.size() == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i) {
            OA_CHECK(visited.at(i) == &windows[calls[c.first_call + i].arguments[0].buffer]);
        }
    };
    for (const auto& c : pulse_cases)
        walk(c, pulse_calls, kit::window_pulse_tree);
    for (const auto& c : draw_children_cases)
        walk(c, draw_children_calls, kit::window_draw_children);
}

void check_unlink() {
    kit::Desktop desktop{};
    kit::Services services{};
    services.desktop = &desktop;
    const auto saved = kit::services_install(services);
    kit::WindowOps ops{};
    ops.on_destroy = VisitedWindow::visit;
    ops.destroy = VisitedWindow::visit;
    std::vector<kit::Window*> visited;
    VisitedWindow root{}, child{};
    root.ops = child.ops = &ops;
    root.visited = child.visited = &visited;
    kit::Window* top = &root;
    kit::Window* item = &child;
    for (const auto& c : close_owned_cases) {
        visited.clear();
        desktop.windows = {&top, 1, 1};
        root.children = {&item, 1, 1};
        child.parent = &root;
        child.owned = c.child_close;
        kit::desktop_destroy_owned(&desktop);
        OA_CHECK(visited.size() == c.call_count);
        for (const auto& call : std::span(close_owned_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.arguments[0].buffer == close_owned_child);
            OA_CHECK(visited.at(call.called == close_owned_calls_detach ? 0 : 1) == &child);
        }
        OA_CHECK(root.children.count == (c.call_count ? 0 : 1));
    }
    root.children = {};
    for (const auto& c : detach_cases) {
        visited.clear();
        desktop.windows = {&top, 1, 1};
        kit::window_destroy(&root);
        OA_CHECK(detach_calls[c.first_call].called == detach_calls_notify);
        OA_CHECK(detach_calls[c.first_call + 1].called == detach_calls_remove);
        OA_CHECK(desktop.windows.count == 0);
        // The toolkit also invokes destruction after unlinking.
        OA_CHECK(visited.size() == 2 && visited.front() == &root && visited.back() == &root);
    }
    // The toolkit's combined release also visits each live child in list order.
    // Compare the closing and delete events, including children on both sides of a gap.
    for (const auto& c : release_window_cases) {
        if (c.window_kids[0].buffer < 0)
            continue;
        visited.clear();
        VisitedWindow first{}, last{};
        first.ops = last.ops = &ops;
        first.visited = last.visited = &visited;
        first.parent = last.parent = &root;
        root.color = root.font = root.text_handle = -1;
        const auto slots = std::size(c.children_elements);
        auto** items = static_cast<kit::Window**>(std::calloc(slots, sizeof(kit::Window*)));
        if (!items)
            std::abort();
        const auto count = static_cast<int32_t>(slots);
        root.children = {items, count, count};
        auto child_for = [&](int buffer) -> kit::Window* {
            if (buffer == release_window_first)
                return &first;
            if (buffer == release_window_last)
                return &last;
            return nullptr;
        };
        for (size_t i = 0; i < slots; ++i)
            items[i] = child_for(c.children_elements[i].buffer);
        kit::window_release(&root);
        std::vector<kit::Window*> expected;
        for (const auto& call :
             std::span(release_window_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == release_window_calls_notify ||
                call.called == release_window_calls_destroy)
                expected.push_back(child_for(call.arguments[0].buffer));
        }
        OA_CHECK(visited == expected);
        OA_CHECK(!root.children.items && !root.children.count && !root.children.capacity);
    }
    kit::services_install(saved);
}

void check_lifetime() {
    kit::ColorService colors{};
    kit::FontService fonts{};
    kit::TextService texts{};
    kit::Services services{};
    services.colors = &colors;
    services.fonts = &fonts;
    services.texts = &texts;
    const auto saved = kit::services_install(services);
    colors.create = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        const auto& call =
            static_cast<Calls<InitializeCall>*>(context)->take(initialize_calls_color);
        OA_CHECK(r == call.arguments[0].offset && g == call.arguments[1].offset);
        OA_CHECK(b == call.arguments[2].offset && a == call.arguments[3].offset);
        return static_cast<int32_t>(call.result.offset);
    };
    for (const auto& c : initialize_cases) {
        const auto expected = changed(KingdomsWindow{}, c, initialize_changes, initialize_window);
        Calls<InitializeCall> calls{
            std::span(initialize_calls).subspan(c.first_call, c.call_count)
        };
        for (int i = 0; i < 3; ++i) {
            OA_CHECK(calls.take(initialize_calls_grow).arguments[2].offset == expected.state_count);
        }
        colors.self = &calls;
        kit::Window w{};
        kit::window_init(&w, &kit::k_window_ops);
        OA_CHECK(calls.remaining.empty());
        OA_CHECK(w.visible == expected.enabled && w.focusable == expected.hittable);
        OA_CHECK(
            w.color == expected.brush_id && w.cursor == expected.cursor_id &&
            w.font == expected.font_id
        );
        OA_CHECK(
            w.states.count == expected.state_count && w.states.current == expected.state_index
        );
        OA_CHECK(
            w.text_handle == expected.help_text &&
            w.reserved_after_text_handle == expected.write_children
        );
        kit::window_release(&w);
        OA_CHECK(!w.states.images && !w.states.texts && !w.states.sounds);
    }
    for (const auto& c : resize_cases) {
        kit::Window w{};
        w.states.count = c.window_count;
        const auto expected = changed(KingdomsWindow{}, c, resize_changes, resize_window);
        kit::window_set_state_count(&w, c.count);
        OA_CHECK(w.states.count == expected.state_count);
        const int32_t* lists[] = {w.states.images, w.states.texts, w.states.sounds};
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = resize_calls[c.first_call + i];
            OA_CHECK(lists[i] != nullptr && call.arguments[2].offset == w.states.count);
        }
        kit::window_release(&w);
    }
    colors.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_color)
                .arguments[0]
                .offset == id
        );
    };
    fonts.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_font)
                .arguments[0]
                .offset == id
        );
    };
    texts.release = [](void* context, int32_t id) {
        OA_CHECK(
            static_cast<Calls<ReleaseCall>*>(context)
                ->take(release_calls_help)
                .arguments[0]
                .offset == id
        );
    };
    for (const auto& c : release_cases) {
        Calls<ReleaseCall> calls{std::span(release_calls).subspan(c.first_call, c.call_count)};
        colors.self = fonts.self = texts.self = &calls;
        kit::Window w{};
        KingdomsWindow before{};
        w.color = before.brush_id = c.window_color;
        w.font = before.font_id = c.window_font;
        w.text_handle = before.help_text = c.window_help;
        const auto expected = changed(before, c, release_changes, release_window);
        kit::window_release(&w);
        OA_CHECK(
            w.color == expected.brush_id && w.font == expected.font_id &&
            w.text_handle == expected.help_text
        );
        for (const auto& call : calls.remaining) {
            OA_CHECK(call.called == release_calls_free && call.arguments[0].offset == 0);
        }
        OA_CHECK(
            w.states.images == nullptr && w.states.texts == nullptr && w.states.sounds == nullptr &&
            w.children.items == nullptr
        );
    }
    kit::services_install(saved);
}
} // namespace

int main() {
    check_image_info();
    check_windows();
    check_release();
    check_motion();
    check_names();
    check_menu_names();
    check_states();
    check_record_geometry();
    check_geometry();
    check_services();
    check_record_children();
    check_record_rows();
    check_walks();
    check_unlink();
    check_lifetime();
    return oa::test::check_exit_status();
}
