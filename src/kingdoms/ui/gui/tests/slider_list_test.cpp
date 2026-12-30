// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check panel setup, slider thumb requests and both versions of saved list boxes.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <span>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/slider_list_test.txt"
};

enum PanelInitBuffer : int8_t { panel_init_panel };

struct PanelInitCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into panel_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PanelInitCalled : uint8_t { panel_init_calls_window };

inline const auto& panel_init_cases = reference_file.cases<PanelInitCase, 1>("panel_init");
inline const auto& panel_init_calls = reference_file.calls<PanelInitCalled, 1, 1>("panel_init");

enum ChangeRangeBuffer : int8_t { change_range_slider };

struct ChangeRangeCase {
    oa::test::Ref self{};
    int32_t limit{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    /// Index into change_range_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into change_range_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChangeRangeCalled : uint8_t { change_range_calls_bind };

inline const auto& change_range_cases = reference_file.cases<ChangeRangeCase, 8>("change_range");
inline const auto& change_range_changes = reference_file.changes<21>("change_range");
inline const auto& change_range_calls =
    reference_file.calls<ChangeRangeCalled, 2, 6>("change_range");

enum ThumbLimitBuffer : int8_t { thumb_limit_slider };

struct ThumbLimitCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    /// Index into thumb_limit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& thumb_limit_cases = reference_file.cases<ThumbLimitCase, 4>("thumb_limit");
inline const auto& thumb_limit_changes = reference_file.changes<4>("thumb_limit");

template <typename Record, typename Case, typename Change>
Record changed(Record initial, const Case& test, const Change& changes) {
    using Bytes = std::array<uint8_t, sizeof(Record)>;
    auto bytes = std::bit_cast<Bytes>(initial);
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        OA_CHECK(change.buffer == test.self.buffer);
        bytes.at(change.offset) = change.value;
    }
    return std::bit_cast<Record>(bytes);
}

void check_panel() {
    for (const auto& test : panel_init_cases) {
        KingdomsPanel panel{};

        struct Setup {
            KingdomsPanel* target{};
            uint32_t count{};
        } setup{&panel};

        SliderListHooks hooks{&setup};
        hooks.construct_window = [](void* context, KingdomsWindow& window) -> KingdomsWindow& {
            auto& state = *static_cast<Setup*>(context);
            ++state.count;
            OA_CHECK(state.target == &window);
            window.calls = 3;
            window.left = 37;
            return window;
        };
        const auto& call = panel_init_calls[test.first_call];
        OA_CHECK(call.called == panel_init_calls_window);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == test.self.buffer);
        OA_CHECK(call.arguments[0].offset == 0);
        OA_CHECK(test.result.buffer == test.self.buffer && test.result.offset == 0);
        OA_CHECK(&Panel::construct(panel, 17, hooks) == &panel);
        OA_CHECK(setup.count == test.call_count);
        KingdomsPanel expected{};
        expected.calls = 17;
        expected.left = 37;
        OA_CHECK(std::memcmp(&panel, &expected, sizeof panel) == 0);
    }
}

/// Models the index write for a slider without a thumb child.
void set_index(KingdomsSlider& slider, int32_t index) {
    slider.value = std::clamp<int32_t>(index, 0, int32_t(slider.maximum));
}

void check_thumb_limits() {
    for (const auto& test : thumb_limit_cases) {
        KingdomsSlider slider{};
        slider.maximum = test.slider_maximum;
        slider.value = test.slider_value;
        const auto expected = changed(slider, test, thumb_limit_changes);
        set_index(slider, test.index);
        OA_CHECK(std::memcmp(&slider, &expected, sizeof slider) == 0);
    }
}

void check_range() {
    for (const auto& test : change_range_cases) {
        KingdomsSlider slider{};
        slider.maximum = test.slider_maximum;
        slider.value = test.slider_value;
        const auto expected = changed(slider, test, change_range_changes);

        struct Request {
            KingdomsSlider* target{};
            int32_t maximum{};
            int32_t index{};
            uint32_t count{};
        } request{&slider};

        SliderListHooks hooks{&request};
        hooks.bind_slider_thumb = [](void* context, KingdomsSlider& control, int32_t index) {
            auto& state = *static_cast<Request*>(context);
            OA_CHECK(&control == state.target);
            ++state.count;
            state.maximum = control.maximum;
            state.index = index;
            set_index(control, index);
        };
        gui_set_slider_range(slider, test.limit, hooks);
        OA_CHECK(request.count == test.call_count);
        for (const auto& call :
             std::span(change_range_calls).subspan(test.first_call, test.call_count)) {
            OA_CHECK(call.called == change_range_calls_bind);
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == test.self.buffer && call.arguments[0].offset == 0);
            OA_CHECK(request.maximum == test.limit);
            OA_CHECK(static_cast<uint32_t>(request.index) == call.arguments[1].offset);
        }
        OA_CHECK(std::memcmp(&slider, &expected, sizeof slider) == 0);
    }
}

} // namespace

void check_slider_list() {
    check_panel();
    check_thumb_limits();
    check_range();
}
