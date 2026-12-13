// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message dialogs, search timing, saved settings and session browser actions.

#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#ifdef __linux__
#include <pthread.h>
#include <sys/prctl.h>
#endif
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using std::string_view;

using namespace oa::kingdoms::ui::frontend::messages;

namespace box_tests {

using oa::kingdoms::KingdomsDialog;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsStatic;
using oa::kingdoms::KingdomsWindow;
using oa::kingdoms::oa_ref32;

// Reference cases, generated: set pwynkkgsgh, 9 cases. Do not edit by hand.
enum UiWrapMessageBuffer : int8_t { ui_wrap_message_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiWrapMessageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiWrapMessageCase {
    UiWrapMessageRef line{};
    /// Index into ui_wrap_message_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr UiWrapMessageCase ui_wrap_message_cases[] = {
    {{ui_wrap_message_text, 0}, 0, 0},
    {{ui_wrap_message_text, 0}, 0, 0},
    {{ui_wrap_message_text, 0}, 0, 1},
    {{ui_wrap_message_text, 0}, 1, 1},
    {{ui_wrap_message_text, 0}, 2, 1},
    {{ui_wrap_message_text, 0}, 3, 2},
    {{ui_wrap_message_text, 0}, 5, 1},
    {{ui_wrap_message_text, 0}, 6, 1},
    {{ui_wrap_message_text, 0}, 7, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiWrapMessageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiWrapMessageChange ui_wrap_message_changes[] = {
    {ui_wrap_message_text, 49, 0x0a},
    {ui_wrap_message_text, 49, 0x0a},
    {ui_wrap_message_text, 48, 0x0a},
    {ui_wrap_message_text, 48, 0x0a},
    {ui_wrap_message_text, 98, 0x0a},
    {ui_wrap_message_text, 1, 0x0a},
    {ui_wrap_message_text, 49, 0x0a},
    {ui_wrap_message_text, 49, 0x0a},
};
// End of reference cases pwynkkgsgh.

// Reference cases, generated: set ztpjmkrwjh, 5 cases. Do not edit by hand.
enum UiExpandMessageBuffer : int8_t { ui_expand_message_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UiExpandMessageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UiExpandMessageCase {
    UiExpandMessageRef line{};
    /// Index into ui_expand_message_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr UiExpandMessageCase ui_expand_message_cases[] = {
    {{ui_expand_message_text, 0}, 0, 0},
    {{ui_expand_message_text, 0}, 0, 6},
    {{ui_expand_message_text, 0}, 6, 4},
    {{ui_expand_message_text, 0}, 10, 2},
    {{ui_expand_message_text, 0}, 12, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UiExpandMessageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UiExpandMessageChange ui_expand_message_changes[] = {
    {ui_expand_message_text, 3, 0x0d},
    {ui_expand_message_text, 4, 0x0a},
    {ui_expand_message_text, 6, 0x0d},
    {ui_expand_message_text, 7, 0x0a},
    {ui_expand_message_text, 8, 0x0d},
    {ui_expand_message_text, 9, 0x0a},
    {ui_expand_message_text, 6, 0x0d},
    {ui_expand_message_text, 7, 0x0a},
    {ui_expand_message_text, 8, 0x0d},
    {ui_expand_message_text, 9, 0x0a},
    {ui_expand_message_text, 0, 0x0d},
    {ui_expand_message_text, 1, 0x0a},
    {ui_expand_message_text, 1, 0x0d},
    {ui_expand_message_text, 2, 0x0a},
};
// End of reference cases ztpjmkrwjh.

// Reference cases, generated: set qskkqjshkv, 1 case. Do not edit by hand.
enum MissingScreenBuffer : int8_t { missing_screen_box, missing_screen_key };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissingScreenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissingScreenCase {
    MissingScreenRef self{};
    MissingScreenRef message{};
    uint8_t flags{};
    MissingScreenRef accepted{};
    MissingScreenRef cancelled{};
    /// Index into missing_screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into missing_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MissingScreenCase missing_screen_cases[] = {
    {{missing_screen_box, 0}, {missing_screen_key, 0}, 2u, {-1, 0}, {-1, 0}, 0, 1, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissingScreenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissingScreenChange missing_screen_changes[] = {
    {missing_screen_box, 23, 0x01},
};

enum MissingScreenCalled : uint8_t {
    missing_screen_calls_begin_file,
    missing_screen_calls_read_file,
    missing_screen_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissingScreenCall {
    MissingScreenCalled called{};
    uint8_t argument_count{};
    MissingScreenRef arguments[2]{};
    MissingScreenRef result{};
};

inline constexpr MissingScreenCall missing_screen_calls[] = {
    {missing_screen_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {missing_screen_calls_read_file, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {missing_screen_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases qskkqjshkv.

// Rebuild each expected buffer from the original input and its changed bytes.
// Comparing the entire buffer also checks text after embedded terminators.
template <class Cases, class Changes, class Edit, std::size_t N>
void check_edits(
    const std::string (&inputs)[N], const Cases& cases, const Changes& changes, Edit edit
) {
    static_assert(N == std::extent_v<Cases>);
    for (std::size_t i = 0; i < N; ++i) {
        const auto& item = cases[i];
        std::array<char, 140> text{};
        std::memcpy(text.data(), inputs[i].data(), inputs[i].size());
        auto expected = text;
        for (const auto& byte : std::span(changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(byte.buffer == item.line.buffer);
            expected[byte.offset] = static_cast<char>(byte.value);
        }
        edit(text.data());
        OA_CHECK(text == expected);
    }
}

void check_wrap() {
    const std::string inputs[]{
        "",
        std::string(50, 'X'),
        std::string(51, 'a'),
        " " + std::string(50, 'b'),
        std::string(46, 'Y') + " W cccc",
        std::string(48, 'q') + " z" + std::string(51, 'r'),
        "a " + std::string(49, 'b'),
        std::string(49, 'a') + "  " + std::string(20, 'r'),
        std::string(51, 'z') + '\0' + std::string(55, 'z')
    };
    check_edits(inputs, ui_wrap_message_cases, ui_wrap_message_changes, ui_wrap_message_lines);
}

void check_breaks() {
    const std::string inputs[]{
        "", "abc\\nD\\n\\n\\", "\\Nn\\r\\\\n\\n", std::string("\\n\0\\n", 5), "n\\nN\r\n"
    };
    check_edits(inputs, ui_expand_message_cases, ui_expand_message_changes, [&](char* line) {
        ui_expand_message_breaks(line);
    });
}

struct DialogRun {
    MessageDialog box{};
    KingdomsStatic help{};
    KingdomsStatic label{};
    std::unique_ptr<KingdomsStatic> replacement{};
    std::istringstream input{"1 42"};
    std::string calls{};
    const char* text{"First\\nSecond."};
    std::string caption{"First\r\nSecond."};
    uint8_t accepted{0x5a};
    uint8_t declined{0x6a};
    bool available{true};
    bool has_help{true};
};

DialogRun& run(void* context) {
    return *static_cast<DialogRun*>(context);
}

MessageBoxHooks box_hooks() {
    MessageBoxHooks hooks{};
    hooks.answer = [](void* ctx, oa_ref32 ref) -> uint8_t& {
        OA_CHECK(ref == 5 || ref == 6);
        return ref == 5 ? run(ctx).accepted : run(ctx).declined;
    };
    hooks.begin_file = [](void* ctx, MessageBoxFile& file) {
        DialogRun& state = run(ctx);
        OA_CHECK(state.accepted == (state.box.accepted ? 0 : 0x5a));
        OA_CHECK(state.declined == (state.box.declined ? 0 : 0x6a));
        state.calls += "begin ";
        file = {};
    };
    hooks.read_file = [](void* ctx, MessageBoxFile& file, const char* name) -> std::istream* {
        DialogRun& state = run(ctx);
        state.calls += name;
        if (!state.available)
            return nullptr;
        file = {11, 12};
        return &state.input;
    };
    hooks.close_file = [](void* ctx, MessageBoxFile& file) {
        DialogRun& state = run(ctx);
        OA_CHECK(file.bytes == (state.available ? 11u : 0u));
        OA_CHECK(file.stream == (state.available ? 12u : 0u));
        state.calls += " close";
    };
    hooks.load_dialog = [](void* ctx, KingdomsDialog& window, std::istream& input) {
        DialogRun& state = run(ctx);
        OA_CHECK(&window == &state.box.window && &input == &state.input);
        int32_t next{};
        input >> next;
        OA_CHECK(next == 42);
        state.calls += " load";
        window.help_text = 9;
    };
    hooks.find = [](
                     void* ctx, KingdomsDialog& window, const char* name, const char* kind
                 ) -> KingdomsStatic* {
        DialogRun& state = run(ctx);
        OA_CHECK(&window == &state.box.window);
        OA_CHECK(std::string_view(kind) == "Static");
        state.calls += " ";
        state.calls += name;
        if (std::string_view(name) == "HelpText")
            return state.has_help ? &state.help : nullptr;
        OA_CHECK(std::string_view(name) == "Message");
        return &state.label;
    };
    hooks.replace_help =
        [](void* ctx, std::unique_ptr<KingdomsStatic> line, KingdomsStatic& prior) {
            DialogRun& state = run(ctx);
            OA_CHECK(&prior == &state.help && line && sizeof(*line) == 121);
            state.replacement = std::move(line);
            state.calls += " replace";
        };
    hooks.set_help = [](void* ctx, KingdomsDialog& window, const char* caption) {
        OA_CHECK(&window == &run(ctx).box.window && caption == nullptr);
        window.help_text = -1;
        run(ctx).calls += " clear";
    };
    hooks.lookup = [](void* ctx, const char* key) {
        OA_CHECK(std::string_view(key) == "NOTICE");
        run(ctx).calls += " lookup";
        return run(ctx).text;
    };
    hooks.set_text = [](void* ctx, KingdomsStatic& label, const char* caption, int32_t flags) {
        OA_CHECK(&label == &run(ctx).label && flags == 16);
        OA_CHECK(std::string_view(caption) == run(ctx).caption);
        run(ctx).calls += " text";
    };
    hooks.set_name = [](void* ctx, KingdomsDialog& window, const char* name) {
        OA_CHECK(&window == &run(ctx).box.window && window.enabled == 0);
        run(ctx).calls += " ";
        run(ctx).calls += name;
    };
    hooks.set_parent = [](void* ctx, KingdomsDialog& window, KingdomsWindow* parent) {
        OA_CHECK(&window == &run(ctx).box.window && window.enabled == 0 && parent == nullptr);
        run(ctx).calls += " desktop";
    };
    hooks.center = [](void* ctx, KingdomsDialog& window, int32_t flag) {
        OA_CHECK(&window == &run(ctx).box.window && window.enabled == 1 && flag == 1);
        run(ctx).calls += " center";
    };
    hooks.center_inset = [](void* ctx, KingdomsDialog& window, int32_t flag) {
        OA_CHECK(&window == &run(ctx).box.window && window.enabled == 1 && flag == 1);
        run(ctx).calls += " inset";
    };
    return hooks;
}

void check_dialogs(MessageBoxHooks hooks) {
    struct Case {
        uint8_t buttons{};
        int32_t phase{};
        bool available{};
        bool has_help{};
        bool answers{};
        const char* calls{};
    };

    constexpr Case cases[] = {
        {1,
         0,
         true,
         true,
         true,
         "begin Ok.gui load HelpText replace clear Message lookup text BYMessageBox desktop center "
         "close"},
        {2,
         3,
         true,
         false,
         true,
         "begin OkCancel.gui load HelpText clear Message lookup text BYMessageBox desktop inset "
         "close"},
        {4,
         4,
         true,
         true,
         false,
         "begin YesNo.gui load HelpText replace clear Message lookup text BYMessageBox desktop "
         "center close"},
        {7,
         3,
         true,
         true,
         true,
         "begin YesNo.gui load HelpText replace clear Message lookup text BYMessageBox desktop "
         "inset close"},
        {3,
         2,
         true,
         true,
         true,
         "begin OkCancel.gui load HelpText replace clear Message lookup text BYMessageBox desktop "
         "center close"},
        {1, 3, false, false, true, "begin Ok.gui close"},
        {2, 2, false, false, false, "begin OkCancel.gui close"},
    };
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& item : missing_screen_cases) {
        DialogRun state{};
        state.available = false;
        hooks.context = &state;
        ui_open_message_box(state.box, *game, "NOTICE", item.flags, 0, 0, hooks);
        MessageDialog expected{};
        expected.window.close = missing_screen_changes[item.first_change].value;
        OA_CHECK(std::memcmp(&state.box, &expected, sizeof expected) == 0);
        std::string expected_calls;
        for (const auto& call :
             std::span(missing_screen_calls).subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case missing_screen_calls_begin_file:
                expected_calls += "begin ";
                break;
            case missing_screen_calls_read_file:
                expected_calls += "OkCancel.gui";
                break;
            case missing_screen_calls_close_file:
                expected_calls += " close";
                break;
            }
        }
        OA_CHECK(state.calls == expected_calls);
    }
    for (const auto& item : cases) {
        DialogRun state{};
        state.available = item.available;
        state.has_help = item.has_help;
        state.box.on_ok = 63;
        hooks.context = &state;
        game->match_phase = item.phase;
        ui_open_message_box(
            state.box,
            *game,
            "NOTICE",
            item.buttons,
            item.answers ? 5 : 0,
            item.answers ? 6 : 0,
            hooks
        );
        OA_CHECK(state.calls == item.calls);
        OA_CHECK(state.box.on_ok == 63);
        OA_CHECK(state.box.accepted == (item.answers ? 5u : 0u));
        OA_CHECK(state.box.declined == (item.answers ? 6u : 0u));
        OA_CHECK(state.accepted == (item.answers ? (item.available ? 0 : 1) : 0x5a));
        OA_CHECK(state.declined == (item.answers ? 0 : 0x6a));
        OA_CHECK(state.box.window.close == (item.available ? 0 : 1));
        OA_CHECK(state.box.window.enabled == (item.available ? 1 : 0));
        OA_CHECK(state.box.window.help_text == (item.available ? -1 : 0));
        OA_CHECK(static_cast<bool>(state.replacement) == item.has_help);
    }
}

// Reference cases, generated: set srrnwhyjrk, 2 cases. Do not edit by hand.
enum OpenScreenBuffer : int8_t {
    open_screen_box,
    open_screen_key,
    open_screen_answers,
    open_screen_file_bytes,
    open_screen_stream,
    open_screen_help,
    open_screen_label,
    open_screen_methods,
    open_screen_line,
    open_screen_text,
    open_screen_copy,
    open_screen_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenScreenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenScreenCase {
    const char* name{};
    OpenScreenRef self{};
    OpenScreenRef message{};
    uint8_t flags{};
    OpenScreenRef accepted{};
    OpenScreenRef cancelled{};
    OpenScreenRef label_methods{};
    uint32_t methods_set{};
    int32_t game_phase{};
    /// Index into open_screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenScreenCase open_screen_cases[] = {
    {"ok in play",
     {open_screen_box, 0},
     {open_screen_key, 0},
     1u,
     {open_screen_answers, 0},
     {open_screen_answers, 1},
     {open_screen_methods, 0},
     4198400u,
     3,
     0,
     22,
     0,
     17},
    {"yes no on the menus",
     {open_screen_box, 0},
     {open_screen_key, 0},
     6u,
     {-1, 0},
     {open_screen_answers, 1},
     {open_screen_methods, 0},
     4198400u,
     2,
     22,
     9,
     17,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenScreenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenScreenChange open_screen_changes[] = {
    {open_screen_box, 20, 0x01},    {open_screen_box, 124, 0x12},   {open_screen_box, 126, 0x38},
    {open_screen_box, 127, 0x01},   {open_screen_box, 128, 0x12},   {open_screen_box, 130, 0x38},
    {open_screen_answers, 0, 0x00}, {open_screen_answers, 1, 0x00}, {open_screen_copy, 0, 0x46},
    {open_screen_copy, 1, 0x69},    {open_screen_copy, 2, 0x72},    {open_screen_copy, 3, 0x73},
    {open_screen_copy, 4, 0x74},    {open_screen_copy, 5, 0x0d},    {open_screen_copy, 6, 0x0a},
    {open_screen_copy, 7, 0x53},    {open_screen_copy, 8, 0x65},    {open_screen_copy, 9, 0x63},
    {open_screen_copy, 10, 0x6f},   {open_screen_copy, 11, 0x6e},   {open_screen_copy, 12, 0x64},
    {open_screen_copy, 13, 0x2e},   {open_screen_box, 20, 0x01},    {open_screen_box, 127, 0x01},
    {open_screen_box, 128, 0x12},   {open_screen_box, 130, 0x38},   {open_screen_answers, 1, 0x00},
    {open_screen_copy, 0, 0x41},    {open_screen_copy, 1, 0x0d},    {open_screen_copy, 2, 0x0a},
    {open_screen_copy, 3, 0x42},
};

enum OpenScreenCalled : uint8_t {
    open_screen_calls_begin_file,
    open_screen_calls_read_file,
    open_screen_calls_read_number,
    open_screen_calls_load_dialog,
    open_screen_calls_find,
    open_screen_calls_allocate,
    open_screen_calls_replace_help,
    open_screen_calls_set_help,
    open_screen_calls_lookup,
    open_screen_calls_allocate_named,
    open_screen_calls_set_text,
    open_screen_calls_release_named,
    open_screen_calls_set_name,
    open_screen_calls_set_parent,
    open_screen_calls_center_inset,
    open_screen_calls_center,
    open_screen_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenScreenCall {
    OpenScreenCalled called{};
    uint8_t argument_count{};
    OpenScreenRef arguments[3]{};
    OpenScreenRef result{};
};

inline constexpr OpenScreenCall open_screen_calls[] = {
    {open_screen_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {open_screen_calls_read_file, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {open_screen_calls_read_number, 2, {{open_screen_stream, 0}, {-2, 0}}, {open_screen_stream, 0}},
    {open_screen_calls_load_dialog, 2, {{open_screen_box, 0}, {open_screen_stream, 0}}, {-1, 0}},
    {open_screen_calls_find, 3, {{open_screen_box, 0}, {-3, 0}, {-3, 0}}, {open_screen_help, 0}},
    {open_screen_calls_allocate, 1, {{-1, 121}}, {open_screen_line, 0}},
    {open_screen_calls_replace_help,
     2,
     {{open_screen_line, 0}, {open_screen_help, 0}},
     {open_screen_line, 0}},
    {open_screen_calls_set_help, 2, {{open_screen_box, 0}, {-1, 0}}, {-1, 0}},
    {open_screen_calls_find, 3, {{open_screen_box, 0}, {-3, 0}, {-3, 0}}, {open_screen_label, 0}},
    {open_screen_calls_lookup, 1, {{open_screen_key, 0}}, {open_screen_text, 0}},
    {open_screen_calls_allocate_named, 2, {{-3, 0}, {-1, 15}}, {open_screen_copy, 0}},
    {open_screen_calls_set_text,
     3,
     {{open_screen_label, 0}, {open_screen_copy, 0}, {-1, 16}},
     {-1, 0}},
    {open_screen_calls_release_named, 1, {{open_screen_copy, 0}}, {-1, 0}},
    {open_screen_calls_set_name, 2, {{open_screen_box, 0}, {-3, 0}}, {-1, 0}},
    {open_screen_calls_set_parent, 2, {{open_screen_box, 0}, {-1, 0}}, {-1, 0}},
    {open_screen_calls_center_inset, 2, {{open_screen_box, 0}, {-1, 1}}, {-1, 0}},
    {open_screen_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
    {open_screen_calls_begin_file, 1, {{-2, 0}}, {-1, 0}},
    {open_screen_calls_read_file, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {open_screen_calls_read_number, 2, {{open_screen_stream, 0}, {-2, 0}}, {open_screen_stream, 0}},
    {open_screen_calls_load_dialog, 2, {{open_screen_box, 0}, {open_screen_stream, 0}}, {-1, 0}},
    {open_screen_calls_find, 3, {{open_screen_box, 0}, {-3, 0}, {-3, 0}}, {open_screen_help, 0}},
    {open_screen_calls_allocate, 1, {{-1, 121}}, {open_screen_line, 0}},
    {open_screen_calls_replace_help,
     2,
     {{open_screen_line, 0}, {open_screen_help, 0}},
     {open_screen_line, 0}},
    {open_screen_calls_set_help, 2, {{open_screen_box, 0}, {-1, 0}}, {-1, 0}},
    {open_screen_calls_find, 3, {{open_screen_box, 0}, {-3, 0}, {-3, 0}}, {open_screen_label, 0}},
    {open_screen_calls_lookup, 1, {{open_screen_key, 0}}, {open_screen_text, 0}},
    {open_screen_calls_allocate_named, 2, {{-3, 0}, {-1, 5}}, {open_screen_copy, 0}},
    {open_screen_calls_set_text,
     3,
     {{open_screen_label, 0}, {open_screen_copy, 0}, {-1, 16}},
     {-1, 0}},
    {open_screen_calls_release_named, 1, {{open_screen_copy, 0}}, {-1, 0}},
    {open_screen_calls_set_name, 2, {{open_screen_box, 0}, {-3, 0}}, {-1, 0}},
    {open_screen_calls_set_parent, 2, {{open_screen_box, 0}, {-1, 0}}, {-1, 0}},
    {open_screen_calls_center, 2, {{open_screen_box, 0}, {-1, 1}}, {-1, 0}},
    {open_screen_calls_close_file, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases srrnwhyjrk.

// Replays the cases recorded with a screen file that opens. The engine's
// own calls stand for the program's, in order; the reads of the first
// number and the copies of the caption are done in the routine itself.
void check_open_screens(MessageBoxHooks hooks) {
    auto game = std::make_unique<KingdomsGame>();
    const std::string texts[] = {"First\\nSecond.", "A\\nB"};
    for (std::size_t i = 0; i < std::size(open_screen_cases); ++i) {
        const auto& item = open_screen_cases[i];
        DialogRun state{};
        state.text = texts[i].c_str();
        state.caption.clear();
        bool enabled_written = false;
        for (const auto& byte :
             std::span(open_screen_changes).subspan(item.first_change, item.change_count)) {
            if (byte.buffer == open_screen_copy && byte.value != 0)
                state.caption += static_cast<char>(byte.value);
            if (byte.buffer == open_screen_box && byte.offset == 20)
                enabled_written = byte.value == 1;
        }
        hooks.context = &state;
        game->match_phase = item.game_phase;
        const bool accepted = item.accepted.buffer == open_screen_answers;
        const bool declined = item.cancelled.buffer == open_screen_answers;
        ui_open_message_box(
            state.box, *game, "NOTICE", item.flags, accepted ? 5 : 0, declined ? 6 : 0, hooks
        );
        std::string expected = "";
        bool first_find = true;
        for (const auto& call :
             std::span(open_screen_calls).subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case open_screen_calls_begin_file:
                expected += "begin ";
                break;
            case open_screen_calls_read_file:
                expected += (item.flags & 4) != 0 ? "YesNo.gui" : "Ok.gui";
                break;
            case open_screen_calls_load_dialog:
                expected += " load";
                break;
            case open_screen_calls_find:
                expected += first_find ? " HelpText" : " Message";
                first_find = false;
                break;
            case open_screen_calls_replace_help:
                expected += " replace";
                break;
            case open_screen_calls_set_help:
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 0);
                expected += " clear";
                break;
            case open_screen_calls_lookup:
                expected += " lookup";
                break;
            case open_screen_calls_set_text:
                OA_CHECK(call.arguments[2].buffer == -1 && call.arguments[2].offset == 16);
                expected += " text";
                break;
            case open_screen_calls_set_name:
                expected += " BYMessageBox";
                break;
            case open_screen_calls_set_parent:
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 0);
                expected += " desktop";
                break;
            case open_screen_calls_center_inset:
                OA_CHECK(call.arguments[1].offset == 1);
                expected += " inset";
                break;
            case open_screen_calls_center:
                OA_CHECK(call.arguments[1].offset == 1);
                expected += " center";
                break;
            case open_screen_calls_close_file:
                expected += " close";
                break;
            case open_screen_calls_read_number:
            case open_screen_calls_allocate:
            case open_screen_calls_allocate_named:
            case open_screen_calls_release_named:
                break;
            }
        }
        OA_CHECK(state.calls == expected);
        OA_CHECK(state.box.window.enabled == (enabled_written ? 1 : 0));
        OA_CHECK(state.box.window.close == 0);
        OA_CHECK(state.accepted == (accepted ? 0 : 0x5a));
        OA_CHECK(state.declined == (declined ? 0 : 0x6a));
        OA_CHECK(state.replacement != nullptr);
    }
}

} // namespace box_tests

void check_box() {
    const MessageBoxHooks hooks = box_tests::box_hooks();
    box_tests::check_wrap();
    box_tests::check_breaks();
    box_tests::check_dialogs(hooks);
    box_tests::check_open_screens(hooks);
}

// Reference cases, generated: set zzmmkwgsqq, 1 case. Do not edit by hand.
enum StartWaitBuffer : int8_t {
    start_wait_box,
    start_wait_label,
    start_wait_cancel,
    start_wait_ok
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartWaitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartWaitCase {
    StartWaitRef self{};
    uint32_t owner{};
    int32_t label_left{};
    int32_t label_top{};
    uint8_t ok_enabled{};
    StartWaitRef result{};
    /// Index into start_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartWaitCase start_wait_cases[] = {
    {{start_wait_box, 0}, 1234u, -20, 7, 1u, {start_wait_box, 0}, 0, 6, 0, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartWaitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartWaitChange start_wait_changes[] = {
    {start_wait_label, 4, 0x5a},
    {start_wait_label, 5, 0x00},
    {start_wait_label, 6, 0x00},
    {start_wait_label, 7, 0x00},
    {start_wait_label, 8, 0x11},
    {start_wait_ok, 20, 0x00},
};

enum StartWaitCalled : uint8_t {
    start_wait_calls_open,
    start_wait_calls_find,
    start_wait_calls_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartWaitCall {
    StartWaitCalled called{};
    uint8_t argument_count{};
    StartWaitRef arguments[5]{};
    StartWaitRef result{};
};

inline constexpr StartWaitCall start_wait_calls[] = {
    {start_wait_calls_open,
     5,
     {{start_wait_box, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {start_wait_box, 0}},
    {start_wait_calls_find, 3, {{start_wait_box, 0}, {-3, 0}, {-3, 0}}, {start_wait_label, 0}},
    {start_wait_calls_caption, 1, {{start_wait_box, 0}}, {-1, 0}},
    {start_wait_calls_find, 3, {{start_wait_box, 0}, {-3, 0}, {-3, 0}}, {start_wait_cancel, 0}},
    {start_wait_calls_find, 3, {{start_wait_box, 0}, {-3, 0}, {-3, 0}}, {start_wait_ok, 0}},
};
// End of reference cases zzmmkwgsqq.

// Reference cases, generated: set jnjpvztmys, 1 case. Do not edit by hand.
enum EndWaitBuffer : int8_t { end_wait_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndWaitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndWaitCase {
    EndWaitRef self{};
    bool active_written{};
    uint32_t active_after{};
    /// Index into end_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndWaitCase end_wait_cases[] = {
    {{end_wait_box, 0}, true, 0u, 0, 1},
};

enum EndWaitCalled : uint8_t { end_wait_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndWaitCall {
    EndWaitCalled called{};
    uint8_t argument_count{};
    EndWaitRef arguments[1]{};
    EndWaitRef result{};
};

inline constexpr EndWaitCall end_wait_calls[] = {
    {end_wait_calls_release, 1, {{end_wait_box, 0}}, {-1, 0}},
};
// End of reference cases jnjpvztmys.

// Reference cases, generated: set zxvkjqknqq, 9 cases. Do not edit by hand.
enum TickWaitBuffer : int8_t { tick_wait_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TickWaitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TickWaitCase {
    TickWaitRef self{};
    int32_t box_counter{};
    int32_t box_stride{};
    uint8_t box_enabled{};
    /// Index into tick_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tick_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TickWaitCase tick_wait_cases[] = {
    {{tick_wait_box, 0}, 49, 50, 0u, 0, 0, 0, 0},
    {{tick_wait_box, 0}, 48, 50, 1u, 0, 1, 0, 0},
    {{tick_wait_box, 0}, 49, 50, 1u, 1, 1, 0, 1},
    {{tick_wait_box, 0}, 99, 50, 1u, 2, 1, 1, 1},
    {{tick_wait_box, 0}, 148, 50, 1u, 3, 1, 2, 0},
    {{tick_wait_box, 0}, 149, 50, 1u, 4, 1, 2, 1},
    {{tick_wait_box, 0}, 150, 50, 1u, 5, 1, 3, 1},
    {{tick_wait_box, 0}, 2, 3, 1u, 6, 1, 4, 1},
    {{tick_wait_box, 0}, 8, 3, 1u, 7, 1, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TickWaitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TickWaitChange tick_wait_changes[] = {
    {tick_wait_box, 177, 0x31},
    {tick_wait_box, 177, 0x32},
    {tick_wait_box, 177, 0x64},
    {tick_wait_box, 177, 0x95},
    {tick_wait_box, 177, 0x00},
    {tick_wait_box, 177, 0x00},
    {tick_wait_box, 177, 0x03},
    {tick_wait_box, 177, 0x00},
};

enum TickWaitCalled : uint8_t { tick_wait_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TickWaitCall {
    TickWaitCalled called{};
    uint8_t argument_count{};
    TickWaitRef arguments[1]{};
    TickWaitRef result{};
};

inline constexpr TickWaitCall tick_wait_calls[] = {
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
    {tick_wait_calls_caption, 1, {{tick_wait_box, 0}}, {-1, 0}},
};
// End of reference cases zxvkjqknqq.

// Reference cases, generated: set wjgqtggrvp, 4 cases. Do not edit by hand.
enum ClickWaitBuffer : int8_t {
    click_wait_box,
    click_wait_event,
    click_wait_button,
    click_wait_ok
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClickWaitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClickWaitCase {
    ClickWaitRef self{};
    ClickWaitRef event_ptr{};
    ClickWaitRef box_cancel{};
    ClickWaitRef event_source{};
    int32_t button_state{};
    /// Index into click_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClickWaitCase click_wait_cases[] = {
    {{click_wait_box, 0},
     {click_wait_event, 0},
     {click_wait_button, 0},
     {click_wait_ok, 0},
     1,
     0,
     0},
    {{click_wait_box, 0},
     {click_wait_event, 0},
     {click_wait_button, 0},
     {click_wait_button, 0},
     0,
     0,
     0},
    {{click_wait_box, 0},
     {click_wait_event, 0},
     {click_wait_button, 0},
     {click_wait_button, 0},
     256,
     0,
     1},
    {{click_wait_box, 0},
     {click_wait_event, 0},
     {click_wait_button, 0},
     {click_wait_button, 0},
     -1,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClickWaitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClickWaitChange click_wait_changes[] = {
    {click_wait_box, 23, 0x01},
    {click_wait_box, 23, 0x01},
};
// End of reference cases wjgqtggrvp.

// Reference cases, generated: set npgzwswzyn, 1 case. Do not edit by hand.
enum WaitTextBuffer : int8_t { wait_text_box, wait_text_label, wait_text_methods, wait_text_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaitTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaitTextCase {
    WaitTextRef self{};
    WaitTextRef box_label{};
    int32_t box_counter{};
    int32_t box_stride{};
    int32_t box_average{};
    WaitTextRef label_methods{};
    /// Index into wait_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wait_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WaitTextCase wait_text_cases[] = {
    {{wait_text_box, 0}, {wait_text_label, 0}, 50, 50, 1, {wait_text_methods, 0}, 0, 46, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WaitTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WaitTextChange wait_text_changes[] = {
    {wait_text_text, 1, 0x53},  {wait_text_text, 2, 0x65},  {wait_text_text, 3, 0x61},
    {wait_text_text, 4, 0x72},  {wait_text_text, 5, 0x63},  {wait_text_text, 6, 0x68},
    {wait_text_text, 7, 0x69},  {wait_text_text, 8, 0x6e},  {wait_text_text, 9, 0x67},
    {wait_text_text, 10, 0x20}, {wait_text_text, 11, 0x66}, {wait_text_text, 12, 0x6f},
    {wait_text_text, 13, 0x72}, {wait_text_text, 14, 0x20}, {wait_text_text, 15, 0x67},
    {wait_text_text, 16, 0x61}, {wait_text_text, 17, 0x6d}, {wait_text_text, 18, 0x65},
    {wait_text_text, 19, 0x2e}, {wait_text_text, 20, 0x2e}, {wait_text_text, 21, 0x0a},
    {wait_text_text, 22, 0x0a}, {wait_text_text, 23, 0x41}, {wait_text_text, 24, 0x76},
    {wait_text_text, 25, 0x65}, {wait_text_text, 26, 0x72}, {wait_text_text, 27, 0x61},
    {wait_text_text, 28, 0x67}, {wait_text_text, 29, 0x65}, {wait_text_text, 30, 0x20},
    {wait_text_text, 31, 0x77}, {wait_text_text, 32, 0x61}, {wait_text_text, 33, 0x69},
    {wait_text_text, 34, 0x74}, {wait_text_text, 35, 0x3a}, {wait_text_text, 36, 0x20},
    {wait_text_text, 37, 0x31}, {wait_text_text, 38, 0x20}, {wait_text_text, 39, 0x6d},
    {wait_text_text, 40, 0x69}, {wait_text_text, 41, 0x6e}, {wait_text_text, 42, 0x75},
    {wait_text_text, 43, 0x74}, {wait_text_text, 44, 0x65}, {wait_text_text, 45, 0x73},
    {wait_text_text, 46, 0x2e},
};

enum WaitTextCalled : uint8_t {
    wait_text_calls_allocate,
    wait_text_calls_release,
    wait_text_calls_set
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WaitTextCall {
    WaitTextCalled called{};
    uint8_t argument_count{};
    WaitTextRef arguments[3]{};
    WaitTextRef result{};
};

inline constexpr WaitTextCall wait_text_calls[] = {
    {wait_text_calls_allocate, 1, {{-1, 65}}, {wait_text_text, 0}},
    {wait_text_calls_set, 3, {{wait_text_label, 0}, {wait_text_text, 1}, {-1, 17}}, {-1, 0}},
    {wait_text_calls_release, 1, {{wait_text_text, 0}}, {-1, 0}},
};
// End of reference cases npgzwswzyn.

// Reference cases, generated: set gqtmwnywyt, 3 cases. Do not edit by hand.
enum MenuResultBuffer : int8_t { menu_result_box, menu_result_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MenuResultRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MenuResultCase {
    int32_t result{};
    uint8_t box_back{};
    /// Index into menu_result_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into menu_result_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MenuResultCase menu_result_cases[] = {
    {256, 1u, 0, 0, 0, 0},
    {0, 0u, 0, 0, 0, 0},
    {0, 2u, 0, 1, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MenuResultChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MenuResultChange menu_result_changes[] = {
    {menu_result_box, 23, 0x01},
};

enum MenuResultCalled : uint8_t {
    menu_result_calls_allocate,
    menu_result_calls_load,
    menu_result_calls_choose
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MenuResultCall {
    MenuResultCalled called{};
    uint8_t argument_count{};
    MenuResultRef arguments[3]{};
    MenuResultRef result{};
};

inline constexpr MenuResultCall menu_result_calls[] = {
    {menu_result_calls_allocate, 1, {{-1, 153}}, {menu_result_menu, 0}},
    {menu_result_calls_load, 3, {{menu_result_menu, 0}, {-3, 0}, {-1, 1}}, {menu_result_menu, 0}},
    {menu_result_calls_choose, 1, {{menu_result_menu, 0}}, {-1, 0}},
};
// End of reference cases gqtmwnywyt.

struct WaitProbe {
    BYQuickPlay dialog{};
    Matchmaking search{};
    oa::kingdoms::KingdomsWindow message{}, cancel{}, ok{};
    oa::boneyards::Window root{}, parent{}, label{}, cancel_button{}, ok_button{};
    oa::boneyards::Window* children[3]{&label, &cancel_button, &ok_button};
    char message_name[8]{"Message"};
    char cancel_name[7]{"Cancel"};
    char ok_name[3]{"Ok"};
    std::string calls{};
    std::string caption{};

    WaitProbe() {
        label.name = message_name;
        label.ops = &oa::boneyards::k_static_ops;
        cancel_button.name = cancel_name;
        cancel_button.ops = &oa::boneyards::k_button_ops;
        ok_button.name = ok_name;
        ok_button.ops = &oa::boneyards::k_button_ops;
        root.children = {children, 3, 3};
        root.parent = &parent;
        parent.visible = 1;
        message.left = -20;
        message.top = 7;
        ok.enabled = 1;
        search.methods = 71;

        auto& hooks = search.hooks;
        hooks.context = this;
        hooks.open = [](void* context,
                        BYQuickPlay& target,
                        const char* file,
                        int32_t modal,
                        uint8_t centre,
                        uint8_t restore) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog);
            OA_CHECK(probe.search.active == nullptr);
            OA_CHECK(std::string_view(file) == "Okcancel.gui");
            OA_CHECK(modal == 1 && centre == 1 && restore == 1);
            target.window.enabled = 1;
            probe.calls += "open ";
        };
        hooks.release = [](void* context, BYQuickPlay& target) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog);
            OA_CHECK(target.window.calls == 71);
            OA_CHECK(probe.search.active == nullptr);
            target.window.calls = 72;
            probe.calls += "release ";
        };
        hooks.find = [](void* context,
                        const BYQuickPlay& target,
                        const char* name,
                        const char* kind) -> uint32_t {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog && probe.search.active == &target);
            OA_CHECK(target.window.calls == 71 && target.owner == 1234);
            OA_CHECK(target.counter == 0 && target.average_minutes == 0 && target.stride == 50);
            probe.calls += std::string(name) + "/" + kind + " ";
            auto* found = oa::boneyards::window_find_named(&probe.root, name, kind);
            if (found == &probe.label)
                return 8;
            if (found == &probe.cancel_button)
                return 19;
            OA_CHECK(found == &probe.ok_button);
            return 23;
        };
        hooks.control = [](void* context, uint32_t ref) -> oa::kingdoms::KingdomsWindow& {
            auto& probe = *static_cast<WaitProbe*>(context);
            if (ref == 8)
                return probe.message;
            if (ref == 19)
                return probe.cancel;
            OA_CHECK(ref == 23);
            return probe.ok;
        };
        hooks.shown = [](void* context, const oa::kingdoms::KingdomsWindow& window) -> uint8_t {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&window == &probe.dialog.window);
            probe.root.visible = window.enabled;
            return oa::boneyards::window_is_shown(&probe.root);
        };
        hooks.set_caption = [](void* context,
                               oa::kingdoms::KingdomsWindow& target,
                               const char* line,
                               int32_t style) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.message);
            OA_CHECK(target.left == 90 && target.top == 17);
            OA_CHECK(style == 17);
            probe.calls += "caption ";
            probe.caption = line;
        };
    }
};

void check_wait_menu() {
    using namespace oa::kingdoms::ui::frontend;

    struct MenuProbe {
        OnlineMenu current{};
        FrontendBootState state{};
        std::string calls{};
    } probe;

    FrontendBootHooks hooks{};
    hooks.context = &probe;
    hooks.construct_menu = [](void* context, MainMenu* menu, const char* file, int32_t flag) {
        auto& seen = *static_cast<MenuProbe*>(context);
        OA_CHECK(seen.current.window.close == 1);
        OA_CHECK(menu == seen.state.main_menu.get());
        OA_CHECK(std::string_view(file) == "MainMenu1.gui" && flag == 1);
        seen.calls += "construct ";
    };
    hooks.choose_skirmish = [](void* context, MainMenu* menu) {
        auto& seen = *static_cast<MenuProbe*>(context);
        OA_CHECK(menu == seen.state.main_menu.get());
        OA_CHECK(menu->methods == &main_menu_methods());
        seen.calls += "choose";
    };
    for (const auto& item : menu_result_cases) {
        probe.current.return_to_menu = item.box_back;
        ui_show_main_menu(&probe.current, item.result, probe.state, hooks);
        const auto expected = item.change_count ? menu_result_changes[item.first_change].value : 0;
        OA_CHECK(probe.current.window.close == expected);
        std::string actions;
        for (const auto& call :
             std::span(menu_result_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == menu_result_calls_load)
                actions += "construct ";
            if (call.called == menu_result_calls_choose)
                actions += "choose";
        }
        OA_CHECK(probe.calls == actions);
        OA_CHECK(bool(probe.state.main_menu) == (item.call_count != 0));
        probe = {};
    }
    ui_show_main_menu(nullptr, 0, probe.state, hooks);
    ui_show_main_menu(&probe.current, 0, probe.state, hooks);
    probe.current.return_to_menu = 1;
    ui_show_main_menu(&probe.current, 256, probe.state, hooks);
    OA_CHECK(probe.current.window.close == 0 && !probe.state.main_menu && probe.calls.empty());
    ui_show_main_menu(&probe.current, 0, probe.state, hooks);
    OA_CHECK(probe.current.window.close == 1 && probe.state.main_menu);
    OA_CHECK(probe.calls == "construct choose");
}

void check_wait() {
    check_wait_menu();
    WaitProbe probe;
    auto& dialog = probe.dialog;
    auto& search = probe.search;
    dialog.counter = -1;
    dialog.stride = -1;
    dialog.average_minutes = -1;
    const auto& start = start_wait_cases[0];
    probe.message.left = start.label_left;
    probe.message.top = start.label_top;
    probe.ok.enabled = start.ok_enabled;
    auto expected_message = probe.message;
    auto expected_ok = probe.ok;
    for (const auto& byte :
         std::span(start_wait_changes).subspan(start.first_change, start.change_count)) {
        auto& control = byte.buffer == start_wait_label ? expected_message : expected_ok;
        reinterpret_cast<unsigned char*>(&control)[byte.offset] = byte.value;
    }
    OA_CHECK(start.result.buffer == start.self.buffer);
    OA_CHECK(&ui_open_ok_cancel(dialog, search, start.owner) == &dialog);
    OA_CHECK(
        probe.message.left == expected_message.left && probe.message.top == expected_message.top
    );
    OA_CHECK(probe.ok.enabled == expected_ok.enabled);
    OA_CHECK(start_wait_calls[start.first_call].called == start_wait_calls_open);
    OA_CHECK(start_wait_calls[start.first_call + 2].called == start_wait_calls_caption);
    OA_CHECK(dialog.message == 8 && dialog.cancel == 19 && dialog.ok == 23);
    OA_CHECK(probe.message.left == 90 && probe.message.top == 17 && probe.ok.enabled == 0);
    OA_CHECK(probe.calls == "open Message/Static caption Cancel/Button Ok/Button ");
    OA_CHECK(probe.caption == "Searching for game.\n\nAverage wait: Unknown");

    for (const auto& item : tick_wait_cases) {
        probe.calls.clear();
        dialog.counter = item.box_counter;
        dialog.stride = item.box_stride;
        dialog.window.enabled = item.box_enabled;
        auto expected = dialog;
        for (const auto& byte :
             std::span(tick_wait_changes).subspan(item.first_change, item.change_count))
            reinterpret_cast<unsigned char*>(&expected)[byte.offset] = byte.value;
        ui_advance_matchmaking_wait(dialog, search);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
        std::string calls;
        for (const auto& call :
             std::span(tick_wait_calls).subspan(item.first_call, item.call_count))
            if (call.called == tick_wait_calls_caption)
                calls += "caption ";
        OA_CHECK(probe.calls == calls);
    }
    dialog.stride = 50;
    for (const auto& item : wait_text_cases) {
        dialog.counter = item.box_counter;
        dialog.stride = item.box_stride;
        dialog.average_minutes = item.box_average;
        probe.calls.clear();
        ui_show_matchmaking_wait(dialog, search);
        char expected[128]{};
        for (const auto& byte :
             std::span(wait_text_changes).subspan(item.first_change, item.change_count))
            expected[byte.offset] = static_cast<char>(byte.value);
        const auto& set = wait_text_calls[item.first_call + 1];
        OA_CHECK(set.called == wait_text_calls_set && set.arguments[2].offset == 17);
        OA_CHECK(probe.calls == "caption " && probe.caption == expected + set.arguments[1].offset);
    }
    auto step = [&](int32_t start, int32_t end, std::string_view line) {
        probe.calls.clear();
        probe.caption.clear();
        dialog.counter = start;
        ui_advance_matchmaking_wait(dialog, search);
        OA_CHECK(dialog.counter == end);
        OA_CHECK(probe.calls == (line.empty() ? "" : "caption "));
        OA_CHECK(probe.caption == line);
    };
    dialog.average_minutes = 2;
    dialog.window.enabled = 0;
    step(49, 49, "");
    dialog.window.enabled = 1;
    probe.parent.visible = 0;
    step(49, 49, "");
    probe.parent.visible = 1;
    step(0, 1, "");
    step(48, 49, "");
    step(49, 50, "Searching for game..\n\nAverage wait: 2 minutes.");
    step(99, 100, "Searching for game...\n\nAverage wait: 2 minutes.");
    step(148, 149, "");
    step(149, 0, "Searching for game.\n\nAverage wait: 2 minutes.");
    step(150, 0, "Searching for game.\n\nAverage wait: 2 minutes.");
    dialog.stride = 3;
    step(2, 3, "Searching for game..\n\nAverage wait: 2 minutes.");
    step(8, 0, "Searching for game.\n\nAverage wait: 2 minutes.");

    BYQuickPlay other{};
    other.stride = 50;
    other.counter = 49;
    other.average_minutes = -1;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game.\n\nAverage wait: Unknown");
    other.counter = 50;
    other.average_minutes = 1;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game..\n\nAverage wait: 1 minutes.");
    other.counter = 100;
    other.average_minutes = 2147483647;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game...\n\nAverage wait: 2147483647 minutes.");

    for (const auto& item : click_wait_cases) {
        dialog.window.close = 0;
        probe.cancel.state_index = item.button_state;
        const auto source =
            item.event_source.buffer == item.box_cancel.buffer ? dialog.cancel : dialog.ok;
        ui_handle_matchmaking_click(dialog, search, {0, source});
        OA_CHECK(
            dialog.window.close ==
            (item.change_count ? click_wait_changes[item.first_change].value : 0)
        );
    }

    probe.calls.clear();
    dialog.window.calls = 0;
    dialog.destroy(search);
    const auto& finish = end_wait_cases[0];
    OA_CHECK(finish.active_written && bool(search.active) == bool(finish.active_after));
    OA_CHECK(
        end_wait_calls[finish.first_call].called == end_wait_calls_release &&
        probe.calls == "release "
    );
    OA_CHECK(dialog.window.calls == 72);
}

// Reference cases, generated: set rstsqszmnv, 1 case. Do not edit by hand.
enum SameOptionsBuffer : int8_t { same_options_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SameOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SameOptionsCase {
    SameOptionsRef self{};
    SameOptionsRef source{};
    SameOptionsRef result{};
};

inline constexpr SameOptionsCase same_options_cases[] = {
    {{same_options_box, 0}, {same_options_box, 0}, {same_options_box, 0}},
};
// End of reference cases rstsqszmnv.

// Reference cases, generated: set wzkzppgjgy, 1 case. Do not edit by hand.
enum LoadNameBuffer : int8_t { load_name_box, load_name_edit, load_name_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadNameCase {
    LoadNameRef self{};
    uint8_t read{};
    LoadNameRef box_edit{};
    /// Index into load_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadNameCase load_name_cases[] = {
    {{load_name_box, 0}, 1u, {load_name_edit, 0}, 0, 3, 0, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadNameChange load_name_changes[] = {
    {load_name_text, 1, 0x5a},
    {load_name_text, 2, 0x65},
    {load_name_text, 3, 0x64},
};

enum LoadNameCalled : uint8_t {
    load_name_calls_open,
    load_name_calls_option,
    load_name_calls_close,
    load_name_calls_assign,
    load_name_calls_allocate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadNameCall {
    LoadNameCalled called{};
    uint8_t argument_count{};
    LoadNameRef arguments[5]{};
    LoadNameRef result{};
};

inline constexpr LoadNameCall load_name_calls[] = {
    {load_name_calls_open, 3, {{-2, 0}, {-1, 1}, {-3, 0}}, {-1, 3141608}},
    {load_name_calls_option, 5, {{-2, 0}, {-3, 0}, {-2, 0}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {load_name_calls_allocate, 1, {{-1, 33}}, {load_name_text, 0}},
    {load_name_calls_assign,
     5,
     {{load_name_edit, 0}, {-3, 0}, {load_name_text, 1}, {-1, 3}, {-1, 31}},
     {-1, 0}},
    {load_name_calls_close, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases wzkzppgjgy.

// Reference cases, generated: set xmtkthjgrz, 1 case. Do not edit by hand.
enum CopyOptionsBuffer : int8_t {
    copy_options_dest,
    copy_options_source,
    copy_options_old_console,
    copy_options_old_extra_game,
    copy_options_old_match,
    copy_options_old_interface_options,
    copy_options_old_music,
    copy_options_old_sound,
    copy_options_old_visual,
    copy_options_src_console,
    copy_options_src_extra_game,
    copy_options_src_match,
    copy_options_src_interface_options,
    copy_options_src_music,
    copy_options_src_sound,
    copy_options_src_visual,
    copy_options_new_console,
    copy_options_new_extra_game,
    copy_options_new_match,
    copy_options_new_interface_options,
    copy_options_new_music,
    copy_options_new_sound,
    copy_options_new_visual
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyOptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyOptionsCase {
    const char* name{};
    CopyOptionsRef self{};
    CopyOptionsRef other{};
    CopyOptionsRef dest_blocks[7]{};
    CopyOptionsRef source_blocks[7]{};
    CopyOptionsRef result{};
    /// Index into copy_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyOptionsCase copy_options_cases[] = {
    {"two sets",
     {copy_options_dest, 0},
     {copy_options_source, 0},
     {{copy_options_old_console, 0},
      {copy_options_old_extra_game, 0},
      {copy_options_old_match, 0},
      {copy_options_old_interface_options, 0},
      {copy_options_old_music, 0},
      {copy_options_old_sound, 0},
      {copy_options_old_visual, 0}},
     {{copy_options_src_console, 0},
      {copy_options_src_extra_game, 0},
      {copy_options_src_match, 0},
      {copy_options_src_interface_options, 0},
      {copy_options_src_music, 0},
      {copy_options_src_sound, 0},
      {copy_options_src_visual, 0}},
     {copy_options_dest, 0},
     0,
     150,
     0,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyOptionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyOptionsChange copy_options_changes[] = {
    {copy_options_dest, 1, 0x20},
    {copy_options_dest, 5, 0x21},
    {copy_options_dest, 9, 0x22},
    {copy_options_dest, 13, 0x23},
    {copy_options_dest, 17, 0x24},
    {copy_options_dest, 21, 0x25},
    {copy_options_dest, 25, 0x26},
    {copy_options_new_console, 0, 0xcc},
    {copy_options_new_console, 1, 0x04},
    {copy_options_new_console, 2, 0x5f},
    {copy_options_new_console, 3, 0x00},
    {copy_options_new_console, 4, 0x1d},
    {copy_options_new_console, 5, 0x20},
    {copy_options_new_console, 6, 0x23},
    {copy_options_new_console, 7, 0x26},
    {copy_options_new_console, 8, 0x29},
    {copy_options_new_console, 9, 0x2c},
    {copy_options_new_console, 10, 0x2f},
    {copy_options_new_console, 11, 0x32},
    {copy_options_new_console, 12, 0x35},
    {copy_options_new_console, 13, 0x38},
    {copy_options_new_extra_game, 0, 0xc0},
    {copy_options_new_extra_game, 1, 0x04},
    {copy_options_new_extra_game, 2, 0x5f},
    {copy_options_new_extra_game, 3, 0x00},
    {copy_options_new_extra_game, 4, 0x2d},
    {copy_options_new_extra_game, 5, 0x30},
    {copy_options_new_extra_game, 6, 0x33},
    {copy_options_new_extra_game, 7, 0x36},
    {copy_options_new_extra_game, 8, 0x39},
    {copy_options_new_extra_game, 9, 0x3c},
    {copy_options_new_extra_game, 10, 0x3f},
    {copy_options_new_extra_game, 11, 0x42},
    {copy_options_new_match, 0, 0xb4},
    {copy_options_new_match, 1, 0x04},
    {copy_options_new_match, 2, 0x5f},
    {copy_options_new_match, 3, 0x00},
    {copy_options_new_match, 4, 0x3d},
    {copy_options_new_match, 5, 0x40},
    {copy_options_new_match, 6, 0x43},
    {copy_options_new_match, 7, 0x46},
    {copy_options_new_match, 8, 0x49},
    {copy_options_new_match, 9, 0x4c},
    {copy_options_new_match, 10, 0x4f},
    {copy_options_new_match, 11, 0x52},
    {copy_options_new_match, 12, 0x55},
    {copy_options_new_match, 13, 0x58},
    {copy_options_new_match, 14, 0x5b},
    {copy_options_new_match, 15, 0x5e},
    {copy_options_new_match, 16, 0x61},
    {copy_options_new_match, 17, 0x64},
    {copy_options_new_match, 18, 0x67},
    {copy_options_new_match, 19, 0x6a},
    {copy_options_new_match, 20, 0x6d},
    {copy_options_new_match, 21, 0x70},
    {copy_options_new_match, 22, 0x73},
    {copy_options_new_match, 23, 0x76},
    {copy_options_new_match, 24, 0x79},
    {copy_options_new_match, 25, 0x7c},
    {copy_options_new_match, 26, 0x7f},
    {copy_options_new_match, 27, 0x82},
    {copy_options_new_match, 28, 0x85},
    {copy_options_new_match, 29, 0x88},
    {copy_options_new_match, 30, 0x8b},
    {copy_options_new_match, 31, 0x8e},
    {copy_options_new_match, 32, 0x91},
    {copy_options_new_match, 33, 0x94},
    {copy_options_new_match, 34, 0x97},
    {copy_options_new_match, 35, 0x9a},
    {copy_options_new_match, 36, 0x9d},
    {copy_options_new_interface_options, 0, 0xa8},
    {copy_options_new_interface_options, 1, 0x04},
    {copy_options_new_interface_options, 2, 0x5f},
    {copy_options_new_interface_options, 3, 0x00},
    {copy_options_new_interface_options, 4, 0x4d},
    {copy_options_new_interface_options, 5, 0x50},
    {copy_options_new_interface_options, 6, 0x53},
    {copy_options_new_interface_options, 7, 0x56},
    {copy_options_new_interface_options, 8, 0x59},
    {copy_options_new_interface_options, 9, 0x5c},
    {copy_options_new_interface_options, 10, 0x5f},
    {copy_options_new_interface_options, 11, 0x62},
    {copy_options_new_interface_options, 12, 0x65},
    {copy_options_new_interface_options, 13, 0x68},
    {copy_options_new_interface_options, 14, 0x6b},
    {copy_options_new_interface_options, 15, 0x6e},
    {copy_options_new_interface_options, 16, 0x71},
    {copy_options_new_interface_options, 17, 0x74},
    {copy_options_new_interface_options, 18, 0x77},
    {copy_options_new_interface_options, 19, 0x7a},
    {copy_options_new_interface_options, 20, 0x7d},
    {copy_options_new_interface_options, 21, 0x80},
    {copy_options_new_interface_options, 22, 0x83},
    {copy_options_new_interface_options, 23, 0x86},
    {copy_options_new_interface_options, 24, 0x89},
    {copy_options_new_interface_options, 25, 0x8c},
    {copy_options_new_interface_options, 26, 0x8f},
    {copy_options_new_interface_options, 27, 0x92},
    {copy_options_new_music, 0, 0x9c},
    {copy_options_new_music, 1, 0x04},
    {copy_options_new_music, 2, 0x5f},
    {copy_options_new_music, 3, 0x00},
    {copy_options_new_music, 4, 0x5d},
    {copy_options_new_music, 5, 0x60},
    {copy_options_new_music, 6, 0x63},
    {copy_options_new_music, 7, 0x66},
    {copy_options_new_music, 8, 0x69},
    {copy_options_new_sound, 0, 0x90},
    {copy_options_new_sound, 1, 0x04},
    {copy_options_new_sound, 2, 0x5f},
    {copy_options_new_sound, 3, 0x00},
    {copy_options_new_sound, 4, 0x6d},
    {copy_options_new_sound, 5, 0x70},
    {copy_options_new_sound, 6, 0x73},
    {copy_options_new_sound, 7, 0x76},
    {copy_options_new_sound, 8, 0x79},
    {copy_options_new_sound, 9, 0x7c},
    {copy_options_new_visual, 0, 0x84},
    {copy_options_new_visual, 1, 0x04},
    {copy_options_new_visual, 2, 0x5f},
    {copy_options_new_visual, 3, 0x00},
    {copy_options_new_visual, 4, 0x7d},
    {copy_options_new_visual, 5, 0x80},
    {copy_options_new_visual, 6, 0x83},
    {copy_options_new_visual, 7, 0x86},
    {copy_options_new_visual, 8, 0x89},
    {copy_options_new_visual, 9, 0x8c},
    {copy_options_new_visual, 10, 0x8f},
    {copy_options_new_visual, 11, 0x92},
    {copy_options_new_visual, 12, 0x95},
    {copy_options_new_visual, 13, 0x98},
    {copy_options_new_visual, 14, 0x9b},
    {copy_options_new_visual, 15, 0x9e},
    {copy_options_new_visual, 16, 0xa1},
    {copy_options_new_visual, 17, 0xa4},
    {copy_options_new_visual, 18, 0xa7},
    {copy_options_new_visual, 19, 0xaa},
    {copy_options_new_visual, 20, 0xad},
    {copy_options_new_visual, 21, 0xb0},
    {copy_options_new_visual, 22, 0xb3},
    {copy_options_new_visual, 23, 0xb6},
    {copy_options_new_visual, 24, 0xb9},
    {copy_options_new_visual, 25, 0xbc},
    {copy_options_new_visual, 26, 0xbf},
    {copy_options_new_visual, 27, 0xc2},
    {copy_options_new_visual, 28, 0xc5},
    {copy_options_new_visual, 29, 0xc8},
    {copy_options_new_visual, 30, 0xcb},
    {copy_options_new_visual, 31, 0xce},
    {copy_options_new_visual, 32, 0xd1},
};

enum CopyOptionsCalled : uint8_t { copy_options_calls_allocate, copy_options_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyOptionsCall {
    CopyOptionsCalled called{};
    uint8_t argument_count{};
    CopyOptionsRef arguments[1]{};
    CopyOptionsRef result{};
};

inline constexpr CopyOptionsCall copy_options_calls[] = {
    {copy_options_calls_release, 1, {{copy_options_old_console, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_extra_game, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_match, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_interface_options, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_music, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_sound, 0}}, {-1, 0}},
    {copy_options_calls_release, 1, {{copy_options_old_visual, 0}}, {-1, 0}},
    {copy_options_calls_allocate, 1, {{-1, 14}}, {copy_options_new_console, 0}},
    {copy_options_calls_allocate, 1, {{-1, 12}}, {copy_options_new_extra_game, 0}},
    {copy_options_calls_allocate, 1, {{-1, 37}}, {copy_options_new_match, 0}},
    {copy_options_calls_allocate, 1, {{-1, 28}}, {copy_options_new_interface_options, 0}},
    {copy_options_calls_allocate, 1, {{-1, 9}}, {copy_options_new_music, 0}},
    {copy_options_calls_allocate, 1, {{-1, 10}}, {copy_options_new_sound, 0}},
    {copy_options_calls_allocate, 1, {{-1, 33}}, {copy_options_new_visual, 0}},
};
// End of reference cases xmtkthjgrz.

/// The game's blocks for the settings copy: a reference is a buffer of the
/// recorded case plus one, and every call is logged as the case logs it.
struct OptionBlocks {
    std::vector<std::vector<uint8_t>> buffers{};
    std::vector<CopyOptionsCall> calls{};
    std::size_t next_new{};

    static OptionBlocks& get(void* context) { return *static_cast<OptionBlocks*>(context); }

    OptionStore store() {
        OptionStore result{};
        result.context = this;
        result.allocate = [](void* c, uint32_t bytes) -> oa::kingdoms::oa_ref32 {
            auto& blocks = get(c);
            const auto index = copy_options_new_console + blocks.next_new++;
            OA_CHECK(blocks.buffers[index].size() == bytes);
            blocks.calls.push_back(
                {copy_options_calls_allocate, 1, {{-1, bytes}}, {static_cast<int8_t>(index), 0}}
            );
            return static_cast<oa::kingdoms::oa_ref32>(index + 1);
        };
        result.release = [](void* c, oa::kingdoms::oa_ref32 block) {
            get(c).calls.push_back(
                {copy_options_calls_release, 1, {{static_cast<int8_t>(block - 1), 0}}, {-1, 0}}
            );
        };
        result.bytes = [](void* c, oa::kingdoms::oa_ref32 block) {
            OA_CHECK(block >= 1 && block <= get(c).buffers.size());
            return get(c).buffers[block - 1].data();
        };
        return result;
    }
};

void check_option_copy() {
    // The sizes and fills the recorded case gave its buffers, and its source bytes.
    constexpr uint32_t sizes[] = {14, 12, 37, 28, 9, 10, 33};
    OptionBlocks blocks{};
    blocks.buffers.resize(copy_options_new_visual + 1);
    blocks.buffers[copy_options_dest].resize(28);
    blocks.buffers[copy_options_source].resize(28);
    for (std::size_t i = 0; i < std::size(sizes); ++i) {
        blocks.buffers[copy_options_old_console + i].assign(sizes[i], 0x5a);
        auto& source = blocks.buffers[copy_options_src_console + i];
        source.resize(sizes[i]);
        for (std::size_t k = 0; k < sizes[i]; ++k)
            source[k] = static_cast<uint8_t>(0x10 * (i + 1) + 3 * k + 1);
        blocks.buffers[copy_options_new_console + i].assign(sizes[i], 0xee);
    }
    const auto& item = copy_options_cases[0];
    SavedOptionBlocks destination{};
    SavedOptionBlocks source{};
    oa::kingdoms::oa_ref32* targets[] = {
        &destination.console,
        &destination.extra_game,
        &destination.match,
        &destination.interface_options,
        &destination.music,
        &destination.sound,
        &destination.visual
    };
    oa::kingdoms::oa_ref32* sources[] = {
        &source.console,
        &source.extra_game,
        &source.match,
        &source.interface_options,
        &source.music,
        &source.sound,
        &source.visual
    };
    for (std::size_t i = 0; i < 7; ++i) {
        *targets[i] = static_cast<uint32_t>(item.dest_blocks[i].buffer + 1);
        *sources[i] = static_cast<uint32_t>(item.source_blocks[i].buffer + 1);
    }
    // The expected blocks: the fill, then every byte the program changed. The
    // first word of each new block is the program's operation table, which
    // the engine is given as the tables argument.
    auto expected = blocks.buffers;
    for (const auto& byte :
         std::span(copy_options_changes).subspan(item.first_change, item.change_count))
        expected[byte.buffer][byte.offset] = byte.value;
    uint32_t words[7]{};
    for (std::size_t i = 0; i < 7; ++i)
        std::memcpy(&words[i], expected[copy_options_new_console + i].data(), sizeof words[i]);
    const OptionTables tables{words[0], words[1], words[2], words[3], words[4], words[5], words[6]};
    OA_CHECK(&ui_copy_saved_options(destination, source, tables, blocks.store()) == &destination);
    OA_CHECK(blocks.calls.size() == item.call_count);
    for (std::size_t i = 0; i < blocks.calls.size() && i < item.call_count; ++i) {
        const auto& want = copy_options_calls[item.first_call + i];
        const auto& got = blocks.calls[i];
        OA_CHECK(got.called == want.called);
        OA_CHECK(got.arguments[0].buffer == want.arguments[0].buffer);
        OA_CHECK(got.arguments[0].offset == want.arguments[0].offset);
        OA_CHECK(got.result.buffer == want.result.buffer);
    }
    for (std::size_t i = 0; i < 7; ++i) {
        OA_CHECK(*targets[i] == copy_options_new_console + i + 1);
        OA_CHECK(*sources[i] == static_cast<uint32_t>(item.source_blocks[i].buffer + 1));
        OA_CHECK(
            blocks.buffers[copy_options_new_console + i] == expected[copy_options_new_console + i]
        );
        OA_CHECK(
            blocks.buffers[copy_options_src_console + i] == expected[copy_options_src_console + i]
        );
        OA_CHECK(
            blocks.buffers[copy_options_old_console + i] == expected[copy_options_old_console + i]
        );
    }
    OA_CHECK(item.result.buffer == copy_options_dest);

    // Assigning a set to itself makes no call at all.
    const auto& same = same_options_cases[0];
    OA_CHECK(same.self.buffer == same.source.buffer && same.self.buffer == same.result.buffer);
    blocks.calls.clear();
    const SavedOptionBlocks before = destination;
    OA_CHECK(
        &ui_copy_saved_options(destination, destination, tables, blocks.store()) == &destination
    );
    OA_CHECK(blocks.calls.empty());
    OA_CHECK(std::memcmp(&before, &destination, sizeof before) == 0);
}

void check_player_options() {
    check_option_copy();

    oa::kingdoms::platform::Options options;
    auto* edit = oa::boneyards::single_edit_create();
    const PlayerNameHooks hooks{
        edit,
        [](void* context) {
            return oa::boneyards::single_edit_text(
                static_cast<oa::boneyards::SingleEdit*>(context)
            );
        },
        [](void* context, const char* text) {
            oa::boneyards::single_edit_set_text(
                static_cast<oa::boneyards::SingleEdit*>(context), text
            );
        }
    };
    oa::boneyards::window_create(&edit->base, "Name", 0, 0, 320, 20, nullptr, true);
    oa::boneyards::single_edit_set_text(edit, "abcdefghijklmnop");
    ui_read_player_options(options, hooks, {}, 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "abcdefghijklmno");
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "abcdefghijklmnop");
    ui_read_player_options(options, hooks, {}, 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "abcdefghijklmno");

    oa::boneyards::single_edit_set_text(edit, "");
    ui_read_player_options(options, hooks, "foo", 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "");
    oa::boneyards::single_edit_set_text(edit, "Zed");
    ui_read_player_options(options, hooks, {}, 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)).empty());

    oa::boneyards::single_edit_set_text(edit, "Zed");
    ui_read_player_options(options, hooks, "June", 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "Zed");
    ui_read_player_options(options, hooks, "June", 2);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "June");
    ui_read_player_options(options, hooks, "1234567890123456", 255);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "123456789012345");
    OA_CHECK(options.text("GameOptions", "PlayerName") == "Zed");
    ui_read_player_options(options, hooks, std::string_view("\0unused", 7), 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "Zed");
    for (const auto& item : load_name_cases) {
        oa::boneyards::single_edit_set_text(edit, "");
        ui_read_player_options(options, hooks, {}, item.read);
        char expected[64]{};
        for (const auto& byte :
             std::span(load_name_changes).subspan(item.first_change, item.change_count))
            expected[byte.offset] = static_cast<char>(byte.value);
        const auto& assign = load_name_calls[item.first_call + 3];
        OA_CHECK(assign.called == load_name_calls_assign);
        OA_CHECK(
            std::string_view(oa::boneyards::single_edit_text(edit)) ==
            std::string_view(
                expected + assign.arguments[2].offset,
                static_cast<std::size_t>(assign.arguments[3].offset)
            )
        );
    }
    oa::boneyards::window_destroy(&edit->base);
}

namespace browser_tests {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::frontend;

/// The published words of a listed game, by the core's names.
GameRules rules(
    uint8_t stored_mark, uint8_t players, uint8_t flags, uint8_t flags_hi, uint16_t version = 17
) {
    GameRules result{};
    result.version = version;
    result.stored_mark = stored_mark;
    std::memcpy(result.stored_text, "3.2AA", 6);
    result.block_after_stored_text[0] = 0x42;
    result.block_after_stored_text[1] = 0x18;
    result.unit_modulus_low = 0xabcd;
    result.block_after_unit_modulus_low[0] = players;
    result.flags = flags;
    result.flags_hi = flags_hi;
    return result;
}

ListedGame example() {
    ListedGame game{};
    std::memcpy(game.game, "Game0", sizeof "Game0");
    std::memcpy(game.host, "Host!", sizeof "Host!");
    std::memcpy(game.map, "Coast", sizeof "Coast");
    game.description = rules(21, 7, 0, 0);
    game.instance = {{9, 8, 7, 6}};
    return game;
}

/// One call the game list made: which service, the control's name and
/// class or the caption's text and style. `copied` keeps a caption's
/// characters, since the text may sit in the routine's own frame.
struct Event {
    std::string service{};
    std::string name{};
    const char* kind{};
    const char* text{};
    int32_t style{};
    std::string copied{};
};

/// The game's English text for a listed game of another version.
constexpr const char* english_version_text =
    "You do not have a compatible version for this game.\\nYour version = %s (%i).\\nCreator "
    "version = %s (%i).";

struct Browser {
    static constexpr oa_ref32 rows_ref = 31;
    static constexpr oa_ref32 first_table_ref = 40;

    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    GameListScreen screen{};
    KingdomsListBox rows{};
    std::unique_ptr<GameDescriptions> table = std::make_unique<GameDescriptions>();
    KingdomsWindow control{};
    KingdomsPlayerInfo info{};
    FrontendBootState frontend{};
    FrontendBootHooks menus{};
    GameListHooks hooks{};
    platform::Options options{};
    PlayerNameHooks name{};
    oa::netgame::WireRules wire{};
    GameList list{screen, *game, frontend, menus, options, name, hooks, wire};
    std::string calls{};
    std::string memory{};
    std::string asked{};
    std::string join_classes{};
    std::vector<Event> trace{};
    std::string label{};
    const char* source{};
    const char* edit{"ABCDEFGHIJKLMNOPQR"};
    const char* version_format{english_version_text};
    std::vector<ListedGame> listed{};
    int32_t count{4};
    int32_t result{};
    uint8_t online{};
    uint8_t available{};
    uint8_t disc{};
    int32_t last_kind{};
    GameListReply reply{};
    bool reject_first{};
    bool hide_creon{};
    bool hide_join{};
    int32_t launch_reads{};
    std::vector<std::unique_ptr<KingdomsGroupBox>> items{};

    static Browser& get(void* context) { return *static_cast<Browser*>(context); }

    Browser() {
        wire.join_version_word = 17;
        game->local_seat = 3;
        game->players[3].player_info = 51;
        info.flags_hi = 0xd3;
        screen.rows = rows_ref;
        screen.descriptions = first_table_ref;
        (*table)[0] = example();
        rows.item_count = 1;
        control.left = 39;
        control.top = 51;
        control.state_count = 3;
        name.context = this;
        name.text = [](void* c) { return get(c).edit; };
        hooks.context = this;
        hooks.list_box = [](void* c, oa_ref32 ref) -> KingdomsListBox& {
            OA_CHECK(ref == rows_ref);
            return get(c).rows;
        };
        hooks.descriptions = [](void* c, oa_ref32 ref) -> GameDescriptions& {
            OA_CHECK(ref == get(c).screen.descriptions && ref != 0);
            return *get(c).table;
        };
        hooks.allocate_descriptions = [](void* c) {
            auto& b = get(c);
            b.table = std::make_unique<GameDescriptions>();
            b.memory += "allocate ";
            b.trace.push_back({"allocate"});
            return static_cast<oa_ref32>(b.screen.descriptions + 1);
        };
        hooks.release_descriptions = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == get(c).screen.descriptions);
            get(c).memory += "release ";
            get(c).trace.push_back({"release"});
        };
        hooks.online = [](void* c) {
            ++get(c).launch_reads;
            return get(c).online;
        };
        hooks.search = [](void* c, const char* address) {
            OA_CHECK(address == get(c).screen.address);
            get(c).calls += "search ";
            get(c).trace.push_back({"search"});
        };
        hooks.enumerate =
            [](void* c, KingdomsGame& current, GameDescriptions& found, int32_t mode) {
                auto& b = get(c);
                OA_CHECK(b.game.get() == &current && mode == 0);
                OA_CHECK(&found == b.table.get() && sizeof(found) == 100352);
                b.calls += "enumerate ";
                b.trace.push_back({"enumerate"});
                if (!b.listed.empty()) {
                    for (std::size_t i = 0; i < b.listed.size(); ++i)
                        found[i] = b.listed[i];
                    return static_cast<int32_t>(b.listed.size());
                }
                for (int32_t i = 0; i < b.count; ++i) {
                    found[i] = example();
                    found[i].game[4] = static_cast<char>('0' + i);
                }
                found[b.reject_first ? 0 : 1].description.version = 18;
                found[2].description.stored_mark = 22;
                return b.count;
            };
        hooks.clear = [](void* c, KingdomsListBox& box) {
            auto& b = get(c);
            OA_CHECK(&box == &b.rows);
            b.items.clear();
            box.item_count = 0;
            box.selection = 0;
            b.calls += "clear ";
            b.trace.push_back({"clear"});
        };
        hooks.load_row = [](void*) { return std::make_unique<KingdomsGroupBox>(); };
        hooks.name_row = [](void* c, KingdomsGroupBox&, const char* row) {
            get(c).calls += std::string(row) + " ";
        };
        hooks.find = [](
                         void* c, KingdomsWindow& owner, const char* key, const char* kind
                     ) -> KingdomsWindow* {
            auto& b = get(c);
            b.label = key;
            b.trace.push_back({"find", key, kind});
            if (b.label == "Join") {
                OA_CHECK(&owner == &b.screen.window);
                b.join_classes += kind ? string_view(kind) : string_view("none");
                b.join_classes += " ";
                if (b.hide_join)
                    return nullptr;
            } else if (b.label == "Name") {
                OA_CHECK(!kind);
            } else {
                OA_CHECK(kind && string_view(kind) == "Static");
                OA_CHECK(
                    (&owner != &b.screen.window) == (b.label == "GameName" || b.label == "HostName")
                );
            }
            if (b.hide_creon && b.label == "CreonAllowed")
                return nullptr;
            return &b.control;
        };
        hooks.state_text =
            [](void* c, KingdomsStatic& target, int32_t state, const char* text, int32_t style) {
                OA_CHECK(&target == &get(c).control && state == 1 && style == 1);
                get(c).calls += get(c).label + "=" + text + " ";
            };
        hooks.append = [](void* c, KingdomsListBox& box, std::unique_ptr<KingdomsGroupBox> item) {
            ++box.item_count;
            get(c).items.push_back(std::move(item));
            get(c).calls += "add ";
        };
        hooks.select = [](void* c, KingdomsListBox& box, int32_t index) {
            OA_CHECK(index == 0 && box.item_count > 0);
            box.selection = index;
            get(c).calls += "select ";
        };
        hooks.set_state = [](void* c, KingdomsButton& button, int32_t state) {
            auto& b = get(c);
            OA_CHECK(&b.control == &button && b.label == "Join");
            if (state >= 0 && state < button.state_count)
                button.state_index = state;
            b.calls += "Join=" + std::to_string(state) + " ";
            b.trace.push_back({"state", "Join", nullptr, nullptr, state});
        };
        hooks.caption = [](void* c, KingdomsStatic& target, const char* text, int32_t style) {
            auto& b = get(c);
            OA_CHECK(&target == &b.control);
            b.calls += b.label + "=" + text + " ";
            b.trace.push_back({"caption", b.label, nullptr, text, style, text});
        };
        hooks.lookup = [](void* c, const char* key) {
            get(c).trace.push_back({"lookup", key, nullptr, key});
            if (string_view(key) == "NOT_A_COMPATIBLE_VERSION")
                return get(c).version_format;
            return key;
        };
        hooks.named = [](void* c, oa_ref32 ref, const char* key) {
            OA_CHECK(ref == 27);
            get(c).asked += std::string(key) + " ";
            return string_view(get(c).source) == key;
        };
        hooks.player = [](void* c, oa_ref32 ref) -> KingdomsPlayerInfo& {
            OA_CHECK(ref == 51);
            return get(c).info;
        };
        hooks.focus = [](void* c, KingdomsWindow* edit_box) {
            OA_CHECK(get(c).label == "Name" && edit_box == &get(c).control);
            get(c).calls += "focus ";
        };
        hooks.notice = [](void* c, const char* text, int32_t kind, GameListReply action) {
            auto& b = get(c);
            b.last_kind = kind;
            b.reply = action;
            b.calls += text;
        };
        hooks.ask_address = [](void* c) { get(c).calls += "address"; };
        hooks.expansion = [](void* c) {
            get(c).calls += "expansion ";
            return get(c).available;
        };
        hooks.ask_password = [](void* c, uint16_t password) {
            OA_CHECK(password == 0x1842);
            get(c).calls += "password";
        };
        hooks.clear_launch = [](void* c) { get(c).calls += "reset "; };
        hooks.check_media = [](void* c) {
            get(c).calls += "media ";
            return get(c).available;
        };
        hooks.base_disc = [](void* c) {
            get(c).calls += "base ";
            return get(c).disc;
        };
        hooks.expansion_disc = [](void* c) -> uint8_t {
            get(c).calls += "disc ";
            return 0;
        };
        hooks.host = [](void* c) {
            OA_CHECK(get(c).options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNO");
            get(c).calls += "host";
        };
        hooks.press = [](void* c, KingdomsButton& button, uint32_t kind, int32_t x, int32_t y) {
            OA_CHECK(&button == &get(c).control && x == 39 && y == 51);
            get(c).calls += std::to_string(kind) + " ";
        };
        hooks.connected = [](void* c) { return get(c).available; };
        hooks.connect = [](void* c, int32_t mode) {
            OA_CHECK(mode == 0);
            get(c).calls += "connect";
        };
        menus.context = this;
        menus.explain_join = [](void* c,
                                uint32_t a,
                                uint32_t b,
                                uint32_t d,
                                uint32_t e,
                                uint32_t seat,
                                int32_t expansion) {
            OA_CHECK(a == 9 && b == 8 && d == 7 && e == 6 && seat == 3);
            get(c).calls += "join " + std::to_string(expansion) + " ";
            return get(c).result;
        };
        menus.open_battle = [](void* c, BattleMenu* menu, int32_t kind, int32_t flag) {
            OA_CHECK(menu == get(c).frontend.battle_menu.get() && kind == 1 && flag == 0);
            OA_CHECK(!get(c).options.text("GameOptions", "PlayerName"));
            get(c).calls += "battle";
        };
        menus.construct_menu = [](void* c, MainMenu*, const char* file, int32_t mode) {
            OA_CHECK(string_view(file) == "MainMenu1.gui" && mode == 1);
            get(c).calls += "menu ";
        };
        menus.choose_skirmish = [](void* c, MainMenu* menu) {
            OA_CHECK(menu->methods == &main_menu_methods());
            get(c).calls += "choose";
        };
    }

    void click(const char* key, uint32_t kind = 1) {
        calls.clear();
        asked.clear();
        join_classes.clear();
        trace.clear();
        source = key;
        ui_handle_game_list_clicks(list, {kind, 27});
    }

    GameRules& description() { return (*table)[rows.selection].description; }
};

// Reference cases, generated: set gnxgrjktnp, 1 case. Do not edit by hand.
enum CopyRulesBuffer : int8_t { copy_rules_target, copy_rules_row };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyRulesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyRulesCase {
    CopyRulesRef out{};
    CopyRulesRef source{};
    /// Index into copy_rules_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CopyRulesCase copy_rules_cases[] = {
    {{copy_rules_target, 0}, {copy_rules_row, 0}, 0, 14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyRulesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyRulesChange copy_rules_changes[] = {
    {copy_rules_target, 140, 0x11},
    {copy_rules_target, 142, 0x15},
    {copy_rules_target, 143, 0x33},
    {copy_rules_target, 144, 0x2e},
    {copy_rules_target, 145, 0x32},
    {copy_rules_target, 146, 0x41},
    {copy_rules_target, 147, 0x41},
    {copy_rules_target, 149, 0x42},
    {copy_rules_target, 150, 0x18},
    {copy_rules_target, 151, 0xcd},
    {copy_rules_target, 152, 0xab},
    {copy_rules_target, 153, 0x07},
    {copy_rules_target, 154, 0x4e},
    {copy_rules_target, 155, 0x08},
};
// End of reference cases gnxgrjktnp.

// Reference cases, generated: set ywmvvghqhs, 5 cases. Do not edit by hand.
enum JoinModeBuffer : int8_t { join_mode_info, join_mode_online };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JoinModeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JoinModeCase {
    JoinModeRef rule{};
    uint8_t info_bytes_per_player{};
    uint8_t info_players{};
    uint8_t online_mode{};
    uint8_t result{};
};

inline constexpr JoinModeCase join_mode_cases[] = {
    {{join_mode_info, 0}, 21u, 0u, 0u, 1u},
    {{join_mode_info, 0}, 21u, 16u, 1u, 1u},
    {{join_mode_info, 0}, 21u, 16u, 0u, 0u},
    {{join_mode_info, 0}, 22u, 16u, 1u, 0u},
    {{join_mode_info, 0}, 21u, 16u, 2u, 0u},
};
// End of reference cases ywmvvghqhs.

// Reference cases, generated: set xzssrjtspm, 1 case. Do not edit by hand.
enum NoListBuffer : int8_t { no_list_box };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NoListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NoListCase {
    NoListRef self{};
    NoListRef box_rows{};
};

inline constexpr NoListCase no_list_cases[] = {
    {{no_list_box, 0}, {-1, 0}},
};
// End of reference cases xzssrjtspm.

// Reference cases, generated: set rgyxzngryp, 1 case. Do not edit by hand.
enum NoItemsBuffer : int8_t { no_items_box, no_items_rows };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NoItemsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NoItemsCase {
    NoItemsRef self{};
    NoItemsRef box_rows{};
    int32_t rows_count{};
};

inline constexpr NoItemsCase no_items_cases[] = {
    {{no_items_box, 0}, {no_items_rows, 0}, 0},
};
// End of reference cases rgyxzngryp.

// Reference cases, generated: set twnmskgzpm, 1 case. Do not edit by hand.
enum JoinRoomBuffer : int8_t {
    join_room_box,
    join_room_rows,
    join_room_games,
    join_room_game,
    join_room_room
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JoinRoomRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JoinRoomCase {
    JoinRoomRef self{};
    JoinRoomRef box_rows{};
    JoinRoomRef box_games{};
    uint8_t game_seat{};
    /// Index into join_room_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into join_room_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr JoinRoomCase join_room_cases[] = {
    {{join_room_box, 0}, {join_room_rows, 0}, {join_room_games, 0}, 3u, 0, 1, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct JoinRoomChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr JoinRoomChange join_room_changes[] = {
    {join_room_box, 23, 0x01},
};

enum JoinRoomCalled : uint8_t {
    join_room_calls_join,
    join_room_calls_allocate,
    join_room_calls_battle,
    join_room_calls_save
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct JoinRoomCall {
    JoinRoomCalled called{};
    uint8_t argument_count{};
    JoinRoomRef arguments[6]{};
    JoinRoomRef result{};
};

inline constexpr JoinRoomCall join_room_calls[] = {
    {join_room_calls_join, 6, {{-1, 9}, {-1, 8}, {-1, 7}, {-1, 6}, {-1, 3}, {-2, 0}}, {-1, 256}},
    {join_room_calls_allocate, 1, {{-1, 436}}, {join_room_room, 0}},
    {join_room_calls_battle, 3, {{join_room_room, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {join_room_calls_save, 2, {{join_room_box, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases twnmskgzpm.

// Reference cases, generated: set njpskttptt, 1 case. Do not edit by hand.
enum AddressClickBuffer : int8_t {
    address_click_box,
    address_click_event,
    address_click_button,
    address_click_text,
    address_click_address
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddressClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddressClickCase {
    AddressClickRef self{};
    AddressClickRef click{};
    int32_t event_kind{};
    AddressClickRef event_source{};
    AddressClickRef button_name{};
    /// Index into address_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AddressClickCase address_click_cases[] = {
    {{address_click_box, 0},
     {address_click_event, 0},
     2,
     {address_click_button, 0},
     {address_click_text, 0},
     0,
     2},
};

enum AddressClickCalled : uint8_t { address_click_calls_allocate, address_click_calls_address };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddressClickCall {
    AddressClickCalled called{};
    uint8_t argument_count{};
    AddressClickRef arguments[1]{};
    AddressClickRef result{};
};

inline constexpr AddressClickCall address_click_calls[] = {
    {address_click_calls_allocate, 1, {{-1, 165}}, {address_click_address, 0}},
    {address_click_calls_address, 1, {{address_click_address, 0}}, {-1, 0}},
};
// End of reference cases njpskttptt.

void check_description() {
    Browser b;
    b.description() = rules(21, 7, 78, 8);
    KingdomsPlayerInfo copy{};
    std::memset(&copy, 0x77, sizeof copy);
    ui_copy_game_rules(copy, (*b.table)[0]);
    OA_CHECK(copy.version == 17 && copy.stored_mark == 21);
    OA_CHECK(string_view(copy.stored_text) == "3.2AA");
    OA_CHECK(copy.block_after_stored_text[0] == 0x42 && copy.block_after_stored_text[1] == 0x18);
    OA_CHECK(copy.unit_modulus_low == 0xabcd && copy.block_after_unit_modulus_low[0] == 7);
    OA_CHECK(copy.flags == 78 && copy.flags_hi == 8);
    OA_CHECK(copy.colour == 0x77 && copy.block_after_copied_word[1] == 0x77);
    for (const auto& item : copy_rules_cases) {
        // The recorded target is a whole player information block of zeros.
        KingdomsPlayerInfo expected{};
        static_assert(sizeof expected == 156);
        auto* bytes = reinterpret_cast<unsigned char*>(&expected);
        for (const auto& byte :
             std::span(copy_rules_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(byte.buffer == item.out.buffer);
            bytes[byte.offset] = byte.value;
        }
        KingdomsPlayerInfo target{};
        ui_copy_game_rules(target, (*b.table)[0]);
        OA_CHECK(std::memcmp(&target, &expected, sizeof expected) == 0);
    }
    for (const auto& item : join_mode_cases) {
        KingdomsPlayerInfo info{};
        info.stored_mark = item.info_bytes_per_player;
        info.block_after_unit_modulus_low[0] = item.info_players;
        b.online = item.online_mode;
        OA_CHECK(static_cast<int>(ui_can_join_game(info, b.hooks)) == item.result);
    }
    OA_CHECK(b.launch_reads == 4);
}

void check_rows() {
    Browser b;
    b.click("Update");
    const std::string summary =
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=7 GameStatus=Open ScriptedStatus=Yes CreonAllowed=Not Allowed ";
    OA_CHECK(
        b.calls == "search enumerate clear Line0 GameName=Game0 HostName=Host! add Line1 "
                   "GameName=Game3 HostName=Host! add select " +
                       summary + "Join=2 "
    );
    OA_CHECK(b.rows.item_count == 2 && b.rows.selection == 0 && b.control.state_index == 2);
    OA_CHECK(b.join_classes == "Button " && b.memory == "release allocate ");
    OA_CHECK(b.screen.descriptions == Browser::first_table_ref + 1);
    OA_CHECK(string_view((*b.table)[1].game) == "Game3");
    OA_CHECK(string_view((*b.table)[2].game) == "Game3");
    b.click("GameList", 1);
    OA_CHECK(b.calls == summary);
    b.click("GameList", 2);
    OA_CHECK(b.calls == summary + "1 200 " && b.join_classes == "none ");
    b.hide_join = true;
    b.click("GameList", 2);
    OA_CHECK(b.calls == summary);
    b.hide_join = false;
    b.click("GameList", 3);
    OA_CHECK(b.calls.empty());
    b.rows.selection = 1;
    b.description() = rules(21, 15, 78, 10);
    ui_describe_game_rules(b.list);
    OA_CHECK(
        b.calls == "Game=Game3 Host=Host! MapName=Coast MonarchDeath=Game Ends LOS=On Mapping=On "
                   "NumPlayers=15 GameStatus=Closed ScriptedStatus=No CreonAllowed=Allowed "
    );
    b.rows.selection = 0;
    b.description() = rules(22, 3, 2, 0);
    b.click("GameList");
    OA_CHECK(
        b.calls ==
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=On "
        "NumPlayers=3 GameStatus=3.2AA ScriptedStatus=Yes CreonAllowed=Not Allowed "
    );
    b.description() = rules(21, 16, 4, 8);
    b.click("GameList");
    OA_CHECK(
        b.calls ==
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=On Mapping=Off "
        "NumPlayers=0 GameStatus=Boneyards ScriptedStatus=Yes CreonAllowed=Allowed "
    );
    b.description() = rules(21, 1, 1, 1);
    b.hide_creon = true;
    b.click("GameList");
    OA_CHECK(
        b.calls == "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off "
                   "Mapping=Off NumPlayers=1 GameStatus=Open ScriptedStatus=Yes "
    );
    b.hide_creon = false;
    b.count = 1;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Line0 GameName=Game0 HostName=Host! add select " +
                       summary + "Join=2 "
    );
    b.reject_first = true;
    b.count = 2;
    b.click("Update");
    OA_CHECK(b.rows.item_count == 1 && string_view((*b.table)[0].game) == "Game1");
    OA_CHECK(
        b.calls ==
        "search enumerate clear Line0 GameName=Game1 HostName=Host! add select Game=Game1 "
        "Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off NumPlayers=7 "
        "GameStatus=Open ScriptedStatus=Yes CreonAllowed=Not Allowed Join=2 "
    );
    b.count = 1;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Join=0 Game= Host= MapName= MonarchDeath= LOS= Mapping= "
                   "NumPlayers= GameStatus= ScriptedStatus= CreonAllowed= "
    );
    OA_CHECK(b.join_classes == "none ");
    b.count = 0;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Join=0 Game= Host= MapName= MonarchDeath= LOS= Mapping= "
                   "NumPlayers= GameStatus= ScriptedStatus= CreonAllowed= "
    );
    OA_CHECK(b.rows.item_count == 0 && b.control.state_index == 0);
    b.click("GameList");
    OA_CHECK(b.calls.empty());
    for (const auto& item : no_items_cases) {
        b.rows.item_count = item.rows_count;
        ui_describe_game_rules(b.list);
        OA_CHECK(b.calls.empty());
    }
    for (const auto& item : no_list_cases) {
        OA_CHECK(item.box_rows.buffer == -1 && item.box_rows.offset == 0);
        b.screen.rows = 0;
        const auto descriptions = b.screen.descriptions;
        b.memory.clear();
        ui_fill_game_summary(b.list);
        OA_CHECK(b.screen.descriptions == descriptions && b.calls.empty() && b.memory.empty());
    }
    b.screen.rows = 0;
    b.click("Update");
    OA_CHECK(b.calls.empty());
}

void check_join() {
    Browser b;
    for (const auto& item : join_room_cases) {
        Browser room;
        room.game->local_seat = item.game_seat;
        room.description().flags = 78;
        room.description().flags_hi = 8;
        const auto& join = join_room_calls[item.first_call];
        OA_CHECK(join.called == join_room_calls_join);
        room.result = static_cast<int32_t>(join.result.offset);
        ui_show_join_error(room.list);
        OA_CHECK(room.calls == "join 1 battle");
        OA_CHECK(room.screen.window.close == join_room_changes[item.first_change].value);
        OA_CHECK(room.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNO");
    }
    b.click("Watch");
    OA_CHECK(b.calls.empty() && b.info.flags_hi == 0xd3);
    b.click("join");
    OA_CHECK(b.calls.empty());
    b.edit = "";
    b.click("Join");
    OA_CHECK(
        b.calls == "focus YOU_MUST_ENTER_YOUR_NAME" && b.last_kind == 1 &&
        b.reply == GameListReply::none
    );
    OA_CHECK(b.info.flags_hi == 0xd3);
    b.edit = "Z";
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME" && string_view(b.frontend.player_name) == "Z");
    b.info.flags_hi = 0xd3;
    b.edit = "ABCDEFGHIJKLMNOPQR";
    b.description().stored_mark = 3;
    b.click("Join");
    // The program's notice for the game's English text and a listed game
    // that publishes 3.2AA and 3.
    OA_CHECK(
        b.calls ==
        "You do not have a compatible version for this game.\\nYour version = 4.0BB (21).\\n"
        "Creator version = 3.2AA (3)."
    );
    OA_CHECK(b.last_kind == 1 && b.reply == GameListReply::none);
    OA_CHECK(string_view(b.frontend.player_name) == "ABCDEFGHIJKLMNOP" && b.info.flags_hi == 0xd2);
    OA_CHECK(b.asked == "Update EnterTCPIPAddress Join Watch ");
    b.source = "Watch";
    b.calls.clear();
    // Only an exact name passes the test, so Watch is never the clicked
    // control inside the Join arm; a test that answers it still sets the bit.
    b.hooks.named = [](void* c, oa_ref32, const char* key) {
        Browser::get(c).asked += std::string(key) + " ";
        return string_view(key) == "Join" || string_view(key) == "Watch";
    };
    b.info.flags_hi = 0xd2;
    b.click("Join");
    OA_CHECK(b.info.flags_hi == 0xd3);
    b.hooks.named = [](void* c, oa_ref32 ref, const char* key) {
        OA_CHECK(ref == 27);
        Browser::get(c).asked += std::string(key) + " ";
        return string_view(Browser::get(c).source) == key;
    };
    b.info.flags_hi = 0xd3;
    b.click("Join");
    OA_CHECK(b.info.flags_hi == 0xd2);
    b.version_format = "%s %u / %s %d 100%%! %q %i";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB 21 / 3.2AA 3 100%! %q %i");
    b.version_format = "%s %x %i";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB %x 21");
    b.version_format = "plain";
    b.click("Join");
    OA_CHECK(b.calls == "plain");
    b.description().stored_text[5] = 'Z';
    b.description().block_after_stored_text[0] = 0;
    b.version_format = "%s %d %s.";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB 21 3.2AAZ.");
    b.description() = rules(3, 7, 0, 0);
    b.description().stored_mark = 21;
    b.description().flags_hi = 1;
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME");
    b.description().flags_hi = 5;
    b.click("Join");
    OA_CHECK(b.calls == "password");
    b.description().flags_hi = 9;
    b.click("Join");
    OA_CHECK(b.calls == "expansion NEED_EXPANSION_TO_PLAY");
    b.description().flags_hi = 2;
    b.click("Join");
    OA_CHECK(b.calls == "GAME_LOCKED_OR_IN_PROGRESS");
    b.description().flags_hi = 0;
    b.description().block_after_unit_modulus_low[0] = 128;
    b.click("Join");
    OA_CHECK(b.calls == "GAME_LOCKED_OR_IN_PROGRESS");
    b.description().block_after_unit_modulus_low[0] = 7;
    b.description().flags_hi = 4;
    b.click("Join");
    OA_CHECK(b.calls == "password");
    b.description().flags_hi = 8;
    b.click("Join");
    OA_CHECK(b.calls == "expansion NEED_EXPANSION_TO_PLAY");
    b.calls.clear();
    ui_show_join_error(b.list);
    OA_CHECK(
        b.calls == "join 1 ERROR_JOINING_GAME" && b.last_kind == 1 &&
        b.reply == GameListReply::refresh
    );
    OA_CHECK(!b.frontend.battle_menu && !b.screen.window.close);
    b.description().flags_hi = 0;
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME");
    b.description().flags_hi = 8;
    b.available = 1;
    b.result = 256;
    b.click("Join");
    OA_CHECK(b.calls == "expansion join 1 battle" && b.screen.window.close == 1);
    OA_CHECK(b.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNO");
}

void check_routes() {
    Browser b;
    for (const auto& item : address_click_cases) {
        b.click("EnterTCPIPAddress", static_cast<uint32_t>(item.event_kind));
        const auto& last = address_click_calls[item.first_call + item.call_count - 1];
        OA_CHECK(last.called == address_click_calls_address && b.calls == "address");
    }
    b.click("Mplayer");
    OA_CHECK(b.calls == "LAUNCH_MPLAYER" && b.last_kind == 4 && b.reply == GameListReply::launch);
    b.click("Boneyards");
    OA_CHECK(
        b.calls == "NOT_CONNECTED_TO_INTERNET" && b.last_kind == 4 &&
        b.reply == GameListReply::connect
    );
    OA_CHECK(!b.screen.window.close);
    b.click("HostGame");
    OA_CHECK(b.calls == "media host");
    b.available = 1;
    b.click("HostGame");
    OA_CHECK(b.calls == "media base disc host");
    b.disc = 1;
    b.click("HostGame");
    OA_CHECK(b.calls == "media base host");
    b.click("Boneyards");
    OA_CHECK(b.calls == "connect" && b.screen.window.close == 1);
    Browser back;
    back.click("MainMenu");
    OA_CHECK(back.calls == "reset menu choose" && back.screen.window.close == 1);
    OA_CHECK(back.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNO");
}

// Reference cases, generated: set pkkjrxtmjs, 1 case. Do not edit by hand.
enum FillNoneBuffer : int8_t {
    fill_none_screen,
    fill_none_rows,
    fill_none_old,
    fill_none_games,
    fill_none_join,
    fill_none_label,
    fill_none_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillNoneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillNoneCase {
    const char* name{};
    FillNoneRef self{};
    FillNoneRef screen_rows{};
    FillNoneRef screen_descriptions{};
    FillNoneRef label_methods{};
    uint32_t methods_set{};
    bool current_written{};
    uint32_t current_after{};
    /// Index into fill_none_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_none_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillNoneCase fill_none_cases[] = {
    {"all rejected",
     {fill_none_screen, 0},
     {fill_none_rows, 0},
     {fill_none_old, 0},
     {fill_none_methods, 0},
     4198400u,
     false,
     0,
     0,
     37,
     0,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillNoneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillNoneChange fill_none_changes[] = {
    {fill_none_screen, 330, 0x14}, {fill_none_games, 180, 0x47}, {fill_none_games, 181, 0x61},
    {fill_none_games, 182, 0x6d},  {fill_none_games, 183, 0x65}, {fill_none_games, 184, 0x32},
    {fill_none_games, 196, 0x48},  {fill_none_games, 197, 0x6f}, {fill_none_games, 198, 0x73},
    {fill_none_games, 199, 0x74},  {fill_none_games, 200, 0x21}, {fill_none_games, 344, 0x12},
    {fill_none_games, 346, 0x15},  {fill_none_games, 572, 0x47}, {fill_none_games, 573, 0x61},
    {fill_none_games, 574, 0x6d},  {fill_none_games, 575, 0x65}, {fill_none_games, 576, 0x32},
    {fill_none_games, 588, 0x48},  {fill_none_games, 589, 0x6f}, {fill_none_games, 590, 0x73},
    {fill_none_games, 591, 0x74},  {fill_none_games, 592, 0x21}, {fill_none_games, 736, 0x12},
    {fill_none_games, 738, 0x15},  {fill_none_games, 964, 0x47}, {fill_none_games, 965, 0x61},
    {fill_none_games, 966, 0x6d},  {fill_none_games, 967, 0x65}, {fill_none_games, 968, 0x32},
    {fill_none_games, 980, 0x48},  {fill_none_games, 981, 0x6f}, {fill_none_games, 982, 0x73},
    {fill_none_games, 983, 0x74},  {fill_none_games, 984, 0x21}, {fill_none_games, 1128, 0x12},
    {fill_none_games, 1130, 0x15},
};

enum FillNoneCalled : uint8_t {
    fill_none_calls_search,
    fill_none_calls_release_named,
    fill_none_calls_allocate_named,
    fill_none_calls_enumerate,
    fill_none_calls_clear,
    fill_none_calls_join_version,
    fill_none_calls_find,
    fill_none_calls_set_state,
    fill_none_calls_set_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillNoneCall {
    FillNoneCalled called{};
    uint8_t argument_count{};
    FillNoneRef arguments[3]{};
    FillNoneRef result{};
};

inline constexpr FillNoneCall fill_none_calls[] = {
    {fill_none_calls_search, 1, {{fill_none_screen, 0}}, {-1, 0}},
    {fill_none_calls_release_named, 1, {{fill_none_old, 0}}, {-1, 0}},
    {fill_none_calls_allocate_named, 2, {{-3, 0}, {-1, 100352}}, {fill_none_games, 0}},
    {fill_none_calls_enumerate, 3, {{-1, 268531304}, {fill_none_games, 0}, {-1, 0}}, {-1, 3}},
    {fill_none_calls_clear, 1, {{fill_none_rows, 0}}, {-1, 0}},
    {fill_none_calls_join_version, 0, {}, {-1, 17}},
    {fill_none_calls_join_version, 0, {}, {-1, 17}},
    {fill_none_calls_join_version, 0, {}, {-1, 17}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-1, 0}}, {fill_none_join, 0}},
    {fill_none_calls_set_state, 2, {{fill_none_join, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_none_calls_find, 3, {{fill_none_screen, 0}, {-3, 0}, {-3, 0}}, {fill_none_label, 0}},
    {fill_none_calls_set_caption, 3, {{fill_none_label, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pkkjrxtmjs.

// Reference cases, generated: set wvtxmyrphr, 5 cases. Do not edit by hand.
enum DescribeOneBuffer : int8_t {
    describe_one_screen,
    describe_one_rows,
    describe_one_games,
    describe_one_online,
    describe_one_label,
    describe_one_methods,
    describe_one_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DescribeOneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DescribeOneCase {
    const char* name{};
    DescribeOneRef self{};
    DescribeOneRef screen_rows{};
    DescribeOneRef screen_descriptions{};
    int32_t rows_count{};
    uint8_t online_mode{};
    DescribeOneRef label_methods{};
    uint32_t methods_set{};
    /// Index into describe_one_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DescribeOneCase describe_one_cases[] = {
    {"open game",
     {describe_one_screen, 0},
     {describe_one_rows, 0},
     {describe_one_games, 0},
     2,
     0u,
     {describe_one_methods, 0},
     4198400u,
     0,
     27},
    {"online game",
     {describe_one_screen, 0},
     {describe_one_rows, 0},
     {describe_one_games, 0},
     2,
     0u,
     {describe_one_methods, 0},
     4198400u,
     27,
     27},
    {"other version",
     {describe_one_screen, 0},
     {describe_one_rows, 0},
     {describe_one_games, 0},
     2,
     0u,
     {describe_one_methods, 0},
     4198400u,
     54,
     26},
    {"closed game",
     {describe_one_screen, 0},
     {describe_one_rows, 0},
     {describe_one_games, 0},
     2,
     0u,
     {describe_one_methods, 0},
     4198400u,
     80,
     27},
    {"other launch",
     {describe_one_screen, 0},
     {describe_one_rows, 0},
     {describe_one_games, 0},
     2,
     1u,
     {describe_one_methods, 0},
     4198400u,
     107,
     26},
};

enum DescribeOneCalled : uint8_t {
    describe_one_calls_selection,
    describe_one_calls_find,
    describe_one_calls_lookup,
    describe_one_calls_set_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DescribeOneCall {
    DescribeOneCalled called{};
    uint8_t argument_count{};
    DescribeOneRef arguments[3]{};
    DescribeOneRef result{};
};

inline constexpr DescribeOneCall describe_one_calls[] = {
    {describe_one_calls_selection, 1, {{describe_one_rows, 0}}, {-1, 1}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 572}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 588}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 604}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_selection, 1, {{describe_one_rows, 0}}, {-1, 1}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 572}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 588}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 604}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_selection, 1, {{describe_one_rows, 0}}, {-1, 1}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 572}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 588}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 604}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_selection, 1, {{describe_one_rows, 0}}, {-1, 1}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 572}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 588}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 604}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_selection, 1, {{describe_one_rows, 0}}, {-1, 1}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 572}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 588}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_games, 604}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_set_caption, 3, {{describe_one_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
    {describe_one_calls_find,
     3,
     {{describe_one_screen, 0}, {-3, 0}, {-3, 0}},
     {describe_one_label, 0}},
    {describe_one_calls_lookup, 1, {{-3, 0}}, {describe_one_text, 0}},
    {describe_one_calls_set_caption,
     3,
     {{describe_one_label, 0}, {describe_one_text, 0}, {-1, 1}},
     {-1, 0}},
};
// End of reference cases wvtxmyrphr.

// Reference cases, generated: set vgzyzrhmgq, 3 cases. Do not edit by hand.
enum HostClickBuffer : int8_t {
    host_click_screen,
    host_click_event,
    host_click_button,
    host_click_form
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostClickCase {
    const char* name{};
    HostClickRef self{};
    HostClickRef click{};
    int32_t event_kind{};
    HostClickRef event_source{};
    /// Index into host_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HostClickCase host_click_cases[] = {
    {"no disc check",
     {host_click_screen, 0},
     {host_click_event, 0},
     1,
     {host_click_button, 0},
     0,
     9},
    {"base disc found",
     {host_click_screen, 0},
     {host_click_event, 0},
     1,
     {host_click_button, 0},
     9,
     10},
    {"base disc missing",
     {host_click_screen, 0},
     {host_click_event, 0},
     1,
     {host_click_button, 0},
     19,
     11},
};

enum HostClickCalled : uint8_t {
    host_click_calls_named,
    host_click_calls_media,
    host_click_calls_base_disc,
    host_click_calls_expansion_disc,
    host_click_calls_save_name,
    host_click_calls_allocate,
    host_click_calls_host_form
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostClickCall {
    HostClickCalled called{};
    uint8_t argument_count{};
    HostClickRef arguments[2]{};
    HostClickRef result{};
};

inline constexpr HostClickCall host_click_calls[] = {
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 1}},
    {host_click_calls_media, 0, {}, {-1, 0}},
    {host_click_calls_save_name, 2, {{host_click_screen, 0}, {-1, 0}}, {-1, 0}},
    {host_click_calls_allocate, 1, {{-1, 177}}, {host_click_form, 0}},
    {host_click_calls_host_form, 1, {{host_click_form, 0}}, {host_click_form, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 1}},
    {host_click_calls_media, 0, {}, {-1, 1}},
    {host_click_calls_base_disc, 0, {}, {-1, 1}},
    {host_click_calls_save_name, 2, {{host_click_screen, 0}, {-1, 0}}, {-1, 0}},
    {host_click_calls_allocate, 1, {{-1, 177}}, {host_click_form, 0}},
    {host_click_calls_host_form, 1, {{host_click_form, 0}}, {host_click_form, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 0}},
    {host_click_calls_named, 2, {{host_click_button, 0}, {-3, 0}}, {-1, 1}},
    {host_click_calls_media, 0, {}, {-1, 1}},
    {host_click_calls_base_disc, 0, {}, {-1, 0}},
    {host_click_calls_expansion_disc, 0, {}, {-1, 0}},
    {host_click_calls_save_name, 2, {{host_click_screen, 0}, {-1, 0}}, {-1, 0}},
    {host_click_calls_allocate, 1, {{-1, 177}}, {host_click_form, 0}},
    {host_click_calls_host_form, 1, {{host_click_form, 0}}, {host_click_form, 0}},
};
// End of reference cases vgzyzrhmgq.

/// A listed game as the recorded enumeration wrote it.
ListedGame listed_row(uint16_t version, uint8_t mark, const char* name) {
    ListedGame row{};
    std::memcpy(row.game, name, std::strlen(name) + 1);
    std::memcpy(row.host, "Host!", sizeof "Host!");
    row.description.version = version;
    row.description.stored_mark = mark;
    return row;
}

// Three listed games, all rejected: the table closes up over each one and
// the ten summary labels are blanked.
void check_fill_replay() {
    constexpr const char* blanked[] = {
        "Game",
        "Host",
        "MapName",
        "MonarchDeath",
        "LOS",
        "Mapping",
        "NumPlayers",
        "GameStatus",
        "ScriptedStatus",
        "CreonAllowed"
    };
    for (const auto& item : fill_none_cases) {
        Browser b;
        b.listed = {
            listed_row(18, 21, "Game0"), listed_row(17, 22, "Game1"), listed_row(18, 21, "Game2")
        };
        b.trace.clear();
        ui_fill_game_summary(b.list);
        std::vector<uint8_t> expected(4 * sizeof(ListedGame));
        bool descriptions_written = false;
        for (const auto& byte :
             std::span(fill_none_changes).subspan(item.first_change, item.change_count)) {
            if (byte.buffer == fill_none_games)
                expected[byte.offset] = byte.value;
            descriptions_written |= byte.buffer == fill_none_screen && byte.offset >= 0x149;
        }
        OA_CHECK(std::memcmp(b.table->data(), expected.data(), expected.size()) == 0);
        OA_CHECK(descriptions_written && b.screen.descriptions == Browser::first_table_ref + 1);
        std::size_t next = 0;
        std::size_t label = 0;
        for (const auto& call :
             std::span(fill_none_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == fill_none_calls_join_version)
                continue;
            OA_CHECK(next < b.trace.size());
            if (next >= b.trace.size())
                break;
            const auto& seen = b.trace[next++];
            switch (call.called) {
            case fill_none_calls_search:
                OA_CHECK(seen.service == "search");
                break;
            case fill_none_calls_release_named:
                OA_CHECK(seen.service == "release");
                break;
            case fill_none_calls_allocate_named:
                OA_CHECK(seen.service == "allocate");
                OA_CHECK(call.arguments[1].offset == sizeof(GameDescriptions));
                break;
            case fill_none_calls_enumerate:
                OA_CHECK(seen.service == "enumerate" && call.arguments[2].offset == 0);
                break;
            case fill_none_calls_clear:
                OA_CHECK(seen.service == "clear");
                break;
            case fill_none_calls_find:
                OA_CHECK(seen.service == "find");
                if (call.arguments[2].buffer == -1) {
                    OA_CHECK(seen.name == "Join" && seen.kind == nullptr);
                } else {
                    OA_CHECK(label < std::size(blanked) && seen.name == blanked[label++]);
                    OA_CHECK(seen.kind && string_view(seen.kind) == "Static");
                }
                break;
            case fill_none_calls_set_state:
                OA_CHECK(seen.service == "state" && seen.style == call.arguments[1].offset);
                break;
            case fill_none_calls_set_caption:
                OA_CHECK(seen.service == "caption" && string_view(seen.text).empty());
                OA_CHECK(seen.style == call.arguments[2].offset);
                break;
            case fill_none_calls_join_version:
                break;
            }
        }
        OA_CHECK(next == b.trace.size() && label == std::size(blanked));
    }
}

// One selected game: the order of the controls, the text each gets and the
// style. The texts the program wrote on its own stack are stated as it
// wrote them for each case.
void check_describe_replay() {
    const GameRules published[] = {
        rules(21, 0x07, 0x4e, 0x08),
        rules(21, 0x13, 0x00, 0x02),
        rules(22, 0x0f, 0x40, 0x06),
        rules(21, 0x05, 0x30, 0x02),
        rules(21, 0x05, 0x30, 0x02)
    };
    const std::vector<string_view> stack_texts[] = {
        {"7"}, {"3"}, {"15", "3.2AA"}, {"5"}, {"5", "3.2AA"}
    };
    const char* summaries[] = {
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Ends LOS=On Mapping=On "
        "NumPlayers=7 GameStatus=Open ScriptedStatus=No CreonAllowed=Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=3 GameStatus=Boneyards ScriptedStatus=Yes CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=15 GameStatus=3.2AA ScriptedStatus=No CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=5 GameStatus=Closed ScriptedStatus=Yes CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=5 GameStatus=3.2AA ScriptedStatus=Yes CreonAllowed=Not Allowed "
    };
    for (std::size_t i = 0; i < std::size(describe_one_cases); ++i) {
        const auto& item = describe_one_cases[i];
        Browser b;
        b.rows.item_count = item.rows_count;
        b.rows.selection = 1;
        auto& row = (*b.table)[1];
        row = example();
        std::memcpy(row.game, "Game1", sizeof "Game1");
        row.description = published[i];
        b.online = item.online_mode;
        b.calls.clear();
        b.trace.clear();
        ui_describe_game_rules(b.list);
        OA_CHECK(b.calls == summaries[i]);
        std::size_t next = 0;
        std::size_t stack = 0;
        const char* looked_up = nullptr;
        for (const auto& call :
             std::span(describe_one_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == describe_one_calls_selection) {
                OA_CHECK(call.result.offset == b.rows.selection);
                continue;
            }
            OA_CHECK(next < b.trace.size());
            if (next >= b.trace.size())
                break;
            const auto& seen = b.trace[next++];
            switch (call.called) {
            case describe_one_calls_find:
                OA_CHECK(seen.service == "find" && seen.kind && string_view(seen.kind) == "Static");
                break;
            case describe_one_calls_lookup:
                OA_CHECK(seen.service == "lookup");
                looked_up = seen.text;
                break;
            case describe_one_calls_set_caption: {
                OA_CHECK(seen.service == "caption" && seen.style == call.arguments[2].offset);
                const auto& text = call.arguments[1];
                if (text.buffer == describe_one_games) {
                    const auto* table = reinterpret_cast<const char*>(b.table->data());
                    OA_CHECK(seen.text == table + text.offset);
                } else if (text.buffer == describe_one_text) {
                    OA_CHECK(seen.text == looked_up);
                } else {
                    OA_CHECK(text.buffer == -2 && stack < stack_texts[i].size());
                    if (stack < stack_texts[i].size())
                        OA_CHECK(seen.copied == stack_texts[i][stack]);
                    ++stack;
                }
                break;
            }
            case describe_one_calls_selection:
                break;
            }
        }
        OA_CHECK(next == b.trace.size() && stack == stack_texts[i].size());
    }
}

// The host button: the disc checks in the program's order and conditions,
// then the name saved and the form opened.
void check_host_replay() {
    for (const auto& item : host_click_cases) {
        Browser b;
        std::string expected;
        std::size_t asked = 0;
        for (const auto& call :
             std::span(host_click_calls).subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case host_click_calls_named:
                ++asked;
                break;
            case host_click_calls_media:
                b.available = static_cast<uint8_t>(call.result.offset);
                expected += "media ";
                break;
            case host_click_calls_base_disc:
                b.disc = static_cast<uint8_t>(call.result.offset);
                expected += "base ";
                break;
            case host_click_calls_expansion_disc:
                expected += "disc ";
                break;
            case host_click_calls_save_name:
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 0);
                break;
            case host_click_calls_host_form:
                expected += "host";
                break;
            case host_click_calls_allocate:
                break;
            }
        }
        b.click("HostGame", static_cast<uint32_t>(item.event_kind));
        OA_CHECK(b.calls == expected);
        OA_CHECK(asked == 5 && b.asked == "Update EnterTCPIPAddress Join MainMenu HostGame ");
    }
}

// The game's own English text, read from the installed game when there is one.
void check_installed_version_text() {
    const auto folder = oa::test::kingdoms_game_directory();
    if (folder.empty()) {
        std::puts("skip: the installed version notice needs OA_KINGDOMS_GAME_DIR");
        return;
    }
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read_if_present("translate/messages.tdf");
    OA_CHECK(file.has_value());
    if (!file)
        return;
    const std::string text(file->bytes.begin(), file->bytes.end());
    const std::string key = "NOT_A_COMPATIBLE_VERSION";
    const auto at = text.find(key);
    OA_CHECK(at != std::string::npos);
    if (at == std::string::npos)
        return;
    auto start = text.find('=', at + key.size());
    const auto end = text.find(';', start);
    OA_CHECK(start != std::string::npos && end != std::string::npos);
    if (start == std::string::npos || end == std::string::npos)
        return;
    ++start;
    while (start < end && (text[start] == ' ' || text[start] == '\t'))
        ++start;
    const std::string format = text.substr(start, end - start);
    OA_CHECK(format == english_version_text);
    Browser b;
    b.version_format = format.c_str();
    b.description().stored_mark = 3;
    b.click("Join");
    OA_CHECK(
        b.calls ==
        "You do not have a compatible version for this game.\\nYour version = 4.0BB (21).\\n"
        "Creator version = 3.2AA (3)."
    );
}

} // namespace browser_tests

#ifndef _WIN32
void expect_named_end(string_view name) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        oa::kingdoms::ui::frontend::not_implemented(name);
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
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

void check_profiles();
void check_screens();
void check_options();
void check_startup();
void check_dialogs();

int main() {
    const auto messages = oa::kingdoms::ui::frontend::messages::not_implemented_routines();
    const auto profiles = oa::kingdoms::ui::frontend::profiles::not_implemented_routines();
    const auto screens = oa::kingdoms::ui::frontend::screens::not_implemented_routines();
    const auto options = oa::kingdoms::ui::frontend::options::not_implemented_routines();
    std::printf(
        "not implemented %zu\n", messages.size() + profiles.size() + screens.size() + options.size()
    );
    OA_CHECK(messages.empty());
    check_box();
    check_wait();
    check_player_options();
    browser_tests::check_description();
    browser_tests::check_rows();
    browser_tests::check_join();
    browser_tests::check_routes();
    browser_tests::check_fill_replay();
    browser_tests::check_describe_replay();
    browser_tests::check_host_replay();
    browser_tests::check_installed_version_text();
    check_profiles();
    check_screens();
    check_options();
#ifdef __linux__
    // The remaining cases deliberately abort child processes. Keep the
    // kernel from sending their core images to the desktop crash reporter.
    pthread_atfork(nullptr, nullptr, [] { prctl(PR_SET_DUMPABLE, 0); });
#endif
    check_startup();
    check_dialogs();
#ifndef _WIN32
    expect_named_end("ui_open_map_chooser");
    expect_named_end("ui_submit_help_line");
    expect_named_end("ui_bind_visual_options");
#endif
    return oa::test::check_exit_status();
}
