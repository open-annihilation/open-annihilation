// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The in-game menus of a skirmish under the keys, both mouse buttons and the
// wheel, sent as the window sends them: what each letter, arrow, right press
// and double press does, where the frame stands afterwards, that the battle
// behind a menu keeps its view, and that a save that fails says so.
#include "oa/app/runtime.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_renderer/scroll_bars.hpp"
#include "oa_layer.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace oa::app {
namespace {

// Saved games enough to run past the list's window.
constexpr int kSaves = 16;

} // namespace

void Runtime::check_match_menu_presses() {
    namespace dialogs = oa::ui::frontend_dialogs;
    std::vector<std::string> failures;
    const auto expect = [&failures](bool ok, const std::string& what) {
        if (!ok)
            failures.push_back(what);
    };
    const auto need = [](bool ok, const std::string& what) {
        if (!ok)
            throw std::runtime_error("match menu press check: " + what);
    };
    bool running = true;
    const auto key = [&](SDL_Keycode code, SDL_Keymod mod = SDL_KMOD_NONE) {
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = mod;
            event.key.down = down;
            dispatch_event(event, running);
            if (down && code > SDLK_SPACE && code < SDLK_DELETE) {
                const char typed[] = {static_cast<char>(code), '\0'};
                SDL_Event text{};
                text.type = SDL_EVENT_TEXT_INPUT;
                text.text.text = typed;
                dispatch_event(text, running);
            }
        }
        need(running, "a key ended the run");
    };
    const auto press = [&](oa::ui::display_layout::Point at, uint8_t button, uint8_t clicks = 1) {
        send_check_pointer(SDL_EVENT_MOUSE_MOTION, at, button);
        for (uint8_t click = 1; click <= clicks; ++click)
            for (const auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
                send_check_pointer(type, at, button, click);
                tick_screen_packages();
            }
    };
    const auto showing = [this](std::string_view layout) {
        return screen_ == Screen::match && match_paused_ && match_hud_ &&
               match_hud_panel_ == oa::data::defs::gui_path(layout);
    };
    const auto framed = [this]() -> std::string {
        if (!match_hud_ || match_hud_focus_ <= 0 ||
            static_cast<std::size_t>(match_hud_focus_) >= match_hud_->layout.gadgets.size())
            return "nothing";
        return match_hud_->layout.gadgets[static_cast<std::size_t>(match_hud_focus_)].common.name;
    };
    // The middle of a button of the side column's panels.
    const auto middle = [&](std::string_view name) {
        for (const auto& gadget : match_hud_->layout.gadgets)
            if (gadget.common.active != 0 && gadget.common.name == name)
                return oa::ui::display_layout::source_to_canvas(
                    match_layout_,
                    gadget.common.x + gadget.common.width / 2,
                    gadget.common.y + gadget.common.height / 2
                );
        throw std::runtime_error(
            "match menu press check: " + match_hud_panel_ + " has no " + std::string(name)
        );
    };
    const auto stage = [this](const std::string& name) {
        const auto found = widget_text_stages_.find(name);
        return found != widget_text_stages_.end() ? static_cast<int>(found->second) : -1;
    };
    // Each question starts from the running skirmish or from the menu opened
    // over it.
    const auto play = [&] {
        dialogs::reset_dialogs();
        if (screen_ == Screen::load_game) {
            if (save_dialog_open())
                close_save_dialog();
            else
                leave_load_dialog();
        }
        if (match_paused_)
            resume_match_pause();
        need(screen_ == Screen::match && match_ && !match_paused_, "the skirmish is gone");
    };
    const auto menu = [&] {
        play();
        key(SDLK_F2);
        need(showing("ARMOPT.GUI"), "F2 did not open the in-game menu");
    };
    const auto options = [&](std::string_view page) {
        menu();
        activate_pause_gadget("PREFS");
        activate_pause_gadget(page);
        need(showing("PREFS.GUI"), "the Options did not open");
    };

    start_benchmark_skirmish();
    need(screen_ == Screen::match && match_ && !match_finished_, "the skirmish did not start");

    // Tab and Shift+Tab cycle a selection without opening a menu.
    for (const bool chosen : {false, true}) {
        play();
        if (chosen)
            select_local_commander();
        else
            clear_match_selection();
        const std::string with = chosen ? " with the commander chosen" : " with nothing chosen";
        key(SDLK_TAB, SDL_KMOD_LSHIFT);
        expect(!match_paused_, "Shift+Tab opened a menu" + with);
        play();
        key(SDLK_TAB);
        expect(!match_paused_, "Tab opened a menu" + with);
    }

    // The arrows move the frame at once, and no ring shows.
    menu();
    expect(framed() == "OK", "the menu opened with its frame on " + framed() + ", not on Resume");
    key(SDLK_DOWN);
    expect(framed() == "LOADGAME", "Down moved the menu's frame to " + framed());
    key(SDLK_RIGHT);
    expect(framed() == "SAVEGAME", "Right moved the menu's frame to " + framed());
    key(SDLK_UP);
    expect(framed() == "LOADGAME", "Up moved the menu's frame to " + framed());
    key(SDLK_LEFT);
    expect(framed() == "OK", "Left moved the menu's frame to " + framed());
    expect(!oa_layer().family_ring_shown(), "an arrow showed the focus ring");
    key(SDLK_E);
    need(showing("EXITMENU.GUI"), "E did not open the exit menu");
    const auto first = framed();
    key(SDLK_DOWN);
    expect(framed() != first, "Down left the exit menu's frame on " + first);

    // The frame stays on the button pressed, and is there again when the
    // window that button opened closes.
    menu();
    press(middle("PREFS"), SDL_BUTTON_LEFT);
    need(showing("PREFS.GUI"), "a press did not open the Options");
    expect(framed() == "PREV", "the Options opened with their frame on " + framed());
    key(SDLK_ESCAPE);
    expect(framed() == "PREFS", "back from the Options the frame is on " + framed());
    key(SDLK_H);
    need(dialogs::dialog_kind() == dialogs::DialogKind::help, "H did not open Help");
    key(SDLK_ESCAPE);
    expect(framed() == "HELP", "back from Help the frame is on " + framed());
    key(SDLK_E);
    key(SDLK_ESCAPE);
    expect(framed() == "EXIT", "back from the exit menu the frame is on " + framed());
    menu();
    expect(framed() == "OK", "opened anew the menu has its frame on " + framed());
    options("SOUND");
    press(middle("MODE"), SDL_BUTTON_LEFT);
    expect(framed() == "MODE", "a press on Sound Mode left the frame on " + framed());
    activate_pause_gadget("RESTORE");
    expect(framed() == "PREV", "Restore Defaults left the frame on " + framed());

    // A right press does what a left one does.
    menu();
    press(middle("PREFS"), SDL_BUTTON_RIGHT);
    expect(showing("PREFS.GUI"), "a right press did not open the Options");
    options("SOUND");
    auto before = stage("MODE");
    press(middle("MODE"), SDL_BUTTON_RIGHT);
    expect(stage("MODE") != before, "a right press did not step Sound Mode");
    press(middle("SPEEDS"), SDL_BUTTON_RIGHT);
    before = stage("LEFTCLICK");
    expect(before >= 0, "a right press did not open Interface");

    // The letters are the ones each page underlines.
    const auto after = [&](std::string_view page, SDL_Keycode letter) {
        options(page);
        key(letter);
    };
    after("SOUND", SDLK_C);
    expect(showing("PREFS.GUI"), "C closed the Options on Sound, whose Cancel shows an A");
    options("SOUND");
    before = stage("MODE");
    key(SDLK_E);
    expect(stage("MODE") == before, "E, which no button shows, stepped Sound Mode");
    after("SOUND", SDLK_A);
    expect(showing("ARMOPT.GUI"), "A did not press Cancel on Sound");
    after("SOUND", SDLK_O);
    expect(showing("ARMOPT.GUI"), "O did not press OK on Sound");
    after("SOUND", SDLK_T);
    expect(framed() == "TEST", "T did not press Test on Sound");
    after("SPEEDS", SDLK_O);
    expect(showing("PREFS.GUI"), "O closed the Options on Interface, whose OK shows a K");
    options("SPEEDS");
    before = stage("LEFTCLICK");
    key(SDLK_L);
    expect(
        stage("LEFTCLICK") == before, "L, which no button shows, changed the interface's button"
    );
    after("SPEEDS", SDLK_K);
    expect(showing("ARMOPT.GUI"), "K did not press OK on Interface");
    after("SPEEDS", SDLK_C);
    expect(showing("ARMOPT.GUI"), "C did not press Cancel on Interface");
    options("VISUALS");
    before = stage("SHADING");
    key(SDLK_0);
    expect(stage("SHADING") == before, "0, which no button shows, changed Shading");
    after("VISUALS", SDLK_C);
    expect(showing("PREFS.GUI"), "C closed the Options on Visuals, whose Cancel shows an A");
    after("VISUALS", SDLK_A);
    expect(showing("ARMOPT.GUI"), "A did not press Cancel on Visuals");
    menu();
    key(SDLK_B);
    expect(showing("ARMOPT.GUI"), "B, which no button shows, opened the game settings");
    menu();
    key(SDLK_T);
    expect(showing("GAMEOPTIONS.GUI"), "T did not press Settings");

    // Help and the message box: the letter under OK, the arrows, the right
    // button.
    const auto help = [&] {
        menu();
        activate_pause_gadget("HELP");
        need(dialogs::dialog_kind() == dialogs::DialogKind::help, "Help did not open");
        render();
    };
    help();
    key(SDLK_O);
    expect(dialogs::dialog_count() == 0, "O did not close Help");
    help();
    const auto page = dialogs::dialog_keyboard_focus();
    key(SDLK_RIGHT);
    expect(dialogs::dialog_keyboard_focus() != page, "Right did not move Help's frame");
    help();
    // The press fills the page's rows again, so its place is read first.
    std::optional<oa::ui::display_layout::Point> turn_page;
    const auto& help_root = dialogs::dialog_resources()->layout.gadgets.front().common;
    for (const auto& gadget : dialogs::dialog_resources()->layout.gadgets)
        if (gadget.common.name == "Page") {
            const auto at = panel_frame_canvas(
                {help_root.x + gadget.common.x + gadget.common.width / 2,
                 help_root.y + gadget.common.y + gadget.common.height / 2,
                 1,
                 1}
            );
            turn_page = {at.x, at.y};
        }
    need(turn_page.has_value(), "Help has no Page");
    press(*turn_page, SDL_BUTTON_RIGHT);
    expect(dialogs::help_page() == 1, "a right press did not turn Help's page");
    menu();
    show_frontend_message("A message", 320, 1, 1);
    need(dialogs::dialog_kind() == dialogs::DialogKind::message_box, "no message box opened");
    key(SDLK_O);
    expect(dialogs::dialog_count() == 0, "O did not close a message box");

    // A turn of the wheel zooms the battle, and leaves it alone behind a menu.
    auto chosen = engine_settings();
    chosen.wheel_zoom = true;
    apply_engine_settings(chosen);
    const auto turn = [&](float notches) {
        float x = 0;
        float y = 0;
        need(
            frame_to_window(
                sdl_.renderer,
                static_cast<float>(match_layout_.left + match_layout_.battlefield_width() / 2),
                static_cast<float>(match_layout_.top + match_layout_.battlefield_height() / 2),
                &x,
                &y
            ),
            SDL_GetError()
        );
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.windowID = SDL_GetWindowID(sdl_.window);
        event.wheel.y = notches;
        event.wheel.mouse_x = x;
        event.wheel.mouse_y = y;
        dispatch_event(event, running);
    };
    for (const std::string_view behind : {"the menu", "the Options", "nothing"}) {
        if (behind == "the menu")
            menu();
        else if (behind == "the Options")
            options("SOUND");
        else
            play();
        const auto zoom = match_zoom_target_;
        turn(1.0F);
        if (behind == "nothing")
            need(match_zoom_target_ != zoom, "a turn of the wheel does not zoom the battle");
        else
            expect(
                match_zoom_target_ == zoom,
                "a turn of the wheel zoomed the battle behind " + std::string(behind)
            );
    }

    // The saved games. The list steps from the row pressed, past its window
    // too; either button picks a row; a double press is OK.
    play();
    step_match_simulation();
    const auto saved_tick = match_timing_.tick;
    for (int index = 0; index < kSaves; ++index) {
        const auto name = "press " + std::to_string(index);
        const auto path = std::string(oa::ui::frontend::kSaveDirectory) + '\\' + name + '.' +
                          std::string(oa::ui::frontend::kSaveExtension);
        need(save_dialog_game(path, name.c_str()), "cannot save " + name);
    }
    const auto open_list = [&](std::string_view button) {
        menu();
        activate_pause_gadget(button);
        need(screen_ == Screen::load_game, std::string(button) + " did not open its list");
        tick_screen_packages();
        render();
    };
    const auto selected = [this] {
        const auto rows = load_game_rows();
        return rows && rows->selected ? static_cast<int>(*rows->selected) : -1;
    };
    open_list("LOADGAME");
    const auto* games = widget("GAMES");
    auto* scrolls = frontend_scrolls();
    need(games != nullptr && scrolls != nullptr, "LOADGAME.GUI has no list");
    const auto* shown = oa::ui::frontend_renderer::find_layout_list(
        *scrolls, static_cast<std::size_t>(games - resources_.layout.gadgets.data())
    );
    need(shown != nullptr && shown->list.item_height > 0, "the list of saved games is not bound");
    const int32_t step = shown->list.item_height;
    const int32_t left = games->common.x + games->common.width / 2;
    const int32_t top = games->common.y + 2 + step / 2;
    // The row at the bottom of the list's first page.
    const int last = shown->list.count - shown->list.last_first - 1;
    need(last > 2 && last < kSaves - 1, "the saved games fit the list's window");
    const auto row = [&](int index) {
        const auto origin = panel_origin();
        const auto at = panel_frame_canvas({origin.x + left, origin.y + top + index * step, 1, 1});
        return oa::ui::display_layout::Point{at.x, at.y};
    };
    press(row(2), SDL_BUTTON_LEFT);
    expect(selected() == 2, "a press chose row " + std::to_string(selected()) + ", not 2");
    key(SDLK_DOWN);
    expect(selected() == 3, "Down went from row 2 to " + std::to_string(selected()));
    press(row(last), SDL_BUTTON_LEFT);
    key(SDLK_DOWN);
    expect(
        selected() == last + 1,
        "Down went from the window's last row, " + std::to_string(last) + ", to " +
            std::to_string(selected())
    );
    expect(frontend_list_first("GAMES").value_or(0) > 0, "Down past the window did not scroll");
    open_list("LOADGAME");
    press(row(4), SDL_BUTTON_RIGHT);
    expect(selected() == 4, "a right press chose row " + std::to_string(selected()) + ", not 4");
    press(row(1), SDL_BUTTON_RIGHT, 2);
    expect(screen_ == Screen::load_game, "a right double press left the list");
    open_list("SAVEGAME");
    press(row(1), SDL_BUTTON_LEFT, 2);
    expect(
        screen_ == Screen::match && !save_dialog_open(),
        "a double press did not save over the game pressed"
    );

    // A folder under the save's name is no file to write over, so this save
    // fails. A message box says so, and once it is closed the save dialog is
    // there still, with the name in it.
    const std::string refused = "refused";
    const auto in_the_way =
        save_roots().saves / (refused + '.' + std::string(oa::ui::frontend::kSaveExtension));
    std::filesystem::create_directory(in_the_way);
    // The middle of a button, from the root of the panel that holds it.
    const auto button = [&](const auto& gadgets, std::string_view name) {
        for (const auto& gadget : gadgets)
            if (gadget.common.name == name) {
                const auto& root = gadgets.front().common;
                const auto at = panel_frame_canvas(
                    {root.x + gadget.common.x + gadget.common.width / 2,
                     root.y + gadget.common.y + gadget.common.height / 2,
                     1,
                     1}
                );
                return oa::ui::display_layout::Point{at.x, at.y};
            }
        throw std::runtime_error("match menu press check: no button " + std::string(name));
    };
    const auto typed_name = [this] {
        const auto* field = widget("GAMENAME");
        return field == nullptr
                   ? std::string{}
                   : load_game_control_text(
                         static_cast<std::size_t>(field - resources_.layout.gadgets.data())
                     )
                         .value_or("");
    };
    const auto name_save = [&](const std::string& name) {
        open_list("SAVEGAME");
        while (!typed_name().empty())
            key(SDLK_BACKSPACE);
        for (const char letter : name)
            key(static_cast<SDL_Keycode>(letter));
        need(typed_name() == name, "the save dialog took the name " + typed_name());
    };
    // The words of the box, whose lines are its labels.
    const auto told = [] {
        std::string words;
        for (const auto& gadget : dialogs::dialog_resources()->layout.gadgets)
            if (const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
                words += (words.empty() ? "" : " ") + label->text;
        return words;
    };
    const std::string failed(oa::data::languages::interface_text("Could not save {name}"));
    // The last name is one that Windows keeps for a device, so nothing is written.
    const std::pair<std::string_view, std::string> fails[] = {
        {"OK", refused}, {"Return", refused}, {"Escape", refused}, {"OK", "con"}
    };
    for (const auto& [closes, name] : fails) {
        const std::string by = " of \"" + name + "\" (closed by " + std::string(closes) + ")";
        name_save(name);
        if (closes == "OK")
            press(button(resources_.layout.gadgets, "LOAD"), SDL_BUTTON_LEFT);
        else
            key(SDLK_RETURN);
        need(
            dialogs::dialog_count() == 1 &&
                dialogs::dialog_kind() == dialogs::DialogKind::message_box,
            "a save that failed opened no message box" + by
        );
        expect(
            told() == fill_entry_token(failed, "{name}", name),
            "a save that failed says \"" + told() + '"' + by
        );
        // The press that saved may be held still.
        SDL_Event held{};
        held.type = SDL_EVENT_KEY_DOWN;
        held.key.key = SDLK_RETURN;
        held.key.scancode = SDL_SCANCODE_RETURN;
        held.key.down = true;
        held.key.repeat = true;
        dispatch_event(held, running);
        need(dialogs::dialog_count() == 1, "a held Return closed the message box" + by);
        render();
        if (closes == "OK")
            press(button(dialogs::dialog_resources()->layout.gadgets, "OK"), SDL_BUTTON_LEFT);
        else
            key(closes == "Return" ? SDLK_RETURN : SDLK_ESCAPE);
        expect(dialogs::dialog_count() == 0, "the message box stayed" + by);
        expect(
            screen_ == Screen::load_game && save_dialog_open() && typed_name() == name,
            "a save that failed left the save dialog" + by
        );
        play();
    }
    std::error_code ignored;
    std::filesystem::remove(in_the_way, ignored);
    // With nothing in its way the same save is written, and nothing is said. A
    // dot in a name does not cut it.
    for (const std::string& name : {refused, std::string("v1.2")}) {
        const auto file =
            save_roots().saves / (name + '.' + std::string(oa::ui::frontend::kSaveExtension));
        name_save(name);
        key(SDLK_RETURN);
        expect(
            screen_ == Screen::match && !save_dialog_open() && dialogs::dialog_count() == 0 &&
                std::filesystem::is_regular_file(file),
            "the save \"" + name + "\" was not written, or did not close the dialog"
        );
        std::filesystem::remove(file, ignored);
    }

    const auto loads = [&](const std::string& how, const auto& act) {
        // A new match can occupy the same address. Play past the saved tick
        // so that returning to the old match cannot pass for a load.
        play();
        step_match_simulation();
        need(match_timing_.tick > saved_tick, "the skirmish did not play past the save");
        open_list("LOADGAME");
        act();
        while (screen_ == Screen::loading)
            idle_tick();
        expect(
            screen_ == Screen::match && match_ && match_timing_.tick == saved_tick,
            how + " did not load the saved game"
        );
        need(screen_ == Screen::match || screen_ == Screen::load_game, "a load left the battle");
    };
    loads("a double press", [&] { press(row(1), SDL_BUTTON_LEFT, 2); });
    loads("Space", [&] { key(SDLK_SPACE); });

    for (const auto& failure : failures)
        std::cerr << "match menu press check: " << failure << '\n';
    need(failures.empty(), std::to_string(failures.size()) + " presses differ from 3.1c");
    std::cout << "match menu press check: Tab, the arrows, the letters, both buttons, the wheel "
                 "and the saved games of the in-game menus\n";
}

} // namespace oa::app
