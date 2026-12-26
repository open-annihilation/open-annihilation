// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed message boxes use the same desktop and frame path as the menu.
#include "input_script.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/base/text.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/app/multiplayer_fixture.hpp"
#include "lan.hpp"
#include "loopback_address.hpp"
#include "menu_play.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "unit_ceiling.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/screens_loadsave.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room_controls.hpp"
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
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <span>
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
namespace multiplayer = oa::kingdoms::ui::screens_multiplayer;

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
          R"({"dialog":"ok","message":"Hi","language":0,"steps":[]})",
          R"({"battle_menu_preview":1,"steps":[]})"})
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
    OA_CHECK(runtime_calls::open_room(game));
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
        // A guest sees where the host's limit stands and cannot move it.
        const auto* bar = field("MaxUnits");
        OA_CHECK(bar != nullptr && bar->value == 130);
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            game.cinema.input.push_back({kind, 539, 225});
            OA_CHECK(hooks.receive_input(hooks.context));
        }
        OA_CHECK(shown() == "150");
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
    // The host's computer player answers for nobody: its row shows the way to its machine.
    oa::kingdoms::ui::screens_skirmish::ComputerNames names;
    OA_CHECK(host.click_name(7, names) == RowClick::changed);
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
        while ((shown().size() < 3 || room.stage() < LanStage::seated) &&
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
            OA_CHECK(numbers.size() == 3);
            if (numbers.size() == 3)
                OA_CHECK(
                    numbers[0] == "0" && numbers[1] == std::to_string(measured) &&
                    numbers[2] == numbers[1]
                );
        }
        OA_CHECK(game.panel_root.children.data() == rows);
        return true;
    };
    OA_CHECK(visit());
    done = true;
    peer.join();
}
#endif

/// Reads the lines of talk a room shows. The network room has the name and the words of a
/// line in cells of their own.
std::vector<std::string> talk(const oa::formats::gui::Widget& panel) {
    std::vector<std::string> shown;
    int32_t row = -1;
    for (const auto& list : panel.children) {
        if (list.name.text != "UserChat")
            continue;
        for (const auto& cell : list.children) {
            const auto& words = cell.texts.at(static_cast<size_t>(cell.state)).text.text;
            if (shown.empty() || cell.y != row)
                shown.push_back(words);
            else
                shown.back() += ' ' + words;
            row = cell.y;
        }
    }
    return shown;
}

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
    game.war_room_launch_active = war_room;
    send({Kind::move, 333, 222});
    OA_CHECK(runtime_calls::open_room(game));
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
    // Only a host has something to do with another player's name.
    OA_CHECK(names[0]->hittable && names[1]->hittable == hosting);
    OA_CHECK(reads(*names[0]) == (hosting ? "Host" : "Join"));
    OA_CHECK(reads(*names[1]) == (hosting ? "Join" : "Host"));
    OA_CHECK(reads(*sides[0]) == "Aramon" && reads(*sides[1]) == "Taros");
    // A side's name stands in the middle of the place the layout gives it.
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
        const auto side = child(child(layout, std::to_string(row)), "PlayerSide");
        OA_CHECK(sides[row]->x == side.x && sides[row]->width == side.width);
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
    const auto lines = [&] { return talk(game.panel_root); };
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
    OA_CHECK(!game.skirmish);
    click(136, 420);
    OA_CHECK(game.oa_screens->screen_id() == (hosting ? "choosemap" : "viewmap"));
    OA_CHECK(game.menu->pointer_x() == 136 && game.menu->pointer_y() == 420);
    // Both rooms display the map's instructions, even when the header names a script.
    OA_CHECK(game.skirmish && game.skirmish->selection() == "Varro Passage");
    if (!game.skirmish)
        return;
    const auto& box = game.skirmish->panel().children;
    OA_CHECK(std::ranges::any_of(box, [&](const auto& field) {
        return field.name.text == "TextLine" &&
               reads(field) == "Fight with established bases and build restrictions.";
    }));
    // The list's own keys choose a map for the host. A guest has no list.
    send({Kind::key, 0, 0, menu_keys::end});
    OA_CHECK(game.skirmish->selection() == (hosting ? game.room_maps.back() : "Varro Passage"));
    send({Kind::key, 0, 0, menu_keys::home});
    OA_CHECK(game.skirmish->selection() == (hosting ? game.room_maps.front() : "Varro Passage"));
    if (!hosting) {
        // The host changes maps while View Map is up. Acknowledging the warning
        // uncovers the new name and an empty briefing, still over the room.
        game.match_ticks.reset();
        auto& info = LoadProbe::info(room, 1);
        oa::base::text::copy_terminated(info.map_name, "lost island");
        OA_CHECK(runtime_calls::open_room_map(game));
        OA_CHECK(game.requester && game.behind_dialog);
        OA_CHECK(std::ranges::any_of(game.message_box.root.children, [&](const auto& field) {
            return field.name.text == "Message" &&
                   reads(field) == "The map, lost island, doesn't exist.";
        }));
        if (!game.requester)
            return;
        click(500, 308);
        OA_CHECK(!game.requester && game.behind_dialog && game.message_box.choice == 1);
        OA_CHECK(game.oa_screens->screen_id() == "viewmap" && game.skirmish);
        if (!game.skirmish)
            return;
        const auto& shown = game.skirmish->panel().children;
        OA_CHECK(std::ranges::any_of(shown, [&](const auto& field) {
            return field.name.text == "MapName" && reads(field) == "Lost Island";
        }));
        OA_CHECK(std::ranges::none_of(shown, [](const auto& field) {
            return field.name.text == "TextLine";
        }));
    }
    send({Kind::key, 0, 0, escape});
    OA_CHECK(game.oa_screens->screen_id() == "battlemenumulti");
    OA_CHECK(!game.skirmish && !game.behind_dialog);
    if (!hosting) {
        namespace face = oa::kingdoms::ui::gui::toolkit_ops::face;
        const auto view = fields("ViewMap");
        OA_CHECK(view.size() == 1 && view.front()->state == face::disabled);
        click(136, 420);
        OA_CHECK(game.room_open() && !game.requester && !game.skirmish);
    }
    OA_CHECK(game.problem.empty());
}

/// Somebody in a row of a room picture.
struct PictureSeat {
    const char* name{};
    uint8_t side{}, colour{}, team{};
    bool ready{};
};

/// What a player says, and the name before it.
struct PictureLine {
    std::string_view name{}, words{};
};

/// What is done in a room before its picture is compared.
enum class Turn : uint8_t {
    none,
    closed_row,    ///< the host has closed the last row
    scrolled_back, ///< the upper arrow of the talk's bar is pressed once
    password       ///< the game has a password
};

/// The parts of a room's picture that are compared.
constexpr std::size_t picture_part_count = 10;

/// A state of the network room and what the original game showed in it.
struct RoomPicture {
    const char* state{};
    const char* language{};
    std::string_view map{};
    bool hosting{};
    std::array<PictureSeat, OA_KINGDOMS_PLAYER_COUNT> seats{};
    std::span<const std::string_view> ticked{};
    std::span<const PictureLine> lines{};
    uint16_t units{};
    std::array<uint64_t, picture_part_count> digests{};
    Turn turn{};
    /// The map box over that room, once its button is pressed. Zeros where it is not opened.
    std::array<uint64_t, 2> map_box{};
    /// The headings of the map box, for a language whose map names are not looked at.
    uint64_t map_headings{};
};

/// The rows of the network room and of the skirmish room.
constexpr uint8_t room_rows = 8;
constexpr uint8_t no_team = 4;
constexpr std::array<std::string_view, 2> usual_rules{"LineOfSight", "StartLocations"};
constexpr std::array<std::string_view, 4> turned_rules{
    "Mapping", "MonarchDeath", "CheatCodes", "CrusadesBalance"
};

/// All that is said. The third line is broken into two rows.
constexpr std::array<PictureLine, 8> all_lines{
    {{"Elsin:", "Will Aramon hold tonight?"},
     {"Kirenna:", "It will, and longer than you think"},
     {"Elsin:",
      "This is a long line of talk that must be broken into more than one row because the panel "
      "is not wide enough for all of its words"},
     {"Elsin:", "two"},
     {"Elsin:", "three"},
     {"Elsin:", "four"},
     {"Elsin:", "five"},
     {"Elsin:", "six"}}
};
constexpr std::span<const PictureLine> both_lines = std::span(all_lines).first<2>();
constexpr std::span<const PictureLine> long_line = std::span(all_lines).subspan<2, 1>();
/// Seven rows in a list of four.
constexpr std::span<const PictureLine> many_lines = std::span(all_lines).subspan<2>();

/// The parts of the picture that are compared: the headings, the marks and names, the sides,
/// colours and teams, the settings' words and lamps, the talk, the map's name with the help
/// line, then the Units row's label, slider and number, and the talk's scroll bar. The pings
/// and the pointer are not in them.
constexpr std::array<std::array<int32_t, 4>, picture_part_count> picture_parts{
    {{62, 34, 590, 50},
     {62, 52, 186, 238},
     {228, 52, 384, 238},
     {400, 52, 584, 214},
     {62, 268, 555, 364},
     {318, 414, 432, 478},
     {400, 214, 452, 240},
     {452, 214, 545, 240},
     {545, 214, 584, 240},
     {555, 268, 590, 364}}
};

/// The parts compared with the map box open: the whole screen but the Mutators button, which is
/// ours alone, and the rows the pointer is in.
constexpr std::array<std::array<int32_t, 4>, 2> map_box_parts{
    {{0, 26, 640, 408}, {0, 434, 640, 480}}
};

constexpr std::array<int32_t, 4> map_heading_part{104, 60, 536, 88};
constexpr std::array<int32_t, 4> typed_line_part{62, 366, 555, 392};

/// Digests of the original game's own screen, two copies of it in one room at 640 by 480.
constexpr RoomPicture room_pictures[]{
    {"the host alone",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xd31c62379307db49,
      0xc5b1a3df179a8f1c,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"a guest joined",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0xce3281ef10ba4914,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {0x43b9712aaf6d4c8a, 0x5d7e0aa07678878d}},
    {"the guest beside the host",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false}, {"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x3cf28845dbe76af8,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {0xef10279dca78f143, 0xdf21d1f63d1c5b0a}},
    {"the host playing for Taros",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 1, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0x9a6b044371c1ed74,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"the host playing for Veruna",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 2, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0x8d697c5b8674986d,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"the host playing for Zhon",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 3, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0x0385f6af1d30f644,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"the host playing for Creon",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 7, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0xb2e6ec73f9eb6481,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"colours and teams",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 2, 0, true}, {"Kirenna", 1, 1, 1, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0xf9380828dc58a810,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"colours and teams, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, 1, false}, {"Elsin", 0, 2, 0, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x597e1cf17411634a,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"every setting turned",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 2, 0, true}, {"Kirenna", 1, 1, 1, false}}},
     turned_rules,
     {},
     360,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0xf9380828dc58a810,
      0x6f87dc5678136d2d,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x19605aaee88111b0,
      0xc11c202591c86b40,
      0xca8c832e4dcc461c}},
    {"every setting turned, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, 1, false}, {"Elsin", 0, 2, 0, true}}},
     turned_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x597e1cf17411634a,
      0x2f59014ac28cd677,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"talk",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, 1, false}, {"Elsin", 0, 2, 0, true}}},
     usual_rules,
     both_lines,
     360,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x597e1cf17411634a,
      0x6d69963ce8fce429,
      0xa9b88b244542fe8c,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x39895a85e2dd04f3,
      0xc11c202591c86b40,
      0xca8c832e4dcc461c}},
    {"a guest ready",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, 1, true}, {"Elsin", 0, 2, 0, true}}},
     usual_rules,
     both_lines,
     360,
     {0xe8cebe7da846e4e8,
      0x98ab23565e5a7f2f,
      0x597e1cf17411634a,
      0x6d69963ce8fce429,
      0xa9b88b244542fe8c,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x39895a85e2dd04f3,
      0xc11c202591c86b40,
      0xca8c832e4dcc461c}},
    {"a long line of talk, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, no_team, false}, {"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     std::span(all_lines).first<3>(),
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x526efa8e2dbeb6c1,
      0x6d69963ce8fce429,
      0xa11885e54bd9f986,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"more talk than fits, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 1, 1, no_team, false}, {"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     all_lines,
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x526efa8e2dbeb6c1,
      0x6d69963ce8fce429,
      0x03ad8c5c2ac0ece1,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0x8b4ff67fc090dbbe}},
    {"a computer player in the last row",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true},
       {"Kirenna", 0, 1, no_team, false},
       {},
       {},
       {},
       {},
       {},
       {"AI Kevin", 0, 2, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xc380baab286095dd,
      0xa794ec9dda4c5c13,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"a computer player, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false},
       {"Elsin", 0, 0, no_team, true},
       {"AI Kevin", 0, 2, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xeecc919b3824f8ad,
      0xce3dcd8e22e9a19d,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"computer players in the rows that were clicked",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true},
       {"Kirenna", 0, 1, no_team, false},
       {"AI Joe", 0, 3, no_team, true},
       {},
       {},
       {"AI Brad", 0, 4, no_team, true},
       {},
       {"AI Kevin", 0, 2, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xa130f2fe1bf99517,
      0xd13abd7cda6a2746,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"computer players in the order they came, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false},
       {"Elsin", 0, 0, no_team, true},
       {"AI Kevin", 0, 2, no_team, true},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Brad", 0, 4, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x3813936464dce38f,
      0xdab65382b7a6bb75,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"eight players",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true},
       {"Kirenna", 0, 1, no_team, false},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Ingrid", 0, 5, no_team, true},
       {"AI Mark", 0, 6, no_team, true},
       {"AI Brad", 0, 4, no_team, true},
       {"AI Jens", 0, 7, no_team, true},
       {"AI Kevin", 0, 2, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x2f078217f3dc7b23,
      0x7c1fee6775da438d,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"eight players, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false},
       {"Elsin", 0, 0, no_team, true},
       {"AI Kevin", 0, 2, no_team, true},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Brad", 0, 4, no_team, true},
       {"AI Ingrid", 0, 5, no_team, true},
       {"AI Mark", 0, 6, no_team, true},
       {"AI Jens", 0, 7, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x8ec9fcae7826ebec,
      0x062f5dc9e79f6925,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"the last row closed beside a guest",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true},
       {"Kirenna", 0, 1, no_team, false},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Ingrid", 0, 5, no_team, true},
       {"AI Mark", 0, 6, no_team, true},
       {"AI Brad", 0, 4, no_team, true},
       {"AI Jens", 0, 7, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x607d9810d3d54157,
      0xab288a9c2077e5f6,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::closed_row},
    {"a row the host closed, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false},
       {"Elsin", 0, 0, no_team, true},
       {},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Brad", 0, 4, no_team, true},
       {"AI Ingrid", 0, 5, no_team, true},
       {"AI Mark", 0, 6, no_team, true},
       {"AI Jens", 0, 7, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x3a164836e13ebfe0,
      0x9e99df602eeedeb0,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"a row left empty by a guest",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true},
       {},
       {"AI Joe", 0, 3, no_team, true},
       {"AI Ingrid", 0, 5, no_team, true},
       {"AI Mark", 0, 6, no_team, true},
       {"AI Brad", 0, 4, no_team, true},
       {"AI Jens", 0, 7, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x4d13617b6cc91674,
      0xaae30cc60443e8ae,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::closed_row},
    {"a password, once a guest joined",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}, {"Kirenna", 0, 1, no_team, false}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0x9014697ac8686222,
      0xce3281ef10ba4914,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::password},
    {"a password, for the guest",
     "english",
     "abnar's terrace",
     false,
     {{{"Kirenna", 0, 1, no_team, false}, {"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xa22a00741fac8951,
      0x3cf28845dbe76af8,
      0x6d69963ce8fce429,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x8d77c6d03d25d538,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::password},
    {"the host in German",
     "german",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, 0, true}}},
     usual_rules,
     {},
     150,
     {0x068cdae7af33583e,
      0x800e73b90ce0c8c8,
      0x4f1e49d621077756,
      0x52df7753294613f2,
      0x9742041224600f64,
      0xa1f43b7d709ef738,
      0xfce7bb31251249ce,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {},
     0x65440d1719a1fdd0},
    {"the host in French",
     "french",
     "abnar's terrace",
     true,
     {{{"Elsan", 0, 0, 0, true}}},
     usual_rules,
     {},
     150,
     {0x23afad4bfe91bb57,
      0x5fe74f69940cf28a,
      0x8933f204fc86cc70,
      0x42bbd846b74e5541,
      0x9742041224600f64,
      0xbebc0f2980255a1c,
      0xde1385570c846994,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {},
     0xee1fc5b8113d10b5},
    {"the host in Italian",
     "italian",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, 0, true}}},
     usual_rules,
     {},
     150,
     {0x0a7ddf609a57cda2,
      0x97229abdb0efccf7,
      0x4f1e49d621077756,
      0xdd5317105f8e2ced,
      0x9742041224600f64,
      0x28aa6e68d060c0e0,
      0x71899b5a4a9b7d28,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {},
     0xf8bf819707be30d2},
    {"the host in Spanish",
     "spanish",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, 0, true}}},
     usual_rules,
     {},
     150,
     {0x533a320ebe9e2a4f,
      0x0b562b84c709e522,
      0x931809007865c170,
      0x3864be25fd783b01,
      0x9742041224600f64,
      0x07a1d0baf0599bf8,
      0x11f3e80aae8d1272,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::none,
     {},
     0x441263705ff0a804},
    {"a row the host closed",
     "english",
     "angvir's maze",
     true,
     {{{"Elsin", 0, 2, 0, true},
       {"enna", 0, 7, no_team, false},
       {"AI Steve", 0, 6, no_team, true},
       {"AI Jim", 0, 5, no_team, true},
       {"AI Nicole", 0, 4, no_team, true},
       {"AI Eric", 0, 3, no_team, true},
       {"AI Matt", 0, 1, no_team, true},
       {}}},
     usual_rules,
     both_lines,
     360,
     {0xe8cebe7da846e4e8,
      0x1f595ce0c3407eb7,
      0x38591cd8feaf73b0,
      0x15490be550ce7c25,
      0xa9b88b244542fe8c,
      0x5f112da168d5a2bf,
      0x00b693feb248a5db,
      0x19605aaee88111b0,
      0xc11c202591c86b40,
      0xca8c832e4dcc461c},
     Turn::closed_row},
    {"a long line of talk",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     long_line,
     150,
     {0xe8cebe7da846e4e8,
      0xd31c62379307db49,
      0xc5b1a3df179a8f1c,
      0x15490be550ce7c25,
      0xe575edcd300cff15,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c}},
    {"more talk than fits",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     many_lines,
     150,
     {0xe8cebe7da846e4e8,
      0xd31c62379307db49,
      0xc5b1a3df179a8f1c,
      0x15490be550ce7c25,
      0x03ad8c5c2ac0ece1,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0x8b4ff67fc090dbbe}},
    {"talk scrolled back",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     many_lines,
     150,
     {0xe8cebe7da846e4e8,
      0xd31c62379307db49,
      0xc5b1a3df179a8f1c,
      0x15490be550ce7c25,
      0x9440d4591e2ee227,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0x7391ba18b8c119ec},
     Turn::scrolled_back},
    {"a password",
     "english",
     "abnar's terrace",
     true,
     {{{"Elsin", 0, 0, no_team, true}}},
     usual_rules,
     {},
     150,
     {0xe8cebe7da846e4e8,
      0xd31c62379307db49,
      0xc5b1a3df179a8f1c,
      0x15490be550ce7c25,
      0x9742041224600f64,
      0xd2b8f243c33d9094,
      0x00b693feb248a5db,
      0x5c9bdf9583140ebf,
      0x53fb46c7cf54a20c,
      0xca8c832e4dcc461c},
     Turn::password},
};

/// Tells whether the empty line of talk in a network room's picture shows its caret.
bool caret_shown(const oa::kingdoms::present::surface::Frame& frame) {
    constexpr int32_t caret_x = 69;
    constexpr int32_t caret_y = 379;
    constexpr uint32_t bright = 20;
    // The backdrop is nearly black there, and the caret is light grey.
    const uint32_t sample = frame.pixels()[caret_y * frame.stride() + caret_x];
    return (sample & 0x1fU) > bright;
}

/// The network room looks as the original game's does in each state, for the host and for a guest.
void room_pictures_match(const fs::path& folder) {
    namespace setup = oa::kingdoms::ui::screens_skirmish;
    // The original's slider ends at 500 units.
    const SettingsUnits settings(500);
    std::ostringstream log;
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    // A scripted match uses the plain connection screens.
    game.match_ticks = 1;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    fixture::bind_measures(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    for (const auto kind : {Kind::move, Kind::press, Kind::release})
        send({kind, 518, 300});
    for (const auto& picture : room_pictures) {
        game.options.set_text("InterfaceOptions", "Language", picture.language);
        show_interface_language(game);
        game.computer_names.reset();
        game.lan = std::make_unique<LanRoom>(picture.hosting, log);
        auto& room = *game.lan;
        if (picture.turn == Turn::password && picture.hosting)
            OA_CHECK(room.password("gate"));
        LoadProbe::arm(room, picture.hosting ? 1 : 2, picture.hosting ? 2 : 1);
        oa::kingdoms::KingdomsMatchSettings rules{};
        for (const std::string_view rule :
             {"MapScript",
              "LineOfSight",
              "Mapping",
              "MonarchDeath",
              "StartLocations",
              "CheatCodes",
              "CrusadesBalance"})
            OA_CHECK(
                setup::change_rule(
                    rules, rule, std::ranges::find(picture.ticked, rule) != picture.ticked.end()
                )
            );
        for (uint8_t seat = 0; seat < picture.seats.size(); ++seat) {
            const auto& shown = picture.seats[seat];
            auto& player = LoadProbe::game(room).players[seat];
            auto& info = LoadProbe::info(room, seat);
            player.occupied = shown.name != nullptr;
            player.player_info = seat + 1U;
            if (shown.name == nullptr)
                continue;
            std::ranges::fill(player.name, '\0');
            std::ranges::copy(std::string_view(shown.name), player.name);
            info.host = seat == (picture.hosting ? 0 : 1);
            info.side = shown.side;
            info.colour = shown.colour;
            oa::kingdoms::sim::core::phases::info_alliance_mark(info).mark = shown.team;
            constexpr uint8_t ready = 0x20;
            info.session_flags = shown.ready ? ready : 0;
            info.unit_modulus_low = picture.units;
            std::ranges::fill(info.map_name, '\0');
            std::ranges::copy(picture.map, info.map_name);
            store_settings(info, rules);
        }
        if (picture.turn == Turn::closed_row)
            LoadProbe::close_row(room, room_rows - 1);
        if (picture.turn == Turn::password && !picture.hosting)
            oa::kingdoms::ui::multiplayer::apply_game_password(LoadProbe::info(room, 1), "gate");
        game.room_lines.clear();
        for (const auto& [name, words] : picture.lines) {
            auto& line = game.room_lines.emplace_back();
            line.speaker = name;
            line.text = words;
        }
        OA_CHECK(runtime_calls::open_room(game));
        if (picture.turn == Turn::scrolled_back)
            for (const auto kind : {Kind::move, Kind::press, Kind::release})
                send({kind, 568, 283});
        send({Kind::move, 300, 408});
        if (!game.problem.empty())
            std::cerr << picture.state << ": " << game.problem << '\n';
        for (size_t part = 0; part < picture_parts.size(); ++part) {
            const auto digest = part_digest(*game.composed, picture_parts[part]);
            if (digest != picture.digests[part])
                std::cerr << "The room with " << picture.state << " differs in part " << part
                          << ": " << std::hex << digest << std::dec << '\n';
            OA_CHECK(digest == picture.digests[part]);
        }
        if (picture.map_box[0] == 0 && picture.map_headings == 0)
            continue;
        // The original's caret blinks: about half of the frames show it, wherever the pointer is.
        const auto blinks = [&] {
            constexpr int32_t frames = 64;
            constexpr int32_t few = 16;
            int32_t lit = 0;
            std::set<uint64_t> looks;
            for (int32_t frame = 0; frame < frames; ++frame) {
                send({Kind::move, 300, 408});
                lit += caret_shown(*game.composed) ? 1 : 0;
                looks.insert(part_digest(*game.composed, typed_line_part));
            }
            return looks.size() == 2 && lit > few && lit < frames - few;
        };
        OA_CHECK(blinks());
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            send({kind, 140, 435});
        // The box opens under a pointer on its Cancel, and says so once the pointer moves.
        OA_CHECK(game.skirmish && game.menu->help_text().empty());
        send({Kind::move, 300, 408});
        if (picture.map_headings != 0) {
            const auto digest = part_digest(*game.composed, map_heading_part);
            if (digest != picture.map_headings)
                std::cerr << "The map box's headings with " << picture.state
                          << " differ: " << std::hex << digest << std::dec << '\n';
            OA_CHECK(digest == picture.map_headings);
        }
        for (size_t part = 0; picture.map_box[0] != 0 && part < map_box_parts.size(); ++part) {
            const auto digest = part_digest(*game.composed, map_box_parts[part]);
            if (digest != picture.map_box[part])
                std::cerr << "The map box over the room with " << picture.state
                          << " differs in part " << part << ": " << std::hex << digest << std::dec
                          << '\n';
            OA_CHECK(digest == picture.map_box[part]);
        }
        send({Kind::key, 0, 0, menu_keys::escape});
        // The caret is back once the map box is gone, and once a message is answered.
        OA_CHECK(blinks());
        OA_CHECK(runtime_calls::show_message(game, {"ok", "Not yet.", picture.language}));
        OA_CHECK(game.behind_dialog && game.requester);
        if (game.behind_dialog)
            OA_CHECK(!caret_shown(*game.behind_dialog));
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            send({kind, 500, 310});
        OA_CHECK(!game.requester && game.room_open());
        OA_CHECK(blinks());
    }
}

/// One step through the menus, and the foot of the screen it leads to.
struct FootStep {
    const char* state{};
    /// Where the button is; a step without one presses Escape under a resting pointer. The pointer
    /// does not move to the place it stands at.
    std::array<int32_t, 2> button{};
    /// The digest of the foot in the original game's own picture after the same step.
    uint64_t foot{};
};

constexpr std::array<int32_t, 2> escape_pressed{-1, -1};

/// The help line of the menus with the ground around it, and what a box over them leaves of it.
constexpr std::array<int32_t, 4> foot_part{172, 434, 468, 480};

/// A box covers an empty help line. The word under the pointer is back when the box goes and the
/// pointer has not moved. A screen opens with an empty line.
constexpr FootStep foot_steps[]{
    {"Options", {553, 434}, 0xbb7172743bcaef2e},
    {"the main menu after Escape in Options", escape_pressed, 0x84502050bc49d230},
    {"Options once more", {553, 434}, 0xbb7172743bcaef2e},
    {"Options, Sound", {361, 138}, 0xbb7172743bcaef2e},
    {"Options, Music", {284, 137}, 0xbb7172743bcaef2e},
    {"Options, Interface", {207, 138}, 0xbb7172743bcaef2e},
    {"Options, Visual", {434, 137}, 0xbb7172743bcaef2e},
    {"the main menu after Cancel in Options", {140, 374}, 0x6d5c7cdcfe707495},
    {"the skirmish room, pressed under the pointer that closed Options",
     {140, 374},
     0x17c087c117b60e18},
    {"Options over the skirmish room", {500, 434}, 0x4848fd9691f2bdb5},
    {"the skirmish room after Escape in Options", escape_pressed, 0x09fefacc9b467338},
    {"Options over the skirmish room once more", {500, 434}, 0x4848fd9691f2bdb5},
    {"the skirmish room after Cancel in Options", {140, 374}, 0x17c087c117b60e18},
    {"Load over the skirmish room", {143, 434}, 0x4848fd9691f2bdb5},
    {"the skirmish room after Escape in Load", escape_pressed, 0xf840e142f868fb23},
    {"the main menu after the skirmish room", {78, 432}, 0x6d5c7cdcfe707495},
    {"the list of games", {499, 257}, 0xe04d1d9d9811d07b},
    {"the box to host", {495, 434}, 0x1c5dd295003d96f8},
    {"the list of games after Escape in the box to host, its hint just gone",
     escape_pressed,
     0xe04d1d9d9811d07b},
    {"the box to host once more", {495, 434}, 0x1c5dd295003d96f8},
    {"the list of games after Escape in the box to host once more",
     escape_pressed,
     0x0ff0f2e1ae812929},
    {"the address box", {141, 434}, 0x1c5dd295003d96f8},
    {"the list of games after Escape in the address box", escape_pressed, 0x84b7bc7532e1f49b},
    {"the address box once more", {141, 434}, 0x1c5dd295003d96f8},
    {"the list of games after Cancel in the address box", {239, 291}, 0xe04d1d9d9811d07b},
    {"the main menu after the list of games", {76, 432}, 0x6d5c7cdcfe707495},
};

/// The foot of each screen says what the original game's says from its first picture on.
void feet_match() {
    MenuPlay play;
    auto& game = play.run;
    if (!play.hooks.create(&game) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    bind_lan(game);
    // Deliver each event separately so a stationary press needs no preceding move.
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(play.hooks.receive_input(&game));
    };
    for (const auto& step : foot_steps) {
        const auto [x, y] = step.button;
        if (step.button == escape_pressed)
            play.key(menu_keys::escape);
        else {
            if (x != game.menu->pointer_x() || y != game.menu->pointer_y())
                send({Kind::move, x, y});
            send({Kind::press, x, y});
            send({Kind::release, x, y});
        }
        // Closing Options leaves the pointer on Play the Machine, whose film waits for a move.
        OA_CHECK(!game.hover.active());
        const auto foot = part_digest(*game.composed, foot_part);
        if (foot != step.foot)
            std::cerr << "The foot of " << step.state << " differs: " << std::hex << foot
                      << std::dec << '\n';
        OA_CHECK(foot == step.foot);
    }
}

/// The boxes of a network room's settings, from the top.
constexpr std::array<std::string_view, 6> setting_boxes{
    "LineOfSight", "Mapping", "MonarchDeath", "StartLocations", "CheatCodes", "CrusadesBalance"
};

/// Finds a control of the panel on screen, or null.
const oa::formats::gui::Widget*
shown_control(const Runtime& game, std::string_view name, std::size_t at = 0) {
    for (const auto& control : game.panel_root.children)
        if (control.name.text == name && at-- == 0)
            return &control;
    return nullptr;
}

/// Gives a control the focus with Tab alone.
template <class Send>
bool tab_to(Runtime& game, std::string_view name, Send send) {
    for (std::size_t tabs = 0; tabs <= game.panel_root.children.size(); ++tabs) {
        if (game.pad_focus && game.pad_focus->name == name)
            return true;
        send({Kind::key, 0, 0, menu_keys::tab});
    }
    return false;
}

/// Checks a part of the picture shown, and prints the digest of one that differs.
void part_matches(
    const Runtime& game,
    std::string_view what,
    const std::array<int32_t, 4>& part,
    uint64_t expected
) {
    const auto digest = part_digest(*game.composed, part);
    if (digest != expected)
        std::cerr << what << " differs: " << std::hex << digest << std::dec << '\n';
    OA_CHECK(digest == expected);
}

/// The skirmish room's players and maps look as the original game's do, as the room opens and
/// once a computer is seated and the player has turned their side and colour.
void skirmish_pictures_match(const fs::path& folder) {
    // The names, sides, coats of arms, teams and maps in the original's own screen.
    constexpr std::array<std::array<int32_t, 4>, 5> parts{
        {{64, 56, 196, 238},
         {196, 56, 284, 238},
         {284, 56, 306, 238},
         {306, 56, 380, 238},
         {210, 275, 590, 391}}
    };
    constexpr std::array<uint64_t, 5> opened{
        0x97f2387d8f6a2e0c,
        0x69bbb1afb3cbd5f1,
        0xcdcc8d5bcbc4f777,
        0xa00ea81b6901a142,
        0xdd6ad9de7ce31389
    };
    constexpr std::array<uint64_t, 5> changed{
        0x78a9fb386cddf189,
        0xbeed0b0ec1f2c6ce,
        0xe8ae1e2473df9cb0,
        0xa00ea81b6901a142,
        0xdd6ad9de7ce31389
    };
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    const auto click = [&](int32_t x, int32_t y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            game.cinema.input.push_back({kind, x, y});
        game.cinema.input.push_back({Kind::move, 0, 0});
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    // The computers draw their names by lot, so each gets the name it has in the original's
    // picture. Its row shows the name once its team has gone all the way round.
    const auto name_computer = [&](std::size_t seat, std::string_view name) {
        constexpr int32_t team_x = 342, first_row = 72, row_height = 22, teams = 5;
        auto& player = game.setup_battle->game.players[seat];
        OA_CHECK(player.occupied);
        std::ranges::fill(player.name, '\0');
        std::ranges::copy(name, player.name);
        for (int32_t turn = 0; turn < teams; ++turn)
            click(team_x, first_row + row_height * static_cast<int32_t>(seat));
    };
    const auto matches = [&](std::string_view state, const std::array<uint64_t, 5>& expected) {
        for (std::size_t part = 0; part < parts.size(); ++part) {
            const auto digest = part_digest(*game.composed, parts[part]);
            if (digest != expected[part])
                std::cerr << "The skirmish room " << state << " differs in part " << part << ": "
                          << std::hex << digest << std::dec << '\n';
            OA_CHECK(digest == expected[part]);
        }
    };
    click(121, 298);
    OA_CHECK(game.in_setup);
    name_computer(1, "AI Dirk");
    matches("as it opens", opened);
    click(110, 116);
    name_computer(2, "AI Steve");
    click(257, 72);
    click(294, 72);
    matches("with a second computer", changed);
}

/// Seats players of different sides, colours and teams in a room without a socket. The host
/// has one computer player in each row after the second.
void seat_players(LanRoom& room, bool hosting, uint8_t count, std::string_view map) {
    LoadProbe::arm(room, hosting ? 1 : 2, hosting ? 2 : 1);
    constexpr std::array<const char*, room_rows> names{
        "Elsin", "Kirenna", "AI Steve", "AI Jim", "AI Nicole", "AI Eric", "AI Matt", "AI Culin"
    };
    constexpr uint8_t ready = 0x20, team_count = 4;
    // Aramon, Taros, Veruna, Zhon and Creon in the installed table.
    constexpr std::array<uint8_t, 5> sides{0, 1, 2, 3, 7};
    for (uint8_t seat = 0; seat < count; ++seat) {
        auto& player = LoadProbe::game(room).players[seat];
        auto& info = LoadProbe::info(room, seat);
        player.occupied = 1;
        player.player_info = seat + 1U;
        std::ranges::fill(player.name, '\0');
        std::ranges::copy(std::string_view(names[seat]), player.name);
        info.host = (seat == 0) == hosting;
        info.side = sides[seat % sides.size()];
        info.colour = seat;
        oa::kingdoms::sim::core::phases::info_alliance_mark(info).mark = seat % team_count;
        info.session_flags = seat % 2 == 0 ? ready : 0;
        info.unit_modulus_low = 200;
        std::ranges::fill(info.map_name, '\0');
        std::ranges::copy(map, info.map_name);
    }
}

/// The online session's dialogue, which has the people of a gathering.
struct GatheredPeople final : multiplayer::WarRoomDialogue {
    std::string_view active{"bywarconsole"};
    std::vector<multiplayer::DialogueRow> rows{};
    multiplayer::DialogueList list{"PeopleList", multiplayer::DialogueRows::people};

    /// Changes who is in the gathering.
    void gather(std::initializer_list<const char*> names) {
        // Only the War Room shows the heading.
        rows = {{.text = "2 Battles", .font = "Times New Roman (100).gaf", .heading = true}};
        for (const char* name : names)
            rows.push_back(
                {.text = name,
                 .font = "B_Times New Roman (100).gaf",
                 .before = {"png ranks\\BYPlayerRankIcons.tsf", "BYPlayerRankIcons", 1},
                 .after = {"BYIconsLatency.Gaf", "Latency_Icons", 2}}
            );
        list.rows = rows;
        ++list.revision;
    }

    std::string_view screen() const override { return active; }

    void opened(oa::formats::gui::Widget&, const oa::AssetStore&) override {}

    bool refresh(oa::formats::gui::Widget&, const oa::AssetStore&) override { return false; }

    void press(oa::formats::gui::Widget&, std::string_view) override {}

    void dismiss() override {}

    multiplayer::DialogueNotice take_notice() override { return {}; }

    void agree() override {}

    std::size_t text_limit(std::string_view) const override { return 15; }

    bool masked(std::string_view) const override { return false; }

    std::span<const multiplayer::DialoguePicture> pictures() const override { return {}; }

    multiplayer::DialogueScroll scroll() const override { return {}; }

    void scroll_to(int32_t) override {}

    std::span<const multiplayer::DialogueList> lists() const override { return {&list, 1}; }
};

/// Each press belongs to the field that had the caret, even if the window
/// delivers the character after another event or in a later frame.
void connection_letters() {
    MenuPlay play;
    auto& game = play.run;
    OA_CHECK(play.hooks.create(&game));
    play.click(518, 300);
    play.click(495, 435);
    if (!game.opponents || game.opponents->current() != "hostgame") {
        OA_CHECK(false);
        return;
    }
    const auto frame = [&](std::initializer_list<MenuEvent> events) {
        game.cinema.input.insert(game.cinema.input.end(), events);
        OA_CHECK(play.hooks.receive_input(&game));
    };
    const auto value = [&](std::string_view name) {
        for (const auto& control : game.opponents->controls())
            if (control.name.text == name)
                return control.edit_text.text;
        OA_CHECK(false);
        return std::string{};
    };
    const MenuEvent down{Kind::key, 0, 0, 'k'}, up{Kind::key_up, 0, 0, 'k'};
    const MenuEvent letter{.kind = Kind::text, .text = "k"};
    for (const auto field : {"GameName", "GamePassword"}) {
        OA_CHECK(value(field).empty());
        frame({down, letter, up});
        OA_CHECK(value(field) == "k");
        frame({down, {Kind::move, 310, 220}, letter, up});
        OA_CHECK(value(field) == "kk");
        frame({down});
        frame({letter, up});
        OA_CHECK(value(field) == "kkk");
        frame({down, up, letter});
        OA_CHECK(value(field) == "kkkkk");
        // With Caps Lock, the text of the held key is not the letter of its keycode.
        frame({down});
        frame({{Kind::move, 312, 220}, {.kind = Kind::text, .text = "K"}, up});
        OA_CHECK(value(field) == "kkkkkK");
        // A held key that repeats, with its text a frame behind.
        frame({down, down});
        frame({letter, letter, up});
        frame({{.kind = Kind::text, .text = "x"}});
        frame({{.kind = Kind::text, .text = "pad"}});
        OA_CHECK(value(field) == "kkkkkKkkxpad");
        frame({down, {Kind::key, 0, 0, menu_keys::tab}});
        frame({letter, up});
        OA_CHECK(value(field) == "kkkkkKkkxpadk");
    }
    OA_CHECK(value("PlayerName").empty());
    // A message over the box keeps what is typed from the field under it.
    OA_CHECK(runtime_calls::show_message(game, {"ok", "Covered"}));
    frame({{.kind = Kind::text, .text = "hidden"}});
    runtime_calls::drop_message(game);
    OA_CHECK(value("PlayerName").empty());
    frame({down, {Kind::key, 0, 0, menu_keys::escape}});
    play.click(495, 435);
    frame({letter, up});
    OA_CHECK(value("GameName").empty());
}

/// The lamp brings in the gathering's people and follows their changes.
void people_gather_in_the_room(Runtime& game) {
    GatheredPeople gathered;
    game.online_table.context = &gathered;
    game.online_table.online_dialogue = [](void* context) -> multiplayer::WarRoomDialogue* {
        return static_cast<GatheredPeople*>(context);
    };
    const auto shown = [&] {
        std::vector<std::string> names;
        const auto* list = oa::kingdoms::ui::gui::panel::find(game.panel_root, "PeopleList");
        OA_CHECK(list != nullptr);
        if (list != nullptr)
            for (const auto& cell : list->children)
                if (!cell.texts.empty() && !cell.texts.front().text.text.empty())
                    names.push_back(cell.texts.front().text.text);
        return names;
    };
    const auto picture = [&] {
        OA_CHECK(runtime_calls::compose_menu(game));
        const auto* list = oa::kingdoms::ui::gui::panel::find(game.panel_root, "PeopleList");
        OA_CHECK(list != nullptr);
        return part_digest(
            *game.composed, {list->x, list->y, list->x + list->width, list->y + list->height}
        );
    };
    using Names = std::vector<std::string>;
    gathered.gather({"oa_guest", "Vex"});
    OA_CHECK(runtime_calls::open_room(game));
    OA_CHECK(shown().empty());
    const auto press_lamp = [&] {
        auto hooks = game.game_hooks();
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            game.cinema.input.push_back({kind, 366, 376});
            OA_CHECK(hooks.receive_input(hooks.context));
        }
    };
    press_lamp();
    OA_CHECK(game.menu->help_text() == "Public Chat");
    OA_CHECK(shown() == (Names{"oa_guest", "Vex"}));
    const auto both = picture();
    OA_CHECK(!runtime_calls::take_room_chat(game));
    gathered.gather({"Vex"});
    OA_CHECK(runtime_calls::take_room_chat(game) && shown() == Names{"Vex"});
    OA_CHECK(picture() != both);
    // The panel is made anew for a change in the room, with the people in it.
    OA_CHECK(runtime_calls::open_room(game) && shown() == Names{"Vex"});
    const auto* people = oa::kingdoms::ui::gui::panel::find(game.panel_root, "PeopleList");
    if (people) {
        const auto shows = [&](std::string_view sequence) {
            return std::ranges::any_of(people->children, [&](const auto& cell) {
                return !cell.frames.empty() && cell.frames.front().sequence.text == sequence;
            });
        };
        OA_CHECK(shows("BYPlayerRankIcons"));
        OA_CHECK(shows("Latency_Icons"));
    }
    // A wide name leaves room for the speed sign on the same row.
    constexpr auto wide = "WWWWWWWWWWWWWWW";
    gathered.gather({wide});
    OA_CHECK(runtime_calls::take_room_chat(game));
    const auto clipped = shown();
    OA_CHECK(
        clipped.size() == 1 && std::string_view(wide).starts_with(clipped.front()) &&
        clipped.front() != wide
    );
    press_lamp();
    OA_CHECK(shown().empty());
    gathered.gather({"Kirenna"});
    (void)runtime_calls::take_room_chat(game);
    OA_CHECK(shown().empty());
    press_lamp();
    OA_CHECK(shown() == Names{"Kirenna"});
    gathered.gather({});
    OA_CHECK(runtime_calls::take_room_chat(game) && shown().empty());
    // A change of the panel in the same room keeps an unsent draft.
    OA_CHECK(runtime_calls::type_room_line(game, "unfinished"));
    OA_CHECK(runtime_calls::open_room(game));
    OA_CHECK(game.menu->edit_text() == "unfinished");
    game.online_table = {};
}

/// The host's map box looks as the original game's does, over the room and with another map
/// chosen. Then the War Room's battle room.
void map_box_and_war_room_match(const fs::path& folder) {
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
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    fixture::bind_measures(game.session, *game.store);
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            game.cinema.input.push_back({kind, x, y});
            OA_CHECK(hooks.receive_input(hooks.context));
        }
    };
    click(518, 300);
    game.lan = std::make_unique<LanRoom>(true, log);
    seat_players(*game.lan, true, 2, "abnar's terrace");
    OA_CHECK(runtime_calls::open_room(game));
    click(140, 435);
    OA_CHECK(game.oa_screens->screen_id() == "choosemap");
    // Digests of the original game's own box, without the button its pointer stands on.
    part_matches(game, "The map box", {78, 33, 562, 404}, 0x9b9530e265e30ee5);
    click(150, 142);
    part_matches(game, "The chosen map's row", {170, 60, 344, 205}, 0xf909274551370efc);
    part_matches(game, "The chosen map's lines", {104, 224, 536, 404}, 0x6a60b911a627c789);
    game.cinema.input.push_back({Kind::key, 0, 0, menu_keys::escape});
    OA_CHECK(hooks.receive_input(hooks.context));

    // Our room without a connected gathering. The next check attaches one.
    constexpr uint64_t own_war_room = 0x5889eebf3c43994b;
    game.lan = std::make_unique<LanRoom>(true, log);
    seat_players(*game.lan, true, 3, " adamantine gate");
    game.war_room_launch_active = true;
    game.room_lines.clear();
    OA_CHECK(runtime_calls::open_room(game));
    OA_CHECK(game.oa_screens->screen_id() == "bybattlemenumulti");
    game.cinema.input.push_back({Kind::move, 300, 408});
    OA_CHECK(hooks.receive_input(hooks.context));
    part_matches(game, "The War Room's room", {0, 0, 640, 448}, own_war_room);
    game.cinema.input.push_back({Kind::move, 480, 72});
    OA_CHECK(hooks.receive_input(hooks.context));
    OA_CHECK(game.menu->help_text() == "Monarch Expendable");
    const auto* talk = oa::kingdoms::ui::gui::panel::find(game.panel_root, "UserChat");
    OA_CHECK(talk && talk->rows_at_bottom);
    people_gather_in_the_room(game);
}

/// The box a rejection opens in each language of the game.
struct RejectionPicture {
    const char* language{};
    uint64_t question{}; ///< what the host is asked
    uint64_t notice{};   ///< what the player who was put out is told
};

/// Digests of the original game's own boxes, three copies of it in one room.
constexpr RejectionPicture rejection_pictures[]{
    {"english", 0x4a9dd341bb4a9185, 0xade4f75e01e7dad7},
    {"german", 0xc89d96876a3a73c7, 0x779166bb4a60eb5c},
    {"french", 0x4df2e36b2817726c, 0x1067ef004ae9c8bf},
    {"italian", 0xfcb890aca50a74e3, 0xe72b0633243085b6},
    {"spanish", 0x4a589857de563542, 0xba4e11ac9df295ca},
};
/// The place of a message box, clear of the pointer.
constexpr std::array<int32_t, 4> message_part{80, 145, 560, 344};

/// A host who clicks another player's name is asked whether to put them out, in a box that is
/// the original's to the pixel in every language. Cancel and Escape leave the room as it was.
/// A guest who clicks a name is asked nothing.
void rejection_is_asked(const fs::path& folder) {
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
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    fixture::bind_measures(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            send({kind, x, y});
    };
    click(518, 300);
    const auto open = [&](bool hosting, const char* language) {
        game.options.set_text("InterfaceOptions", "Language", language);
        show_interface_language(game);
        game.computer_names.reset();
        game.lan = std::make_unique<LanRoom>(hosting, log);
        seat_players(*game.lan, hosting, 2, "abnar's terrace");
        OA_CHECK(runtime_calls::open_room(game));
    };
    // The room has no other machine to poll, so it is settled for the click alone.
    const auto click_name = [&](uint8_t row) {
        LoadProbe::reach(*game.lan, LanStage::seated);
        const bool changed = runtime_calls::click_room_name(game, row);
        LoadProbe::reach(*game.lan, LanStage::idle);
        return changed;
    };
    for (const auto& picture : rejection_pictures) {
        open(true, picture.language);
        OA_CHECK(click_name(1) && game.requester != nullptr);
        send({Kind::move, 115, 117});
        part_matches(
            game, std::string("The question in ") + picture.language, message_part, picture.question
        );
        click(140, 310);
        OA_CHECK(!game.requester && game.room_open() && !game.asked_player);
        OA_CHECK(click_name(1) && game.requester != nullptr);
        send({Kind::key, 0, 0, menu_keys::escape});
        OA_CHECK(!game.requester && game.room_open());
        OA_CHECK(game.lan->game().players[1].occupied && game.lan->player_name(1) == "Kirenna");
        // The host's own name changes the row without asking about rejection.
        OA_CHECK(click_name(0) && !game.requester && game.room_open());
    }
    open(false, "english");
    for (const uint8_t row : {0, 1})
        OA_CHECK(!click_name(row));
    OA_CHECK(!game.requester && game.room_open() && game.problem.empty());
}

/// Every word of the three rooms can be read in every language the game ships: none is cut and
/// none stands over another word, a lamp, a slider or a button.
void rooms_read_in_every_language(const fs::path& folder) {
    std::ostringstream log;
    for (const char* const language : {"english", "german", "french", "italian", "spanish"}) {
        Runtime game;
        game.folder = folder;
        game.headless = game.skip_intro = game.cinema.muted = true;
        game.match_ticks = 1;
        auto hooks = game.game_hooks();
        if (!hooks.create(hooks.context) || !game.frame) {
            OA_CHECK(false);
            return;
        }
        bind_lan(game);
        fixture::bind_chat_font(game.session, *game.store);
        fixture::bind_measures(game.session, *game.store);
        game.options.set_text("InterfaceOptions", "Language", language);
        show_interface_language(game);
        fixture::CutWords reader(*game.store);
        const auto reads = [&](std::string_view room, const oa::formats::gui::Widget& panel) {
            for (const auto& problem : {reader.find_cell(panel), reader.find_covered(panel)}) {
                if (!problem.empty())
                    std::cerr << room << " in " << language << ": " << problem << '\n';
                OA_CHECK(problem.empty());
            }
        };
        const auto click = [&](int x, int y) {
            for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
                game.cinema.input.push_back({kind, x, y});
                OA_CHECK(hooks.receive_input(hooks.context));
            }
        };
        // Play the Machine: a player in every row, each with a team, and a side of their own.
        constexpr int first_row = 72, row_height = 22;
        click(121, 298);
        OA_CHECK(game.in_setup && game.skirmish);
        if (!game.skirmish)
            return;
        for (int row = 2; row < room_rows; ++row)
            click(130, first_row + row_height * row);
        for (int row = 0; row < room_rows; ++row) {
            OA_CHECK(game.setup_battle->game.players[row].occupied);
            click(342, first_row + row_height * row);
            for (int turn = 0; turn < row; ++turn)
                click(257, first_row + row_height * row);
        }
        reads("The skirmish room", game.skirmish->panel());
        game.cinema.input.push_back({Kind::key, 0, 0, menu_keys::escape});
        OA_CHECK(hooks.receive_input(hooks.context) && !game.in_setup);

        click(518, 300);
        for (const bool war_room : {false, true})
            for (const bool hosting : {true, false})
                // A room with empty rows, then a full one.
                for (const uint8_t count : {uint8_t{2}, room_rows}) {
                    game.computer_names.reset();
                    game.lan = std::make_unique<LanRoom>(hosting, log);
                    seat_players(*game.lan, hosting, count, "abnar's terrace");
                    game.war_room_launch_active = war_room;
                    OA_CHECK(runtime_calls::open_room(game));
                    OA_CHECK(game.problem.empty());
                    reads(
                        war_room  ? (hosting ? "The War Room's host" : "The War Room's guest")
                        : hosting ? "The network host"
                                  : "The network guest",
                        game.panel_root
                    );
                }
    }
}

/// Counts the rows of the picture from the first to the last that differ inside a control's columns.
int changed_rows(
    const oa::kingdoms::present::surface::Frame& before,
    const oa::kingdoms::present::surface::Frame& after,
    const oa::formats::gui::Widget& line
) {
    int first = after.height(), last = -1;
    for (int y = 0; y < after.height(); ++y)
        for (int x = line.x; x < line.x + line.width; ++x)
            if (before.pixels()[y * before.stride() + x] !=
                after.pixels()[y * after.stride() + x]) {
                first = std::min(first, y);
                last = y;
            }
    return std::max(0, last - first + 1);
}

/// The boxes and help lines of the menus show whole sentences in every language the game ships.
void sentences_stand_whole(const fs::path& folder) {
    namespace languages = oa::kingdoms::data::languages;
    namespace saves = oa::kingdoms::ui::screens_loadsave;
    namespace screens = oa::kingdoms::ui::screens_options;
    using oa::formats::gui::Widget;
    using WidgetKind = oa::formats::gui::Kind;
    // Two rows of the menus' letters are at least this high.
    constexpr int two_rows = 20;
    const auto scratch = oa::test::make_scratch_directory("kingdoms-sentences");
    for (const char* const language : {"english", "german", "french", "italian", "spanish"}) {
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
        fixture::bind_measures(game.session, *game.store);
        game.options.set_text("InterfaceOptions", "Language", language);
        show_interface_language(game);
        languages::TranslationTable table{};
        OA_CHECK(languages::load_translation_table(&table, *game.store, language));
        fixture::CutWords reader(*game.store);
        const auto reads = [&](const char* place, const Widget& panel) {
            const auto problem = reader.find(panel);
            if (!problem.empty())
                std::cerr << place << " in " << language << ": " << problem << '\n';
            OA_CHECK(problem.empty());
        };
        const auto send = [&](const MenuEvent& event) {
            game.cinema.input.push_back(event);
            OA_CHECK(hooks.receive_input(hooks.context));
        };
        const auto click = [&](int x, int y) {
            for (const auto kind : {Kind::move, Kind::press, Kind::release})
                send({kind, x, y});
        };
        const auto words = [](Widget& panel, std::string_view name) {
            const auto* w = oa::kingdoms::ui::gui::panel::find(panel, name);
            OA_CHECK(w != nullptr);
            return w && static_cast<size_t>(w->state) < w->texts.size()
                       ? w->texts[static_cast<size_t>(w->state)].text.text
                       : std::string{};
        };
        /// The help line as it is drawn, alone on a panel.
        const auto help_line = [&](std::span<const Widget> controls) {
            Widget alone;
            for (const auto& w : controls)
                if (w.name.text == "HelpText") {
                    alone.children.push_back(w);
                    fit_help_line(
                        *game.store, *game.composed, game.pictures, alone.children.back()
                    );
                }
            OA_CHECK(!alone.children.empty());
            return alone;
        };

        // Play in the skirmish room, alone and then with everybody on one team. Each reason
        // stands in a box over the room, and the room is still there after its answer.
        click(121, 298);
        OA_CHECK(game.in_setup && game.skirmish);
        if (!game.skirmish)
            return;
        const auto refused = [&](const char* reason) {
            click(563, 432);
            OA_CHECK(game.requester && !game.showing_battle);
            if (!game.requester)
                return;
            OA_CHECK(
                words(game.message_box.root, "Message") == languages::translate(&table, reason)
            );
            reads("The skirmish room's box", game.message_box.root);
            auto room = game.skirmish->panel();
            OA_CHECK(words(room, "HelpText").empty());
            send({Kind::key, 0, 0, menu_keys::enter});
            OA_CHECK(!game.requester && game.in_setup && game.skirmish);
        };
        // The room opens with one computer. A click on its name takes it away, another brings
        // it back.
        constexpr int first_row = 72, row_height = 22;
        click(130, first_row + row_height);
        OA_CHECK(!game.setup_battle->game.players[1].occupied);
        refused("NO_OPPONENT_IN_BATTLEROOM");
        click(130, first_row + row_height);
        OA_CHECK(game.setup_battle->game.players[1].occupied);
        for (const int row : {0, 1})
            click(342, first_row + row_height * row);
        refused("EVERYONE_ON_SAME_TEAM");
        send({Kind::key, 0, 0, menu_keys::escape});
        OA_CHECK(!game.in_setup);

        // The question after a change of the cursor.
        screens::Screen options(*game.store, game.options);
        const auto press = [&](std::string_view name) {
            const auto page = options.drawing();
            for (const auto& w : page.children)
                if (w.name.text == name && w.kind != WidgetKind::static_widget) {
                    const int x = w.x + w.width / 2, y = w.y + w.height / 2;
                    options.move(x, y);
                    options.press(x, y);
                    options.release(x, y);
                    return;
                }
            OA_CHECK(false);
        };
        press("Visual");
        press("HardwareCursor");
        OA_CHECK(options.page() == "okcancel");
        auto question = options.drawing();
        OA_CHECK(
            words(question, "Message") == languages::translate(&table, "CONFIRM_HARDWARE_CURSOR")
        );
        std::erase_if(question.children, [](const Widget& w) { return w.name.text != "Message"; });
        reads("The cursor's question", question);

        // Every help line of the network forms.
        click(518, 300);
        OA_CHECK(game.opponents != nullptr);
        if (!game.opponents)
            return;
        for (const char* form : {"selectgame", "hostgame", "entertcpipaddress"}) {
            OA_CHECK(game.opponents->open(form));
            const auto open = game.opponents->controls();
            const std::vector<Widget> controls(open.begin(), open.end());
            int helped = 0;
            for (const auto& w : controls) {
                game.opponents->hover(w.x + w.width / 2, w.y + w.height / 2);
                auto line = help_line(game.opponents->controls());
                helped += words(line, "HelpText").empty() ? 0 : 1;
                reads(form, line);
            }
            OA_CHECK(helped > 1);
        }

        // A failed connection's sentence of two rows in the list of games.
        OA_CHECK(game.opponents->open("selectgame") && runtime_calls::compose_menu(game));
        const auto list = *game.composed;
        OA_CHECK(
            runtime_calls::connection_error(game, "The game password is longer than 15 characters.")
        );
        OA_CHECK(runtime_calls::compose_menu(game));
        auto line = help_line(game.opponents->controls());
        reads("The list of games", line);
        OA_CHECK(changed_rows(list, *game.composed, line.children.front()) >= two_rows);

        // A name that cannot be a file's is told in a box, not in the help line.
        saves::SaveSession session;
        session.folder = scratch;
        session.accept = [](const saves::SaveRequest&) {};
        saves::Chooser chooser(*game.store, session, "SaveGame");
        for (const char letter : std::string_view("bad?\r"))
            chooser.input({6, letter});
        OA_CHECK(chooser.take_notice() == "ENTER_VALID_FILENAME");
        auto saving = chooser.panel();
        OA_CHECK(words(saving, "HelpText").empty());
        languages::translation_table_free(&table);
    }
    fs::remove_all(scratch);
}

/// The book's help line shows both rows of a sentence that needs them.
void book_shows_a_long_sentence() {
    MenuPlay play;
    auto& run = play.run;
    OA_CHECK(play.hooks.create(&run));
    play.click(320, 300);
    play.key('a');
    play.key(menu_keys::enter);
    OA_CHECK(run.story && !run.showing_battle);
    if (!run.story)
        return;
    OA_CHECK(runtime_calls::compose_menu(run));
    const auto book = *run.composed;
    const auto* line = oa::kingdoms::ui::gui::panel::find(run.panel_root, "HelpText");
    OA_CHECK(line != nullptr);
    run.story->show_notice("ENTER_VALID_FILENAME");
    OA_CHECK(run.story->notice != "ENTER_VALID_FILENAME" && runtime_calls::compose_menu(run));
    constexpr int two_rows = 20;
    if (line)
        OA_CHECK(changed_rows(book, *run.composed, *line) >= two_rows);
}

#if defined(__linux__)
/// A guest whose host leaves is told so over the room, in a box that is the original's to the
/// pixel. The answer leads to the game list.
void host_leaves(const fs::path& folder) {
    const auto address = tests::loopback_address;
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
    fixture::bind_measures(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    for (const auto kind : {Kind::move, Kind::press, Kind::release})
        send({kind, 518, 300});
    std::ostringstream host_log, guest_log;
    std::atomic<bool> leave{};
    // The host turns each setting twice, one turn for every time it is asked.
    std::atomic<std::size_t> asked{};
    using oa::kingdoms::ui::screens_skirmish::rule_ticked;
    std::thread hosting([&] {
        LanRoom host(true, host_log);
        OA_CHECK(host.name("Elsin", "Leaving") && host.addresses(address(89), ""));
        std::string error = host.connect();
        std::size_t turns{};
        while (error.empty() && !leave) {
            error = host.poll(true);
            if (error.empty() && turns < asked) {
                const auto box = setting_boxes[turns++ / 2];
                error = host.choose_rule(box, !*rule_ticked(host.settings(), box));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    game.lan = std::make_unique<LanRoom>(false, guest_log);
    auto& guest = *game.lan;
    OA_CHECK(guest.name("Kirenna", "Leaving") && guest.addresses(address(88), address(89)));
    for (int attempt = 0; attempt < 40 && !guest.selection(); ++attempt)
        OA_CHECK(guest.search().empty());
    OA_CHECK(guest.selection() != nullptr && guest.connect().empty());
    game.headless = false;
    const auto until = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!done() && std::chrono::steady_clock::now() < deadline) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return done();
    };
    OA_CHECK(until([&] { return guest.stage() == LanStage::seated; }));
    OA_CHECK(runtime_calls::open_room(game) && game.room_open());
    // The guest sees each setting the host turns, and can turn none with the mouse or a key.
    // The monarch rule's box is out of use for a guest, as the original shows it.
    namespace face = oa::kingdoms::ui::gui::toolkit_ops::face;
    for (std::size_t box = 0; box < setting_boxes.size(); ++box) {
        const auto name = setting_boxes[box];
        const auto ticked = [&] { return *rule_ticked(guest.settings(), name); };
        for (const bool expected : {!ticked(), ticked()}) {
            ++asked;
            OA_CHECK(until([&] {
                const int state = name == "MonarchDeath" ? face::disabled
                                  : expected             ? face::checked_up
                                                         : face::unchecked_up;
                return ticked() == expected && shown_control(game, name)->state == state;
            }));
            for (const auto kind : {Kind::move, Kind::press, Kind::release})
                send({kind, 565, 94 + 22 * static_cast<int>(box)});
            OA_CHECK(ticked() == expected);
            send({Kind::key, 0, 0, menu_keys::tab});
            OA_CHECK(tab_to(game, name, send));
            for (const int32_t code : {int32_t{' '}, int32_t{menu_keys::enter}})
                send({Kind::key, 0, 0, code});
            OA_CHECK(ticked() == expected && game.room_open() && game.problem.empty());
        }
    }
    const auto units = guest.settings().unit_modulus;
    OA_CHECK(tab_to(game, "MaxUnits", send));
    send({Kind::key, 0, 0, menu_keys::right});
    OA_CHECK(guest.settings().unit_modulus == units && game.room_open());
    OA_CHECK(asked == 2 * setting_boxes.size());
    leave = true;
    hosting.join();
    OA_CHECK(until([&] { return game.requester != nullptr; }));
    OA_CHECK(game.lan && game.lan->creator_left());
    send({Kind::move, 115, 117});
    const auto digest = part_digest(*game.composed, {80, 145, 560, 344});
    if (digest != 0x7ede9b03acf853a8)
        std::cerr << "The box differs: " << std::hex << digest << std::dec << '\n'
                  << host_log.str() << guest_log.str();
    OA_CHECK(digest == 0x7ede9b03acf853a8);
    for (const auto kind : {Kind::move, Kind::press, Kind::release})
        send({kind, 500, 310});
    OA_CHECK(!game.requester && !game.lan && !game.room_open());
    OA_CHECK(game.oa_screens->screen_id() == "selectgame");
}

/// A guest whom the host puts out is told so over the room, in a box that is the original's to
/// the pixel in every language, and the answer leads to the game list. The next guest takes
/// the row they had.
void rejected_guest_is_told(const fs::path& folder) {
    const auto address = tests::loopback_address;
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
    fixture::bind_measures(game.session, *game.store);
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            send({kind, x, y});
    };
    click(518, 300);
    std::ostringstream host_log, guest_log;
    std::atomic<bool> reject{}, leave{};
    std::thread hosting([&] {
        LanRoom host(true, host_log);
        OA_CHECK(host.name("Elsin", "Rejecting") && host.addresses(address(87), ""));
        std::string error = host.connect();
        while (error.empty() && !leave) {
            error = host.poll(true);
            if (error.empty() && reject.exchange(false)) {
                OA_CHECK(host.player_name(1) == "Kirenna");
                error = host.reject_player(host.game().players[1].directplay_id);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        OA_CHECK(error.empty());
    });
    const auto until = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!done() && std::chrono::steady_clock::now() < deadline) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return done();
    };
    for (const auto& picture : rejection_pictures) {
        game.headless = true;
        game.options.set_text("InterfaceOptions", "Language", picture.language);
        show_interface_language(game);
        game.computer_names.reset();
        game.lan = std::make_unique<LanRoom>(false, guest_log);
        auto& guest = *game.lan;
        OA_CHECK(guest.name("Kirenna", "Rejecting") && guest.addresses(address(86), address(87)));
        for (int attempt = 0; attempt < 40 && !guest.selection(); ++attempt)
            OA_CHECK(guest.search().empty());
        OA_CHECK(guest.selection() != nullptr && guest.connect().empty());
        game.headless = false;
        OA_CHECK(until([&] { return guest.stage() == LanStage::seated; }));
        OA_CHECK(runtime_calls::open_room(game) && game.room_open());
        reject = true;
        OA_CHECK(until([&] { return game.requester != nullptr; }));
        OA_CHECK(guest.rejected() && !guest.creator_left());
        send({Kind::move, 115, 117});
        part_matches(
            game, std::string("The notice in ") + picture.language, message_part, picture.notice
        );
        click(500, 310);
        OA_CHECK(!game.requester && !game.lan && !game.room_open());
        OA_CHECK(game.oa_screens->screen_id() == "selectgame");
    }
    leave = true;
    hosting.join();
}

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
    type("\t\tada\tisles\r");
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
    // Play waits for somebody to join.
    const auto field = [&](std::string_view name, std::size_t at = 0) {
        return shown_control(game, name, at);
    };
    namespace face = oa::kingdoms::ui::gui::toolkit_ops::face;
    OA_CHECK(field("Play")->state == face::disabled);
    // A press on an empty row seats a computer player, the next closes the row and the next
    // opens it again.
    click(115, 94);
    OA_CHECK(shown("PlayerName")[1].starts_with("AI ") && shown("PlayerSide").size() == 2);
    OA_CHECK(field("PlayerReady", 1)->state == face::checked_up);
    OA_CHECK(field("PlayerName", 1)->help.text.text == "Local AI");
    OA_CHECK(field("PlayerName", 2)->help.text.text == "Select player or AI");
    OA_CHECK(field("Play")->state == face::disabled);
    click(115, 94);
    OA_CHECK(shown("PlayerName")[1] == "Blocked" && shown("PlayerSide").size() == 1);
    click(115, 94);
    OA_CHECK(shown("PlayerName")[1] == "Empty");
    // Each setting's box turns its setting and shows it: with the mouse, and with Space or
    // Enter once Tab has given it the keyboard, which it keeps.
    const auto press = [&](int32_t code) { send({Kind::key, 0, 0, code}); };
    const auto has_keys = [&](std::string_view name) {
        return game.pad_focus && game.pad_focus->name == name;
    };
    for (std::size_t box = 0; box < setting_boxes.size(); ++box) {
        const auto name = setting_boxes[box];
        const auto ticked = [&] {
            return *oa::kingdoms::ui::screens_skirmish::rule_ticked(game.lan->settings(), name);
        };
        bool expected = ticked();
        const auto turned = [&] {
            expected = !expected;
            OA_CHECK(ticked() == expected);
            OA_CHECK(field(name)->state == (expected ? face::checked_up : face::unchecked_up));
            OA_CHECK(has_keys(name));
        };
        for (int time = 0; time < 2; ++time) {
            click(565, 94 + 22 * static_cast<int>(box));
            turned();
        }
        press(menu_keys::tab);
        OA_CHECK(!has_keys(name) && tab_to(game, name, send));
        for (const int32_t code : {int32_t{' '}, int32_t{menu_keys::enter}}) {
            press(code);
            turned();
        }
    }
    // The unit limit's slider takes the arrows once it has the keyboard, and they go on
    // moving it. A line begun in the chat takes the keyboard.
    const auto units = [&] { return game.lan->settings().unit_modulus; };
    const auto limit = units();
    OA_CHECK(tab_to(game, "MaxUnits", send));
    press(menu_keys::right);
    press(menu_keys::up);
    OA_CHECK(units() == limit + 2 && shown("NumberOfUnits")[0] == std::to_string(limit + 2));
    type("so");
    press(menu_keys::left);
    press(menu_keys::down);
    OA_CHECK(units() == limit + 2 && !has_keys("MaxUnits"));
    press(menu_keys::right);
    type("\b\b");
    press(' ');
    OA_CHECK(game.menu->edit_text().empty());
    OA_CHECK(units() == limit + 2);
    OA_CHECK(tab_to(game, "MaxUnits", send));
    press(menu_keys::left);
    press(menu_keys::down);
    OA_CHECK(units() == limit && has_keys("MaxUnits"));
    // The host turns their own colour and side, and reads their own words.
    const auto colour = game.lan->info(0).colour;
    click(304, 70);
    OA_CHECK(game.lan->info(0).colour == colour + 1);
    click(231, 70);
    OA_CHECK(shown("PlayerSide") == std::vector<std::string>{"Taros"});
    type("anybody\r");
    OA_CHECK(talk(game.panel_root) == std::vector<std::string>{"ada: anybody"});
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
    // A watcher keeps the name button and the ready lamp, but no playing controls.
    click(115, 72);
    OA_CHECK(shown("PlayerName")[0] == "Watching" && field("PlayerReady"));
    OA_CHECK(shown("PlayerPing").empty() && shown("PlayerSide").empty());
    OA_CHECK(shown("PlayerColor").empty() && shown("PlayerTeam").empty());
    click(115, 72);
    OA_CHECK(shown("PlayerName") == names);
    OA_CHECK(shown("PlayerSide") == std::vector<std::string>{"Taros"});
    OA_CHECK(shown("PlayerColor").size() == 1 && shown("PlayerTeam").size() == 1);
    // Escape leaves the room alone. Back returns to the choice of a game.
    send({Kind::key, 0, 0, menu_keys::escape});
    OA_CHECK(game.room_open() && !game.requester);
    click(77, 435);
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
    std::ofstream(launch.input_events) << R"({"battle_menu_preview":true,"steps":[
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
    std::ofstream(launch.input_events) << R"({"dialog":"yesno","message":"A question",
        "battle_menu_preview":true,"steps":[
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

/// The engine's own words in one language, from the catalogue the game ships, while it lives.
class ShownWords {
  public:

    explicit ShownWords(std::string_view tag) {
        std::ifstream file(OA_INTERFACE_WORDS, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(file), {}};
        const auto* language = oa::data::languages::find_by_tag(tag);
        OA_CHECK(!text.empty() && catalogue_.add(text) && language != nullptr);
        if (language != nullptr)
            oa::data::languages::set_interface_language(&catalogue_, *language);
    }

    ~ShownWords() {
        const auto* english = oa::data::languages::find_by_tag("en");
        oa::data::languages::set_interface_language(nullptr, *english);
    }

    ShownWords(const ShownWords&) = delete;
    ShownWords& operator=(const ShownWords&) = delete;

  private:

    oa::data::languages::InterfaceText catalogue_{};
};

/// Writes the manifest of a pack with one map, and that map's files, which hold nothing.
/// @param packages the folder that holds the player's packages
/// @param needs a line of the manifest that names what the map needs, or nothing
void write_pack(const fs::path& packages, std::string_view needs) {
    const auto pack = packages / "Maps" / "glens";
    fs::create_directories(pack / "maps");
    std::ofstream(pack / "oamap.yaml", std::ios::binary)
        << "oamap: 1\nid: \"glens\"\nname: \"Glens\"\nversion: \"1.0\"\n"
           "author: {name: \"Ada\"}\n"
           "packaging: {revision: 1, date: \"2026-11-01\", packager: \"Ada\"}\n"
           "supportedGames: [\"kingdoms\"]\n"
        << needs
        << "maps:\n  - stem: \"00Glen\"\n    name: \"Glen\"\n    size: \"5x5\"\n"
           "    players: 2\n    files: [maps/00Glen.ota, maps/00Glen.tnt]\n";
    for (const char* extension : {"ota", "tnt"})
        std::ofstream(pack / "maps" / (std::string("00Glen.") + extension)) << ' ';
}

#if defined(__linux__)
/// A guest in the War Room's battle room has another release of the host's pack. A box says so
/// when the host chooses the pack's map and at each press on Ready, which marks nothing until
/// the host chooses another map.
void a_launched_guest_with_another_release(const fs::path& folder, const fs::path& scratch) {
    const auto address = tests::loopback_address;
    constexpr std::string_view packed = "00Glen@glens", plain = "Varro Passage";
    const auto user = scratch / "guest";
    write_pack(user, {});
    Runtime game;
    game.folder = folder;
    game.headless = game.skip_intro = game.cinema.muted = true;
    game.preferences_file = scratch / "preferences.conf";
    oa::platform::preferences::save(
        *game.preferences_file,
        {{std::string(oa::app::user_folder_preference), fs::absolute(user).string()}}
    );
    auto hooks = game.game_hooks();
    if (!hooks.create(hooks.context) || !game.frame) {
        OA_CHECK(false);
        return;
    }
    bind_lan(game);
    fixture::bind_chat_font(game.session, *game.store);
    fixture::bind_measures(game.session, *game.store);
    game.computer_names.reset();
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release}) {
            game.cinema.input.push_back({kind, x, y});
            OA_CHECK(hooks.receive_input(hooks.context));
        }
    };
    click(518, 300);
    game.room_maps = oa::kingdoms::ui::screens_skirmish::map_names(*game.store, false, nullptr);
    game.room_maps.emplace_back(packed);
    const auto maps = game.room_maps;
    std::ostringstream host_log, guest_log;
    std::atomic<bool> open{}, leave{};
    std::atomic<const std::string_view*> chosen{};
    std::thread hosting([&] {
        LanRoom host(true, host_log);
        host.offer_packages(
            [](std::string_view) {
                oa::netgame::PresenceMapPack pack;
                pack.key = "glens";
                pack.release = 2;
                pack.sha256.fill(1);
                pack.registry = "shelf";
                pack.name = "Glens";
                return std::optional(pack);
            },
            [](const auto&) { return true; },
            false
        );
        OA_CHECK(host.name("Elsin", "Packs") && host.addresses(address(77), ""));
        auto error = host.connect(maps);
        open = true;
        while (error.empty() && !leave) {
            error = host.poll(true);
            if (const auto* map = chosen.exchange(nullptr); map && error.empty())
                error = host.choose_map(*map);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        OA_CHECK(error.empty());
    });
    const auto until = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (game.lan && !done() && std::chrono::steady_clock::now() < deadline) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return game.lan && done();
    };
    const auto play_through = [&] {
        while (!open)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        game.war_room_launch_active = true;
        game.lan = std::make_unique<LanRoom>(false, guest_log);
        auto& guest = *game.lan;
        game.oa_screens->offer_room_packages(guest);
        OA_CHECK(guest.name("Kirenna", "Packs") && guest.addresses(address(78), address(77)));
        std::string error;
        for (int attempt = 0; attempt < 40 && !guest.selection() && error.empty(); ++attempt)
            error = guest.search();
        if (!error.empty() || !guest.selection() || !guest.connect(game.room_maps).empty()) {
            OA_CHECK(!"the guest did not join");
            return;
        }
        game.headless = false;
        if (!until([&] { return guest.stage() == LanStage::seated && guest.host_loadout(); })) {
            OA_CHECK(!"the room did not open");
            return;
        }
        const auto told = [&] {
            for (const auto& field : game.message_box.root.children)
                if (field.name.text == "Message")
                    return field.texts.at(static_cast<size_t>(field.state)).text.text;
            return std::string{};
        };
        const auto marked = [&] {
            constexpr uint8_t ready_mark = 0x20;
            return (guest.info(guest.game().local_seat).session_flags & ready_mark) != 0;
        };
        const auto press_ready = [&] { click(76, 69); };
        OA_CHECK(!game.requester);
        chosen = &packed;
        // The pack was not installed from a registry, so its own release has no number.
        const std::string sentence = "You have release ? of Glens; the host plays release 2.";
        for (int time = 0; time < 2; ++time) {
            if (!until([&] { return game.requester != nullptr; })) {
                OA_CHECK(!"the guest was not told");
                return;
            }
            OA_CHECK(told() == sentence && !marked());
            click(500, 310);
            OA_CHECK(!game.requester && game.room_open());
            if (time == 0)
                press_ready();
        }
        chosen = &plain;
        OA_CHECK(until([&] { return !guest.missing_pack(); }));
        for (int turn = 0; turn < 50; ++turn) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        press_ready();
        OA_CHECK(!game.requester && marked());
    };
    play_through();
    leave = true;
    hosting.join();
}

/// A host is told, in German, that the player of the original game who sits down cannot play
/// a map pack. The room stays open, also once that player is ready, until the host chooses
/// another map. The box spells the sentence as it does the game's own words.
void a_guest_that_plays_no_packs(const fs::path& folder) {
    const auto address = tests::loopback_address;
    constexpr std::string_view packed = "00Glen@glens", plain = "Varro Passage";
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
    fixture::bind_measures(game.session, *game.store);
    game.options.set_text("InterfaceOptions", "Language", "german");
    show_interface_language(game);
    const ShownWords german("de");
    game.computer_names.reset();
    const auto send = [&](const MenuEvent& event) {
        game.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(hooks.context));
    };
    const auto click = [&](int x, int y) {
        for (const auto kind : {Kind::move, Kind::press, Kind::release})
            send({kind, x, y});
    };
    click(518, 300);
    game.room_maps = oa::kingdoms::ui::screens_skirmish::map_names(*game.store, false, nullptr);
    game.room_maps.emplace_back(packed);
    const auto maps = game.room_maps;
    std::ostringstream host_log, guest_log;
    game.lan = std::make_unique<LanRoom>(true, host_log);
    auto& host = *game.lan;
    OA_CHECK(host.name("Elsin", "Packs") && host.addresses(address(75), ""));
    OA_CHECK(host.connect(game.room_maps).empty());
    std::atomic<bool> ready{}, leave{};
    std::thread joining([&] {
        LanRoom guest(false, guest_log);
        OA_CHECK(guest.name("Kirenna", "Packs") && guest.addresses(address(76), address(75)));
        std::string error;
        for (int attempt = 0; attempt < 40 && !guest.selection() && error.empty(); ++attempt)
            error = guest.search();
        OA_CHECK(guest.selection() != nullptr);
        if (error.empty())
            error = guest.connect(maps);
        while (error.empty() && !leave) {
            error = guest.poll(true);
            if (error.empty() && guest.stage() == LanStage::seated && ready.exchange(false))
                error = guest.toggle_guest_ready();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        OA_CHECK(error.empty());
    });
    game.headless = false;
    const auto until = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (game.lan && !done() && std::chrono::steady_clock::now() < deadline) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return game.lan && done();
    };
    const auto told = [&] {
        for (const auto& field : game.message_box.root.children)
            if (field.name.text == "Message")
                return field.texts.at(static_cast<size_t>(field.state)).text.text;
        return std::string{};
    };
    const auto play_through = [&] {
        // Both rooms are of this engine. Once the guest has answered the host's record, the
        // host takes its player for one of the original game, which sends none.
        OA_CHECK(until([&] {
            return host.stage() == LanStage::seated &&
                   host_log.str().find("Kingdoms guest loadout agrees") != std::string::npos;
        }));
        LoadProbe::note_engine_peer(host, false);
        OA_CHECK(!game.requester && host.choose_map(packed).empty());
        if (!until([&] { return game.requester != nullptr; })) {
            OA_CHECK(!"the host was not told");
            return;
        }
        const std::string sentence = "Der andere Spieler spielt das Originalspiel, das keine "
                                     "Kartenpakete spielen kann. W\u00e4hle eine andere Karte.";
        OA_CHECK(told() == sentence);
        send({Kind::move, 115, 117});
        const auto shown = part_digest(*game.composed, message_part);
        click(500, 310);
        OA_CHECK(!game.requester && game.room_open());
        // The game's own words are Windows-1252, where this letter is one byte.
        std::string own = sentence;
        own.replace(own.find("\u00e4"), 2, "\xe4");
        for (const auto& [text, same] :
             {std::pair{own, true}, {std::string(own).replace(own.find('\xe4'), 1, "a"), false}}) {
            OA_CHECK(runtime_calls::compose_menu(game));
            OA_CHECK(runtime_calls::show_message(game, {"ok", text, "german"}));
            send({Kind::move, 115, 117});
            OA_CHECK((part_digest(*game.composed, message_part) == shown) == same);
            click(500, 310);
        }
        // The player's ready mark starts nothing and closes nothing.
        ready = true;
        constexpr uint8_t ready_mark = 0x20;
        const auto marked = [&] { return (host.info(1).session_flags & ready_mark) != 0; };
        OA_CHECK(until(marked));
        for (int turn = 0; turn < 100; ++turn) {
            (void)runtime_calls::poll_room(game);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        OA_CHECK(game.lan && game.room_open() && !game.requester && game.problem.empty());
        if (!game.lan)
            return;
        namespace face = oa::kingdoms::ui::gui::toolkit_ops::face;
        OA_CHECK(host.stage() == LanStage::seated && !host.may_start());
        OA_CHECK(shown_control(game, "Play")->state == face::disabled);
        OA_CHECK(host.choose_map(plain).empty());
        if (!until(marked) || !until([&] { return host.may_start(); }))
            OA_CHECK(!"the room did not go on with another map");
        OA_CHECK(!game.requester);
        // The other sentences of a missing map.
        const auto missing = [&](std::string_view map) {
            oa::base::text::copy_terminated(LoadProbe::info(host, 0).map_name, map);
            OA_CHECK(runtime_calls::report_missing_map(game) && game.requester);
            const auto text = told();
            click(500, 310);
            return text;
        };
        OA_CHECK(
            missing("lost island")
                .ends_with(
                    " Kopiere die zus\u00e4tzlichen Karten \u00fcber Einstellungen > Spielinhalt > "
                    "Erneut kopieren von..."
                )
        );
        LoadProbe::note_engine_peer(host, true);
        OA_CHECK(missing("lost@glens") == "Installiere das Kartenpaket glens, um lost zu spielen.");
    };
    play_through();
    leave = true;
    joining.join();
}
#endif

/// A map that needs Iron Plague stays in both lists while it is off: its row is grey and says
/// what it needs, in the player's language. Taking it says why it cannot be played.
void maps_that_need_iron_plague(const fs::path& folder, const fs::path& scratch) {
    write_pack(scratch / "packs", "requiredExpansions: [\"iron-plague\"]\n");

    struct Words {
        const char* language{};
        const char* tag{};
        const char* playable{};
        const char* row{};
        const char* reason{};
    };

    constexpr std::array words{
        Words{
            "english",
            "en",
            "Glen (5x5, 2 players)",
            "Glen (needs Iron Plague)",
            "Needs Iron Plague, which is off."
        },
        Words{
            "german",
            "de",
            "Glen (5x5, 2 Spieler)",
            "Glen (braucht Iron Plague)",
            "Braucht Iron Plague, und das ist aus."
        }
    };
    namespace screens = oa::kingdoms::ui::screens_skirmish;
    for (const auto& expected : words) {
        Runtime game;
        game.folder = folder;
        game.headless = game.skip_intro = game.cinema.muted = true;
        auto hooks = game.game_hooks();
        if (!hooks.create(hooks.context) || !game.frame) {
            OA_CHECK(false);
            return;
        }
        game.options.set_text("InterfaceOptions", "Language", expected.language);
        show_interface_language(game);
        const ShownWords shown(expected.tag);
        const auto listed = pack_maps(scratch / "packs", true);
        OA_CHECK(listed.size() == 1);
        OA_CHECK(!listed.empty() && listed[0].caption == expected.playable && !listed[0].blocked);
        for (const auto page : {screens::Page::room, screens::Page::choose_map}) {
            screens::Battle battle;
            screens::Setup setup(*game.store, battle, game.player_profiles, game.options);
            setup.set_pack_maps(pack_maps(scratch / "packs", false), [&](std::string_view name) {
                return select_pack_map(*game.store, scratch / "packs", name, false);
            });
            OA_CHECK(setup.open(page) && setup.selection() != "00Glen@glens");
            OA_CHECK(setup.open(page, "00Glen@glens") && setup.selection() == "00Glen@glens");
            const auto& controls = setup.panel().children;
            const auto words_of = [](const oa::formats::gui::Widget& control) {
                const auto at = static_cast<std::size_t>(control.state);
                return at < control.texts.size() ? control.texts[at].text.text : std::string{};
            };
            const auto row = std::ranges::find_if(controls, [&](const auto& control) {
                return words_of(control) == expected.row;
            });
            OA_CHECK(row != controls.end() && row->text_colour.kind == 3);
            OA_CHECK(std::ranges::count_if(controls, [](const auto& control) {
                         return control.text_colour.kind == 3 &&
                                control.text_colour.component[0] == 128;
                     }) == 1);
            const auto take = std::ranges::find_if(controls, [&](const auto& control) {
                return control.name.text == (page == screens::Page::room ? "Play" : "OK");
            });
            OA_CHECK(take != controls.end());
            // It is said every time, and Choose Map goes on.
            for (int time = 0; time < 2 && take != controls.end(); ++time) {
                const auto at = static_cast<std::size_t>(take - controls.begin());
                OA_CHECK(setup.click(at, take->x, take->y) == screens::Outcome::refused);
                OA_CHECK(setup.refusal() == expected.reason);
                OA_CHECK(setup.page() == page && setup.selection() == "00Glen@glens");
            }
        }
    }
}

int main(int argc, char** argv) {
    scripts();
    const auto folder = oa::test::require_kingdoms_game_directory("message box navigation");
    if (argc == 2 && std::string_view(argv[1]) == "map-packs") {
        const auto packs = oa::test::make_scratch_directory("kingdoms-dialog-packs");
#if defined(__linux__)
        a_guest_that_plays_no_packs(folder);
        a_launched_guest_with_another_release(folder, packs);
#endif
        maps_that_need_iron_plague(folder, packs);
        fs::remove_all(packs);
        return oa::test::check_exit_status();
    }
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
    room_pictures_match(folder);
    skirmish_pictures_match(folder);
    feet_match();
    connection_letters();
    map_box_and_war_room_match(folder);
    rejection_is_asked(folder);
    rooms_read_in_every_language(folder);
    sentences_stand_whole(folder);
    book_shows_a_long_sentence();
#if defined(__linux__)
    lone_room(folder);
    host_leaves(folder);
    rejected_guest_is_told(folder);
#endif
    room(folder, argc == 3 && std::string_view(argv[1]) == "--capture" ? argv[2] : "");
    modal(folder, scratch);
    running(folder, scratch);
    fs::remove_all(scratch);
    return oa::test::check_exit_status();
}
