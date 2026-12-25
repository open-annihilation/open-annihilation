// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message controls, centred panels and modal input over the installed menu.
#include "oa/kingdoms/ui/screens_dialogs.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
using namespace oa::kingdoms;
using ui::screens_dialogs::Screen;
namespace fs = std::filesystem;

// Reference cases, generated: set qtxxznxtqw, 6 cases. Do not edit by hand.
enum DialogControlBuffer : int8_t {
    dialog_control_box,
    dialog_control_note,
    dialog_control_control,
    dialog_control_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogControlRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogControlCase {
    const char* name{};
    DialogControlRef self{};
    DialogControlRef notice{};
    uint8_t box_close{};
    int32_t box_result_call{};
    DialogControlRef note_source{};
    DialogControlRef control_title{};
    uint8_t label_text[9]{};
    /// Index into dialog_control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dialog_control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DialogControlCase dialog_control_cases[] = {
    {"Ok",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {79u, 107u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     1,
     0,
     1},
    {"Cancel",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {67u, 97u, 110u, 99u, 101u, 108u, 0u, 0u, 0u},
     1,
     1,
     1,
     1},
    {"Yes",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {89u, 101u, 115u, 0u, 0u, 0u, 0u, 0u, 0u},
     2,
     1,
     2,
     1},
    {"No",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {78u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3,
     1,
     3,
     1},
    {"Message",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {77u, 101u, 115u, 115u, 97u, 103u, 101u, 0u, 0u},
     4,
     0,
     4,
     0},
    {"HelpText",
     {dialog_control_box, 0},
     {dialog_control_note, 0},
     0u,
     9111312,
     {dialog_control_control, 0},
     {dialog_control_label, 0},
     {72u, 101u, 108u, 112u, 84u, 101u, 120u, 116u, 0u},
     4,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DialogControlChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DialogControlChange dialog_control_changes[] = {
    {dialog_control_box, 23, 0x01},
    {dialog_control_box, 23, 0x01},
    {dialog_control_box, 23, 0x01},
    {dialog_control_box, 23, 0x01},
};

enum DialogControlCalled : uint8_t { dialog_control_calls_result };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DialogControlCall {
    DialogControlCalled called{};
    uint8_t argument_count{};
    DialogControlRef arguments[1]{};
    DialogControlRef result{};
};

inline constexpr DialogControlCall dialog_control_calls[] = {
    {dialog_control_calls_result, 1, {{-1, 1}}, {-1, 0}},
    {dialog_control_calls_result, 1, {{-1, 2}}, {-1, 0}},
    {dialog_control_calls_result, 1, {{-1, 4}}, {-1, 0}},
    {dialog_control_calls_result, 1, {{-1, 8}}, {-1, 0}},
};

// End of reference cases qtxxznxtqw.
// Reference cases, generated: set xkpygwnthx, 2 cases. Do not edit by hand.
enum ViewportBuffer : int8_t { viewport_widget, viewport_screen };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewportRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ViewportCase {
    ViewportRef target{};
    int32_t widget_width{};
    int32_t widget_height{};
    int32_t screen_width{};
    int32_t screen_height{};
    ViewportRef active{};
    /// Index into viewport_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ViewportCase viewport_cases[] = {
    {{viewport_widget, 0}, 486, 210, 640, 480, {viewport_screen, 0}, 0, 1},
    {{viewport_widget, 0}, 486, 210, 801, 601, {viewport_screen, 0}, 1, 1},
};

enum ViewportCalled : uint8_t { viewport_calls_move };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ViewportCall {
    ViewportCalled called{};
    uint8_t argument_count{};
    ViewportRef arguments[3]{};
    ViewportRef result{};
};

inline constexpr ViewportCall viewport_calls[] = {
    {viewport_calls_move, 3, {{viewport_widget, 0}, {-1, 77}, {-1, 135}}, {-1, 0}},
    {viewport_calls_move, 3, {{viewport_widget, 0}, {-1, 157}, {-1, 195}}, {-1, 0}},
};
// End of reference cases xkpygwnthx.

// Reference cases, generated: set rgyhwntxph, 2 cases. Do not edit by hand.
enum PlayAreaBuffer : int8_t { play_area_widget, play_area_screen, play_area_host };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayAreaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayAreaCase {
    PlayAreaRef target{};
    int32_t widget_width{};
    int32_t widget_height{};
    int32_t screen_width{};
    int32_t screen_height{};
    PlayAreaRef host_display{};
    PlayAreaRef active{};
    /// Index into play_area_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayAreaCase play_area_cases[] = {
    {{play_area_widget, 0}, 486, 210, 640, 480, {play_area_screen, 0}, {play_area_host, 0}, 0, 1},
    {{play_area_widget, 0}, 486, 210, 801, 601, {play_area_screen, 0}, {play_area_host, 0}, 1, 1},
};

enum PlayAreaCalled : uint8_t { play_area_calls_move };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayAreaCall {
    PlayAreaCalled called{};
    uint8_t argument_count{};
    PlayAreaRef arguments[3]{};
    PlayAreaRef result{};
};

inline constexpr PlayAreaCall play_area_calls[] = {
    {play_area_calls_move, 3, {{play_area_widget, 0}, {-1, 13}, {-1, 111}}, {-1, 0}},
    {play_area_calls_move, 3, {{play_area_widget, 0}, {-1, 93}, {-1, 171}}, {-1, 0}},
};
// End of reference cases rgyhwntxph.

/// Checks the complete window and the caller's result even for a label notification.
void notifications() {
    for (const auto& c : dialog_control_cases) {
        oa::kingdoms::ui::screens_dialogs::Display display;
        Screen screen(display);
        ui::frontend::KingdomsMesgBox box{};
        box.answer = static_cast<oa_ref32>(c.box_result_call);
        box.window.close = c.box_close;
        auto expected = box;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = dialog_control_changes[c.first_change + i];
            OA_CHECK(change.buffer == dialog_control_box);
            OA_CHECK(change.offset == offsetof(KingdomsWindow, close));
            expected.window.close = change.value;
        }

        struct Sender {
            KingdomsWindow child{};
            char label[9]{};
        } sender;

        sender.child.name = 11;
        std::memcpy(sender.label, c.label_text, sizeof sender.label);
        ui::gui::DesktopRecords desktop{};
        desktop.store.context = &sender;
        desktop.store.bytes = [](void* context, oa_ref32 source) {
            OA_CHECK(source == 7);
            return reinterpret_cast<uint8_t*>(&static_cast<Sender*>(context)->child);
        };
        desktop.store.name_text = [](void* context, oa_ref32 ref) -> char* {
            OA_CHECK(ref == 11);
            return static_cast<Sender*>(context)->label;
        };
        screen.notify(box, desktop, {0, 7, 0});
        OA_CHECK(std::memcmp(&box, &expected, sizeof box) == 0);
        if (c.call_count == 0)
            OA_CHECK(screen.choice == 0);
        else {
            OA_CHECK(c.call_count == 1);
            const auto& call = dialog_control_calls[c.first_call];
            OA_CHECK(call.called == dialog_control_calls_result);
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(screen.choice == call.arguments[0].offset);
        }
    }
}

/// No screen file is needed to discard an obsolete question.
void removed_prompts(const oa::AssetStore& store) {
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);
    const auto dismissed = [&](const char* id) {
        return screen.open(store, {"okcancel", id, ""}, 640, 480).empty() &&
               screen.root.children.empty() && screen.choice == 0;
    };
    OA_CHECK(dismissed("INSERT_CD"));
    OA_CHECK(dismissed("INSERT_IRONPLAGUE_CD"));
    OA_CHECK(dismissed("AN_UPDATE_IS_AVAILABLE"));
    OA_CHECK(dismissed("A_FULL_UPDATE_IS_REQUIRED"));
    OA_CHECK(dismissed("SERIOUS_UPDATE_PROBLEMS"));
    OA_CHECK(dismissed("Unrecognized CD Key."));
    OA_CHECK(dismissed("CDKey usage limit exceeded."));
    OA_CHECK(screen.open(store, {"../other", "Hello", ""}, 640, 480) == "Unknown message box.");
}

/// Exercises the label state at the edges of the file reader's allowed range.
void label_states(const fs::path& folder) {
    fs::create_directory(folder / "guis");
    const auto file = folder / "guis" / "ok.gui";
    const auto load = [&](int state, int kind = 19) {
        std::ofstream(
            file
        ) << "1 1 2 0 0 300 100 0 1 0 0 3 0 0 0 0 1 0 0 1 0 2 Ok 0 1 0 0 0 2 0 0 1 "
          << kind << " 1 1 2 1 1 20 10 1 0 0 0 3 0 0 0 0 1 0 0 1 0 7 Message " << state
          << " 64 0 0 0 2 0 0 0";
        oa::kingdoms::ui::screens_dialogs::Display display;
        Screen screen(display);
        const auto problem = screen.open(oa::AssetStore(folder), {"ok", "Hi", ""}, 640, 480);
        if (problem.empty()) {
            OA_CHECK(screen.root.enabled);
            OA_CHECK(screen.box.window.active == 0 && screen.root.active == 0);
            const auto& captions = screen.root.children.at(0).texts;
            OA_CHECK(captions.size() == static_cast<size_t>(state + 1));
            OA_CHECK(captions.back().text.text == "Hi");
        }
        return problem;
    };
    OA_CHECK(load(0).empty());
    OA_CHECK(load(63).empty());
    OA_CHECK(load(0, 4) == "The message box has no usable message label.");
    OA_CHECK(load(-1) == "The message box has no usable message label.");
    OA_CHECK(load(64) == "The message box has no usable message label.");
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);
    screen.display.cursor = 11;
    screen.display.focus = 7;
    fs::remove(file);
    OA_CHECK(
        screen.open(oa::AssetStore(folder), {"ok", "Hi"}, 640, 480) == "The message box is missing."
    );
    std::ofstream(file) << "bad";
    OA_CHECK(
        screen.open(oa::AssetStore(folder), {"ok", "Hi", ""}, 640, 480) ==
        "The message box could not be read."
    );
    OA_CHECK(screen.root.children.empty() && !screen.box.owned && !screen.display.draw);
    OA_CHECK(screen.display.menu.open_dialogs == 0 && screen.display.menu.counted_dialogs == 0);
    OA_CHECK(screen.display.cursor == 11 && screen.display.focus == 7);
}

/// Opening owns a cursor hold and a counted, active dialog until teardown.
void lifetime(const oa::AssetStore& store) {
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);
    display.cursor = 9;
    {
        Screen pending(display);
        OA_CHECK(pending.open(store, {"ok", "Check"}, 640, 480).empty());
        OA_CHECK(pending.box.answer == 1 && display.draw);
        OA_CHECK(!display.drawing.use_count && !display.drawing.flag);
    }
    OA_CHECK(!display.menu.open_dialogs && !display.menu.counted_dialogs);
    OA_CHECK(!display.draw && display.cursor == 9);
    display.drawing.use_count = 3;
    display.drawing.flag = 1;
    display.menu.open_dialogs = 5;
    display.menu.counted_dialogs = 7;
    display.focus = 57;
    for (const auto& c : play_area_cases) {
        const auto& move = play_area_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && move.called == play_area_calls_move);
        for (const auto* form : {"ok", "okcancel", "yesno"}) {
            for (int phase : {1, 2, 3}) {
                display.visible = false;
                display.cursor = 17;
                display.draw = phase == 2;
                OA_CHECK(screen
                             .open(
                                 store,
                                 {form, "Check", "english", phase, 29},
                                 c.screen_width,
                                 c.screen_height
                             )
                             .empty());
                const auto& window = screen.box.window;
                OA_CHECK(window.active == 1 && window.enabled == 1);
                OA_CHECK(screen.root.active == 1);
                OA_CHECK(screen.box.owned != 0 && screen.box.answer == 29);
                OA_CHECK(screen.box.brush == 0 && screen.box.hold && screen.box.dismiss_on_close);
                OA_CHECK(screen.box.count_when_open && screen.box.place_when_open);
                OA_CHECK(display.draw && display.visible && display.cursor == 19);
                OA_CHECK(display.menu.open_dialogs == 6 && display.menu.counted_dialogs == 8);
                OA_CHECK(display.menu.help_statics == 1);
                OA_CHECK(display.drawing.use_count == 3 && display.drawing.flag == 1);
                const auto& full = viewport_calls[c.first_call];
                OA_CHECK(
                    window.left ==
                    (phase == 3 ? move.arguments[1].offset : full.arguments[1].offset)
                );
                OA_CHECK(
                    window.top == (phase == 3 ? move.arguments[2].offset : full.arguments[2].offset)
                );
                OA_CHECK(screen.root.x == window.left && screen.root.y == window.top);
                OA_CHECK(screen.root.children.at(0).x == window.left + 46);
                OA_CHECK(screen.root.children.at(0).y == window.top + 37);
                OA_CHECK(screen.box.enter.length == screen.root.enter_key.size());
                OA_CHECK(screen.box.escape.length == screen.root.escape_key.size());
                display.focus = 93;
                screen.close();
                screen.close();
                OA_CHECK(!screen.box.enter.characters && !screen.box.escape.characters);
                OA_CHECK(!window.enabled && !window.active && !screen.root.enabled);
                OA_CHECK(!screen.box.owned && screen.box.brush == UINT32_MAX && !screen.box.answer);
                OA_CHECK(display.cursor == 17 && display.visible == (phase == 3));
                OA_CHECK(display.draw == (phase == 2) && display.focus == 57);
                OA_CHECK(display.menu.open_dialogs == 5 && display.menu.counted_dialogs == 7);
                OA_CHECK(!display.menu.help_statics);
            }
        }
    }
}

/// Checks the centre, child offsets and caption independently of the menu renderer.
void installed_panels(const oa::AssetStore& store) {
    oa::kingdoms::ui::screens_dialogs::Display display;
    Screen screen(display);
    for (const auto& c : viewport_cases) {
        OA_CHECK(c.call_count == 1);
        const auto& call = viewport_calls[c.first_call];
        OA_CHECK(call.called == viewport_calls_move && call.argument_count == 3);
        for (const auto* name : {"ok", "okcancel", "yesno"}) {
            const auto problem =
                screen.open(store, {name, "One\\nTwo", "english"}, c.screen_width, c.screen_height);
            OA_CHECK(problem.empty());
            if (!problem.empty()) {
                std::cerr << name << " " << problem << '\n';
                continue;
            }
            const auto& root = screen.root;
            OA_CHECK(root.enabled);
            OA_CHECK(root.width == c.widget_width && root.height == c.widget_height);
            OA_CHECK(root.x == call.arguments[1].offset);
            OA_CHECK(root.y == call.arguments[2].offset);
            OA_CHECK(root.frames.at(static_cast<size_t>(root.state)).sequence.text == "GenericBG");
            OA_CHECK(root.frames.at(static_cast<size_t>(root.state)).frame == 1);
            OA_CHECK(root.children.size() == (std::string_view(name) == "ok" ? 3 : 4));
            const auto& message = root.children.at(0);
            OA_CHECK(message.name.text == "Message");
            OA_CHECK(message.x == root.x + 46 && message.y == root.y + 37);
            const auto& caption = message.texts.at(static_cast<size_t>(message.state));
            OA_CHECK(caption.alignment == 16);
            OA_CHECK(caption.text.text == "One\r\nTwo");
            OA_CHECK(caption.text.length == 8);
            OA_CHECK(root.children.back().name.text == "HelpText");
        }
    }
    OA_CHECK(screen.open(store, {"ok", "EL_INSTALL_ERROR", "french"}, 640, 480).empty());
    const auto& label = screen.root.children.at(0);
    OA_CHECK(
        label.texts.at(static_cast<size_t>(label.state)).text.text == "Erreur durant l'installation"
    );
    OA_CHECK(screen.open(store, {"ok", "NEED_EXPANSION_TO_PLAY", "english"}, 640, 480).empty());
    OA_CHECK(screen.root.children.size() == 3);
    const auto& notice = screen.root.children.at(0);
    const auto& text = notice.texts.at(static_cast<size_t>(notice.state)).text.text;
    OA_CHECK(!text.empty() && text != "NEED_EXPANSION_TO_PLAY");
    OA_CHECK(screen.open(store, {"ok", "INSERT_CD", ""}, 640, 480).empty());
    OA_CHECK(screen.root.children.empty());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        const auto folder = oa::test::require_kingdoms_game_directory("message boxes");
        oa::AssetStore store(folder);
        (void)store.discover(oa::kingdoms_discovery_plan());
        installed_panels(store);
        lifetime(store);
    } else {
        notifications();
        const auto scratch = oa::test::make_scratch_directory("kingdoms-dialogs");
        removed_prompts(oa::AssetStore(scratch));
        label_states(scratch);
        fs::remove_all(scratch);
    }
    return oa::test::check_exit_status();
}
