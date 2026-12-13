// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check panel setup, slider thumb requests and both versions of saved list boxes.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <sstream>
#include <string>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set nhggxzjhwr, 1 case. Do not edit by hand.
enum PanelInitBuffer : int8_t { panel_init_panel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelInitCase {
    PanelInitRef self{};
    PanelInitRef result{};
    /// Index into panel_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelInitCase panel_init_cases[] = {
    {{panel_init_panel, 0}, {panel_init_panel, 0}, 0, 1},
};

enum PanelInitCalled : uint8_t { panel_init_calls_window };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelInitCall {
    PanelInitCalled called{};
    uint8_t argument_count{};
    PanelInitRef arguments[1]{};
    PanelInitRef result{};
};

inline constexpr PanelInitCall panel_init_calls[] = {
    {panel_init_calls_window, 1, {{panel_init_panel, 0}}, {panel_init_panel, 0}},
};

// End of reference cases nhggxzjhwr.
// Reference cases, generated: set kmznmpxtky, 8 cases. Do not edit by hand.
enum ChangeRangeBuffer : int8_t { change_range_slider };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChangeRangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChangeRangeCase {
    ChangeRangeRef self{};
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

inline constexpr ChangeRangeCase change_range_cases[] = {
    {{change_range_slider, 0}, -1, 9, 5, 0, 0, 0, 0},
    {{change_range_slider, 0}, 0, 8, 7, 0, 0, 0, 0},
    {{change_range_slider, 0}, 1, 5, 4, 0, 2, 0, 1},
    {{change_range_slider, 0}, 18, 9, 5, 2, 2, 1, 1},
    {{change_range_slider, 0}, 18, 9, 9, 4, 2, 2, 1},
    {{change_range_slider, 0}, 7, 4, 11, 6, 2, 3, 1},
    {{change_range_slider, 0}, 7, 5, -9, 8, 5, 4, 1},
    {{change_range_slider, 0}, 2147483647, 1, 3, 13, 8, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChangeRangeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChangeRangeChange change_range_changes[] = {
    {change_range_slider, 121, 0x01}, {change_range_slider, 125, 0x00},
    {change_range_slider, 121, 0x12}, {change_range_slider, 125, 0x00},
    {change_range_slider, 121, 0x12}, {change_range_slider, 125, 0x12},
    {change_range_slider, 121, 0x07}, {change_range_slider, 125, 0x07},
    {change_range_slider, 121, 0x07}, {change_range_slider, 125, 0x00},
    {change_range_slider, 126, 0x00}, {change_range_slider, 127, 0x00},
    {change_range_slider, 128, 0x00}, {change_range_slider, 121, 0xff},
    {change_range_slider, 122, 0xff}, {change_range_slider, 123, 0xff},
    {change_range_slider, 124, 0x7f}, {change_range_slider, 125, 0xfd},
    {change_range_slider, 126, 0xff}, {change_range_slider, 127, 0xff},
    {change_range_slider, 128, 0x7f},
};

enum ChangeRangeCalled : uint8_t { change_range_calls_bind };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChangeRangeCall {
    ChangeRangeCalled called{};
    uint8_t argument_count{};
    ChangeRangeRef arguments[2]{};
    ChangeRangeRef result{};
};

inline constexpr ChangeRangeCall change_range_calls[] = {
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 0}}, {-1, 0}},
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 0}}, {-1, 0}},
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 18}}, {-1, 0}},
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 14}}, {-1, 0}},
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 4294967289}}, {-1, 0}},
    {change_range_calls_bind, 2, {{change_range_slider, 0}, {-1, 2147483645}}, {-1, 0}},
};

// End of reference cases kmznmpxtky.
// Reference cases, generated: set jsjyzxjjyr, 4 cases. Do not edit by hand.
enum ThumbLimitBuffer : int8_t { thumb_limit_slider };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ThumbLimitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ThumbLimitCase {
    ThumbLimitRef self{};
    int32_t index{};
    int32_t slider_maximum{};
    int32_t slider_value{};
    /// Index into thumb_limit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ThumbLimitCase thumb_limit_cases[] = {
    {{thumb_limit_slider, 0}, -1, 10, 7, 0, 1},
    {{thumb_limit_slider, 0}, 5, 10, 7, 1, 1},
    {{thumb_limit_slider, 0}, 10, 10, 7, 2, 1},
    {{thumb_limit_slider, 0}, 11, 10, 7, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ThumbLimitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ThumbLimitChange thumb_limit_changes[] = {
    {thumb_limit_slider, 125, 0x00},
    {thumb_limit_slider, 125, 0x05},
    {thumb_limit_slider, 125, 0x0a},
    {thumb_limit_slider, 125, 0x0a},
};

// End of reference cases jsjyzxjjyr.
// Reference cases, generated: set yqwrpwwwzt, 4 cases. Do not edit by hand.
enum ListLoadBuffer : int8_t { list_load_list, list_load_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListLoadCase {
    ListLoadRef self{};
    ListLoadRef input{};
    int32_t stream_word{};
    ListLoadRef result{};
    /// Index into list_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ListLoadCase list_load_cases[] = {
    {{list_load_list, 0}, {list_load_stream, 0}, 1, {list_load_list, 0}, 0, 31, 0, 8},
    {{list_load_list, 0}, {list_load_stream, 0}, 2, {list_load_list, 0}, 31, 31, 8, 8},
    {{list_load_list, 0}, {list_load_stream, 0}, -3, {list_load_list, 0}, 62, 31, 16, 8},
    {{list_load_list, 0}, {list_load_stream, 0}, 12, {list_load_list, 0}, 93, 31, 24, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListLoadChange list_load_changes[] = {
    {list_load_list, 121, 0xff}, {list_load_list, 122, 0xff}, {list_load_list, 123, 0x00},
    {list_load_list, 124, 0x00}, {list_load_list, 125, 0x01}, {list_load_list, 126, 0x00},
    {list_load_list, 127, 0x00}, {list_load_list, 128, 0x00}, {list_load_list, 129, 0x01},
    {list_load_list, 130, 0x00}, {list_load_list, 131, 0x00}, {list_load_list, 132, 0x00},
    {list_load_list, 133, 0x01}, {list_load_list, 134, 0x00}, {list_load_list, 135, 0x00},
    {list_load_list, 136, 0x00}, {list_load_list, 137, 0x01}, {list_load_list, 138, 0x00},
    {list_load_list, 139, 0x00}, {list_load_list, 140, 0x00}, {list_load_list, 141, 0x2f},
    {list_load_list, 142, 0x00}, {list_load_list, 143, 0x00}, {list_load_list, 144, 0x00},
    {list_load_list, 145, 0x51}, {list_load_list, 146, 0x00}, {list_load_list, 147, 0x00},
    {list_load_list, 148, 0x00}, {list_load_list, 149, 0x00}, {list_load_list, 150, 0x00},
    {list_load_list, 151, 0x00}, {list_load_list, 121, 0xff}, {list_load_list, 122, 0xff},
    {list_load_list, 123, 0x00}, {list_load_list, 124, 0x00}, {list_load_list, 125, 0x02},
    {list_load_list, 126, 0x00}, {list_load_list, 127, 0x00}, {list_load_list, 128, 0x00},
    {list_load_list, 129, 0x02}, {list_load_list, 130, 0x00}, {list_load_list, 131, 0x00},
    {list_load_list, 132, 0x00}, {list_load_list, 133, 0x02}, {list_load_list, 134, 0x00},
    {list_load_list, 135, 0x00}, {list_load_list, 136, 0x00}, {list_load_list, 137, 0x02},
    {list_load_list, 138, 0x00}, {list_load_list, 139, 0x00}, {list_load_list, 140, 0x00},
    {list_load_list, 141, 0x17}, {list_load_list, 142, 0x00}, {list_load_list, 143, 0x00},
    {list_load_list, 144, 0x00}, {list_load_list, 145, 0x51}, {list_load_list, 146, 0x00},
    {list_load_list, 147, 0x00}, {list_load_list, 148, 0x00}, {list_load_list, 149, 0x00},
    {list_load_list, 150, 0x00}, {list_load_list, 151, 0x00}, {list_load_list, 121, 0xff},
    {list_load_list, 122, 0xff}, {list_load_list, 123, 0x00}, {list_load_list, 124, 0x00},
    {list_load_list, 125, 0xfd}, {list_load_list, 126, 0xff}, {list_load_list, 127, 0xff},
    {list_load_list, 128, 0xff}, {list_load_list, 129, 0xfd}, {list_load_list, 130, 0xff},
    {list_load_list, 131, 0xff}, {list_load_list, 132, 0xff}, {list_load_list, 133, 0xfd},
    {list_load_list, 134, 0xff}, {list_load_list, 135, 0xff}, {list_load_list, 136, 0xff},
    {list_load_list, 137, 0xfd}, {list_load_list, 138, 0xff}, {list_load_list, 139, 0xff},
    {list_load_list, 140, 0xff}, {list_load_list, 141, 0x2f}, {list_load_list, 142, 0x00},
    {list_load_list, 143, 0x00}, {list_load_list, 144, 0x00}, {list_load_list, 145, 0x51},
    {list_load_list, 146, 0x00}, {list_load_list, 147, 0x00}, {list_load_list, 148, 0x00},
    {list_load_list, 149, 0x00}, {list_load_list, 150, 0x00}, {list_load_list, 151, 0x00},
    {list_load_list, 121, 0xff}, {list_load_list, 122, 0xff}, {list_load_list, 123, 0x00},
    {list_load_list, 124, 0x00}, {list_load_list, 125, 0x0c}, {list_load_list, 126, 0x00},
    {list_load_list, 127, 0x00}, {list_load_list, 128, 0x00}, {list_load_list, 129, 0x0c},
    {list_load_list, 130, 0x00}, {list_load_list, 131, 0x00}, {list_load_list, 132, 0x00},
    {list_load_list, 133, 0x0c}, {list_load_list, 134, 0x00}, {list_load_list, 135, 0x00},
    {list_load_list, 136, 0x00}, {list_load_list, 137, 0x0c}, {list_load_list, 138, 0x00},
    {list_load_list, 139, 0x00}, {list_load_list, 140, 0x00}, {list_load_list, 141, 0x17},
    {list_load_list, 142, 0x00}, {list_load_list, 143, 0x00}, {list_load_list, 144, 0x00},
    {list_load_list, 145, 0x51}, {list_load_list, 146, 0x00}, {list_load_list, 147, 0x00},
    {list_load_list, 148, 0x00}, {list_load_list, 149, 0x00}, {list_load_list, 150, 0x00},
    {list_load_list, 151, 0x00},
};

enum ListLoadCalled : uint8_t {
    list_load_calls_read,
    list_load_calls_load,
    list_load_calls_highlight,
    list_load_calls_focused,
    list_load_calls_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListLoadCall {
    ListLoadCalled called{};
    uint8_t argument_count{};
    ListLoadRef arguments[5]{};
    ListLoadRef result{};
};

inline constexpr ListLoadCall list_load_calls[] = {
    {list_load_calls_read, 2, {{list_load_stream, 0}, {-2, 0}}, {list_load_stream, 0}},
    {list_load_calls_highlight,
     5,
     {{list_load_list, 0}, {-1, 158}, {-1, 110}, {-1, 45}, {-1, 75}},
     {-1, 0}},
    {list_load_calls_focused,
     5,
     {{list_load_list, 0}, {-1, 111}, {-1, 0}, {-1, 206}, {-1, 100}},
     {-1, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 125}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 129}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 133}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 137}},
     {list_load_stream, 0}},
    {list_load_calls_gadget, 2, {{list_load_list, 0}, {list_load_stream, 0}}, {list_load_list, 0}},
    {list_load_calls_read, 2, {{list_load_stream, 0}, {-2, 0}}, {list_load_stream, 0}},
    {list_load_calls_load, 1, {{list_load_stream, 0}}, {-1, 23}},
    {list_load_calls_focused,
     5,
     {{list_load_list, 0}, {-1, 111}, {-1, 0}, {-1, 206}, {-1, 100}},
     {-1, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 125}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 129}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 133}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 137}},
     {list_load_stream, 0}},
    {list_load_calls_gadget, 2, {{list_load_list, 0}, {list_load_stream, 0}}, {list_load_list, 0}},
    {list_load_calls_read, 2, {{list_load_stream, 0}, {-2, 0}}, {list_load_stream, 0}},
    {list_load_calls_highlight,
     5,
     {{list_load_list, 0}, {-1, 158}, {-1, 110}, {-1, 45}, {-1, 75}},
     {-1, 0}},
    {list_load_calls_focused,
     5,
     {{list_load_list, 0}, {-1, 111}, {-1, 0}, {-1, 206}, {-1, 100}},
     {-1, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 125}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 129}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 133}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 137}},
     {list_load_stream, 0}},
    {list_load_calls_gadget, 2, {{list_load_list, 0}, {list_load_stream, 0}}, {list_load_list, 0}},
    {list_load_calls_read, 2, {{list_load_stream, 0}, {-2, 0}}, {list_load_stream, 0}},
    {list_load_calls_load, 1, {{list_load_stream, 0}}, {-1, 23}},
    {list_load_calls_focused,
     5,
     {{list_load_list, 0}, {-1, 111}, {-1, 0}, {-1, 206}, {-1, 100}},
     {-1, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 125}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 129}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 133}},
     {list_load_stream, 0}},
    {list_load_calls_read,
     2,
     {{list_load_stream, 0}, {list_load_list, 137}},
     {list_load_stream, 0}},
    {list_load_calls_gadget, 2, {{list_load_list, 0}, {list_load_stream, 0}}, {list_load_list, 0}},
};
// End of reference cases yqwrpwwwzt.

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

struct ListTrace {
    KingdomsListBox& list;
    std::istream& input;
    std::span<const ListLoadCall> calls;
    uint32_t next{};
    std::streampos after_version{};
    int32_t selected{};
    bool gadget_loaded{};

    void brush(ListLoadCalled kind, KingdomsListBox& box, ListColour colour) {
        OA_CHECK(&box == &list);
        OA_CHECK(input.tellg() == after_version);
        OA_CHECK(box.row_brush == -1);
        if (next >= calls.size()) {
            OA_CHECK(false);
            return;
        }
        const auto& call = calls[next++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == 5);
        OA_CHECK(call.arguments[0].buffer == list_load_list);
        OA_CHECK(call.arguments[1].offset == colour.red);
        OA_CHECK(call.arguments[2].offset == colour.green);
        OA_CHECK(call.arguments[3].offset == colour.blue);
        OA_CHECK(call.arguments[4].offset == colour.alpha);
    }
};

SliderListHooks list_hooks(ListTrace& trace) {
    SliderListHooks hooks{&trace};
    hooks.set_highlight = [](void* context, KingdomsListBox& list, ListColour colour) {
        auto& state = *static_cast<ListTrace*>(context);
        OA_CHECK(list.selected_brush == -1);
        state.brush(list_load_calls_highlight, list, colour);
        state.selected = 47;
        list.selected_brush = state.selected;
    };
    hooks.load_color_stream = [](void* context, std::istream& input) {
        auto& state = *static_cast<ListTrace*>(context);
        OA_CHECK(&input == &state.input && input.tellg() == state.after_version);
        const auto& call = state.calls[state.next++];
        OA_CHECK(call.called == list_load_calls_load);
        OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == list_load_stream);
        state.selected = static_cast<int32_t>(call.result.offset);
        return state.selected;
    };
    hooks.set_focused_highlight = [](void* context, KingdomsListBox& list, ListColour colour) {
        auto& state = *static_cast<ListTrace*>(context);
        state.brush(list_load_calls_focused, list, colour);
        OA_CHECK(list.selected_brush == state.selected);
        list.row_brush = 81;
    };
    hooks.load_gadget =
        [](void* context, KingdomsGadget& window, std::istream& input) -> KingdomsGadget& {
        auto& state = *static_cast<ListTrace*>(context);
        OA_CHECK(&window == &state.list.window && &input == &state.input);
        OA_CHECK(input.good() && input.peek() == '!');
        OA_CHECK(state.next == 3);
        OA_CHECK(!state.gadget_loaded);
        state.gadget_loaded = true;
        OA_CHECK(state.list.item_limit == 65535);
        OA_CHECK(state.list.rows_at_bottom == 0);
        OA_CHECK(state.list.hide_selection == 0);
        OA_CHECK(state.list.hide_slider_only == 0);
        const auto& call = state.calls.back();
        OA_CHECK(call.called == list_load_calls_gadget && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == list_load_list);
        OA_CHECK(call.arguments[1].buffer == list_load_stream);
        return window;
    };
    return hooks;
}

void check_list(const ListLoadCase& test, bool distinguish_rows) {
    const auto calls = std::span(list_load_calls).subspan(test.first_call, test.call_count);
    OA_CHECK(calls.size() == 8);
    OA_CHECK(calls.front().called == list_load_calls_read);
    OA_CHECK(calls.front().arguments[0].buffer == test.input.buffer);
    OA_CHECK(calls.front().arguments[1].buffer == -2);
    KingdomsListBox list{};
    std::memset(&list, 0xa5, sizeof list);
    auto expected = changed(list, test, list_load_changes);
    std::string words = std::to_string(test.stream_word);
    const auto after_version = static_cast<std::streamoff>(words.size());
    // Give each read a distinct value on a second pass to catch exchanged destinations.
    constexpr std::array<int32_t, 4> rows{39, 8, 12, 15};
    constexpr std::array<size_t, 4> destinations{
        offsetof(KingdomsListBox, item_count),
        offsetof(KingdomsListBox, first_visible),
        offsetof(KingdomsListBox, selection),
        offsetof(KingdomsListBox, last_visible)
    };
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& call = calls[i + 3];
        OA_CHECK(call.called == list_load_calls_read && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == test.input.buffer);
        OA_CHECK(call.arguments[1].buffer == test.self.buffer);
        OA_CHECK(call.arguments[1].offset == static_cast<int64_t>(destinations[i]));
        words += ' ';
        words += std::to_string(distinguish_rows ? rows[i] : test.stream_word);
    }
    if (distinguish_rows) {
        expected.item_count = rows[0];
        expected.first_visible = rows[1];
        expected.selection = rows[2];
        expected.last_visible = rows[3];
    }
    std::istringstream input(words + "!");
    ListTrace trace{list, input, calls, 1, after_version};
    OA_CHECK(test.result.buffer == test.self.buffer && test.result.offset == 0);
    OA_CHECK(&gui_list_box_stream_read(list, input, list_hooks(trace)) == &list);
    OA_CHECK(trace.next == 3 && trace.gadget_loaded);
    OA_CHECK(std::memcmp(&list, &expected, sizeof list) == 0);
}

} // namespace

void check_slider_list() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_slider_list().empty());
    check_panel();
    check_thumb_limits();
    check_range();
    for (const auto& test : list_load_cases) {
        check_list(test, false);
        check_list(test, true);
    }
}
