// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity labels, interface shutdown, a console static load, and the current frame.

#include "oa/kingdoms/ui/gui/gui_host.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

// clang-format off
// Reference cases, generated: set jgwzphhrgj, 5 cases. Do not edit by hand.
enum CurrentFrameBuffer : int8_t { current_frame_window, current_frame_cells };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CurrentFrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CurrentFrameCase {
    const char* name{};
    CurrentFrameRef object{};
    int32_t window_state_index{};
    CurrentFrameRef window_rows{};
    uint32_t cells_word[4]{};
    int32_t result{};
};
inline constexpr CurrentFrameCase current_frame_cases[] = {
    {"first", {current_frame_window, 0}, 0, {current_frame_cells, 0}, {17u, 34u, 51u, 68u}, 17},
    {"second", {current_frame_window, 0}, 1, {current_frame_cells, 0}, {17u, 34u, 51u, 68u}, 34},
    {"last", {current_frame_window, 0}, 3, {current_frame_cells, 0}, {17u, 34u, 51u, 68u}, 68},
    {"before the first", {current_frame_window, 0}, -1, {current_frame_cells, 4}, {170u, 17u, 34u, 51u}, 170},
    {"no frame", {current_frame_window, 0}, 0, {current_frame_cells, 0}, {4294967295u, 0u, 1u, 2u}, -1},
};
// End of reference cases jgwzphhrgj.
// Reference cases, generated: set xvvyknxvtq, 11 cases. Do not edit by hand.
enum LabelActivityBuffer : int8_t { label_activity_marker, label_activity_frames, label_activity_clip };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LabelActivityRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LabelActivityCase {
    const char* name{};
    LabelActivityRef object{};
    uint32_t level{};
    uint32_t divisor{};
    LabelActivityRef region{};
    LabelActivityRef marker_frames{};
    uint32_t marker_dividend{};
    uint16_t frames_count{};
    uint8_t result{};
    /// Index into label_activity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LabelActivityCase label_activity_cases[] = {
    {"mod index 4", {label_activity_marker, 0}, 0u, 7u, {label_activity_clip, 0}, {label_activity_frames, 0}, 100u, 5u, 1u, 0, 3},
    {"mod index 0", {label_activity_marker, 0}, 0u, 1u, {label_activity_clip, 0}, {label_activity_frames, 0}, 0u, 1u, 1u, 3, 3},
    {"mod wide dividend", {label_activity_marker, 0}, 0u, 2u, {label_activity_clip, 0}, {label_activity_frames, 0}, 4294967295u, 3u, 1u, 6, 3},
    {"mod single frame", {label_activity_marker, 0}, 0u, 10u, {label_activity_clip, 0}, {label_activity_frames, 0}, 99u, 1u, 1u, 9, 3},
    {"mod equal", {label_activity_marker, 0}, 0u, 50u, {label_activity_clip, 0}, {label_activity_frames, 0}, 50u, 4u, 1u, 12, 3},
    {"mod short", {label_activity_marker, 0}, 0u, 10u, {label_activity_clip, 0}, {label_activity_frames, 0}, 9u, 8u, 1u, 15, 3},
    {"mod remainder 6", {label_activity_marker, 0}, 0u, 1u, {label_activity_clip, 0}, {label_activity_frames, 0}, 1000u, 7u, 1u, 18, 3},
    {"high", {label_activity_marker, 0}, 1u, 4u, {label_activity_clip, 0}, {label_activity_frames, 0}, 13u, 5u, 1u, 21, 3},
    {"maximum", {label_activity_marker, 0}, 2u, 3u, {label_activity_clip, 0}, {label_activity_frames, 0}, 20u, 6u, 1u, 24, 3},
    {"level 3", {label_activity_marker, 0}, 3u, 1u, {label_activity_clip, 0}, {label_activity_frames, 0}, 1u, 1u, 0u, 27, 0},
    {"level below", {label_activity_marker, 0}, 4294967295u, 1u, {label_activity_clip, 0}, {label_activity_frames, 0}, 1u, 1u, 0u, 27, 0},
};
enum LabelActivityCalled : uint8_t { label_activity_calls_set_picture_name, label_activity_calls_select_frame, label_activity_calls_compose_surface };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LabelActivityCall {
    LabelActivityCalled called{};
    uint8_t argument_count{};
    LabelActivityRef arguments[3]{};
    LabelActivityRef result{};
};
inline constexpr LabelActivityCall label_activity_calls[] = {
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 4}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 0}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 1}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 0}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 1}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 0}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 6}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 3}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
    {label_activity_calls_set_picture_name, 2, {{label_activity_marker, 5540}, {-3, 0}}, {-1, 0}},
    {label_activity_calls_select_frame, 2, {{label_activity_marker, 5540}, {-1, 0}}, {-1, 0}},
    {label_activity_calls_compose_surface, 3, {{label_activity_marker, 5635}, {label_activity_marker, 5540}, {label_activity_clip, 0}}, {-1, 0}},
};
// End of reference cases xvvyknxvtq.
// Reference cases, generated: set wvyhqmzkkt, 2 cases. Do not edit by hand.
enum DestroyInterfaceBuffer : int8_t { destroy_interface_host, destroy_interface_methods, destroy_interface_font, destroy_interface_cursor, destroy_interface_text, destroy_interface_image, destroy_interface_input, destroy_interface_brush, destroy_interface_sound, destroy_interface_graphics, destroy_interface_surface, destroy_interface_children };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyInterfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DestroyInterfaceCase {
    const char* name{};
    DestroyInterfaceRef interface{};
    uint32_t host_cursor_handle{};
    uint32_t host_font_handle{};
    DestroyInterfaceRef host_children{};
    DestroyInterfaceRef host_surface{};
    DestroyInterfaceRef host_image{};
    DestroyInterfaceRef host_font{};
    DestroyInterfaceRef host_text{};
    DestroyInterfaceRef host_input{};
    DestroyInterfaceRef host_cursor{};
    DestroyInterfaceRef host_sound{};
    DestroyInterfaceRef host_brush{};
    DestroyInterfaceRef host_graphics{};
    DestroyInterfaceRef font_methods{};
    DestroyInterfaceRef cursor_methods{};
    DestroyInterfaceRef text_methods{};
    DestroyInterfaceRef image_methods{};
    DestroyInterfaceRef input_methods{};
    DestroyInterfaceRef brush_methods{};
    DestroyInterfaceRef sound_methods{};
    DestroyInterfaceRef graphics_methods{};
    DestroyInterfaceRef surface_methods{};
    /// Index into destroy_interface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_interface_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DestroyInterfaceCase destroy_interface_cases[] = {
    {"every slot", {destroy_interface_host, 0}, 2002u, 1001u, {destroy_interface_children, 0}, {destroy_interface_surface, 0}, {destroy_interface_image, 0}, {destroy_interface_font, 0}, {destroy_interface_text, 0}, {destroy_interface_input, 0}, {destroy_interface_cursor, 0}, {destroy_interface_sound, 0}, {destroy_interface_brush, 0}, {destroy_interface_graphics, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, 0, 3, 0, 22},
    {"optional slots empty", {destroy_interface_host, 0}, 7u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {destroy_interface_font, 0}, {-1, 0}, {-1, 0}, {destroy_interface_cursor, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {destroy_interface_methods, 0}, {destroy_interface_methods, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 3, 22, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyInterfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DestroyInterfaceChange destroy_interface_changes[] = {
    {destroy_interface_host, 0, 0xf0},
    {destroy_interface_host, 1, 0x47},
    {destroy_interface_host, 2, 0x5f},
    {destroy_interface_host, 0, 0xf0},
    {destroy_interface_host, 1, 0x47},
    {destroy_interface_host, 2, 0x5f},
};
enum DestroyInterfaceCalled : uint8_t { destroy_interface_calls_release, destroy_interface_calls_delete_handler, destroy_interface_calls_destroy_children, destroy_interface_calls_free_children, destroy_interface_calls_clear_desktop, destroy_interface_calls_clear_text, destroy_interface_calls_clear_font, destroy_interface_calls_clear_cursor, destroy_interface_calls_clear_image, destroy_interface_calls_clear_input, destroy_interface_calls_clear_brush, destroy_interface_calls_clear_sound, destroy_interface_calls_clear_graphics };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyInterfaceCall {
    DestroyInterfaceCalled called{};
    uint8_t argument_count{};
    DestroyInterfaceRef arguments[2]{};
    DestroyInterfaceRef result{};
};
inline constexpr DestroyInterfaceCall destroy_interface_calls[] = {
    {destroy_interface_calls_release, 2, {{destroy_interface_font, 0}, {-1, 1001}}, {-1, 0}},
    {destroy_interface_calls_release, 2, {{destroy_interface_cursor, 0}, {-1, 2002}}, {-1, 0}},
    {destroy_interface_calls_destroy_children, 1, {{destroy_interface_children, 0}}, {-1, 0}},
    {destroy_interface_calls_free_children, 1, {{destroy_interface_children, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_desktop, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_text, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_text, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_font, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_font, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_cursor, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_cursor, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_image, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_image, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_input, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_input, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_brush, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_brush, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_sound, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_sound, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_graphics, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_graphics, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_surface, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_release, 2, {{destroy_interface_font, 0}, {-1, 9}}, {-1, 0}},
    {destroy_interface_calls_release, 2, {{destroy_interface_cursor, 0}, {-1, 7}}, {-1, 0}},
    {destroy_interface_calls_clear_desktop, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_text, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_font, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_font, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_delete_handler, 2, {{destroy_interface_cursor, 0}, {-1, 1}}, {-1, 0}},
    {destroy_interface_calls_clear_cursor, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_image, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_input, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_brush, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_sound, 1, {{-1, 0}}, {-1, 0}},
    {destroy_interface_calls_clear_graphics, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases wvyhqmzkkt.
// Reference cases, generated: set knxwhyqrjg, 1 case. Do not edit by hand.
enum LoadFromWindowBuffer : int8_t { load_from_window_window, load_from_window_methods, load_from_window_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadFromWindowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LoadFromWindowCase {
    const char* name{};
    LoadFromWindowRef object{};
    LoadFromWindowRef prototype{};
    LoadFromWindowRef window_methods{};
    /// Index into load_from_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LoadFromWindowCase load_from_window_cases[] = {
    {"one source", {load_from_window_window, 0}, {load_from_window_source, 0}, {load_from_window_methods, 0}, 0, 8},
};
enum LoadFromWindowCalled : uint8_t { load_from_window_calls_open_stream, load_from_window_calls_bind_stream, load_from_window_calls_prepare_buffer, load_from_window_calls_write_source, load_from_window_calls_read_leading, load_from_window_calls_load_window, load_from_window_calls_close_buffer, load_from_window_calls_close_stream };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadFromWindowCall {
    LoadFromWindowCalled called{};
    uint8_t argument_count{};
    LoadFromWindowRef arguments[5]{};
    LoadFromWindowRef result{};
};
inline constexpr LoadFromWindowCall load_from_window_calls[] = {
    {load_from_window_calls_open_stream, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_from_window_calls_bind_stream, 1, {{-2, 0}}, {-1, 0}},
    {load_from_window_calls_prepare_buffer, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {load_from_window_calls_write_source, 2, {{-2, 0}, {load_from_window_source, 0}}, {-1, 0}},
    {load_from_window_calls_read_leading, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {load_from_window_calls_load_window, 2, {{load_from_window_window, 0}, {-2, 0}}, {-1, 0}},
    {load_from_window_calls_close_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_from_window_calls_close_stream, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases knxwhyqrjg.
// clang-format on

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

template <typename Fn>
void expect_abort(const char* name, Fn&& call) {
#ifndef _WIN32
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
#else
    (void)name;
    (void)call;
#endif
}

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
    expect_abort("activity frame", [&] { (void)paint(0); });
    state.sequence.frame_count = 0;
    expect_abort("activity frame", [&] { (void)paint(4); });
    state.sequence.frame_count = 5;
    hooks.set_picture_name = [](void*, KingdomsGafFile& picture, const char*) {
        picture.sequence = 0;
    };
    expect_abort("activity frame", [&] { (void)paint(4); });
    hooks.set_picture_name = nullptr;
    expect_abort("set picture name", [&] { (void)paint(4); });
    hooks.set_picture_name = set_picture;
    hooks.frame_table = nullptr;
    expect_abort("frame table", [&] { (void)paint(4); });
    hooks.frame_table = lookup_sequence;
    // The picture can acquire its sequence during name selection.
    OA_CHECK(paint(4) == 1);
    OA_CHECK(state.index == 3);
}

oa_ref32 ref_for(DestroyInterfaceRef ref) {
    return ref.buffer < 0 ? 0 : static_cast<oa_ref32>(ref.buffer) + 1u;
}

struct ShutdownState {
    KingdomsUi ui{};
    const DestroyInterfaceCall* next{};
    uint32_t remaining{};
};

void check_step(void* context, DestroyInterfaceCalled called, oa_ref32 first, uint32_t second = 0) {
    auto& state = *static_cast<ShutdownState*>(context);
    OA_CHECK(state.ui.calls == 23);
    OA_CHECK(state.remaining > 0);
    if (!state.remaining) {
        return;
    }
    const auto& call = *state.next++;
    --state.remaining;
    OA_CHECK(call.called == called);
    const auto arg = call.arguments[0];
    if (arg.buffer < 0) {
        OA_CHECK(first == arg.offset);
    } else {
        OA_CHECK(first == ref_for(arg));
    }
    if (call.argument_count == 2) {
        OA_CHECK(second == call.arguments[1].offset);
    }
}

template <DestroyInterfaceCalled operation>
void shutdown_step(void* context, uint32_t value) {
    check_step(context, operation, value);
}

UiDestroyHooks shutdown_hooks(ShutdownState& state) {
    UiDestroyHooks hooks{};
    hooks.context = &state;
    hooks.interface_calls = 23;
    hooks.release = [](void* ctx, oa_ref32 handler, uint32_t handle) {
        check_step(ctx, destroy_interface_calls_release, handler, handle);
    };
    hooks.destroy_children = shutdown_step<destroy_interface_calls_destroy_children>;
    hooks.free_block = shutdown_step<destroy_interface_calls_free_children>;
    hooks.clear_desktop = shutdown_step<destroy_interface_calls_clear_desktop>;
    hooks.clear_text = shutdown_step<destroy_interface_calls_clear_text>;
    hooks.clear_font = shutdown_step<destroy_interface_calls_clear_font>;
    hooks.clear_cursor = shutdown_step<destroy_interface_calls_clear_cursor>;
    hooks.clear_image = shutdown_step<destroy_interface_calls_clear_image>;
    hooks.clear_input = shutdown_step<destroy_interface_calls_clear_input>;
    hooks.clear_brush = shutdown_step<destroy_interface_calls_clear_brush>;
    hooks.clear_sound = shutdown_step<destroy_interface_calls_clear_sound>;
    hooks.clear_graphics = shutdown_step<destroy_interface_calls_clear_graphics>;
    hooks.delete_handler = [](void* ctx, oa_ref32 handler, uint32_t flag) {
        check_step(ctx, destroy_interface_calls_delete_handler, handler, flag);
    };
    return hooks;
}

void check_shutdown() {
    for (const auto& item : destroy_interface_cases) {
        ShutdownState state{};
        state.next = destroy_interface_calls + item.first_call;
        state.remaining = item.call_count;
        auto& ui = state.ui;
        ui.marker = static_cast<int32_t>(item.host_cursor_handle);
        std::memcpy(ui.block_before_handlers, &item.host_font_handle, sizeof item.host_font_handle);
        ui.block = ref_for(item.host_children);
        ui.firesurf = ref_for(item.host_surface);
        ui.image_handler = ref_for(item.host_image);
        ui.font_handler = ref_for(item.host_font);
        ui.text_handler = ref_for(item.host_text);
        ui.input_handler = ref_for(item.host_input);
        ui.cursor_handler = ref_for(item.host_cursor);
        ui.sound_handler = ref_for(item.host_sound);
        ui.brush_handler = ref_for(item.host_brush);
        ui.graphics_handler = ref_for(item.host_graphics);

        // Only the call table changes. Bind its recorded word as the base table.
        KingdomsUi expected = ui;
        OA_CHECK(item.change_count == 3);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = destroy_interface_changes[item.first_change + i];
            OA_CHECK(change.buffer == destroy_interface_host);
            OA_CHECK(change.offset == i);
            expected.calls |= static_cast<uint32_t>(change.value) << (8 * i);
        }
        auto hooks = shutdown_hooks(state);
        hooks.base_calls = expected.calls;
        kingdoms_ui_destroy(ui, hooks);
        OA_CHECK(std::memcmp(&ui, &expected, sizeof ui) == 0);
        OA_CHECK(state.remaining == 0);
    }

    ShutdownState state{};
    auto hooks = shutdown_hooks(state);
    state.ui.cursor_handler = 1;
    expect_abort("font release", [&] { kingdoms_ui_destroy(state.ui, hooks); });
    state.ui.font_handler = 2;
    state.ui.cursor_handler = 0;
    hooks.release = nullptr;
    expect_abort("font release", [&] { kingdoms_ui_destroy(state.ui, hooks); });
    hooks.release = [](void*, oa_ref32, uint32_t) {};
    expect_abort("cursor release", [&] { kingdoms_ui_destroy(state.ui, hooks); });
}

void check_frame() {
    for (const auto& item : current_frame_cases) {
        auto cells = std::to_array(item.cells_word);
        KingdomsWindow window{};
        window.state_index = item.window_state_index;
        window.frame_begin = 7;
        ToolkitStore store{};
        store.context = cells.data() + item.window_rows.offset / 4;
        store.bytes = [](void* context, oa_ref32 begin) {
            OA_CHECK(begin == 7);
            return static_cast<uint8_t*>(context);
        };
        const auto before = window;
        OA_CHECK(gui_edit_state_word(window, store) == item.result);
        OA_CHECK(std::memcmp(&window, &before, sizeof window) == 0);
        OA_CHECK(std::memcmp(cells.data(), item.cells_word, sizeof item.cells_word) == 0);
    }
    expect_abort("frame rows", [] { (void)gui_edit_state_word({}, {}); });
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
    check_shutdown();
    check_frame();
    check_console_static();
    return oa::test::check_exit_status();
}
