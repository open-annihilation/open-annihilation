// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercises the console line's placement, its keys and typed unit selection.

#include "oa/kingdoms/ui/console.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/ui/toolkit/operations.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::ui::console::ConsoleDialog;
using oa::kingdoms::ui::console::ConsoleKeyEvent;
using oa::kingdoms::ui::console::DialogHooks;
using oa::kingdoms::ui::console::SelectHooks;
using oa::kingdoms::ui::console::UnitMask;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/console/tests/cases/dialog_test.txt"};

enum PlacementBuffer : int8_t { placement_dialog, placement_desktop, placement_parent, placement_children, placement_child };

struct PlacementCase {
    const char* name{};
    oa::test::Ref window{};
    int32_t dialog_left{};
    int32_t dialog_top{};
    int32_t dialog_width{};
    int32_t dialog_height{};
    oa::test::Ref dialog_parent{};
    oa::test::Ref dialog_begin{};
    oa::test::Ref dialog_end{};
    int32_t desktop_width{};
    int32_t desktop_height{};
    int32_t parent_left{};
    int32_t parent_top{};
    int32_t parent_width{};
    int32_t parent_height{};
    oa::test::Ref children_first{};
    int32_t child_left{};
    int32_t child_top{};
    int32_t child_width{};
    int32_t child_height{};
    oa::test::Ref child_parent{};
    oa::test::Ref screen{};
    int32_t result{};
    /// Index into placement_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& placement_cases = reference_file.cases<PlacementCase, 7>("placement");
inline const auto& placement_changes = reference_file.changes<21>("placement");

enum SelectionBuffer : int8_t { selection_tokens, selection_first, selection_second, selection_storage, selection_mask };

struct SelectionCase {
    const char* name{};
    oa::test::Ref source{};
    int32_t add{};
    int32_t screen{};
    /// Index into selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectionCalled : uint8_t { selection_calls_count, selection_calls_word, selection_calls_expression, selection_calls_definition, selection_calls_category, selection_calls_apply, selection_calls_allocate, selection_calls_free, selection_calls_compile_expression, selection_calls_compile_name };
using SelectionCall = oa::test::Call<SelectionCalled, 3>;

inline const auto& selection_cases = reference_file.cases<SelectionCase, 5>("selection");
inline const auto& selection_calls = reference_file.calls<SelectionCalled, 3, 49>("selection");

enum KeypressBuffer : int8_t { keypress_dialog, keypress_event, keypress_control };

struct KeypressCase {
    const char* name{};
    oa::test::Ref window{};
    oa::test::Ref key{};
    oa::test::Ref dialog_edit{};
    int32_t event_code{};
    int32_t result{};
    /// Index into keypress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KeypressCalled : uint8_t { keypress_calls_focus, keypress_calls_close, keypress_calls_other };

inline const auto& keypress_cases = reference_file.cases<KeypressCase, 4>("keypress");
inline const auto& keypress_calls = reference_file.calls<KeypressCalled, 2, 4>("keypress");

enum SubmitBuffer : int8_t { submit_dialog, submit_event, submit_control, submit_game, submit_line };

struct SubmitCase {
    const char* name{};
    oa::test::Ref window{};
    oa::test::Ref key{};
    oa::test::Ref dialog_edit{};
    uint8_t dialog_command[10]{};
    uint8_t dialog_chat[10]{};
    int32_t event_code{};
    uint8_t game_seat{};
    uint16_t game_link{};
    oa::test::Ref current{};
    oa::test::Ref copy_line{};
    int32_t result{};
    /// Index into submit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SubmitCalled : uint8_t { submit_calls_close, submit_calls_read_line, submit_calls_copy, submit_calls_send, submit_calls_dispatch };

inline const auto& submit_cases = reference_file.cases<SubmitCase, 22>("submit");
inline const auto& submit_calls = reference_file.calls<SubmitCalled, 5, 89>("submit");

// clang-format on

/// Pointed-to bytes recorded with the calls, in case order.
struct SelectionBytes {
    const char* first{};
    const char* second{};
    const char* text{};
    UnitMask compiled;
    UnitMask applied;
};

constexpr SelectionBytes selection_bytes[] = {
    {"alpha",
     "beta",
     "alpha beta",
     {{0x36251403u,
       0x7a695847u,
       0xbead9c8bu,
       0x02f1e0cfu,
       0x46352413u,
       0x8a796857u,
       0xcebdac9bu,
       0x1201f0dfu,
       0x56453423u,
       0x9a897867u,
       0xdecdbcabu,
       0x221100efu,
       0x66554433u,
       0xaa998877u,
       0xeeddccbbu,
       0x322110ffu}},
     {{0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x53423120u,
       0x97867564u,
       0xdbcab9a8u,
       0x1f0efdecu,
       0x63524130u,
       0xa7968574u,
       0xebdac9b8u,
       0x2f1e0dfcu,
       0x73625140u,
       0xb7a69584u,
       0xfbead9c8u,
       0x3f2e1d0cu,
       0x83726150u,
       0xc7b6a594u,
       0x0bfae9d8u,
       0x4f3e2d1cu}},
     {{0x53423120u,
       0x97867564u,
       0xdbcab9a8u,
       0x1f0efdecu,
       0x63524130u,
       0xa7968574u,
       0xebdac9b8u,
       0x2f1e0dfcu,
       0x73625140u,
       0xb7a69584u,
       0xfbead9c8u,
       0x3f2e1d0cu,
       0x83726150u,
       0xc7b6a594u,
       0x0bfae9d8u,
       0x4f3e2d1cu}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x705f4e3du,
       0xb4a39281u,
       0xf8e7d6c5u,
       0x3c2b1a09u,
       0x806f5e4du,
       0xc4b3a291u,
       0x08f7e6d5u,
       0x4c3b2a19u,
       0x907f6e5du,
       0xd4c3b2a1u,
       0x1807f6e5u,
       0x5c4b3a29u,
       0xa08f7e6du,
       0xe4d3c2b1u,
       0x281706f5u,
       0x6c5b4a39u}},
     {{0x705f4e3du,
       0xb4a39281u,
       0xf8e7d6c5u,
       0x3c2b1a09u,
       0x806f5e4du,
       0xc4b3a291u,
       0x08f7e6d5u,
       0x4c3b2a19u,
       0x907f6e5du,
       0xd4c3b2a1u,
       0x1807f6e5u,
       0x5c4b3a29u,
       0xa08f7e6du,
       0xe4d3c2b1u,
       0x281706f5u,
       0x6c5b4a39u}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x8d7c6b5au,
       0xd1c0af9eu,
       0x1504f3e2u,
       0x59483726u,
       0x9d8c7b6au,
       0xe1d0bfaeu,
       0x251403f2u,
       0x69584736u,
       0xad9c8b7au,
       0xf1e0cfbeu,
       0x35241302u,
       0x79685746u,
       0xbdac9b8au,
       0x01f0dfceu,
       0x45342312u,
       0x89786756u}},
     {{0x8d7c6b5au,
       0xd1c0af9eu,
       0x1504f3e2u,
       0x59483726u,
       0x9d8c7b6au,
       0xe1d0bfaeu,
       0x251403f2u,
       0x69584736u,
       0xad9c8b7au,
       0xf1e0cfbeu,
       0x35241302u,
       0x79685746u,
       0xbdac9b8au,
       0x01f0dfceu,
       0x45342312u,
       0x89786756u}}},
    {"alpha",
     "beta",
     "",
     {{0xaa998877u,
       0xeeddccbbu,
       0x322110ffu,
       0x76655443u,
       0xbaa99887u,
       0xfeeddccbu,
       0x4231200fu,
       0x86756453u,
       0xcab9a897u,
       0x0efdecdbu,
       0x5241301fu,
       0x96857463u,
       0xdac9b8a7u,
       0x1e0dfcebu,
       0x6251402fu,
       0xa6958473u}},
     {{0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u}}},
};
static_assert(oa::test::row_count<decltype(selection_cases)> == std::size(selection_bytes));

/// Text at copy, dispatch and delivery, and the ten bytes read by delivery.
struct LineBytes {
    const char* input{};
    const char* command{};
    const char* sent{};
    std::array<uint8_t, 10> recipients;
};

constexpr LineBytes line_bytes[] = {
    {"hello", nullptr, "hello", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"hello", nullptr, nullptr, {}},
    {"hello", nullptr, "hello", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"+page", "page", nullptr, {}},
    {"+PAGE", "PAGE", nullptr, {}},
    {"+Page extra", "Page extra", nullptr, {}},
    {"+p", "p", nullptr, {}},
    {"+p down", "p down", nullptr, {}},
    {"+pagex", "pagex", "+pagex", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"+pX", "pX", "+pX", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"+", "", "+", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"   hi", nullptr, "hi", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {" ", nullptr, "", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"+xage extra", "xage extra", "+xage extra", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"  +x down", "x down", "+x down", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbb",
     nullptr,
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
     {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"", nullptr, nullptr, {}},
    {"+page", "page", nullptr, {}},
    {" +P up", "P up", nullptr, {}},
    {"+pAge X", "pAge X", nullptr, {}},
    {"+x", "x", nullptr, {}},
    {"+page\t", "page\t", "+page\t", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
};
static_assert(oa::test::row_count<decltype(submit_cases)> == std::size(line_bytes));
namespace gui = oa::kingdoms::ui::gui;
namespace console = oa::kingdoms::ui::console;
namespace gui = oa::kingdoms::ui::gui;
using oa::kingdoms::oa_ref32;

struct Windows {
    ConsoleDialog dialog{};
    oa::kingdoms::KingdomsWindow parent{};
    oa::kingdoms::KingdomsWindow child{};
    oa::kingdoms::KingdomsUiBlock desktop{};
    oa_ref32 entry{};
    // The vector's first occupied entry straddles a change in the upper result bytes.
    static constexpr oa_ref32 children = 0x38001300;

    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& w = *static_cast<Windows*>(context);
        switch (ref) {
        case 1:
            return reinterpret_cast<uint8_t*>(&w.desktop);
        case 2:
            return reinterpret_cast<uint8_t*>(&w.parent);
        case 3:
            return reinterpret_cast<uint8_t*>(&w.dialog);
        case 4:
            return reinterpret_cast<uint8_t*>(&w.child);
        case children + 252:
            return reinterpret_cast<uint8_t*>(&w.entry);
        default:
            OA_CHECK(false);
            return nullptr;
        }
    }
};

void check_placement() {
    constexpr int32_t margin = 5;
    for (const auto& c : placement_cases) {
        Windows w{};
        auto& window = w.dialog.window;
        window.left = c.dialog_left;
        window.top = c.dialog_top;
        window.width = c.dialog_width;
        window.height = c.dialog_height;
        window.parent = c.dialog_parent.buffer == placement_parent ? 2 : 0;
        if (c.dialog_begin.buffer == placement_children) {
            window.children_begin =
                Windows::children + static_cast<oa_ref32>(c.dialog_begin.offset);
            window.children_end = Windows::children + static_cast<oa_ref32>(c.dialog_end.offset);
        }
        w.entry = c.children_first.buffer == placement_child ? 4 : 0;
        w.child.parent = c.child_parent.buffer == placement_dialog ? 3 : 0;
        w.child.left = c.child_left;
        w.child.top = c.child_top;
        w.child.width = c.child_width;
        w.child.height = c.child_height;
        w.parent.left = c.parent_left;
        w.parent.top = c.parent_top;
        w.parent.width = c.parent_width;
        w.parent.height = c.parent_height;
        w.desktop.leading[gui::toolkit_rules::desktop_width_word] = c.desktop_width;
        w.desktop.leading[gui::toolkit_rules::desktop_height_word] = c.desktop_height;
        auto expected = w;
        for (uint32_t j = 0; j < c.change_count; ++j) {
            const auto change = placement_changes[c.first_change + j];
            OA_CHECK(change.buffer == placement_dialog || change.buffer == placement_child);
            auto* bytes = Windows::bytes(&expected, change.buffer == placement_dialog ? 3 : 4);
            bytes[change.offset] = change.value;
        }
        gui::ToolkitStore store{};
        store.context = &w;
        store.bytes = Windows::bytes;
        const gui::ToolkitAccess access(store, {}, 1);
        OA_CHECK(access.desktop_height() == c.desktop_height);
        const int32_t top = console::console_dialog_bottom_y(c.desktop_height, c.dialog_height);
        oa::ui::toolkit::ops::window_move_to(&window, 0, top, margin, access);
        OA_CHECK(std::memcmp(&w.dialog, &expected.dialog, sizeof w.dialog) == 0);
        OA_CHECK(std::memcmp(&w.child, &expected.child, sizeof w.child) == 0);
        OA_CHECK(std::memcmp(&w.parent, &expected.parent, sizeof w.parent) == 0);
        OA_CHECK(std::memcmp(&w.desktop, &expected.desktop, sizeof w.desktop) == 0);
        OA_CHECK(w.entry == expected.entry);
    }
}

struct Selection {
    const SelectionBytes& bytes;
    std::span<const SelectionCall> calls;
    int tokens{};
    int names{};
    UnitMask applied{};
    int applies{};

    static Selection& from(void* context) { return *static_cast<Selection*>(context); }

    SelectionCall take(SelectionCalled kind) {
        // The local string owns its storage. Only its allocator calls are internal.
        while (!calls.empty() && (calls.front().called == selection_calls_allocate ||
                                  calls.front().called == selection_calls_free)) {
            calls = calls.subspan(1);
        }
        if (calls.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    SelectionCall parse(SelectionCalled kind, const char* text) {
        const std::string copy(text);
        OA_CHECK(copy == bytes.text);
        return take(kind);
    }

    SelectHooks hooks() {
        SelectHooks h{};
        h.context = this;
        h.token_count = [](void* context, const void* source) {
            auto& s = from(context);
            OA_CHECK(source == &s.tokens);
            return static_cast<int32_t>(s.take(selection_calls_count).result.offset);
        };
        h.token_word = [](void* context, const void* source, int32_t index, const void* fallback) {
            auto& s = from(context);
            OA_CHECK(source == &s.tokens && fallback == &s.names);
            const auto call = s.take(selection_calls_word);
            OA_CHECK(index == call.arguments[1].offset);
            return call.result.buffer == selection_first ? s.bytes.first : s.bytes.second;
        };
        h.has_operator = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_expression, text).result.offset
            );
        };
        h.is_definition = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_definition, text).result.offset
            );
        };
        h.is_category = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_category, text).result.offset
            );
        };
        h.compile_expression = [](void* context, const char* text) {
            auto& s = from(context);
            OA_CHECK(
                s.parse(selection_calls_compile_expression, text).result.buffer == selection_mask
            );
            return s.bytes.compiled;
        };
        h.compile_name = [](void* context, const char* text) {
            auto& s = from(context);
            OA_CHECK(s.parse(selection_calls_compile_name, text).result.buffer == selection_mask);
            return s.bytes.compiled;
        };
        h.apply_mask = [](void* context, const UnitMask& mask, int32_t add, int32_t screen) {
            auto& s = from(context);
            const auto call = s.take(selection_calls_apply);
            OA_CHECK(add == call.arguments[1].offset && screen == call.arguments[2].offset);
            s.applied = mask;
            ++s.applies;
        };
        return h;
    }
};

void check_select() {
    for (std::size_t i = 0; i < std::size(selection_cases); ++i) {
        const auto& c = selection_cases[i];
        Selection selection{
            selection_bytes[i], std::span(selection_calls).subspan(c.first_call, c.call_count)
        };
        console::console_select_unit_mask(
            &selection.tokens, c.add, c.screen, &selection.names, selection.hooks()
        );
        OA_CHECK(selection.applies == 1);
        OA_CHECK(
            std::memcmp(&selection.applied, &selection_bytes[i].applied, sizeof(UnitMask)) == 0
        );
        OA_CHECK(
            selection.calls.empty() ||
            (selection.calls.size() == 1 && selection.calls.front().called == selection_calls_free)
        );
    }
}

struct Keys {
    ConsoleDialog dialog{};
    ConsoleKeyEvent event{};
    const char* line{};
    std::vector<KeypressCalled> keys{};
    std::vector<SubmitCalled> submit{};
    std::string command{};
    std::string sent{};
    std::array<uint8_t, 10> recipients{};
    oa::kingdoms::KingdomsPlayer* player{};
    int32_t flag{};
    int32_t kind{};
    int32_t extra{};

    static Keys& from(void* context) { return *static_cast<Keys*>(context); }

    int32_t press(oa::kingdoms::KingdomsGame& game, int32_t code) {
        event.code = code;
        DialogHooks h{};
        h.context = this;
        h.close_edit = [](void* context, ConsoleDialog* dialog) {
            auto& k = from(context);
            OA_CHECK(dialog == &k.dialog);
            k.keys.push_back(keypress_calls_close);
            k.submit.push_back(submit_calls_close);
            return 0x10ff00;
        };
        h.edit_text = [](void* context, oa_ref32 edit) {
            auto& k = from(context);
            OA_CHECK(edit == 37);
            k.submit.push_back(submit_calls_read_line);
            return k.line;
        };
        h.focus_edit = [](void* context, oa_ref32 edit) {
            OA_CHECK(edit == 37);
            from(context).keys.push_back(keypress_calls_focus);
        };
        h.other_key = [](void* context, ConsoleDialog* dialog, const ConsoleKeyEvent* event) {
            auto& k = from(context);
            OA_CHECK(dialog == &k.dialog && event == &k.event);
            k.keys.push_back(keypress_calls_other);
            return static_cast<int32_t>(0x99aabbcc);
        };
        h.dispatch_command = [](void* context, const char* text, int32_t flag) {
            auto& k = from(context);
            k.submit.push_back(submit_calls_dispatch);
            k.command = text;
            k.flag = flag;
            return 0xabcde00;
        };
        h.send_line = [](void* context,
                         oa::kingdoms::KingdomsPlayer* player,
                         std::span<const uint8_t, 10> recipients,
                         const char* text,
                         int32_t kind,
                         int32_t extra) {
            auto& k = from(context);
            k.submit.push_back(submit_calls_send);
            k.player = player;
            std::copy(recipients.begin(), recipients.end(), k.recipients.begin());
            k.sent = text;
            k.kind = kind;
            k.extra = extra;
        };
        return console::console_handle_dialog_keys(dialog, event, game, h);
    }
};

void check_keys() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    for (const auto& c : keypress_cases) {
        Keys k{};
        k.dialog.edit = c.dialog_edit.buffer == keypress_control ? 37 : 0;
        OA_CHECK(k.press(*game, c.event_code) == c.result);
        std::vector<KeypressCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i)
            expected.push_back(keypress_calls[c.first_call + i].called);
        OA_CHECK(k.keys == expected);
        for (auto call : k.submit)
            OA_CHECK(call == submit_calls_close);
    }
    for (std::size_t i = 0; i < std::size(submit_cases); ++i) {
        const auto& c = submit_cases[i];
        const auto& bytes = line_bytes[i];
        Keys k{};
        game->local_seat = c.game_seat;
        game->link_flags = c.game_link;
        k.dialog.edit = 37;
        std::memcpy(k.dialog.command_recipients, c.dialog_command, 10);
        std::memcpy(k.dialog.chat_recipients, c.dialog_chat, 10);
        k.line = bytes.input;
        OA_CHECK(k.press(*game, c.event_code) == c.result);
        std::vector<SubmitCalled> expected;
        for (uint32_t j = 0; j < c.call_count; ++j) {
            const auto& call = submit_calls[c.first_call + j];
            if (call.called == submit_calls_copy) {
                OA_CHECK(call.arguments[2].offset == 257);
                if (std::strlen(bytes.input) == 300)
                    OA_CHECK(k.sent.size() == 256);
                continue;
            }
            expected.push_back(call.called);
            if (call.called == submit_calls_send) {
                OA_CHECK(k.player == &game->players[c.game_seat]);
                OA_CHECK(k.kind == call.arguments[3].offset && k.extra == call.arguments[4].offset);
                OA_CHECK(bytes.sent && k.sent == bytes.sent);
                OA_CHECK(k.recipients == bytes.recipients);
            }
            if (call.called == submit_calls_dispatch) {
                OA_CHECK(bytes.command && k.command == bytes.command);
                OA_CHECK(k.flag == call.arguments[1].offset);
            }
        }
        OA_CHECK(k.submit == expected);
        if (*bytes.input == '\0') {
            Keys no_text{};
            no_text.dialog.edit = 37;
            OA_CHECK(no_text.press(*game, c.event_code) == c.result);
            OA_CHECK(no_text.submit == expected);
        }
    }
}

} // namespace

int main() {
    check_placement();
    check_select();
    check_keys();
    return oa::test::check_exit_status();
}
