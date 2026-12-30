// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The headless check of the keys the in-game menu's and the tab menu's
// panels take, over the navigation check's skirmish.
#include "oa/app/runtime.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/hud/unit_panel.hpp"
#include <SDL3/SDL.h>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace oa::app {

void Runtime::check_match_panel_keys() {
    const auto require = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("match panel key check: " + what);
    };
    require(
        screen_ == Screen::match && match_ && !match_finished_ && !match_paused_,
        "needs a running match with no menu open"
    );
    bool running = true;
    const auto press = [&](SDL_Keycode code, SDL_Scancode scancode, SDL_Keymod mod) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = code;
        event.key.scancode = scancode;
        event.key.mod = mod;
        event.key.down = true;
        dispatch_event(event, running);
        require(running, "a key ended the run");
    };
    // Typed text follows its key press, as the system sends it.
    const auto type = [&](const char* typed) {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.text = typed;
        dispatch_event(event, running);
        require(running, "typed text ended the run");
    };
    const auto showing = [&](std::string_view layout) {
        return screen_ == Screen::match && match_paused_ && match_hud_ &&
               match_hud_panel_ == layout;
    };
    const auto menu = oa::data::defs::gui_path("ARMOPT.GUI");
    const auto exit_menu = oa::data::defs::gui_path("EXITMENU.GUI");

    // Escape goes back from OA Settings, which keeps the key until it is up.
    const auto close_settings = [&] {
        press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE);
        SDL_Event up{};
        up.type = SDL_EVENT_KEY_UP;
        up.key.key = SDLK_ESCAPE;
        up.key.scancode = SDL_SCANCODE_ESCAPE;
        dispatch_event(up, running);
        require(
            engine_settings_dialog() == nullptr && showing(menu),
            "Escape did not go back to the in-game menu"
        );
    };

    // The in-game menu gives its panels the keyboard. A key with Ctrl down
    // types no character and presses nothing; a quick key presses its
    // button in either case.
    show_match_pause_menu();
    require(showing(menu) && match_panels_keyboard_, "the in-game menu did not take the keyboard");

    // OA Settings is a button like the menu's own: as large as Resume, with
    // room above and below, clear of every other button, its key underlined
    // and answered.
    {
        const auto* resume = [&]() -> const oa::ui::gui_layout::CommonFields* {
            for (const auto& gadget : match_hud_->layout.gadgets)
                if (gadget.common.name == "OK")
                    return &gadget.common;
            return nullptr;
        }();
        require(resume != nullptr, "the in-game menu has no Resume");
        require(
            resume->width == match_button_source_width &&
                resume->height == match_button_source_height,
            "OA Settings is not as large as Resume"
        );
        for (const auto& gadget : match_hud_->layout.gadgets) {
            const auto& common = gadget.common;
            if (common.type == oa::ui::gui_layout::GadgetType::button && common.active != 0 &&
                common.x < match_button_source_x + match_button_source_width)
                require(
                    common.y + common.height + match_button_source_room <= match_button_source_y,
                    "OA Settings has no room under " + common.name
                );
        }
        require(
            match_button_source_y + match_button_source_height + match_button_source_room <= 480,
            "OA Settings has no room over the foot of the panel"
        );
        require(match_button_key() == 'A', "OA Settings does not underline its A");
        const auto face = [&](std::string_view caption) {
            return match_button_face(MatchButtonLook{caption, false}).rgba;
        };
        const auto count = [](const std::vector<uint8_t>& rgba) {
            std::size_t pixels = 0;
            for (std::size_t at = 0; at + 3 < rgba.size(); at += 4)
                if (rgba[at + 1] > 2 * rgba[at] && rgba[at + 1] > 2 * rgba[at + 2])
                    ++pixels;
            return pixels;
        };
        require(
            count(face("OA Settings")) > count(face("O Settings")),
            "OA Settings underlines no letter in the menu's green"
        );
        press(SDLK_A, SDL_SCANCODE_A, SDL_KMOD_NONE);
        require(engine_settings_dialog() != nullptr, "'a' did not press OA Settings");
        close_settings();
    }
    // Over the top and bottom bars, the last unit stays on the bottom
    // bar but a feature goes. The menu itself hides both.
    {
        auto& game = match_->state().game;
        const auto kept_unit = game.cursor_unit_id;
        const auto kept_feature = game.cursor_feature;
        const float kept_x = pointer_x_;
        const float kept_y = pointer_y_;
        uint16_t named = 0;
        char line[oa::ui::hud::kPanelLineBytes];
        for (; named < match_->state().feature_def_count; ++named) {
            game.cursor_feature = named;
            if (oa::ui::hud::feature_readout(
                    match_->state(), false, nullptr, nullptr, line, sizeof line
                ) &&
                line[0] != '\0' && line[0] != ' ')
                break;
        }
        require(named < match_->state().feature_def_count, "no feature has a name");
        // The bar is the picture's rows under the battlefield.
        const auto bar = [&] {
            render_match_surface();
            const auto row = static_cast<std::ptrdiff_t>(surface_.width) * 3;
            const auto foot = match_layout_.top + match_layout_.battlefield_height();
            return std::vector<uint8_t>(surface_.rgb.begin() + row * foot, surface_.rgb.end());
        };
        uint16_t commander = 0;
        for (const auto& slot : match_->world().slots)
            if (slot.unit != nullptr && slot.unit_index != 0 &&
                slot.record.owner_index == match_local_player_) {
                commander = slot.unit_index;
                break;
            }
        require(commander != 0, "the player has no unit");
        // What the bar gains with a unit or a feature last met under the pointer.
        const auto says = [&](float x, float y, uint16_t unit, uint16_t feature) {
            update_pointer(x, y);
            game.cursor_unit_id = 0;
            game.cursor_feature = oa::sim::spatial_state::no_feature;
            const auto without = bar();
            game.cursor_unit_id = unit;
            game.cursor_feature = feature;
            return bar() != without;
        };
        const auto middle_x =
            static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2);
        const auto middle_y =
            static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2);
        const auto beside = oa::ui::display_layout::source_to_canvas(match_layout_, 4, 300);
        const auto button = match_button_rect(match_layout_);
        for (const auto& [what, unit, feature] : {
                 std::tuple<std::string, uint16_t, uint16_t>{"feature", 0, named},
                 std::tuple<std::string, uint16_t, uint16_t>{
                     "unit", commander, oa::sim::spatial_state::no_feature
                 },
             }) {
            require(
                says(middle_x, middle_y, unit, feature),
                "the bottom bar does not name the " + what + " under the pointer"
            );
            for (const auto point :
                 {oa::ui::display_layout::source_to_canvas(match_layout_, 320, 8),
                  oa::ui::display_layout::source_to_canvas(match_layout_, 400, 470)}) {
                require(
                    says(static_cast<float>(point.x), static_cast<float>(point.y), unit, feature) ==
                        (unit != 0),
                    "wrong " + what + " readout over a bar with the menu open"
                );
            }
            // Between the menu's buttons, and on its OA Settings button.
            require(
                !says(static_cast<float>(beside.x), static_cast<float>(beside.y), unit, feature) &&
                    !says(
                        static_cast<float>(button.x + button.width / 2),
                        static_cast<float>(button.y + button.height / 2),
                        unit,
                        feature
                    ),
                "the bottom bar names a " + what + " while the pointer is on the menu"
            );
            // On OA Settings' own window, which stands over the battlefield.
            press(SDLK_A, SDL_SCANCODE_A, SDL_KMOD_NONE);
            require(
                !says(middle_x, middle_y, unit, feature),
                "the bottom bar names a " + what + " while the pointer is on OA Settings"
            );
            close_settings();
        }
        update_pointer(kept_x, kept_y);
        game.cursor_unit_id = kept_unit;
        game.cursor_feature = kept_feature;
    }
    press(SDLK_E, SDL_SCANCODE_E, SDL_KMOD_LCTRL);
    require(showing(menu), "Ctrl+E pressed the in-game menu's Exit");
    press(SDLK_E, SDL_SCANCODE_E, SDL_KMOD_NONE);
    require(showing(exit_menu), "'e' did not press the in-game menu's Exit");
    // EXITMENU.GUI names no Escape default; the loader gives it CANCEL, which
    // goes back to the in-game menu.
    press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE);
    require(showing(menu), "Escape did not press the exit menu's Cancel");
    press(SDLK_E, SDL_SCANCODE_E, SDL_KMOD_LSHIFT);
    require(showing(exit_menu), "'E' did not press the in-game menu's Exit");
    press(SDLK_R, SDL_SCANCODE_R, SDL_KMOD_NONE);
    require(
        showing(oa::data::defs::gui_path("RESTART.GUI")),
        "'r' did not press the exit menu's Restart"
    );
    // RESTART.GUI's Enter default is CANCEL.
    press(SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE);
    require(showing(menu), "Enter did not press the restart dialog's Cancel");

    // The surrender confirmation takes its quick keys, and Space presses its
    // focused No.
    press(SDLK_E, SDL_SCANCODE_E, SDL_KMOD_NONE);
    activate_pause_gadget("EXITGAME");
    require(showing(oa::data::defs::gui_path("YESORNO.GUI")), "EXITGAME did not ask to surrender");
    press(SDLK_N, SDL_SCANCODE_N, SDL_KMOD_NONE);
    require(showing(menu) && !exit_requested_, "'n' did not answer the confirmation as No");
    press(SDLK_E, SDL_SCANCODE_E, SDL_KMOD_NONE);
    activate_pause_gadget("EXITGAME");
    press(SDLK_SPACE, SDL_SCANCODE_SPACE, SDL_KMOD_NONE);
    require(showing(menu) && !exit_requested_, "Space did not press the confirmation's No");

    // ARMOPT.GUI's Enter and Escape defaults are OK, Resume, as is 'r'.
    press(SDLK_KP_ENTER, SDL_SCANCODE_KP_ENTER, SDL_KMOD_NONE);
    require(!match_paused_, "Enter did not press the in-game menu's Resume");
    show_match_pause_menu();
    press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE);
    require(!match_paused_, "Escape did not press the in-game menu's Resume");
    show_match_pause_menu();
    press(SDLK_O, SDL_SCANCODE_O, SDL_KMOD_NONE);
    require(
        showing(oa::data::defs::gui_path("PREFS.GUI")),
        "'o' did not press the in-game menu's Options"
    );
    press(SDLK_C, SDL_SCANCODE_C, SDL_KMOD_NONE);
    require(showing(menu), "'c' did not press the preferences' Cancel");
    press(SDLK_R, SDL_SCANCODE_R, SDL_KMOD_NONE);
    require(!match_paused_, "'r' did not press the in-game menu's Resume");

    // The tab menu of a multiplayer match gives its panels the keyboard too.
    const Extension saved_extension = extension_;
    try {
        extension_.state = [](void*, const Runtime&) -> uint32_t {
            return extension_state::multiplayer | extension_state::shared_match;
        };
        toggle_team_menu();
        require(
            showing(oa::data::defs::gui_path("TABMENU.GUI")) && match_panels_keyboard_,
            "the tab menu did not take the keyboard"
        );
        press(SDLK_A, SDL_SCANCODE_A, SDL_KMOD_NONE);
        require(
            showing(oa::data::defs::gui_path("ALLIES.GUI")),
            "'a' did not press the tab menu's Allies"
        );
        // ALLIES.GUI's Enter default is OK.
        press(SDLK_RETURN, SDL_SCANCODE_RETURN, SDL_KMOD_NONE);
        require(!team_panel_open() && !match_paused_, "Enter did not press ALLIES.GUI's OK");
        toggle_team_menu();
        press(SDLK_S, SDL_SCANCODE_S, SDL_KMOD_NONE);
        require(
            showing(oa::data::defs::gui_path("SHARE.GUI")), "'s' did not press the tab menu's Share"
        );
        // SHARE.GUI's Escape default is CANCEL.
        press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE);
        require(!team_panel_open() && !match_paused_, "Escape did not press SHARE.GUI's Cancel");
        toggle_team_menu();
        // The tab menu's Escape default closes it.
        press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, SDL_KMOD_NONE);
        require(!team_panel_open() && !match_paused_, "Escape did not close the tab menu");
    } catch (...) {
        if (match_paused_ && !match_finished_)
            resume_match_pause();
        extension_ = saved_extension;
        throw;
    }
    extension_ = saved_extension;

    // The surrender confirmation a close request opens over the running
    // match gives its panel no keyboard focus, yet takes its quick keys in
    // either case: 'n' answers No, as Escape does. A key with Ctrl down
    // answers nothing, nor does Space. 'Y' answers Yes, as Enter does, which
    // leaves the match and ends the run; this game ends here.
    const auto confirm = oa::data::defs::gui_path("YESORNO.GUI");
    for (const auto& [code, scancode, name] :
         {std::tuple{SDLK_N, SDL_SCANCODE_N, "'n'"},
          std::tuple{SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, "Escape"}}) {
        request_match_close();
        require(
            showing(confirm) && !match_panels_keyboard_,
            "the close request did not ask to surrender"
        );
        press(code, scancode, SDL_KMOD_NONE);
        require(
            !match_paused_ && !exit_requested_ && match_,
            std::string(name) + " did not answer the close request as No"
        );
    }

    // Over an open chat line the confirmation takes the keys first, and the
    // line keeps what was typed for after it: text typed while it is up
    // reaches no line, nor does the 'n' that answers it, and Escape answers
    // it No and leaves the line open.
    open_chat_line();
    require(chat_composing_, "the chat line did not open");
    type("a");
    for (const auto& [code, scancode, name] :
         {std::tuple{SDLK_N, SDL_SCANCODE_N, "'n'"},
          std::tuple{SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, "Escape"}}) {
        request_match_close();
        require(showing(confirm), "the close request over the chat line did not ask to surrender");
        type("q");
        require(chat_buffer_ == "a", "text typed under the confirmation reached the chat line");
        press(code, scancode, SDL_KMOD_NONE);
        if (code == SDLK_N)
            type("n");
        require(
            !match_paused_ && !exit_requested_ && match_ && chat_composing_ && chat_buffer_ == "a",
            std::string(name) + " did not answer the close request over the chat line as No, or "
                                "reached the line"
        );
    }
    press(SDLK_N, SDL_SCANCODE_N, SDL_KMOD_NONE);
    type("n");
    require(chat_buffer_ == "an", "the chat line did not take typing after the confirmation");
    close_chat_line();

    request_match_close();
    press(SDLK_Y, SDL_SCANCODE_Y, SDL_KMOD_LCTRL);
    require(showing(confirm) && !exit_requested_, "Ctrl+Y answered the close request");
    press(SDLK_SPACE, SDL_SCANCODE_SPACE, SDL_KMOD_NONE);
    require(showing(confirm) && !exit_requested_, "Space answered the close request");
    press(SDLK_Y, SDL_SCANCODE_Y, SDL_KMOD_LSHIFT);
    require(exit_requested_ && !match_, "'Y' did not answer the close request as Yes");
    exit_requested_ = false;
    std::cout << "match panel key check: quick keys, Enter, Space and Escape on ARMOPT.GUI, "
                 "EXITMENU.GUI, RESTART.GUI, YESORNO.GUI (asked from the menu and by a close "
                 "request), PREFS.GUI, TABMENU.GUI, ALLIES.GUI and SHARE.GUI\n";
}

} // namespace oa::app
