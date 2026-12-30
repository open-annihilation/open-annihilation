// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity labels, interface shutdown, a console static load, and the current frame.

#include "oa/kingdoms/ui/gui/gui_host.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

// clang-format off
namespace {
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/gui/tests/cases/gui_host_test.txt"};
} // namespace

enum LabelActivityBuffer : int8_t { label_activity_marker, label_activity_frames, label_activity_clip };

struct LabelActivityCase {
    const char* name{};
    oa::test::Ref object{};
    uint32_t level{};
    uint32_t divisor{};
    oa::test::Ref region{};
    oa::test::Ref marker_frames{};
    uint32_t marker_dividend{};
    uint16_t frames_count{};
    uint8_t result{};
    /// Index into label_activity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LabelActivityCalled : uint8_t { label_activity_calls_set_picture_name, label_activity_calls_select_frame, label_activity_calls_compose_surface };

inline const auto& label_activity_cases = reference_file.cases<LabelActivityCase, 11>("label_activity");
inline const auto& label_activity_calls = reference_file.calls<LabelActivityCalled, 3, 27>("label_activity");

enum LoadFromWindowBuffer : int8_t { load_from_window_window, load_from_window_methods, load_from_window_source };

struct LoadFromWindowCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref prototype{};
    oa::test::Ref window_methods{};
    /// Index into load_from_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadFromWindowCalled : uint8_t { load_from_window_calls_open_stream, load_from_window_calls_bind_stream, load_from_window_calls_prepare_buffer, load_from_window_calls_write_source, load_from_window_calls_read_leading, load_from_window_calls_load_window, load_from_window_calls_close_buffer, load_from_window_calls_close_stream };

inline const auto& load_from_window_cases = reference_file.cases<LoadFromWindowCase, 1>("load_from_window");
inline const auto& load_from_window_calls = reference_file.calls<LoadFromWindowCalled, 5, 8>("load_from_window");

// clang-format on

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

struct ActivityState {
    ActivityOwner owner{};
    ActivityClip clip{};
    KingdomsGafSequence sequence{};
    const char* name{};
    uint32_t index{};
    uint32_t calls{};
};

void set_picture(void* context, KingdomsGafFile& picture, const char* name) {
    auto& state = *static_cast<ActivityState*>(context);
    OA_CHECK(&picture == &state.owner.picture);
    OA_CHECK(state.calls == 0);
    ++state.calls;
    state.name = name;
    picture.sequence = 1;
    picture.frame = state.sequence.frame_entry.frame;
    picture.layer_index = 0;
}

const KingdomsGafSequence* lookup_sequence(void* context, oa_ref32 ref) {
    auto& state = *static_cast<ActivityState*>(context);
    OA_CHECK(ref == 1);
    OA_CHECK(state.calls == 1);
    return &state.sequence;
}

void select_frame(void* context, KingdomsGafFile& picture, uint32_t index) {
    auto& state = *static_cast<ActivityState*>(context);
    OA_CHECK(&picture == &state.owner.picture);
    OA_CHECK(state.calls == 1);
    ++state.calls;
    state.index = index;
    picture.frame = state.sequence.frame_entry.frame + index;
    picture.layer_index = 0;
}

void compose(
    void* context, ActivityCompose& target, KingdomsGafFile& picture, const ActivityClip& clip
) {
    auto& state = *static_cast<ActivityState*>(context);
    OA_CHECK(state.calls == 2);
    ++state.calls;
    OA_CHECK(&target == &state.owner.compose);
    OA_CHECK(&picture == &state.owner.picture);
    OA_CHECK(&clip == &state.clip);
    OA_CHECK(picture.frame == 10 + state.index);
}

void check_activity() {
    constexpr std::string_view labels[] = {"Activity Mod", "Activity High", "Activity Maximum"};
    for (const auto& item : label_activity_cases) {
        ActivityState state{};
        state.owner.clock = item.marker_dividend;
        state.owner.picture.sequence = 1;
        state.sequence.frame_count = item.frames_count;
        state.sequence.frame_entry.frame = 10;
        const ActivityHooks hooks{&state, set_picture, lookup_sequence, select_frame, compose};
        const auto result =
            gui_label_activity_level(state.owner, item.level, item.divisor, state.clip, hooks);
        OA_CHECK(result == item.result);
        OA_CHECK(state.calls == item.call_count);
        if (item.call_count == 0) {
            OA_CHECK(state.name == nullptr);
            continue;
        }
        const auto* calls = label_activity_calls + item.first_call;
        OA_CHECK(item.call_count == 3);
        OA_CHECK(calls[0].called == label_activity_calls_set_picture_name);
        OA_CHECK(calls[0].arguments[0].buffer == item.object.buffer);
        OA_CHECK(calls[0].arguments[0].offset == offsetof(ActivityOwner, picture));
        OA_CHECK(calls[0].arguments[1].buffer == -3);
        OA_CHECK(state.name && labels[item.level] == state.name);
        OA_CHECK(calls[1].called == label_activity_calls_select_frame);
        OA_CHECK(calls[1].arguments[0].buffer == item.object.buffer);
        OA_CHECK(calls[1].arguments[0].offset == offsetof(ActivityOwner, picture));
        OA_CHECK(calls[1].arguments[1].buffer == -1);
        OA_CHECK(state.index == calls[1].arguments[1].offset);
        OA_CHECK(calls[2].called == label_activity_calls_compose_surface);
        OA_CHECK(calls[2].arguments[0].buffer == item.object.buffer);
        OA_CHECK(calls[2].arguments[0].offset == offsetof(ActivityOwner, compose));
        OA_CHECK(calls[2].arguments[1].buffer == item.object.buffer);
        OA_CHECK(calls[2].arguments[1].offset == offsetof(ActivityOwner, picture));
        OA_CHECK(calls[2].arguments[2].buffer == item.region.buffer);
    }

    ActivityState state{};
    state.owner.clock = 13;
    state.sequence.frame_count = 5;
    state.sequence.frame_entry.frame = 10;
    ActivityHooks hooks{&state, set_picture, lookup_sequence, select_frame, compose};
    const auto paint = [&](uint32_t step) {
        return gui_label_activity_level(state.owner, 1, step, state.clip, hooks);
    };
    oa::test::expect_not_implemented("activity frame", [&] { (void)paint(0); });
    state.sequence.frame_count = 0;
    oa::test::expect_not_implemented("activity frame", [&] { (void)paint(4); });
    state.sequence.frame_count = 5;
    hooks.set_picture_name = [](void*, KingdomsGafFile& picture, const char*) {
        picture.sequence = 0;
    };
    oa::test::expect_not_implemented("activity frame", [&] { (void)paint(4); });
    hooks.set_picture_name = nullptr;
    oa::test::expect_not_implemented("set picture name", [&] { (void)paint(4); });
    hooks.set_picture_name = set_picture;
    hooks.frame_table = nullptr;
    oa::test::expect_not_implemented("frame table", [&] { (void)paint(4); });
    hooks.frame_table = lookup_sequence;
    // The picture can acquire its sequence during name selection.
    OA_CHECK(paint(4) == 1);
    OA_CHECK(state.index == 3);
}

struct ConsoleState {
    KingdomsWindow source{};
    KingdomsWindow destination{};
    unsigned calls{};
};

void check_console_static() {
    for (const auto& item : load_from_window_cases) {
        const auto* calls = load_from_window_calls + item.first_call;
        OA_CHECK(item.call_count == 8);
        OA_CHECK(calls[0].called == load_from_window_calls_open_stream);
        OA_CHECK(calls[1].called == load_from_window_calls_bind_stream);
        OA_CHECK(calls[2].called == load_from_window_calls_prepare_buffer);
        OA_CHECK(calls[3].called == load_from_window_calls_write_source);
        OA_CHECK(calls[3].arguments[1].buffer == item.prototype.buffer);
        OA_CHECK(calls[4].called == load_from_window_calls_read_leading);
        OA_CHECK(calls[5].called == load_from_window_calls_load_window);
        OA_CHECK(calls[5].arguments[0].buffer == item.object.buffer);
        OA_CHECK(calls[6].called == load_from_window_calls_close_buffer);
        OA_CHECK(calls[7].called == load_from_window_calls_close_stream);

        ConsoleState state{};
        RoomListHooks hooks{};
        hooks.context = &state;
        hooks.type_code = [](void* context, const KingdomsWindow& source) -> int32_t {
            auto& s = *static_cast<ConsoleState*>(context);
            OA_CHECK(&source == &s.source);
            OA_CHECK(s.calls == 0);
            ++s.calls;
            return 19;
        };
        hooks.write_record = [](void* context, const KingdomsWindow& source, ControlText& text) {
            auto& s = *static_cast<ConsoleState*>(context);
            OA_CHECK(&source == &s.source);
            OA_CHECK(s.calls == 1);
            ++s.calls;
            OA_CHECK(text.position == 0);
            OA_CHECK(text.size == 3);
            OA_CHECK(std::memcmp(text.bytes.data(), "19 ", 3) == 0);
            append_control_byte(text, 'x');
        };
        hooks.load_record = [](void* context, KingdomsWindow& destination, ControlText& text) {
            auto& s = *static_cast<ConsoleState*>(context);
            OA_CHECK(&destination == &s.destination);
            OA_CHECK(s.calls == 2);
            ++s.calls;
            OA_CHECK(text.position == 2);
            OA_CHECK(text.size == 4);
            OA_CHECK(std::memcmp(text.bytes.data(), "19 x", 4) == 0);
        };
        gui_load_console_static(state.destination, state.source, hooks);
        OA_CHECK(state.calls == 3);
    }
}

} // namespace

int main() {
    check_activity();
    check_console_static();
    return oa::test::check_exit_status();
}
