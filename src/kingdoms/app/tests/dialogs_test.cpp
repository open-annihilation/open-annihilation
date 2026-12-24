// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed message boxes use the same desktop and frame path as the menu.
#include "input_script.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "lan.hpp"
#include "loopback_address.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "unit_ceiling.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/kingdoms_frame.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms::app;
using oa::kingdoms::ui::screens_dialogs::Screen;
using oa::kingdoms::oa_ref32;
using Kind = MenuEvent::Kind;
namespace fs = std::filesystem;

// Reference cases, generated: set kvkjhjxsyr, 3 cases. Do not edit by hand.
enum DialogKeyBuffer : int8_t {
    dialog_key_box,
    dialog_key_event,
    dialog_key_ok_button,
    dialog_key_cancel_button,
    dialog_key_yes_button,
    dialog_key_no_button,
    dialog_key_ok_label,
    dialog_key_cancel_label,
    dialog_key_yes_label,
    dialog_key_no_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogKeyCase {
    const char* name{};
    DialogKeyRef box_ref{};
    DialogKeyRef event_ref{};
    uint8_t box_close{};
    uint32_t box_callback{};
    uint32_t event_code{};
    uint32_t result{};
    /// Index into dialog_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dialog_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogKeyCase dialog_key_cases[] = {
    {"n", {dialog_key_box, 0}, {dialog_key_event, 0}, 0u, 11514640u, 110u, 11514625u, 0, 0, 0, 9},
    {"m", {dialog_key_box, 0}, {dialog_key_event, 0}, 0u, 11514640u, 109u, 1u, 0, 1, 9, 10},
    {"y", {dialog_key_box, 0}, {dialog_key_event, 0}, 0u, 11514640u, 121u, 1u, 1, 1, 19, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DialogKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DialogKeyChange dialog_key_changes[] = {
    {dialog_key_box, 23, 0x01},
    {dialog_key_box, 23, 0x01},
};

enum DialogKeyCalled : uint8_t {
    dialog_key_calls_take_key,
    dialog_key_calls_find,
    dialog_key_calls_lookup,
    dialog_key_calls_answer
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogKeyCall {
    DialogKeyCalled called{};
    uint8_t argument_count{};
    DialogKeyRef arguments[3]{};
    DialogKeyRef result{};
};

inline constexpr DialogKeyCall dialog_key_calls[] = {
    {dialog_key_calls_take_key, 2, {{dialog_key_box, 0}, {dialog_key_event, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_yes_button, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_no_button, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_ok_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_cancel_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_yes_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_no_label, 0}},
    {dialog_key_calls_take_key, 2, {{dialog_key_box, 0}, {dialog_key_event, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_yes_button, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_no_button, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_ok_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_cancel_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_yes_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_no_label, 0}},
    {dialog_key_calls_answer, 1, {{-1, 8}}, {-1, 0}},
    {dialog_key_calls_take_key, 2, {{dialog_key_box, 0}, {dialog_key_event, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_yes_button, 0}},
    {dialog_key_calls_find, 3, {{dialog_key_box, 0}, {-3, 0}, {-3, 0}}, {dialog_key_no_button, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_ok_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_cancel_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_yes_label, 0}},
    {dialog_key_calls_lookup, 1, {{-3, 0}}, {dialog_key_no_label, 0}},
    {dialog_key_calls_answer, 1, {{-1, 4}}, {-1, 0}},
};
// End of reference cases kvkjhjxsyr.

// Reference cases, generated: set wtphwphprq, 2 cases. Do not edit by hand.
enum OkLetterBuffer : int8_t {
    ok_letter_box,
    ok_letter_event,
    ok_letter_ok_button,
    ok_letter_cancel_button,
    ok_letter_yes_button,
    ok_letter_no_button,
    ok_letter_ok_label,
    ok_letter_cancel_label,
    ok_letter_yes_label,
    ok_letter_no_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OkLetterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OkLetterCase {
    const char* name{};
    OkLetterRef box_ref{};
    OkLetterRef event_ref{};
    uint8_t box_close{};
    uint32_t box_callback{};
    uint32_t event_code{};
    uint32_t result{};
    /// Index into ok_letter_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ok_letter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OkLetterCase ok_letter_cases[] = {
    {"o", {ok_letter_box, 0}, {ok_letter_event, 0}, 0u, 11514640u, 111u, 1u, 0, 1, 0, 10},
    {"c", {ok_letter_box, 0}, {ok_letter_event, 0}, 0u, 11514640u, 99u, 1u, 1, 1, 10, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OkLetterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OkLetterChange ok_letter_changes[] = {
    {ok_letter_box, 23, 0x01},
    {ok_letter_box, 23, 0x01},
};

enum OkLetterCalled : uint8_t {
    ok_letter_calls_take_key,
    ok_letter_calls_find,
    ok_letter_calls_lookup,
    ok_letter_calls_answer
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OkLetterCall {
    OkLetterCalled called{};
    uint8_t argument_count{};
    OkLetterRef arguments[3]{};
    OkLetterRef result{};
};

inline constexpr OkLetterCall ok_letter_calls[] = {
    {ok_letter_calls_take_key, 2, {{ok_letter_box, 0}, {ok_letter_event, 0}}, {-1, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {ok_letter_ok_button, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {ok_letter_cancel_button, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_ok_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_cancel_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_yes_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_no_label, 0}},
    {ok_letter_calls_answer, 1, {{-1, 1}}, {-1, 0}},
    {ok_letter_calls_take_key, 2, {{ok_letter_box, 0}, {ok_letter_event, 0}}, {-1, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {ok_letter_ok_button, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {ok_letter_cancel_button, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {ok_letter_calls_find, 3, {{ok_letter_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_ok_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_cancel_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_yes_label, 0}},
    {ok_letter_calls_lookup, 1, {{-3, 0}}, {ok_letter_no_label, 0}},
    {ok_letter_calls_answer, 1, {{-1, 2}}, {-1, 0}},
};
// End of reference cases wtphwphprq.

// Reference cases, generated: set hxwngnkznj, 6 cases. Do not edit by hand.
enum NamedKeyBuffer : int8_t {
    named_key_dialog,
    named_key_event,
    named_key_names,
    named_key_window,
    named_key_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamedKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamedKeyCase {
    const char* name{};
    NamedKeyRef dialog_ref{};
    NamedKeyRef key_event{};
    NamedKeyRef dialog_enter_characters{};
    int32_t dialog_enter_length{};
    NamedKeyRef dialog_escape_characters{};
    int32_t dialog_escape_length{};
    uint8_t dialog_kept{};
    int32_t event_code{};
    NamedKeyRef window_methods{};
    int32_t window_left{};
    int32_t window_top{};
    uint32_t table_press{};
    uint32_t table_release{};
    uint8_t result{};
    /// Index into named_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NamedKeyCase named_key_cases[] = {
    {"ok",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {named_key_names, 0},
     2,
     {-1, 0},
     0,
     1u,
     13,
     {named_key_table, 0},
     482,
     282,
     9131536u,
     13993744u,
     1u,
     0,
     3},
    {"ok",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {-1, 0},
     0,
     {named_key_names, 0},
     2,
     1u,
     27,
     {named_key_table, 0},
     482,
     282,
     9131536u,
     13993744u,
     1u,
     3,
     3},
    {"okcancel",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {named_key_names, 0},
     2,
     {-1, 0},
     0,
     1u,
     13,
     {named_key_table, 0},
     482,
     282,
     9131536u,
     13993744u,
     1u,
     6,
     3},
    {"okcancel",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {-1, 0},
     0,
     {named_key_names, 0},
     6,
     1u,
     27,
     {named_key_table, 0},
     121,
     282,
     9131536u,
     13993744u,
     1u,
     9,
     3},
    {"yesno",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {named_key_names, 0},
     3,
     {-1, 0},
     0,
     1u,
     13,
     {named_key_table, 0},
     482,
     282,
     9131536u,
     13993744u,
     1u,
     12,
     3},
    {"yesno",
     {named_key_dialog, 0},
     {named_key_event, 0},
     {-1, 0},
     0,
     {named_key_names, 0},
     2,
     1u,
     27,
     {named_key_table, 0},
     121,
     282,
     9131536u,
     13993744u,
     1u,
     15,
     3},
};

enum NamedKeyCalled : uint8_t {
    named_key_calls_find_child,
    named_key_calls_press,
    named_key_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NamedKeyCall {
    NamedKeyCalled called{};
    uint8_t argument_count{};
    NamedKeyRef arguments[3]{};
    NamedKeyRef result{};
};

inline constexpr NamedKeyCall named_key_calls[] = {
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_find_child,
     3,
     {{named_key_dialog, 0}, {named_key_names, 0}, {-1, 0}},
     {named_key_window, 0}},
    {named_key_calls_press, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
    {named_key_calls_release, 2, {{named_key_window, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases hxwngnkznj.

/// Checks the message parameters before mounting a game.
void scripts() {
    const auto input =
        read_input_script(R"({"dialog":"ok","message":"Hello","language":"italian","steps":[]})");
    OA_CHECK(input.problem.empty());
    OA_CHECK(input.dialog == "ok" && input.message == "Hello" && input.language == "italian");
    for (auto bad :
         {R"({"dialog":42,"message":"Hi","steps":[]})",
          R"({"dialog":"","message":"Hi","steps":[]})",
          R"({"dialog":"ok","steps":[]})",
          R"({"dialog":"ok","message":42,"steps":[]})",
          R"({"dialog":"ok","message":"Hi","language":0,"steps":[]})"})
        OA_CHECK(!read_input_script(bad).problem.empty());
}

/// The named button receives both halves of the click at its own origin.
void named_delivery(Screen& screen, const NamedKeyCase& c, const oa::formats::gui::Widget& button) {
    struct Receiver {
        const NamedKeyCase& sample;
        oa::kingdoms::KingdomsWindow child{};
        std::string text;
        uint32_t count{};
    } receiver{c, {}, std::string(1, '\0') + button.name.text};

    receiver.child.left = button.x;
    receiver.child.top = button.y;
    auto& box = screen.box;
    box.hold = c.dialog_kept;
    box.enter.length = c.dialog_enter_length;
    box.escape.length = c.dialog_escape_length;
    box.enter.characters = c.dialog_enter_length ? 1 : 0;
    box.escape.characters = c.dialog_escape_length ? 1 : 0;
    oa::kingdoms::ui::gui::DesktopRecords desktop{};
    desktop.store.context = &receiver;
    desktop.store.bytes = [](void* p, oa_ref32 ref) {
        OA_CHECK(ref == 0);
        return reinterpret_cast<uint8_t*>(static_cast<Receiver*>(p)->text.data());
    };
    oa::kingdoms::ui::frontend::screens::ScreenHooks delivery{};
    delivery.context = &receiver;
    delivery.find_child =
        [](void* p, oa::kingdoms::KingdomsWindow*, const char* name, const char* kind) {
            auto& r = *static_cast<Receiver*>(p);
            OA_CHECK(kind == nullptr && r.text.substr(1) == name);
            OA_CHECK(
                named_key_calls[r.sample.first_call + r.count].called == named_key_calls_find_child
            );
            ++r.count;
            return &r.child;
        };
    delivery.deliver_click =
        [](void* p, oa::kingdoms::KingdomsWindow& child, uint32_t code, int32_t x, int32_t y) {
            auto& r = *static_cast<Receiver*>(p);
            OA_CHECK(&child == &r.child);
            OA_CHECK(r.count < r.sample.call_count);
            if (r.count < r.sample.call_count) {
                const auto& call = named_key_calls[r.sample.first_call + r.count];
                OA_CHECK(call.arguments[0].buffer == named_key_window);
                OA_CHECK(
                    (call.called == named_key_calls_press && code == 0x201) ||
                    (call.called == named_key_calls_release && code == 0x202)
                );
            }
            OA_CHECK(x == r.sample.window_left && y == r.sample.window_top);
            ++r.count;
        };
    OA_CHECK(screen.key(box, desktop, c.event_code, delivery) == (c.result != 0));
    OA_CHECK(receiver.count == c.call_count);
}

/// The letter cases supply O, C, Y and M as lookup results. Check what
/// the installed English table actually returns independently.
void initials(const oa::AssetStore& store) {
    namespace words = oa::kingdoms::data::languages;
    words::TranslationTable table{};
    OA_CHECK(words::load_translation_table(&table, store, "english"));
    const auto lookup = [&](const char* id) { return std::string(words::translate(&table, id)); };
    OA_CHECK(lookup("MESG_BOX_OK") == "O");
    OA_CHECK(lookup("MESG_BOX_CANCEL") == "C");
    OA_CHECK(lookup("MESG_BOX_YES") == "Y");
    OA_CHECK(lookup("MESG_BOX_No") == "N");
    OA_CHECK(lookup("MESG_BOX_NO") == "MESG_BOX_NO");
    words::translation_table_free(&table);
}

/// Presses both labels, drags off the positive button, then takes each answer.
void navigation(const oa::AssetStore& store) {
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);

    struct Reply {
        Screen& screen;
        int count{};
        int value{};
    } reply{screen};

    const auto receive = [](void* p, oa_ref32 destination, int32_t value) {
        auto& r = *static_cast<Reply*>(p);
        OA_CHECK(destination == 37 && r.count == 0);
        OA_CHECK(r.screen.box.window.enabled && r.screen.box.owned);
        OA_CHECK(r.screen.display.menu.open_dialogs == 1);
        OA_CHECK(value == r.screen.choice);
        ++r.count;
        r.value = value;
    };
    screen.display.focus = 57;
    for (std::string_view name : {"ok", "okcancel", "yesno"}) {
        const auto open = [&] {
            OA_CHECK(screen.display.focus == 57 && screen.display.menu.open_dialogs == 0);
            reply.count = reply.value = 0;
            OA_CHECK(screen
                         .open(
                             store,
                             {std::string(name), "A question", "english", 0, 37, &reply, receive},
                             640,
                             480
                         )
                         .empty());
        };
        const auto check = [&](MenuInput& input, int expected) {
            OA_CHECK(input.closed() == (expected != 0));
            if (input.closed())
                input.handle({Kind::key, 0, 0, 27});
            OA_CHECK(reply.count == (expected != 0));
            OA_CHECK(reply.value == expected && screen.choice == expected);
        };
        const auto button = [&](int x, int result) {
            open();
            MenuInput input(screen);
            OA_CHECK(input.focus() && input.focus() == screen.display.focus);
            for (int y : {210, 320}) {
                input.handle({Kind::move, 320, y});
                input.handle({Kind::press, 320, y});
                input.handle({Kind::release, 320, y});
                OA_CHECK(!input.closed());
                OA_CHECK(input.sounds().empty());
            }
            input.handle({Kind::move, 500, 305});
            OA_CHECK(!input.help_text().empty());
            input.handle({Kind::press, 500, 305});
            OA_CHECK(input.state(1) == 1);
            input.handle({Kind::move, 320, 210});
            OA_CHECK(input.state(1) == 2);
            input.handle({Kind::release, 320, 210});
            OA_CHECK(!input.closed());
            input.handle({Kind::move, x, 305});
            input.handle({Kind::press, x, 305});
            OA_CHECK(!input.closed());
            input.handle({Kind::release, x, 305});
            check(input, result);
            OA_CHECK(!input.sounds().empty());
            return input.sounds().back();
        };
        const auto key = [&](int code, int answer, bool disable = false) {
            open();
            if (disable)
                screen.root.children.at(1).kind = oa::formats::gui::Kind::static_widget;
            MenuInput input(screen);
            input.handle({Kind::key, 0, 0, 'z'});
            OA_CHECK(!input.closed());
            input.handle({Kind::key, 0, 0, code});
            check(input, answer);
            return input.closed();
        };
        const auto letter =
            [&](const auto& c, const auto& calls, const auto& changes, auto answer, auto box) {
                const auto& last = calls[c.first_call + c.call_count - 1];
                const bool answers = last.called == answer;
                OA_CHECK(c.change_count == (answers ? 1u : 0u));
                auto close = c.box_close;
                for (uint32_t i = 0; i < c.change_count; ++i) {
                    const auto& change = changes[c.first_change + i];
                    OA_CHECK(change.buffer == box);
                    OA_CHECK(change.offset == offsetof(oa::kingdoms::KingdomsWindow, close));
                    close = change.value;
                }
                const int result = answers ? static_cast<int>(last.arguments[0].offset) : 0;
                OA_CHECK(key(static_cast<int>(c.event_code), result) == (close != 0));
                // The desktop has returned the window to its owner.
                OA_CHECK(screen.box.window.close == close && !screen.box.window.enabled);
                return result;
            };
        int positive = 0, negative = 0;
        if (name == "yesno") {
            for (const auto& c : dialog_key_cases) {
                int value = letter(
                    c, dialog_key_calls, dialog_key_changes, dialog_key_calls_answer, dialog_key_box
                );
                if (c.event_code == 'y')
                    positive = value;
                if (c.event_code == 'm')
                    negative = value;
            }
            key('y', 0, true);
        } else {
            for (const auto& c : ok_letter_cases) {
                if (c.event_code == 'c' && name == "ok")
                    continue;
                int value = letter(
                    c, ok_letter_calls, ok_letter_changes, ok_letter_calls_answer, ok_letter_box
                );
                (c.event_code == 'o' ? positive : negative) = value;
            }
        }
        const auto yes_sound = button(500, positive);
        const auto no_sound = name == "ok" ? std::string{} : button(140, negative);
        for (const auto& c : named_key_cases) {
            if (name != c.name)
                continue;
            open();
            const bool first = screen.root.children.at(1).x == c.window_left;
            const auto& child = screen.root.children.at(first ? 1 : 2);
            OA_CHECK(
                child.name.text ==
                (c.event_code == 13 ? screen.root.enter_key : screen.root.escape_key)
            );
            named_delivery(screen, c, child);
            MenuInput input(screen);
            input.handle({Kind::key, 0, 0, c.event_code});
            check(input, first ? positive : negative);
            OA_CHECK(!input.sounds().empty());
            if (!input.sounds().empty())
                OA_CHECK(input.sounds().back() == (first ? yes_sound : no_sound));
        }
    }
}

/// A real focused desktop loses the keyboard only for the lifetime of the question.
void focus(const oa::AssetStore& store) {
    oa::kingdoms::ui::screens_dialogs::Display previous;
    Screen owner(previous);
    OA_CHECK(owner.open(store, {"ok", "Previous"}, 640, 480).empty());
    MenuInput desktop(owner);
    const auto saved = desktop.focus();
    OA_CHECK(saved != 0);
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);
    screen.display.focus = saved;
    OA_CHECK(screen.open(store, {"okcancel", "Check"}, 640, 480).empty());
    {
        MenuInput input(screen, &desktop);
        OA_CHECK(!desktop.focus() && input.focus());
        input.handle({Kind::key, 0, 0, 13});
        OA_CHECK(input.closed() && !desktop.focus());
    }
    OA_CHECK(desktop.focus() == saved && !desktop.closed());
    desktop.handle({Kind::key, 0, 0, 13});
    OA_CHECK(desktop.closed());
}

/// The full RGB area, including the border, at the original five bits per channel.
uint64_t panel_rgb(const std::string& frame) {
    constexpr size_t size = 640 * 480 * 3;
    OA_CHECK(frame.size() >= size);
    if (frame.size() < size)
        return 0;
    uint64_t hash = 14695981039346656037ULL;
    for (size_t y = 135; y < 345; ++y) {
        const size_t start = frame.size() - size + 640 * 3 * y;
        for (size_t offset = 77 * 3; offset < 563 * 3; ++offset) {
            const auto channel = static_cast<unsigned char>(frame[start + offset]);
            hash ^= channel >> 3;
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

/// Gives the running game a unit limit in Settings, as the program's shell does.
class SettingsUnits {
  public:

    /// @param units the limit; zero for a player who has chosen none
    explicit SettingsUnits(uint16_t units) {
        shell_ = oa::ui::settings::read_kingdoms_settings({}, {.units_per_player = unit_limits});
        if (units != 0)
            shell_.current.unit_limit = units;
        oa::ui::game_switch::SwitchHooks hooks;
        hooks.settings = &shell_;
        oa::ui::game_switch::set_switch_hooks(hooks);
    }

    ~SettingsUnits() { oa::ui::game_switch::set_switch_hooks({}); }

    SettingsUnits(const SettingsUnits&) = delete;
    SettingsUnits& operator=(const SettingsUnits&) = delete;

  private:

    oa::ui::settings::ProfileSettings shell_{};
};

/// Enters by Play the Machine and works the room's cells and slider with the pointer.
///
/// @param folder the installation
/// @param stored the unit limit in Settings; zero for none stored
/// @param ceiling the limit at the slider's far end
void room_controls(const fs::path& folder, uint16_t stored, int32_t ceiling) {
    const SettingsUnits settings(stored);
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    const auto send = [&](Kind kind, int x, int y) {
        game.cinema.input.push_back({kind, x, y});
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        send(Kind::move, x, y);
        send(Kind::press, x, y);
        send(Kind::release, x, y);
    };
    click(121, 298);
    if (!game.in_setup || !game.skirmish) {
        OA_CHECK(false);
        return;
    }
    const auto& battle = *game.setup_battle;
    // The caption a player reads on the control that covers a point.
    const auto reads = [&](std::string_view name, int x, int y) {
        for (const auto& control : game.skirmish->panel().children)
            if (control.name.text == name && x >= control.x && x < control.x + control.width &&
                y >= control.y && y < control.y + control.height && !control.texts.empty())
                return control.texts.at(static_cast<size_t>(control.state)).text.text;
        return std::string{};
    };

    // Three clicks on a side in place: the side turns and the pointer stays.
    constexpr int side_x = 231, side_y = 70;
    OA_CHECK(reads("PlayerSide", side_x, side_y) == "Aramon");
    for (const auto* side : {"Taros", "Veruna", "Zhon"}) {
        click(side_x, side_y);
        OA_CHECK(reads("PlayerSide", side_x, side_y) == side);
        OA_CHECK(game.menu->pointer_x() == side_x && game.menu->pointer_y() == side_y);
    }

    // A third seat, then eight turns of one colour cell. No two seats ever match.
    click(130, 115);
    OA_CHECK(battle.game.players[2].occupied);
    for (int i = 0; i < 8; ++i) {
        const auto before = battle.info[0].colour;
        click(294, 70);
        OA_CHECK(battle.info[0].colour != before);
        OA_CHECK(battle.info[0].colour != battle.info[1].colour);
        OA_CHECK(battle.info[0].colour != battle.info[2].colour);
        OA_CHECK(battle.info[1].colour != battle.info[2].colour);
    }

    const auto team = [&] {
        for (const auto& control : game.skirmish->panel().children)
            if (control.name.text == "PlayerTeam" && control.y < 70)
                return control.state;
        return -1;
    };
    const auto flag = team();
    click(342, 70);
    OA_CHECK(flag >= 0 && team() != flag);

    // The unit limit: both ends by the thumb, single steps by the arrows.
    constexpr int units_x = 550, units_y = 203, bar_y = 224;
    const auto units = [&] { return reads("NumberOfUnits", units_x, units_y); };
    const auto drag = [&](int from, int to) {
        send(Kind::move, from, bar_y);
        send(Kind::press, from, bar_y);
        send(Kind::move, to, bar_y);
        send(Kind::release, to, bar_y);
    };
    const auto thumb = [&] {
        for (const auto& control : game.skirmish->panel().children)
            if (control.name.text == "sbutton" && control.y < 240)
                return control.x + control.width / 2;
        return -1;
    };
    constexpr int right_arrow = 566, left_arrow = 421;
    OA_CHECK(units() == "150");
    drag(thumb(), 415);
    OA_CHECK(units() == "20");
    click(left_arrow, bar_y);
    OA_CHECK(units() == "20");
    click(right_arrow, bar_y);
    OA_CHECK(units() == "21");
    drag(thumb(), 571);
    OA_CHECK(units() == std::to_string(ceiling));
    click(right_arrow, bar_y);
    OA_CHECK(units() == std::to_string(ceiling));
    click(left_arrow, bar_y);
    OA_CHECK(units() == std::to_string(ceiling - 1));
    OA_CHECK(battle.rules.unit_modulus == ceiling - 1);
}

/// The host's unit slider in the network room ends at the unit limit in Settings while every
/// other player runs Open Annihilation, and at the original game's 500 otherwise. The other
/// players hear of the limit when the slider is let go, and a guest has no slider.
void network_units(const fs::path& folder, bool hosting, uint16_t stored, bool peer, int32_t end) {
    const SettingsUnits settings(stored);
    std::ostringstream log;
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    game.match_ticks = 1;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    // The network screens come first, as they do for a player.
    for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
        game.cinema.input.push_back({kind, 518, 300});
        OA_CHECK(hooks.receive_input(hooks.context));
    }
    game.lan = std::make_unique<LanRoom>(hosting, log);
    auto& room = *game.lan;
    LoadProbe::arm(room, hosting ? 1 : 2, hosting ? 2 : 1);
    LoadProbe::note_engine_peer(room, peer);
    LoadProbe::info(room, 0).host = hosting;
    LoadProbe::info(room, 1).host = !hosting;
    LoadProbe::info(room, hosting ? 0 : 1).unit_modulus_low = 150;
    game.in_room = true;
    game.lan_background = game.composed;
    game.cinema.input.push_back({Kind::key, 0, 0, 27});
    OA_CHECK(hooks.receive_input(hooks.context));
    OA_CHECK(game.oa_screens->screen_id() == "battlemenumulti");
    const auto field = [&](std::string_view name, std::size_t after = 0) {
        const auto& all = game.panel_root.children;
        const auto found = std::ranges::find_if(all, [&](const auto& control) {
            return control.name.text == name;
        });
        return found == all.end() ? nullptr : &found[static_cast<std::ptrdiff_t>(after)];
    };
    const auto shown = [&] {
        const auto* label = field("NumberOfUnits");
        return label ? label->texts.at(static_cast<std::size_t>(label->state)).text.text : "";
    };
    OA_CHECK(shown() == "150");
    if (!hosting) {
        OA_CHECK(field("MaxUnits") == nullptr);
        return;
    }
    const auto* track = field("MaxUnits");
    OA_CHECK(track != nullptr);
    if (track == nullptr)
        return;
    OA_CHECK(track->maximum == end - 20 && track->value == 130);

    const auto send = [&](Kind kind, int32_t x, int32_t y) {
        game.cinema.input.push_back({kind, x, y});
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    // The room's stage is set for the release alone, since this room has no socket to poll.
    const auto let_go = [&](int32_t x, int32_t y) {
        static_cast<void>(LoadProbe::take_sent(room));
        LoadProbe::reach(room, LanStage::seated);
        OA_CHECK(take_room_slider(game, {Kind::release, x, y}) == true);
        LoadProbe::reach(room, LanStage::idle);
        OA_CHECK(LoadProbe::take_sent(room).size() == 1);
        OA_CHECK(!game.slider_held);
    };
    const auto middle = [](const oa::formats::gui::Widget& part) {
        return std::pair{part.x + part.width / 2, part.y + part.height / 2};
    };
    const auto part = [&](std::string_view name) {
        for (std::size_t at = 1; at < 4; ++at)
            if (const auto* found = field("MaxUnits", at); found && found->name.text == name)
                return middle(*found);
        OA_CHECK(false);
        return std::pair{0, 0};
    };
    const auto [grip, row] = part("sbutton");
    send(Kind::move, grip, row);
    send(Kind::press, grip, row);
    OA_CHECK(game.slider_held != nullptr);
    send(Kind::move, 639, row);
    OA_CHECK(shown() == std::to_string(end));
    OA_CHECK(room.host_info().unit_modulus_low == 150);
    let_go(639, row);
    OA_CHECK(room.host_info().unit_modulus_low == end && room.settings().unit_modulus == end);
    OA_CHECK(shown() == std::to_string(end));
    track = field("MaxUnits");
    OA_CHECK(track && track->maximum == end - 20 && track->value == end - 20);

    const auto [arrow, line] = part("decbutton");
    send(Kind::press, arrow, line);
    let_go(arrow, line);
    OA_CHECK(room.host_info().unit_modulus_low == end - 1);
    OA_CHECK(shown() == std::to_string(end - 1));

    // Held down, the arrow moves once at the press and again on every pass after thirty.
    send(Kind::press, arrow, line);
    OA_CHECK(shown() == std::to_string(end - 2));
    for (int pass = 0; pass < 40; ++pass)
        OA_CHECK(hooks.receive_input(hooks.context));
    OA_CHECK(shown() == std::to_string(end - 13));
    let_go(arrow, line);
    OA_CHECK(room.host_info().unit_modulus_low == end - 13);

    // A limit chosen another way is held to the same range.
    LoadProbe::reach(room, LanStage::seated);
    OA_CHECK(room.choose_units(20000).empty() && room.settings().unit_modulus == end);
    // A player of the original game who sits down lowers the limit to what it can play.
    LoadProbe::note_engine_peer(room, false);
    OA_CHECK(room.settings().unit_modulus == std::min(end, 500));
    LoadProbe::note_engine_peer(room, peer);
    OA_CHECK(room.choose_units(0).empty() && room.settings().unit_modulus == 20);
    LoadProbe::reach(room, LanStage::loading);
    OA_CHECK(!room.choose_units(100).empty() && room.settings().unit_modulus == 20);
    LoadProbe::reach(room, LanStage::idle);
}

/// The connection screens a player opens from the main menu. Without a choice in Settings, a
/// game hosted from them offers every limit.
void connection_screens(const fs::path& folder) {
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
        game.cinema.input.push_back({kind, 518, 300});
        OA_CHECK(hooks.receive_input(hooks.context));
    }
    OA_CHECK(game.opponents != nullptr);
    OA_CHECK(game.session.unit_ceiling == 1500);
}

#if defined(__linux__)
/// A guest's open room shows each new round trip to its host, and keeps its rows for it.
void room_pings(const fs::path& folder) {
    const auto pid = static_cast<unsigned>(::getpid());
    const auto address = [&](int network) {
        return "127." + std::to_string(network) + '.' + std::to_string((pid >> 8) & 255) + '.' +
               std::to_string(pid & 255);
    };
    std::ostringstream host_log, log;
    LanRoom host(true, host_log);
    OA_CHECK(host.name("Host", "Pings") && host.addresses(address(115), ""));
    OA_CHECK(host.connect().empty());
    std::atomic<bool> done{};
    std::thread peer([&] {
        while (!done && host.poll(true).empty())
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    const auto visit = [&] {
        Runtime game;
        game.folder = folder;
        game.headless = game.skip_intro = game.cinema.muted = true;
        auto hooks = game.game_hooks();
        if (!hooks.create(hooks.context) || !game.frame)
            return false;
        const auto send = [&](const MenuEvent& event) {
            game.cinema.input.push_back(event);
            return hooks.receive_input(hooks.context);
        };
        // The main menu's way to the connection screen.
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            if (!send({kind, 518, 300}))
                return false;
        game.lan = std::make_unique<LanRoom>(false, log);
        auto& room = *game.lan;
        if (!room.name("Join", "Pings") || !room.addresses(address(116), address(115)))
            return false;
        for (int attempt = 0; attempt < 20 && !room.selection(); ++attempt)
            if (!room.search().empty())
                return false;
        if (!room.selection() || !room.connect().empty())
            return false;
        game.in_room = true;
        const auto shown = [&] {
            std::vector<std::string> numbers;
            for (const auto& field : game.panel_root.children)
                if (field.name.text == "PlayerPing")
                    numbers.push_back(field.texts.at(static_cast<size_t>(field.state)).text.text);
            return numbers;
        };
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        // The room opens before both have settled, and its rows are built once more then.
        while ((shown().size() < 2 || room.stage() < LanStage::seated) &&
               std::chrono::steady_clock::now() < deadline)
            if (!send({Kind::move, 333, 222}))
                return false;
        // The host's answer can come in at any time, so the number is compared
        // with the one the room holds.
        OA_CHECK(game.oa_screens->screen_id() == "battlemenumulti");
        const auto* rows = game.panel_root.children.data();
        for (const int32_t trip : {250, 1375}) {
            auto& measured = LoadProbe::game(room).players[1].clock_delta;
            measured = trip;
            if (!send({Kind::move, 333, 223}))
                return false;
            const auto numbers = shown();
            OA_CHECK(numbers.size() == 2);
            if (numbers.size() == 2)
                OA_CHECK(numbers[0] == "0" && numbers[1] == std::to_string(measured));
        }
        OA_CHECK(game.panel_root.children.data() == rows);
        return true;
    };
    OA_CHECK(visit());
    done = true;
    peer.join();
}
#endif

/// The network room's two rows and its map dialog, for a host and for a guest.
/// Leaving a dialog and opening one both keep the pointer where it was. The War
/// Room's battle room has a panel of its own and shows the same rows and chat.
void network_room(const fs::path& folder, bool hosting, bool war_room = false) {
    std::ostringstream log;
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    // A scripted match uses the two-seat room and its dialogs.
    game.match_ticks = 1;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        send({Kind::move, x, y});
        send({Kind::press, x, y});
        send({Kind::release, x, y});
    };
    constexpr int escape = 27;
    click(518, 300);
    OA_CHECK(game.in_multiplayer && game.oa_screens->screen_id() == "selectgame");

    // Two seated players, without a socket. Nothing is polled before a room waits.
    game.room_maps = oa::kingdoms::ui::screens_skirmish::map_names(*game.store, false, nullptr);
    game.lan = std::make_unique<LanRoom>(hosting, log);
    auto& room = *game.lan;
    LoadProbe::arm(room, hosting ? 1 : 2, hosting ? 2 : 1);
    constexpr std::string_view map = "Varro Passage";
    constexpr uint8_t ready = 0x20;
    for (uint8_t seat = 0; seat < 2; ++seat) {
        auto& info = LoadProbe::info(room, seat);
        info.host = (seat == 0) == hosting;
        info.side = seat;
        info.colour = static_cast<uint8_t>(seat * 3);
        std::fill(std::begin(info.map_name), std::end(info.map_name), '\0');
        std::copy(map.begin(), map.end(), info.map_name);
    }
    LoadProbe::info(room, 1).session_flags |= ready;
    LoadProbe::info(room, 0).colour = 3;
    LoadProbe::info(room, 1).colour = 5;
    LoadProbe::game(room).players[1].clock_delta = 137;
    game.in_room = true;
    game.war_room_launch_active = war_room;
    game.lan_background = game.composed;
    send({Kind::move, 333, 222});
    if (war_room)
        OA_CHECK(runtime_calls::open_room(game));
    else
        send({Kind::key, 0, 0, escape});
    OA_CHECK(game.oa_screens->screen_id() == (war_room ? "bybattlemenumulti" : "battlemenumulti"));
    OA_CHECK(game.menu->pointer_x() == 333 && game.menu->pointer_y() == 222);

    const auto fields = [&](std::string_view name) {
        std::vector<const oa::formats::gui::Widget*> found;
        for (const auto& field : game.panel_root.children)
            if (field.name.text == name)
                found.push_back(&field);
        return found;
    };
    const auto reads = [](const oa::formats::gui::Widget& field) {
        return field.texts.at(static_cast<size_t>(field.state)).text.text;
    };
    const auto names = fields("PlayerName"), sides = fields("PlayerSide"),
               marks = fields("PlayerReady");
    // The empty rows show only a name, which seats a computer player when it is clicked.
    OA_CHECK(names.size() > 2 && sides.size() == 2 && marks.size() == 2);
    if (names.size() <= 2 || sides.size() != 2 || marks.size() != 2)
        return;
    for (const auto* empty : std::span(names).subspan(2))
        OA_CHECK(reads(*empty) == reads(*names[2]) && empty->hittable);
    OA_CHECK(names[0]->hittable && !names[1]->hittable);
    OA_CHECK(reads(*names[0]) == (hosting ? "Host" : "Join"));
    OA_CHECK(reads(*names[1]) == (hosting ? "Join" : "Host"));
    OA_CHECK(reads(*sides[0]) == "Aramon" && reads(*sides[1]) == "Taros");
    // A side's name may use the gap up to the colour the layout puts after it.
    oa::formats::gui::Widget layout;
    OA_CHECK(
        oa::kingdoms::ui::screens_skirmish::load_screen(
            *game.store, war_room ? "bybattlemenumulti" : "battlemenumulti", layout
        )
    );
    const auto child = [](const oa::formats::gui::Widget& parent, std::string_view name) {
        const auto at = std::ranges::find_if(parent.children, [&](const auto& item) {
            return item.name.text == name;
        });
        OA_CHECK(at != parent.children.end());
        return at == parent.children.end() ? oa::formats::gui::Widget{} : *at;
    };
    for (size_t row = 0; row < sides.size(); ++row) {
        const auto group = child(layout, std::to_string(row));
        const auto side = child(group, "PlayerSide"), colour = child(group, "PlayerColor");
        OA_CHECK(colour.x - side.x > side.width);
        OA_CHECK(sides[row]->width == colour.x - side.x);
    }
    // The second player is ready, and a host always is. Only a guest can press the
    // mark, and only their own.
    constexpr int32_t checked = 4, unchecked = 3;
    OA_CHECK(marks[0]->state == (hosting ? checked : unchecked) && marks[1]->state == checked);
    OA_CHECK(marks[0]->hittable == !hosting && !marks[1]->hittable);
    // Each player starts without a team, and turns only their own cell.
    const auto teams = fields("PlayerTeam");
    OA_CHECK(teams.size() == 2);
    if (teams.size() != 2)
        return;
    constexpr int32_t no_team = 6;
    OA_CHECK(teams[0]->state == no_team && teams[1]->state == no_team);
    OA_CHECK(teams[0]->hittable && !teams[1]->hittable);
    // Each shows their side's own logo in their colour, and turns only their own.
    const auto colours = fields("PlayerColor");
    OA_CHECK(colours.size() == 2);
    constexpr std::array<std::string_view, 2> logos{"arateam", "tarteam"};
    for (uint8_t seat = 0; seat < colours.size() && seat < logos.size(); ++seat) {
        const auto& cell = *colours[seat];
        const auto& logo = cell.frames.at(static_cast<size_t>(cell.state));
        OA_CHECK(logo.gaf.text == "teamlogos.gaf");
        OA_CHECK(oa::base::text::iequals(logo.sequence.text, logos[seat]));
        OA_CHECK(logo.frame == 2 + room.info(seat).colour);
        OA_CHECK(cell.hittable == (seat == 0));
    }
    OA_CHECK(room.info(0).colour != room.info(1).colour);
    const auto pings = fields("PlayerPing");
    OA_CHECK(pings.size() == 2 && reads(*pings[0]) == "0" && reads(*pings[1]) == "137");
    for (const auto* ping : pings) {
        OA_CHECK(!ping->hittable);
        // The number is on the screen, not only in the cell.
        oa::formats::gui::Widget alone;
        alone.children.push_back(*ping);
        alone.children.front().frames.clear();
        oa::kingdoms::present::surface::Frame drawn(game.frame->width(), game.frame->height());
        const std::vector clear(drawn.pixels(), drawn.pixels() + drawn.pixel_count());
        OA_CHECK(draw_controls(*game.store, alone, drawn, game.pictures).problem.empty());
        OA_CHECK(!std::equal(clear.begin(), clear.end(), drawn.pixels()));
    }
    // The unit limit's word stands in a group of the layout, and is looked up as well.
    std::string words;
    for (const auto& field : game.panel_root.children)
        for (const auto& line : field.texts)
            words += line.text.text + "\n";
    OA_CHECK(words.find("_MPUnits_") == std::string::npos);
    OA_CHECK(words.find("Units\n") != std::string::npos);

    // What a player types is shown to everybody, themself included. A text comes as the
    // window gives it, or as keys: here with Shift held.
    constexpr int left_shift = 0x400000e1;
    const auto lines = [&] {
        std::vector<std::string> shown;
        for (const auto* list : fields("UserChat"))
            for (const auto& line : list->children)
                shown.push_back(line.texts.front().text.text);
        return shown;
    };
    const auto mine = room.player_name(0), theirs = room.player_name(1);
    static_cast<void>(LoadProbe::take_sent(room));
    send({Kind::key, 0, 0, left_shift});
    for (const char letter : std::string_view("ok/1"))
        send({Kind::key, 0, 0, letter});
    send({Kind::key_up, 0, 0, left_shift});
    OA_CHECK(game.menu->edit_text() == "OK?!");
    send({Kind::key, 0, 0, menu_keys::enter});
    OA_CHECK(lines() == std::vector<std::string>{mine + ": OK?!"});
    MenuEvent text{Kind::text};
    text.text = " why? 100% \"&'(.-#$";
    send(text);
    send({Kind::key, 0, 0, menu_keys::enter});
    OA_CHECK(lines().size() == 2 && lines().back() == mine + ": why? 100% \"&'(.-#$");
    const auto sent = LoadProbe::take_sent(room);
    OA_CHECK(sent.size() == 2);
    for (const auto& record : sent) {
        LoadProbe::feed(room, record);
        OA_CHECK(LoadProbe::dispatch(room));
    }
    OA_CHECK(runtime_calls::take_room_chat(game));
    OA_CHECK(lines().size() == 4 && lines()[2] == theirs + ": OK?!");
    if (war_room)
        return;

    // The host chooses a map and the guest views it. Both see its overview.
    OA_CHECK(!game.map_picture);
    click(136, 420);
    OA_CHECK(game.oa_screens->screen_id() == (hosting ? "choosemap" : "viewmap"));
    OA_CHECK(game.menu->pointer_x() == 136 && game.menu->pointer_y() == 420);
    // The map's file says "10 x 6  2 Player  32MB (Scripted)". The English table words it so.
    OA_CHECK(game.map_picture && game.map_picture->description == "Scripted Multiplayer Only");
    OA_CHECK(fields("MapView").size() == 1);
    send({Kind::key, 0, 0, escape});
    OA_CHECK(game.oa_screens->screen_id() == "battlemenumulti");
    OA_CHECK(!game.map_picture);
    OA_CHECK(game.problem.empty());
}

#if defined(__linux__)
/// Hosts from the menus. The host is alone in the room and it is the room all the
/// same: their own row, seven empty ones, one label for each thing, and a chat
/// list that shows what they say.
void lone_room(const fs::path& folder) {
    ::setenv("OA_KINGDOMS_BIND_ADDRESS", tests::loopback_address(99).c_str(), 1);
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        send({Kind::move, x, y});
        send({Kind::press, x, y});
        send({Kind::release, x, y});
    };
    const auto type = [&](std::string_view keys) {
        for (const char letter : keys)
            send({Kind::key, 0, 0, letter});
    };
    click(518, 300);
    click(495, 435);
    type("ada\tisles\r");
    for (int frame = 0; frame < 100 && !game.room_open(); ++frame)
        OA_CHECK(hooks.receive_input(hooks.context));
    OA_CHECK(game.room_open() && game.lan && game.lan->stage() == LanStage::waiting);
    OA_CHECK(!game.opponents && game.problem.empty());
    if (!game.room_open())
        return;
    const auto shown = [&](std::string_view name) {
        std::vector<std::string> found;
        for (const auto& field : game.panel_root.children)
            if (field.name.text == name)
                found.push_back(
                    field.texts.empty() ? std::string{}
                                        : field.texts.at(static_cast<size_t>(field.state)).text.text
                );
        return found;
    };
    const auto names = shown("PlayerName");
    OA_CHECK(names.size() == 8 && names[0] == "ada");
    for (size_t row = 1; row < names.size(); ++row)
        OA_CHECK(names[row] == "Empty");
    OA_CHECK(shown("PlayerPing") == std::vector<std::string>{"0"});
    OA_CHECK(shown("PlayerSide") == std::vector<std::string>{"Aramon"});
    OA_CHECK(shown("PlayerColor").size() == 1 && shown("PlayerTeam").size() == 1);
    // No two labels share a place.
    const auto& controls = game.panel_root.children;
    for (size_t a = 0; a < controls.size(); ++a)
        for (size_t b = a + 1; b < controls.size(); ++b) {
            const auto words = [](const oa::formats::gui::Widget& field) {
                return field.kind == oa::formats::gui::Kind::static_widget &&
                       !field.texts.empty() &&
                       !field.texts.at(static_cast<size_t>(field.state)).text.text.empty();
            };
            if (words(controls[a]) && words(controls[b]))
                OA_CHECK(controls[a].x != controls[b].x || controls[a].y != controls[b].y);
        }
    // The host turns their own colour and side, and reads their own words.
    const auto colour = game.lan->info(0).colour;
    click(304, 70);
    OA_CHECK(game.lan->info(0).colour == colour + 1);
    click(231, 70);
    OA_CHECK(shown("PlayerSide") == std::vector<std::string>{"Taros"});
    type("anybody\r");
    for (const auto& list : controls)
        if (list.name.text == "UserChat")
            OA_CHECK(
                list.children.size() == 1 &&
                list.children.front().texts.front().text.text == "ada: anybody"
            );
    OA_CHECK(shown("UserChat").size() == 1);
    // A ping that changes is written over the old one, and nothing else is drawn anew.
    const auto before = *game.frame;
    LoadProbe::game(*game.lan).players[0].clock_delta = 888;
    OA_CHECK(hooks.receive_input(hooks.context));
    OA_CHECK(shown("PlayerPing") == std::vector<std::string>{"888"});
    int inside = 0, outside = 0;
    for (int y = 0; y < before.height(); ++y)
        for (int x = 0; x < before.width(); ++x)
            if (before.pixels()[y * before.stride() + x] !=
                game.frame->pixels()[y * game.frame->stride() + x])
                ++(x >= 186 && x < 228 && y >= 61 && y < 81 ? inside : outside);
    OA_CHECK(inside > 20 && outside == 0);
    // Leaving goes back to the choice of a game.
    send({Kind::key, 0, 0, menu_keys::escape});
    OA_CHECK(!game.in_room && !game.lan && game.oa_screens->screen_id() == "selectgame");
    ::unsetenv("OA_KINGDOMS_BIND_ADDRESS");
}
#endif

/// Enter setup through Play the Machine. The room stays in place while its
/// notice owns the desktop. Dismissing without moving still presents the room.
void room(const fs::path& folder, const fs::path& captures) {
    using Request = oa::kingdoms::ui::screens_dialogs::Request;
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    const auto pump = [&] {
        game.changed = false;
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    OA_CHECK(game.main_menu_visible());
    pump();
    OA_CHECK(!game.changed);
    game.cinema.input = {
        {Kind::move, 121, 298},
        {Kind::press, 121, 298},
        {Kind::release, 121, 298},
        {Kind::move, 0, 0}
    };
    pump();
    OA_CHECK(game.in_setup && !game.main_menu_visible() && game.changed);
    const auto before = *game.frame;
    const auto* desktop = game.menu.get();
    const auto focus = desktop->focus();
    game.messages.next = [](void*, std::string_view active, Request& request) {
        OA_CHECK(active == "battlemenusingle");
        request = {"ok", "There are no saved games.", "english"};
        return true;
    };
    pump();
    game.messages = {};
    OA_CHECK(game.requester.get() == desktop && game.menu->focus() && game.changed);
    OA_CHECK(!game.main_menu_visible());
    // Pairs from the room before and during the notice, including the high bit.
    const auto samples = [&](int x, int y, uint16_t a, uint16_t b, uint16_t c, uint16_t d) {
        const auto* under = before.pixels() + y * before.stride() + x;
        const auto* over = game.frame->pixels() + y * game.frame->stride() + x;
        OA_CHECK(under[0] == a && under[1] == b);
        OA_CHECK(over[0] == c && over[1] == d);
    };
    samples(44, 12, 0xad48, 0xa927, 0x94a4, 0x1483);
    // The main menu's Library and Settings marks stay behind the room.
    samples(554, 80, 0x98a2, 0x9882, 0x0c41, 0x0c41);
    samples(614, 80, 0xe66d, 0xe66d, 0xb126, 0x3126);
    samples(614, 160, 0xeaaf, 0xeeac, 0x3547, 0x3546);
    samples(554, 470, 0x8000, 0x9083, 0x8000, 0x0841);
    oa::test::capture_kingdoms_frame(captures, "ok", "battlemenusingle", 0, *game.frame);
    pump();
    OA_CHECK(!game.changed);
    game.cinema.input.push_back({Kind::move, 500, 305});
    pump();
    samples(44, 12, 0xad48, 0xa927, 0x94a4, 0x1483);
    game.cinema.input.push_back({Kind::move, 0, 0});
    pump();
    game.cinema.input.push_back({Kind::key, 0, 0, menu_keys::enter});
    pump();
    OA_CHECK(game.changed && !game.behind_dialog && game.in_setup);
    OA_CHECK(game.menu.get() == desktop && game.menu->focus() == focus);
    OA_CHECK(
        std::equal(
            before.pixels(),
            before.pixels() + before.pixel_count(),
            game.frame->pixels(),
            game.frame->pixels() + game.frame->pixel_count()
        )
    );
    game.cinema.input.push_back({Kind::key, 0, 0, menu_keys::escape});
    pump();
    OA_CHECK(game.main_menu_visible() && !game.in_setup);

    // A menu phase that hides the pointer still needs to present the restored frame.
    game.messages.next = [](void*, std::string_view active, Request& request) {
        OA_CHECK(active == "mainmenu1");
        request = {"okcancel", "Return to the game?", "english", 1};
        return true;
    };
    pump();
    game.messages = {};
    OA_CHECK(!game.main_menu_visible() && game.display.visible);
    game.cinema.input.push_back({Kind::key, 0, 0, menu_keys::escape});
    pump();
    OA_CHECK(game.changed && game.main_menu_visible() && !game.display.visible);
    OA_CHECK(
        std::equal(
            game.composed->pixels(),
            game.composed->pixels() + game.composed->pixel_count(),
            game.frame->pixels(),
            game.frame->pixels() + game.frame->pixel_count()
        )
    );
}

/// An already running skirmish menu asks a question, receives one answer
/// and resumes with its entire picture intact.
void running(const fs::path& folder, const fs::path& scratch) {
    using Request = oa::kingdoms::ui::screens_dialogs::Request;

    struct Owner {
        bool sent{};
        int answers{};
        bool resumed{};
    } owner;

    Launch launch;
    launch.folder = folder;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.input_events = scratch / "active.json";
    launch.snapshot = scratch / "active.ppm";
    // Park the cursor inside the panel so it covers none of the shaded pixels.
    std::ofstream(launch.input_events) << R"({"steps":[
        {"frame":1,"events":[{"kind":"pointer_move","x":140,"y":305},
        {"kind":"key_down","scancode":59,"keycode":1073741883},
        {"kind":"pointer_move","x":320,"y":224}]},
        {"frame":3,"events":[{"kind":"key_down","scancode":40,"keycode":13}]}]})";
    const auto frame = [&](size_t count) {
        launch.frame_limit = count;
        fs::remove(launch.snapshot);
        OA_CHECK(run(launch) == 0);
        std::ifstream input(launch.snapshot, std::ios::binary);
        OA_CHECK(input.good());
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto before = frame(2);
    launch.messages.context = &owner;
    launch.messages.next = [](void* p, std::string_view active, Request& request) {
        auto& state = *static_cast<Owner*>(p);
        if (state.sent) {
            OA_CHECK(active == "f2menuskirmish" && state.answers == 1);
            state.resumed = true;
            return false;
        }
        if (active != "f2menuskirmish")
            return false;
        state.sent = true;
        request = {
            "okcancel",
            "Return to the game?",
            "english",
            0,
            73,
            p,
            [](void* context, oa_ref32 destination, int32_t answer) {
                auto& requester = *static_cast<Owner*>(context);
                OA_CHECK(destination == 73 && requester.sent && !requester.resumed);
                OA_CHECK(
                    answer == ok_letter_calls[ok_letter_cases[0].call_count - 1].arguments[0].offset
                );
                ++requester.answers;
            }
        };
        return true;
    };
    const auto during = frame(2);
    OA_CHECK(owner.sent && !owner.answers && !owner.resumed);
    OA_CHECK(before != during && before.size() == during.size());
    constexpr size_t pixels = 640 * 480 * 3;
    OA_CHECK(before.size() >= pixels);
    if (before.size() >= pixels && before.size() == during.size()) {
        const size_t start = before.size() - pixels;
        // Compare each five-bit channel of the covered picture outside the panel.
        const auto shaded = [](char original, char shown) {
            return (static_cast<unsigned char>(original) >> 4) ==
                   (static_cast<unsigned char>(shown) >> 3);
        };
        for (size_t y = 0; y < 480; ++y) {
            const size_t offset = start + y * 640 * 3;
            const size_t edge = y >= 135 && y < 345 ? 77 * 3 : 640 * 3;
            OA_CHECK(
                std::equal(
                    before.data() + offset,
                    before.data() + offset + edge,
                    during.data() + offset,
                    shaded
                )
            );
            const size_t right = offset + 563 * 3;
            OA_CHECK(
                std::equal(
                    before.data() + right,
                    before.data() + right + 77 * 3,
                    during.data() + right,
                    shaded
                )
            );
        }
    }
    owner = {};
    const auto after = frame(4);
    OA_CHECK(owner.sent && owner.answers == 1 && owner.resumed);
    OA_CHECK(after == before);
    launch.messages.next = [](void*, std::string_view active, Request& request) {
        if (active != "f2menuskirmish")
            return false;
        request = {"unknown", "Check"};
        return true;
    };
    OA_CHECK(run(launch) == 1);

    launch.messages = {};
    std::ofstream(launch.input_events)
        << R"({"dialog":"ok","message":"There are no saved games.","steps":[
        {"frame":2,"events":[{"kind":"pointer_move","x":0,"y":90}]}]})";
    const auto still = frame(1);
    const auto moved = frame(2);
    OA_CHECK(still != moved);
    OA_CHECK(panel_rgb(still) == 0xccc8c3e007b4d3d2ULL);
    OA_CHECK(panel_rgb(moved) == 0xccc8c3e007b4d3d2ULL);
    std::ofstream(
        launch.input_events
    ) << R"({"dialog":"yesno","message":"Are you sure you want to delete the player 'Walk'?","steps":[]})";
    OA_CHECK(panel_rgb(frame(3)) == 0xdecf085cfd3a0808ULL);
}

/// Exit is covered. Dismissing over Play Computer returns the pointer to it,
/// so the next F2 opens the skirmish menu. Exit works after returning.
void modal(const fs::path& folder, const fs::path& scratch) {
    Launch launch;
    launch.folder = folder;
    launch.headless = true;
    launch.skip_intro = true;
    launch.mute = true;
    launch.frame_limit = 6;
    launch.input_events = scratch / "events.json";
    launch.snapshot = scratch / "menu.ppm";
    std::ofstream(launch.input_events) << R"({"dialog":"yesno","message":"A question","steps":[
        {"frame":1,"events":[{"kind":"button_down","x":87,"y":432},{"kind":"button_up"}]},
        {"frame":2,"events":[{"kind":"pointer_move","x":140,"y":305},{"kind":"button_down"}]},
        {"frame":3,"events":[{"kind":"button_up"}]},
        {"frame":4,"events":[{"kind":"key_down","scancode":59,"keycode":1073741883}]},
        {"frame":5,"events":[{"kind":"key_down","scancode":41,"keycode":27}]},
        {"frame":6,"events":[{"kind":"button_down","x":87,"y":432},{"kind":"button_up"}]}]})";
    std::ostringstream out;
    auto* previous = std::cout.rdbuf(out.rdbuf());
    const int status = run(launch);
    std::cout.rdbuf(previous);
    OA_CHECK(status == 0);
    OA_CHECK(
        out.str().find(
            "Message box yesno\nMessage answer 8\nOA screen f2menuskirmish\n"
            "OA screen mainmenu1\nExit was clicked: the game ends."
        ) != std::string::npos
    );
    OA_CHECK(out.str().find("OA button oa.") == std::string::npos);
    OA_CHECK(fs::exists(launch.snapshot));
}

} // namespace

int main(int argc, char** argv) {
    scripts();
    const auto folder = oa::test::require_kingdoms_game_directory("message box navigation");
    oa::AssetStore store(folder);
    (void)store.discover(oa::kingdoms_discovery_plan());
    initials(store);
    navigation(store);
    focus(store);
    const auto scratch = oa::test::make_scratch_directory("kingdoms-dialog-input");
    room_controls(folder, 0, 1500);
    room_controls(folder, 800, 800);
    room_controls(folder, 500, 500);
    network_units(folder, true, 0, true, 1500);
    network_units(folder, true, 800, true, 800);
    network_units(folder, true, 500, true, 500);
    network_units(folder, true, 0, false, 500);
    network_units(folder, true, 200, false, 200);
    network_units(folder, false, 0, true, 0);
    connection_screens(folder);
#if defined(__linux__)
    room_pings(folder);
#endif
    network_room(folder, true);
    network_room(folder, false);
    network_room(folder, true, true);
    network_room(folder, false, true);
#if defined(__linux__)
    lone_room(folder);
#endif
    room(folder, argc == 3 && std::string_view(argv[1]) == "--capture" ? argv[2] : "");
    modal(folder, scratch);
    running(folder, scratch);
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}
