// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box picture names, pointer presses, and loading and saving.
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <istream>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
namespace gui = oa::kingdoms::ui::gui;

struct Arg {
    bool numeric = false;
    void* pointer = nullptr;
    int64_t number = 0;
};

struct Seen {
    int called = -1;
    int argc = 0;
    Arg args[4]{};
};

void expect_num(const Arg& seen, int64_t want) {
    OA_CHECK(seen.numeric);
    OA_CHECK(static_cast<uint32_t>(seen.number) == static_cast<uint32_t>(want));
}

void expect_ptr(const Arg& seen, const void* want) {
    OA_CHECK(!seen.numeric);
    OA_CHECK(seen.pointer == want);
}

// Reference cases, generated: set svghrvqrzh, 3 cases. Do not edit by hand.
enum CheckBoxSetFourFramesBuffer : int8_t {
    check_box_set_four_frames_widget,
    check_box_set_four_frames_down_name,
    check_box_set_four_frames_checked_name,
    check_box_set_four_frames_clear_name,
    check_box_set_four_frames_up_name,
    check_box_set_four_frames_blank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxSetFourFramesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxSetFourFramesCase {
    const char* name{};
    CheckBoxSetFourFramesRef box{};
    CheckBoxSetFourFramesRef down{};
    CheckBoxSetFourFramesRef checked{};
    CheckBoxSetFourFramesRef clear{};
    CheckBoxSetFourFramesRef up{};
    /// Index into check_box_set_four_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxSetFourFramesCase check_box_set_four_frames_cases[] = {
    {"four names",
     {check_box_set_four_frames_widget, 0},
     {check_box_set_four_frames_down_name, 0},
     {check_box_set_four_frames_checked_name, 0},
     {check_box_set_four_frames_clear_name, 0},
     {check_box_set_four_frames_up_name, 0},
     0,
     4},
    {"null names", {check_box_set_four_frames_widget, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 4},
    {"empty first and a later name",
     {check_box_set_four_frames_widget, 0},
     {check_box_set_four_frames_blank, 0},
     {-1, 0},
     {check_box_set_four_frames_clear_name, 0},
     {-1, 0},
     8,
     4},
};

enum CheckBoxSetFourFramesCalled : uint8_t { check_box_set_four_frames_calls_set_frame };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxSetFourFramesCall {
    CheckBoxSetFourFramesCalled called{};
    uint8_t argument_count{};
    CheckBoxSetFourFramesRef arguments[4]{};
    CheckBoxSetFourFramesRef result{};
};

inline constexpr CheckBoxSetFourFramesCall check_box_set_four_frames_calls[] = {
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 1},
      {check_box_set_four_frames_down_name, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 2},
      {check_box_set_four_frames_checked_name, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 3},
      {check_box_set_four_frames_clear_name, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 4},
      {check_box_set_four_frames_up_name, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 1}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 2}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 3}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 4}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 1},
      {check_box_set_four_frames_blank, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 2}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0},
      {-1, 3},
      {check_box_set_four_frames_clear_name, 0},
      {-1, 9}},
     {-1, 0}},
    {check_box_set_four_frames_calls_set_frame,
     4,
     {{check_box_set_four_frames_widget, 0}, {-1, 4}, {-1, 0}, {-1, 9}},
     {-1, 0}},
};

// End of reference cases svghrvqrzh.

// Reference cases, generated: set sjhqmpzjzj, 2 cases. Do not edit by hand.
enum CheckBoxRightDoubleBuffer : int8_t {
    check_box_right_double_widget,
    check_box_right_double_table,
    check_box_right_double_event
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxRightDoubleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxRightDoubleCase {
    const char* name{};
    CheckBoxRightDoubleRef box{};
    CheckBoxRightDoubleRef message{};
    CheckBoxRightDoubleRef widget_calls{};
    uint32_t table_forward{};
    /// Index into check_box_right_double_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxRightDoubleCase check_box_right_double_cases[] = {
    {"forwards the event",
     {check_box_right_double_widget, 0},
     {check_box_right_double_event, 0},
     {check_box_right_double_table, 0},
     16306448u,
     0,
     1},
    {"forwards a null event",
     {check_box_right_double_widget, 0},
     {-1, 0},
     {check_box_right_double_table, 0},
     16306448u,
     1,
     1},
};

enum CheckBoxRightDoubleCalled : uint8_t { check_box_right_double_calls_forward };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxRightDoubleCall {
    CheckBoxRightDoubleCalled called{};
    uint8_t argument_count{};
    CheckBoxRightDoubleRef arguments[2]{};
    CheckBoxRightDoubleRef result{};
};

inline constexpr CheckBoxRightDoubleCall check_box_right_double_calls[] = {
    {check_box_right_double_calls_forward,
     2,
     {{check_box_right_double_widget, 0}, {check_box_right_double_event, 0}},
     {-1, 7}},
    {check_box_right_double_calls_forward,
     2,
     {{check_box_right_double_widget, 0}, {-1, 0}},
     {-1, 7}},
};

// End of reference cases sjhqmpzjzj.

// Reference cases, generated: set msrqthynpn, 1 case. Do not edit by hand.
enum CheckBoxLeftDoubleBuffer : int8_t {
    check_box_left_double_widget,
    check_box_left_double_table,
    check_box_left_double_event
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxLeftDoubleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxLeftDoubleCase {
    const char* name{};
    CheckBoxLeftDoubleRef box{};
    CheckBoxLeftDoubleRef message{};
    CheckBoxLeftDoubleRef widget_calls{};
    uint32_t table_press{};
    /// Index into check_box_left_double_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxLeftDoubleCase check_box_left_double_cases[] = {
    {"forwards the event",
     {check_box_left_double_widget, 0},
     {check_box_left_double_event, 0},
     {check_box_left_double_table, 0},
     10896400u,
     0,
     1},
};

enum CheckBoxLeftDoubleCalled : uint8_t { check_box_left_double_calls_press };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxLeftDoubleCall {
    CheckBoxLeftDoubleCalled called{};
    uint8_t argument_count{};
    CheckBoxLeftDoubleRef arguments[2]{};
    CheckBoxLeftDoubleRef result{};
};

inline constexpr CheckBoxLeftDoubleCall check_box_left_double_calls[] = {
    {check_box_left_double_calls_press,
     2,
     {{check_box_left_double_widget, 0}, {check_box_left_double_event, 0}},
     {-1, 7}},
};
// End of reference cases msrqthynpn.

// Reference cases, generated: set jkjxkypygq, 1 case. Do not edit by hand.
enum CheckBoxRightDownBuffer : int8_t {
    check_box_right_down_widget,
    check_box_right_down_table,
    check_box_right_down_event
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckBoxRightDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckBoxRightDownCase {
    const char* name{};
    CheckBoxRightDownRef box{};
    CheckBoxRightDownRef message{};
    CheckBoxRightDownRef widget_calls{};
    uint32_t table_press{};
    /// Index into check_box_right_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckBoxRightDownCase check_box_right_down_cases[] = {
    {"forwards the event",
     {check_box_right_down_widget, 0},
     {check_box_right_down_event, 0},
     {check_box_right_down_table, 0},
     10896400u,
     0,
     1},
};

enum CheckBoxRightDownCalled : uint8_t { check_box_right_down_calls_press };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckBoxRightDownCall {
    CheckBoxRightDownCalled called{};
    uint8_t argument_count{};
    CheckBoxRightDownRef arguments[2]{};
    CheckBoxRightDownRef result{};
};

inline constexpr CheckBoxRightDownCall check_box_right_down_calls[] = {
    {check_box_right_down_calls_press,
     2,
     {{check_box_right_down_widget, 0}, {check_box_right_down_event, 0}},
     {-1, 7}},
};
// End of reference cases jkjxkypygq.

// Reference cases, generated: set gpxjqnrqgz, 1 case. Do not edit by hand.
enum CheckBoxRightUpBuffer : int8_t {
    check_box_right_up_widget,
    check_box_right_up_table,
    check_box_right_up_event
};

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
    {"forwards the event",
     {check_box_right_up_widget, 0},
     {check_box_right_up_event, 0},
     {check_box_right_up_table, 0},
     10742032u,
     0,
     1},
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
    {check_box_right_up_calls_release,
     2,
     {{check_box_right_up_widget, 0}, {check_box_right_up_event, 0}},
     {-1, 7}},
};
// End of reference cases gpxjqnrqgz.

struct FrameRun {
    KingdomsCheckBox* box{};
    const char* down{};
    const char* checked{};
    const char* clear_name{};
    const char* up{};
    const char* blank{};
    Seen seen[8]{};
    uint32_t count{};
};

FrameRun* active_frame = nullptr;

const char* frame_text(int8_t buffer, const FrameRun& run) {
    if (buffer == check_box_set_four_frames_down_name) {
        return run.down;
    }
    if (buffer == check_box_set_four_frames_checked_name) {
        return run.checked;
    }
    if (buffer == check_box_set_four_frames_clear_name) {
        return run.clear_name;
    }
    if (buffer == check_box_set_four_frames_up_name) {
        return run.up;
    }
    if (buffer == check_box_set_four_frames_blank) {
        return run.blank;
    }
    return nullptr;
}

Seen& begin_frame(int called, int argc) {
    if (active_frame->count >= 8) {
        OA_CHECK(false);
        return active_frame->seen[7];
    }
    Seen& call = active_frame->seen[active_frame->count];
    active_frame->count += 1;
    call.called = called;
    call.argc = argc;
    return call;
}

void set_frame_fake(
    void* context, KingdomsCheckBox* box, int32_t index, const char* name, int32_t kind
) {
    OA_CHECK(context == active_frame);
    Seen& call = begin_frame(check_box_set_four_frames_calls_set_frame, 4);
    call.args[0].pointer = box;
    call.args[1].numeric = true;
    call.args[1].number = index;
    call.args[2].pointer = const_cast<void*>(static_cast<const void*>(name));
    call.args[3].numeric = true;
    call.args[3].number = kind;
}

void check_frames() {
    const char down[] = "down";
    const char checked[] = "checked";
    const char clear_name[] = "clear";
    const char up[] = "up";
    const char blank[] = "";
    for (const CheckBoxSetFourFramesCase& item : check_box_set_four_frames_cases) {
        KingdomsCheckBox box{};
        FrameRun run{};
        run.box = &box;
        run.down = down;
        run.checked = checked;
        run.clear_name = clear_name;
        run.up = up;
        run.blank = blank;
        active_frame = &run;
        gui::CheckBoxHooks hooks{};
        hooks.context = &run;
        hooks.set_frame = set_frame_fake;
        const char* names[] = {
            frame_text(item.down.buffer, run),
            frame_text(item.checked.buffer, run),
            frame_text(item.clear.buffer, run),
            frame_text(item.up.buffer, run),
        };
        gui::check_box_set_four_frames(box, names[0], names[1], names[2], names[3], hooks);
        active_frame = nullptr;
        if (run.count != item.call_count) {
            std::fprintf(stderr, "case %s\n", item.name);
        }
        OA_CHECK(run.count == item.call_count);
        const uint32_t count = run.count < item.call_count ? run.count : item.call_count;
        for (uint32_t index = 0; index < count; ++index) {
            const CheckBoxSetFourFramesCall& row =
                check_box_set_four_frames_calls[item.first_call + index];
            const Seen& seen = run.seen[index];
            OA_CHECK(seen.called == row.called);
            OA_CHECK(seen.argc == row.argument_count);
            OA_CHECK(row.arguments[0].buffer == check_box_set_four_frames_widget);
            expect_ptr(seen.args[0], &box);
            OA_CHECK(row.arguments[1].buffer < 0);
            expect_num(seen.args[1], row.arguments[1].offset);
            expect_ptr(seen.args[2], frame_text(row.arguments[2].buffer, run));
            OA_CHECK(row.arguments[3].buffer < 0);
            expect_num(seen.args[3], row.arguments[3].offset);
            OA_CHECK(row.result.buffer < 0);
        }
    }
}

struct RightRun {
    KingdomsCheckBox* box{};
    const gui::WindowMessage* event{};
    Seen seen[4]{};
    uint32_t count{};
};

RightRun* active_right = nullptr;

void forward_fake(void* context, KingdomsCheckBox* box, const gui::WindowMessage* message) {
    OA_CHECK(context == active_right);
    if (active_right->count >= 4) {
        OA_CHECK(false);
        return;
    }
    Seen& call = active_right->seen[active_right->count];
    active_right->count += 1;
    call.called = check_box_right_double_calls_forward;
    call.argc = 2;
    call.args[0].pointer = box;
    call.args[1].pointer = const_cast<gui::WindowMessage*>(message);
}

void check_right_double() {
    for (const CheckBoxRightDoubleCase& item : check_box_right_double_cases) {
        KingdomsCheckBox box{};
        gui::WindowMessage event{};
        RightRun run{};
        run.box = &box;
        run.event = item.message.buffer < 0 ? nullptr : &event;
        active_right = &run;
        gui::CheckBoxHooks hooks{};
        hooks.context = &run;
        hooks.forward_right_down = forward_fake;
        gui::check_box_right_double(box, run.event, hooks);
        active_right = nullptr;
        OA_CHECK(item.widget_calls.buffer == check_box_right_double_table);
        OA_CHECK(item.table_forward == check_box_right_double_cases[0].table_forward);
        OA_CHECK(run.count == item.call_count);
        if (item.call_count == 0 || run.count == 0) {
            continue;
        }
        const CheckBoxRightDoubleCall& row = check_box_right_double_calls[item.first_call];
        const Seen& seen = run.seen[0];
        OA_CHECK(seen.called == row.called);
        OA_CHECK(seen.argc == row.argument_count);
        OA_CHECK(row.arguments[0].buffer == check_box_right_double_widget);
        expect_ptr(seen.args[0], &box);
        if (row.arguments[1].buffer < 0) {
            expect_ptr(seen.args[1], nullptr);
        } else {
            OA_CHECK(row.arguments[1].buffer == check_box_right_double_event);
            expect_ptr(seen.args[1], &event);
        }
        OA_CHECK(row.result.buffer < 0);
        OA_CHECK(row.result.offset == 7);
    }
}

struct ForwardRun {
    int slot = -1;
    KingdomsCheckBox* box = nullptr;
    const gui::WindowMessage* message = nullptr;
    uint32_t count = 0;
    bool answer = false;
};

ForwardRun* active_forward = nullptr;

bool note_slot(int slot, KingdomsCheckBox* box, const gui::WindowMessage* message) {
    OA_CHECK(active_forward != nullptr);
    if (active_forward == nullptr || active_forward->count >= 4) {
        OA_CHECK(false);
        return false;
    }
    active_forward->count += 1;
    active_forward->slot = slot;
    active_forward->box = box;
    active_forward->message = message;
    return active_forward->answer;
}

bool press_fake(KingdomsCheckBox* box, const gui::WindowMessage* message) {
    return note_slot(0, box, message);
}

bool release_fake(KingdomsCheckBox* box, const gui::WindowMessage* message) {
    return note_slot(1, box, message);
}

gui::CheckBoxPressAccess press_access() {
    gui::CheckBoxPressAccess access{};
    access.press = press_fake;
    access.release = release_fake;
    return access;
}

template <typename Case, typename Call>
void expect_press(
    const Case& item,
    const Call& row,
    bool got,
    const ForwardRun& run,
    const KingdomsCheckBox& box,
    const gui::WindowMessage& event,
    int8_t widget,
    int8_t event_buffer,
    uint32_t slot_value,
    int want_slot
) {
    OA_CHECK(item.widget_calls.buffer >= 0);
    OA_CHECK(slot_value != 0);
    OA_CHECK(got == (row.result.offset != 0));
    OA_CHECK(run.count == item.call_count);
    OA_CHECK(run.slot == want_slot);
    OA_CHECK(static_cast<int>(row.called) == 0);
    OA_CHECK(row.argument_count == 2);
    OA_CHECK(row.arguments[0].buffer == widget);
    OA_CHECK(run.box == &box);
    OA_CHECK(row.arguments[1].buffer == event_buffer);
    OA_CHECK(run.message == &event);
    OA_CHECK(row.result.buffer < 0);
}

void check_left_double() {
    for (const CheckBoxLeftDoubleCase& item : check_box_left_double_cases) {
        KingdomsCheckBox box{};
        gui::WindowMessage event{};
        const CheckBoxLeftDoubleCall& row = check_box_left_double_calls[item.first_call];
        ForwardRun run{};
        run.answer = row.result.offset != 0;
        active_forward = &run;
        const bool got = gui::check_box_left_double(box, &event, press_access());
        active_forward = nullptr;
        expect_press(
            item,
            row,
            got,
            run,
            box,
            event,
            check_box_left_double_widget,
            check_box_left_double_event,
            item.table_press,
            0
        );
    }
}

void check_right_down() {
    for (const CheckBoxRightDownCase& item : check_box_right_down_cases) {
        KingdomsCheckBox box{};
        gui::WindowMessage event{};
        const CheckBoxRightDownCall& row = check_box_right_down_calls[item.first_call];
        ForwardRun run{};
        run.answer = row.result.offset != 0;
        active_forward = &run;
        const bool got = gui::check_box_right_down(box, &event, press_access());
        active_forward = nullptr;
        expect_press(
            item,
            row,
            got,
            run,
            box,
            event,
            check_box_right_down_widget,
            check_box_right_down_event,
            item.table_press,
            0
        );
    }
}

void check_right_up() {
    for (const CheckBoxRightUpCase& item : check_box_right_up_cases) {
        KingdomsCheckBox box{};
        gui::WindowMessage event{};
        const CheckBoxRightUpCall& row = check_box_right_up_calls[item.first_call];
        ForwardRun run{};
        run.answer = row.result.offset != 0;
        active_forward = &run;
        const bool got = gui::check_box_right_up(box, &event, press_access());
        active_forward = nullptr;
        expect_press(
            item,
            row,
            got,
            run,
            box,
            event,
            check_box_right_up_widget,
            check_box_right_up_event,
            item.table_release,
            1
        );
    }
}

struct StreamRun {
    KingdomsCheckBox* box = nullptr;
    std::istream* input = nullptr;
    std::ostream* output = nullptr;
    uint32_t gadget_loads = 0;
    uint32_t gadget_writes = 0;
};

StreamRun* active_stream = nullptr;

void load_gadget_fake(void* context, KingdomsCheckBox& box, std::istream& input) {
    OA_CHECK(context == active_stream);
    OA_CHECK(&box == active_stream->box);
    OA_CHECK(&input == active_stream->input);
    active_stream->gadget_loads += 1;
}

uint32_t write_gadget_fake(void* context, KingdomsCheckBox& box, std::ostream& output) {
    OA_CHECK(context == active_stream);
    OA_CHECK(&box == active_stream->box);
    OA_CHECK(&output == active_stream->output);
    active_stream->gadget_writes += 1;
    return 60u;
}

void check_load() {
    alignas(KingdomsCheckBox) unsigned char image[sizeof(KingdomsCheckBox)];
    std::memset(image, 0xa5, sizeof image);
    auto* box = reinterpret_cast<KingdomsCheckBox*>(image);
    std::stringstream input("6 6");
    StreamRun run{};
    run.box = box;
    run.input = &input;
    active_stream = &run;
    gui::CheckBoxHooks hooks{};
    hooks.context = &run;
    hooks.load_gadget = load_gadget_fake;
    KingdomsCheckBox* got = gui::check_box_load_from_stream(*box, input, hooks);
    active_stream = nullptr;
    OA_CHECK(got == box);
    OA_CHECK(box->caption_inset == 6);
    OA_CHECK(run.gadget_loads == 1);
    int32_t extra = 0;
    input >> extra;
    OA_CHECK(input.fail());
    bool changed[sizeof(KingdomsCheckBox)]{};
    const auto inset_at = static_cast<std::size_t>(offsetof(KingdomsCheckBox, caption_inset));
    for (std::size_t index = 0; index < sizeof(int32_t); ++index) {
        changed[inset_at + index] = true;
    }
    for (std::size_t offset = 0; offset < sizeof image; ++offset) {
        if (!changed[offset]) {
            OA_CHECK(image[offset] == 0xa5);
        }
    }
}

struct SyncBuf : std::stringbuf {
    int syncs = 0;
    int fail = 0;
    std::string at_sync{};

    int sync() override {
        syncs += 1;
        at_sync = str();
        return fail;
    }
};

void check_write() {
    KingdomsCheckBox box{};
    box.caption_inset = 6;
    std::stringstream output;
    StreamRun run{};
    run.box = &box;
    run.output = &output;
    active_stream = &run;
    gui::CheckBoxHooks hooks{};
    hooks.context = &run;
    hooks.write_gadget = write_gadget_fake;
    const uint32_t got = gui::check_box_write_to_stream(box, output, hooks);
    active_stream = nullptr;
    OA_CHECK(output.str() == "1 6 \n");
    OA_CHECK(got == 60u);
    OA_CHECK(run.gadget_writes == 1);
    OA_CHECK(!output.bad());

    SyncBuf counting;
    std::ostream counted(&counting);
    StreamRun counted_run{};
    counted_run.box = &box;
    counted_run.output = &counted;
    active_stream = &counted_run;
    hooks.context = &counted_run;
    const uint32_t counted_got = gui::check_box_write_to_stream(box, counted, hooks);
    active_stream = nullptr;
    OA_CHECK(counting.str() == "1 6 \n");
    OA_CHECK(counting.syncs == 1);
    OA_CHECK(counting.at_sync == "1 6 \n");
    OA_CHECK(counted_got == 60u);
    OA_CHECK(!counted.bad());

    SyncBuf failing;
    failing.fail = -1;
    std::ostream failed(&failing);
    StreamRun failed_run{};
    failed_run.box = &box;
    failed_run.output = &failed;
    active_stream = &failed_run;
    hooks.context = &failed_run;
    const uint32_t failed_got = gui::check_box_write_to_stream(box, failed, hooks);
    active_stream = nullptr;
    OA_CHECK(failing.syncs == 1);
    OA_CHECK(failing.at_sync == "1 6 \n");
    OA_CHECK(failed.bad());
    OA_CHECK(failed_got == 60u);
    OA_CHECK(failed_run.gadget_writes == 1);
}

#ifndef _WIN32
void expect_stop(void (*body)(), const char* message) {
    int descriptors[2]{};
    if (pipe(descriptors) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child == 0) {
        close(descriptors[0]);
        dup2(descriptors[1], STDERR_FILENO);
        close(descriptors[1]);
        body();
        _exit(0);
    }
    close(descriptors[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        char text[160]{};
        const ssize_t got = read(descriptors[0], text, sizeof text - 1);
        OA_CHECK(got > 0);
        OA_CHECK(std::strcmp(text, message) == 0);
    }
    close(descriptors[0]);
}

void stop_without_frame_store() {
    KingdomsCheckBox box{};
    gui::check_box_set_four_frames(box, "down", "checked", "clear", "up", {});
}

void stop_without_right_press() {
    KingdomsCheckBox box{};
    gui::WindowMessage message{};
    gui::check_box_right_double(box, &message, {});
}

void stop_without_press() {
    KingdomsCheckBox box{};
    gui::WindowMessage message{};
    const bool got = gui::check_box_left_double(box, &message, {});
    static_cast<void>(got);
}

void stop_without_release() {
    KingdomsCheckBox box{};
    gui::WindowMessage message{};
    const bool got = gui::check_box_right_up(box, &message, {});
    static_cast<void>(got);
}

void stop_without_load() {
    KingdomsCheckBox box{};
    std::stringstream input("6 6");
    KingdomsCheckBox* got = gui::check_box_load_from_stream(box, input, {});
    static_cast<void>(got);
}

void stop_without_write() {
    KingdomsCheckBox box{};
    std::stringstream output;
    const uint32_t written = gui::check_box_write_to_stream(box, output, {});
    static_cast<void>(written);
}
#endif

} // namespace

int main() {
    check_frames();
    check_right_double();
    check_left_double();
    check_right_down();
    check_right_up();
    check_load();
    check_write();
#ifndef _WIN32
    expect_stop(stop_without_frame_store, "not implemented: load state frame\n");
    expect_stop(stop_without_right_press, "not implemented: check box right press\n");
    expect_stop(stop_without_press, "not implemented: check box left press\n");
    expect_stop(stop_without_release, "not implemented: check box left release\n");
    expect_stop(stop_without_load, "not implemented: load gadget\n");
    expect_stop(stop_without_write, "not implemented: write gadget\n");
#endif
    return oa::test::check_exit_status();
}
