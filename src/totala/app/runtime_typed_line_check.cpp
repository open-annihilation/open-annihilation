// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The lines a player types in a skirmish, each edited with the same keys and
// pasted into: the chat line, a whiteboard marker's text and a save's name.
// The check's layout gives End, Delete and Backspace to the camera's zoom, as
// Home and the arrows are the camera's in every layout.
#include "oa/app/runtime.hpp"

#include "device_state.hpp"
#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/hud/whiteboard.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {
namespace {

/// The most bytes of a chat line that are sent.
constexpr std::size_t kChatLineBytes = 255;
/// The most bytes of a marker's text.
constexpr std::size_t kMarkerBytes = 64;
/// Characters pasted to pass every line's limit.
constexpr std::size_t kLongPaste = 400;
/// Drawings a picture gets to settle in, and how many alike make it steady.
constexpr int kMostDrawings = 600;
constexpr int kSteadyDrawings = 4;

/// One line the player types.
struct TypedLineCase {
    std::string name;                            ///< the line, in a failure's words
    std::size_t limit{};                         ///< the most characters it holds
    std::function<std::string()> text;           ///< what it holds
    std::function<std::vector<uint8_t>()> shown; ///< the picture it is drawn in
};

} // namespace

void Runtime::check_typed_lines() {
    const auto require = [](bool ok, const std::string& failure) {
        if (!ok)
            throw std::runtime_error("typed lines: " + failure);
    };
    require(sdl_.window != nullptr && sdl_.renderer != nullptr, "needs the window");
    start_benchmark_skirmish();
    require(match_ != nullptr && whiteboard_on(), "needs a skirmish with ui.whiteboard on");

    const auto dispatch = [&](SDL_Event& event) {
        bool running = true;
        dispatch_event(event, running);
        require(running, "an event ended the run");
    };
    const auto press = [&](SDL_Scancode scancode, int times = 1, SDL_Keymod mods = SDL_KMOD_NONE) {
        SDL_Event event{};
        event.key.windowID = SDL_GetWindowID(sdl_.window);
        event.key.scancode = scancode;
        event.key.key = SDL_GetKeyFromScancode(scancode, mods, true);
        event.key.mod = mods;
        event.key.down = true;
        event.type = SDL_EVENT_KEY_DOWN;
        for (int each = 0; each < times; ++each) {
            event.key.repeat = each != 0;
            dispatch(event);
        }
        event.type = SDL_EVENT_KEY_UP;
        event.key.down = false;
        event.key.repeat = false;
        dispatch(event);
    };
    const auto type = [&](const char* text) {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = SDL_GetWindowID(sdl_.window);
        event.text.text = text;
        dispatch(event);
    };
    const auto paste = [&](const std::string& text) {
        require(SDL_SetClipboardText(text.c_str()), "the clipboard was not set");
        device_state::hold_key(SDL_SCANCODE_LCTRL, true);
        press(SDL_SCANCODE_V, 1, SDL_KMOD_LCTRL);
        device_state::hold_key(SDL_SCANCODE_LCTRL, false);
    };

    // The keys are the camera's while no line is open.
    for (const SDL_Scancode key : {SDL_SCANCODE_END, SDL_SCANCODE_DELETE}) {
        const float zoom = match_zoom_target_;
        press(key);
        require(match_zoom_target_ != zoom, "the layout does not give the camera its keys");
    }

    const auto edit = [&](const TypedLineCase& line) {
        const float zoom = match_zoom_target_;
        const auto view_x = match_camera_x_;
        const auto view_z = match_camera_z_;
        const auto holds = [&](const std::string& wanted, const char* what) {
            const std::string text = line.text();
            require(
                text == wanted,
                std::string(what) + " left \"" + text + "\" in " + line.name + ", not \"" + wanted +
                    '"'
            );
        };
        type("abcxd");
        holds("abcxd", "typing");
        press(SDL_SCANCODE_LEFT);
        press(SDL_SCANCODE_BACKSPACE);
        holds("abcd", "Left and Backspace");
        press(SDL_SCANCODE_HOME);
        type("(");
        press(SDL_SCANCODE_END);
        type(")");
        holds("(abcd)", "Home and End");
        press(SDL_SCANCODE_LEFT, 5);
        press(SDL_SCANCODE_RIGHT, 2);
        press(SDL_SCANCODE_DELETE, 2);
        holds("(ab)", "the held arrows and Delete");
        // The cursor is drawn where the next letter goes. The match's resource
        // readout and zoom ease from draw to draw, so a picture counts once
        // they have settled.
        const auto steady = [&] {
            auto picture = line.shown();
            int alike = 1;
            for (int drawn = 1; drawn < kMostDrawings && alike < kSteadyDrawings; ++drawn) {
                auto next = line.shown();
                alike = next == picture ? alike + 1 : 1;
                picture = std::move(next);
            }
            require(alike == kSteadyDrawings, "the picture of " + line.name + " never settled");
            return picture;
        };
        const auto inside = steady();
        press(SDL_SCANCODE_END);
        const auto at_end = steady();
        require(inside != at_end, "End did not move the cursor drawn in " + line.name);
        press(SDL_SCANCODE_LEFT);
        require(steady() == inside, "Left did not move the cursor back in " + line.name);
        // A paste goes in at the caret, up to the first line break.
        paste("12\r\n34");
        holds("(ab12)", "a paste of two lines");
        type("3");
        holds("(ab123)", "typing after a paste");
        paste("\n");
        holds("(ab123)", "a paste of a line break");
        // It is cut where the line is full, and keeps what follows the caret.
        paste(std::string(kLongPaste, 'm'));
        const std::string full =
            "(ab123" + std::string(line.limit - std::string_view("(ab123)").size(), 'm') + ")";
        holds(full, "a long paste");
        type("z");
        holds(full, "typing in a full line");
        press(SDL_SCANCODE_BACKSPACE, static_cast<int>(line.limit));
        holds(")", "held Backspace");
        type("mark");
        holds("mark)", "typing after held Backspace");
        require(
            match_zoom_target_ == zoom && match_camera_x_ == view_x && match_camera_z_ == view_z,
            "the keys typed in " + line.name + " moved the view"
        );
        std::cout << "typed lines: " << line.name << " holds " << line.limit << '\n';
    };
    press(SDL_SCANCODE_RETURN);
    require(chat_composing_, "Return did not open the chat line");
    edit(
        {"the chat line",
         kChatLineBytes,
         [this] { return chat_buffer_; },
         [this] {
             render_match_surface();
             return match_hud_cpu_.rgb;
         }}
    );
    press(SDL_SCANCODE_RETURN);
    require(!chat_composing_ && status_ == "mark)", "Return did not send the chat line");

    // A double-click with the whiteboard key held opens a marker's text.
    const auto open_marker = [&] {
        float x = 0;
        float y = 0;
        require(
            frame_to_window(
                sdl_.renderer,
                static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2),
                static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2),
                &x,
                &y
            ),
            "the battlefield has no place in the window"
        );
        device_state::hold_key(SDL_SCANCODE_BACKSLASH, true);
        for (const auto kind : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event event{};
            event.type = kind;
            event.button.windowID = SDL_GetWindowID(sdl_.window);
            event.button.button = SDL_BUTTON_LEFT;
            event.button.down = kind == SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.clicks = 2;
            event.button.x = x;
            event.button.y = y;
            dispatch(event);
        }
        device_state::hold_key(SDL_SCANCODE_BACKSLASH, false);
        require(whiteboard_input_.editing, "a double-click did not open a marker's text");
    };
    whiteboard_ = {};
    open_marker();
    edit(
        {"a marker's text",
         kMarkerBytes,
         [this] { return whiteboard_input_.edit_text; },
         [this] {
             render_match_surface();
             return match_world_cpu_.rgb;
         }}
    );
    press(SDL_SCANCODE_RETURN);
    require(
        !whiteboard_input_.editing && whiteboard_.markers.size() == 1 &&
            whiteboard_.markers.front().text == "mark)",
        "Return did not place the marker with its text"
    );
    // Opened again, the marker's text is typed on at its end.
    open_marker();
    press(SDL_SCANCODE_BACKSPACE);
    type("s");
    press(SDL_SCANCODE_RETURN);
    require(
        whiteboard_.markers.size() == 1 && whiteboard_.markers.front().text == "marks",
        "the marker's text was not edited at its end"
    );

    show_match_pause_menu();
    activate_pause_gadget("SAVEGAME");
    require(screen_ == Screen::load_game && save_dialog_open(), "SAVEGAME opened no save dialog");
    tick_screen_packages();
    std::size_t name_index = 0;
    for (std::size_t index = 1; index < resources_.layout.gadgets.size(); ++index)
        if (resources_.layout.gadgets[index].common.name == "GAMENAME")
            name_index = index;
    require(name_index != 0, "the save dialog has no GAMENAME");
    // As many characters as the dialog's file gives the field, no more than a save's list shows.
    const auto* box = std::get_if<oa::ui::gui_layout::TextBoxFields>(
        &resources_.layout.gadgets[name_index].fields
    );
    require(box != nullptr && box->max_characters > 0, "GAMENAME is no text field");
    const auto name_text = [this, name_index] {
        return load_game_control_text(name_index).value_or("");
    };
    press(SDL_SCANCODE_END);
    press(SDL_SCANCODE_BACKSPACE, static_cast<int>(kLongPaste));
    require(name_text().empty(), "held Backspace did not empty the save's name");
    edit(
        {"the save's name",
         std::min(
             static_cast<std::size_t>(box->max_characters),
             oa::ui::frontend::kSaveDescriptionBytes - 1
         ),
         name_text,
         [this] {
             rebuild_surface();
             return surface_.rgb;
         }}
    );
    press(SDL_SCANCODE_ESCAPE);
    require(
        screen_ == Screen::match && !save_dialog_open(), "Escape did not leave the save dialog"
    );
    std::cout << "typed lines: the editing keys and a paste act in every line\n";
}

} // namespace oa::app
