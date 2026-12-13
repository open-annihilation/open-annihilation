// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box states and desktop frame order.

#include "oa/kingdoms/ui/gui/controls.hpp"

#include "oa/test/check.hpp"

#include <cstring>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace gui = oa::kingdoms::ui::gui;

// Reference cases, generated: set ttqqwkrrpx, 10 cases. Do not edit by hand.
enum CheckedUpBuffer : int8_t { checked_up_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckedUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckedUpCase {
    CheckedUpRef self{};
    int32_t box_state{};
    uint32_t result{};
};

inline constexpr CheckedUpCase checked_up_cases[] = {
    {{checked_up_box, 0}, -1, 0u},
    {{checked_up_box, 0}, 0, 0u},
    {{checked_up_box, 0}, 1, 0u},
    {{checked_up_box, 0}, 2, 0u},
    {{checked_up_box, 0}, 3, 0u},
    {{checked_up_box, 0}, 4, 1u},
    {{checked_up_box, 0}, 5, 0u},
    {{checked_up_box, 0}, 260, 0u},
    {{checked_up_box, 0}, 65540, 0u},
    {{checked_up_box, 0}, -2147483644, 0u},
};
// End of reference cases ttqqwkrrpx.

// Reference cases, generated: set rpmqvpktyh, 2 cases. Do not edit by hand.
enum DesktopFrameBuffer : int8_t { desktop_frame_desktop };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopFrameCase {
    DesktopFrameRef self{};
    /// Index into desktop_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopFrameCase desktop_frame_cases[] = {
    {{desktop_frame_desktop, 0}, 0, 3},
    {{desktop_frame_desktop, 4}, 3, 3},
};

enum DesktopFrameCalled : uint8_t {
    desktop_frame_calls_destroy_owned,
    desktop_frame_calls_pulse,
    desktop_frame_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopFrameCall {
    DesktopFrameCalled called{};
    uint8_t argument_count{};
    DesktopFrameRef arguments[1]{};
    DesktopFrameRef result{};
};

inline constexpr DesktopFrameCall desktop_frame_calls[] = {
    {desktop_frame_calls_destroy_owned, 1, {{desktop_frame_desktop, 0}}, {-1, 0}},
    {desktop_frame_calls_pulse, 1, {{desktop_frame_desktop, 0}}, {-1, 0}},
    {desktop_frame_calls_draw, 1, {{desktop_frame_desktop, 0}}, {-1, 0}},
    {desktop_frame_calls_destroy_owned, 1, {{desktop_frame_desktop, 4}}, {-1, 1}},
    {desktop_frame_calls_pulse, 1, {{desktop_frame_desktop, 4}}, {-1, 2}},
    {desktop_frame_calls_draw, 1, {{desktop_frame_desktop, 4}}, {-1, 0}},
};
// End of reference cases rpmqvpktyh.

void check_checked_up() {
    for (const auto& item : checked_up_cases) {
        oa::kingdoms::KingdomsCheckBox box{};
        box.window.state_index = item.box_state;
        const auto before = box;
        OA_CHECK(static_cast<uint32_t>(gui::gui_is_checked_up(box)) == item.result);
        OA_CHECK(std::memcmp(&box, &before, sizeof box) == 0);
    }
}

struct Frame {
    DesktopFrameRef object{};
    std::vector<DesktopFrameCalled> calls{};
};

void remove_closed(void* context) {
    auto& frame = *static_cast<Frame*>(context);
    frame.calls.push_back(desktop_frame_calls_destroy_owned);
}

void pulse(void* context) {
    auto& frame = *static_cast<Frame*>(context);
    frame.calls.push_back(desktop_frame_calls_pulse);
}

void draw(void* context) {
    auto& frame = *static_cast<Frame*>(context);
    frame.calls.push_back(desktop_frame_calls_draw);
}

void check_desktop_frame() {
    for (const auto& item : desktop_frame_cases) {
        Frame frame{item.self};
        gui::gui_update_desktop({&frame, remove_closed, pulse, draw});
        OA_CHECK(frame.calls.size() == item.call_count);
        for (size_t i = 0; i < frame.calls.size() && i < item.call_count; ++i) {
            const auto& call = desktop_frame_calls[item.first_call + i];
            OA_CHECK(frame.calls[i] == call.called);
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == frame.object.buffer);
            OA_CHECK(call.arguments[0].offset == frame.object.offset);
        }
    }
}

#ifndef _WIN32
void check_missing_operation(gui::DesktopFrameHooks hooks, std::string_view message) {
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
        gui::gui_update_desktop(hooks);
        _exit(0);
    }
    close(descriptors[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        char text[128]{};
        OA_CHECK(read(descriptors[0], text, sizeof text - 1) > 0);
        OA_CHECK(text == message);
    }
    close(descriptors[0]);
}
#endif

} // namespace

int main() {
    check_checked_up();
    check_desktop_frame();
#ifndef _WIN32
    Frame frame{};
    check_missing_operation(
        {&frame, nullptr, pulse, draw}, "not implemented: desktop_destroy_owned\n"
    );
    check_missing_operation(
        {&frame, remove_closed, nullptr, draw}, "not implemented: desktop_pulse\n"
    );
    check_missing_operation(
        {&frame, remove_closed, pulse, nullptr}, "not implemented: desktop_draw\n"
    );
#endif
    return oa::test::check_exit_status();
}
