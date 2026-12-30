// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Chat, battle and locator lists, and the slider a list adds.
#include "oa/kingdoms/ui/gui/room_lists.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/room_lists_test.txt"
};

enum AddSliderChildBuffer : int8_t {
    add_slider_child_parent,
    add_slider_child_parent_calls,
    add_slider_child_slider,
    add_slider_child_slider_calls
};

struct AddSliderChildCase {
    const char* name{};
    uint32_t label{};
    oa::test::Ref list{};
    oa::test::Ref parent_calls{};
    int32_t parent_left{};
    int32_t parent_top{};
    int32_t parent_width{};
    int32_t parent_limit{};
    int32_t parent_count{};
    uint32_t parent_calls_range{};
    oa::test::Ref slider_calls{};
    uint32_t slider_calls_bind{};
    /// Index into add_slider_child_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_slider_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddSliderChildCalled : uint8_t {
    add_slider_child_calls_allocate,
    add_slider_child_calls_construct,
    add_slider_child_calls_place,
    add_slider_child_calls_bind,
    add_slider_child_calls_attach,
    add_slider_child_calls_set_range,
    add_slider_child_calls_clamp
};

using AddSliderChildCall = oa::test::Call<AddSliderChildCalled, 7>;

inline const auto& add_slider_child_cases =
    reference_file.cases<AddSliderChildCase, 4>("add_slider_child");
inline const auto& add_slider_child_changes = reference_file.changes<6>("add_slider_child");
inline const auto& add_slider_child_calls =
    reference_file.calls<AddSliderChildCalled, 7, 28>("add_slider_child");

struct Seen {
    const void* first{};
    const void* second{};
    int32_t numbers[6]{};
    uint8_t number_count{};
};

constexpr uint32_t seen_limit = 8;

struct SeenLog {
    Seen items[seen_limit]{};
    uint32_t count{};
};

void push_seen(SeenLog& log, Seen seen) {
    if (log.count == seen_limit) {
        return;
    }
    log.items[log.count] = seen;
    log.count += 1u;
}

Seen number_seen(const void* object, std::initializer_list<int32_t> numbers) {
    Seen seen{};
    seen.first = object;
    uint8_t count = 0;
    for (const int32_t number : numbers) {
        seen.numbers[count] = number;
        count += 1u;
    }
    seen.number_count = count;
    return seen;
}

struct SliderState {
    KingdomsStatic storage{};
    SeenLog log{};
    bool constructed{};
};

SliderState* slider_state(void* context) {
    return static_cast<SliderState*>(context);
}

KingdomsStatic* allocate_slider(void* context, uint32_t bytes) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(nullptr, {int32_t(bytes)}));
    return &state.storage;
}

KingdomsStatic* construct_slider(void* context, KingdomsStatic& slider) {
    SliderState& state = *slider_state(context);
    state.constructed = true;
    push_seen(state.log, number_seen(&slider, {}));
    return &slider;
}

void place_slider(
    void* context,
    KingdomsStatic* slider,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height,
    int32_t parent,
    uint8_t enabled
) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(slider, {left, top, width, height, parent, int32_t(enabled)}));
}

void bind_slider(void* context, KingdomsStatic& slider, uint32_t label, int32_t mode) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&slider, {int32_t(label), mode}));
}

void set_slider_range(void* context, KingdomsListBox& list, int32_t index) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&list, {index}));
}

void clamp_slider(void* context, KingdomsListBox& list) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&list, {}));
}

void apply_case_changes(KingdomsListBox& list, const AddSliderChildCase& row) {
    const uint32_t count_at = uint32_t(offsetof(KingdomsListBox, item_count));
    OA_CHECK(count_at == 125u);
    uint8_t bytes[4] = {};
    std::memcpy(bytes, &list.item_count, sizeof bytes);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const oa::test::Change& change = add_slider_child_changes[row.first_change + i];
        OA_CHECK(change.buffer == add_slider_child_parent);
        OA_CHECK(change.offset >= count_at && change.offset < count_at + 4u);
        bytes[change.offset - count_at] = change.value;
    }
    std::memcpy(&list.item_count, bytes, sizeof bytes);
}

void check_slider_calls(const SliderState& state, const AddSliderChildCase& row) {
    OA_CHECK(row.call_count == 7u);
    OA_CHECK(state.log.count == 7u);
    OA_CHECK(state.constructed);
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const AddSliderChildCall& call = add_slider_child_calls[row.first_call + i];
        const Seen& seen = state.log.items[i];
        OA_CHECK(uint8_t(call.called) == uint8_t(i));
        if (call.called == add_slider_child_calls_allocate) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(call.arguments[0].buffer == -1);
            OA_CHECK(seen.numbers[0] == int32_t(call.arguments[0].offset));
            OA_CHECK(seen.numbers[0] == 121);
        } else if (call.called == add_slider_child_calls_place) {
            OA_CHECK(call.argument_count == 7u);
            OA_CHECK(seen.number_count == 6u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
            OA_CHECK(uint32_t(seen.numbers[1]) == uint32_t(call.arguments[2].offset));
            OA_CHECK(uint32_t(seen.numbers[2]) == uint32_t(call.arguments[3].offset));
            OA_CHECK(uint32_t(seen.numbers[3]) == uint32_t(call.arguments[4].offset));
            OA_CHECK(uint32_t(seen.numbers[4]) == uint32_t(call.arguments[5].offset));
            OA_CHECK(uint32_t(seen.numbers[5]) == uint32_t(call.arguments[6].offset));
            OA_CHECK(seen.numbers[3] == 20);
            OA_CHECK(seen.numbers[4] == 0);
            OA_CHECK(seen.numbers[5] == 0);
        } else if (call.called == add_slider_child_calls_bind) {
            OA_CHECK(call.argument_count == 3u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
            OA_CHECK(uint32_t(seen.numbers[1]) == uint32_t(call.arguments[2].offset));
            OA_CHECK(seen.numbers[0] == int32_t(row.label));
            OA_CHECK(seen.numbers[1] == 1);
        } else if (call.called == add_slider_child_calls_set_range) {
            OA_CHECK(call.argument_count == 2u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
        } else if (call.called == add_slider_child_calls_attach) {
            OA_CHECK(call.argument_count == 2u);
            OA_CHECK(seen.first != nullptr);
            OA_CHECK(seen.second == &state.storage);
        } else if (call.called == add_slider_child_calls_clamp) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(seen.first != nullptr);
        } else if (call.called == add_slider_child_calls_construct) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(seen.first == &state.storage);
        }
    }
}

struct SliderCarrier {
    SliderState* state{};
    const AddSliderChildCase* row{};
};

void check_sliders() {
    OA_CHECK(std::size(add_slider_child_cases) == 4u);
    for (const AddSliderChildCase& row : add_slider_child_cases) {
        KingdomsListBox list{};
        list.window.left = row.parent_left;
        list.window.top = row.parent_top;
        list.window.width = row.parent_width;
        list.item_limit = row.parent_limit;
        list.item_count = row.parent_count;
        SliderState state{};
        SliderCarrier carrier{&state, &row};
        SliderChildHooks bound{};
        bound.context = &carrier;
        bound.allocate = [](void* context, uint32_t bytes) {
            return allocate_slider(static_cast<SliderCarrier*>(context)->state, bytes);
        };
        bound.construct = [](void* context, KingdomsStatic& slider) {
            return construct_slider(static_cast<SliderCarrier*>(context)->state, slider);
        };
        bound.place = [](void* context,
                         KingdomsStatic* slider,
                         int32_t left,
                         int32_t top,
                         int32_t width,
                         int32_t height,
                         int32_t parent,
                         uint8_t enabled) {
            place_slider(
                static_cast<SliderCarrier*>(context)->state,
                slider,
                left,
                top,
                width,
                height,
                parent,
                enabled
            );
        };
        bound.bind = [](void* context, KingdomsStatic& slider, uint32_t label, int32_t mode) {
            bind_slider(static_cast<SliderCarrier*>(context)->state, slider, label, mode);
        };
        bound.attach = [](void* context, KingdomsListBox& owner, KingdomsStatic& slider) {
            SliderCarrier& local = *static_cast<SliderCarrier*>(context);
            push_seen(local.state->log, number_seen(&owner, {}));
            local.state->log.items[local.state->log.count - 1u].second = &slider;
            apply_case_changes(owner, *local.row);
        };
        bound.set_range = [](void* context, KingdomsListBox& owner, int32_t index) {
            set_slider_range(static_cast<SliderCarrier*>(context)->state, owner, index);
        };
        bound.clamp = [](void* context, KingdomsListBox& owner) {
            clamp_slider(static_cast<SliderCarrier*>(context)->state, owner);
        };
        gui_add_slider_child(row.label, list, bound);
        check_slider_calls(state, row);
        const AddSliderChildCall& range = add_slider_child_calls[row.first_call + 5u];
        OA_CHECK(range.called == add_slider_child_calls_set_range);
        OA_CHECK(uint32_t(state.log.items[5].numbers[0]) == uint32_t(range.arguments[1].offset));
    }
}

void check_missing_slider() {
    KingdomsListBox list{};
    list.window.left = 11;
    list.window.top = 22;
    list.window.width = 33;
    SliderChildHooks hooks{};
    hooks.allocate = [](void*, uint32_t bytes) -> KingdomsStatic* {
        std::fprintf(stderr, "alloc %u\n", bytes);
        return nullptr;
    };
    hooks.place = [](void*,
                     KingdomsStatic* slider,
                     int32_t left,
                     int32_t top,
                     int32_t width,
                     int32_t height,
                     int32_t parent,
                     uint8_t enabled) {
        std::fprintf(
            stderr,
            "placed %d %d %d %d %d %d %d\n",
            slider == nullptr ? 1 : 0,
            left,
            top,
            width,
            height,
            parent,
            int32_t(enabled)
        );
    };
    hooks.bind = [](void*, KingdomsStatic&, uint32_t, int32_t) { std::fprintf(stderr, "bound\n"); };
    const auto end = oa::test::run_apart([&] { gui_add_slider_child(7u, list, hooks); });
    OA_CHECK(end.ending == oa::test::Ending::aborted);
    OA_CHECK(end.text.find("not implemented: slider") != std::string::npos);
    OA_CHECK(end.text.find("alloc 121\nplaced 1 11 22 33 20 0 0\n") != std::string::npos);
    OA_CHECK(end.text.find("bound\n") == std::string::npos);
}

void check_text_limit() {
    // 1283 is the largest template these loads write, with its slider and buttons.
    ControlText text{};
    for (uint32_t i = 0; i < 1283u; ++i) {
        append_control_byte(text, 'a');
    }
    OA_CHECK(text.size == 1283u);
    oa::test::expect_abort_with("not implemented: control text", [&] {
        append_control_byte(text, 'b');
    });
}

} // namespace

int main() {
    check_sliders();
    check_missing_slider();
    check_text_limit();
    return oa::test::check_exit_status();
}
