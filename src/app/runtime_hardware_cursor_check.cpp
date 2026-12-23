// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Hardware cursor setting in a window, on the main menu and in a
// skirmish. Off, the game draws its cursor into the window and the system's
// pointer stays hidden with its own cursor. On, the system's pointer shows
// the game's cursor, standard output names each change of the system's
// cursor, and the window holds no cursor, at any Cursor size. The pointer
// hides for a photo a gamepad frames, a middle-click pan and the end screen
// before its panel; touch controls keep the game's own cursor at the finger;
// and a screen the system's pointer drives gets the system's arrow.
#include "oa/app/runtime.hpp"
#include "oa_layer_check.hpp"
#include "pad_state.hpp"
#include "touch_state.hpp"
#include "oa/app/shell/middle_pan.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::app {
namespace {

namespace settings = oa::ui::engine_settings;

/// The line oa::app::set_hardware_cursor writes when the system's cursor changes.
constexpr std::string_view kCursorSet = "SDL cursor set";

/// Counts a text's lines that hold kCursorSet.
///
/// @param text standard output of one step
/// @return the changes of the system's cursor the step wrote
std::size_t cursor_lines(std::string_view text) {
    std::size_t lines = 0;
    for (std::size_t at = text.find(kCursorSet); at != std::string_view::npos;
         at = text.find(kCursorSet, at + kCursorSet.size()))
        ++lines;
    return lines;
}

} // namespace

void Runtime::check_hardware_cursor() {
    namespace layout = oa::ui::display_layout;
    const auto require = [](bool held, const std::string& what) {
        if (!held)
            throw std::runtime_error("hardware cursor: " + what);
    };
    require(sdl_.window != nullptr && sdl_.renderer != nullptr, "needs the window");
    require(screen_ == Screen::main_menu, "does not start on the main menu");
    require(cursors_loaded_, "the game has no cursors");

    const auto choose = [this](bool hardware, settings::CursorSize size) {
        auto chosen = engine_settings();
        chosen.hardware_cursor = hardware;
        chosen.cursor_size = size;
        chosen.middle_click_pan = true;
        apply_engine_settings(chosen);
    };

    // A run before this one must not leave the setting on.
    struct PutBack {
        Runtime& runtime;

        ~PutBack() {
            try {
                auto chosen = runtime.engine_settings();
                chosen.hardware_cursor = false;
                chosen.cursor_size = settings::CursorSize::size_100;
                runtime.apply_engine_settings(chosen);
            } catch (...) {
            }
        }
    } put_back{*this};

    choose(false, settings::CursorSize::size_100);
    require(!engine_settings().hardware_cursor, "the setting is not off by default");

    // Standard output of one step, passed on once the step has been read.
    const auto written = [](const auto& step) {
        std::ostringstream text;
        std::streambuf* shown = std::cout.rdbuf(text.rdbuf());
        try {
            step();
        } catch (...) {
            std::cout.rdbuf(shown);
            std::cout << text.str();
            throw;
        }
        std::cout.rdbuf(shown);
        std::cout << text.str();
        return cursor_lines(text.str());
    };
    // The window, with the game's cursor where the game draws one, or as it
    // is without any. The menu's sparks start each frame from one state.
    std::optional<renderer::MenuSparks> sparks;
    const auto window = [&](bool cursor) {
        if (sparks)
            menu_sparks_ = *sparks;
        frame_without_cursor_ = !cursor;
        renderer::Surface frame;
        try {
            frame = presented_check_frame();
        } catch (...) {
            frame_without_cursor_ = false;
            throw;
        }
        frame_without_cursor_ = false;
        return frame;
    };
    const auto system_shows_game_cursor = [] {
        return SDL_CursorVisible() && SDL_GetCursor() != SDL_GetDefaultCursor();
    };
    const auto system_shows_arrow = [] {
        return SDL_CursorVisible() && SDL_GetCursor() == SDL_GetDefaultCursor();
    };
    // The pixels in which the game's cursor shows: none while the system
    // draws it. The main menu's frames start from the same sparks, so the
    // whole window is compared; a match's bars draw a clock, so only a
    // square about the pointer is, in the window's own pixels.
    const auto drawn_at = [&](layout::Point pointer, int32_t percent) {
        const renderer::Surface with = window(true);
        const renderer::Surface bare = window(false);
        if (sparks) {
            const auto whole = static_cast<int32_t>(std::max(with.width, with.height));
            return cursor_square_differences(with, bare, {{whole / 2, whole / 2}, whole});
        }
        return cursor_square_differences(with, bare, {pointer, 64 * percent / 100});
    };

    // The plain main menu, the pointer off its buttons.
    const layout::Point first{4, 240};
    const layout::Point second{4, 200};
    sparks = menu_sparks_;
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, first, 0);
    std::size_t lines = written([&] { std::ignore = window(true); });
    require(lines == 0, "the main menu set a system cursor with the setting off");
    require(!SDL_CursorVisible(), "the system's pointer shows over the main menu");
    require(drawn_at(first, 100) > 0, "the main menu draws no cursor with the setting off");

    lines = written([&] {
        choose(true, settings::CursorSize::size_100);
        std::ignore = window(true);
        // The arrow's animation settles on the frame it shows from then on.
        std::ignore = window(true);
    });
    require(lines >= 1, "the main menu set no system cursor with the setting on");
    require(hardware_cursor_in_use(), "the setting did not take the pointer on the main menu");
    require(system_shows_game_cursor(), "the system's pointer is not the game's cursor");
    require(drawn_at(first, 100) == 0, "the main menu still draws its cursor with the setting on");
    SDL_Cursor* const menu_cursor = SDL_GetCursor();
    // The pointer moves after the cursor is set: the same cursor follows it.
    lines = written([&] {
        send_check_pointer(SDL_EVENT_MOUSE_MOTION, second, 0);
        std::ignore = window(true);
    });
    require(lines == 0, "moving the pointer set the system's cursor again");
    require(
        system_shows_game_cursor() && SDL_GetCursor() == menu_cursor,
        "the system's cursor did not stay with the moved pointer"
    );
    require(drawn_at(second, 100) == 0, "the main menu draws its cursor at the moved pointer");
    // A larger Cursor size draws no cursor either, and the system's stays.
    lines = written([&] {
        choose(true, settings::CursorSize::size_200);
        std::ignore = window(true);
    });
    require(
        lines == 0 && SDL_GetCursor() == menu_cursor, "Cursor size changed the system's cursor"
    );
    require(
        drawn_at(second, 200) == 0, "the main menu draws an enlarged cursor with the setting on"
    );
    // Off again: the system's own cursor returns, hidden, and the game draws.
    lines = written([&] {
        choose(false, settings::CursorSize::size_100);
        std::ignore = window(true);
    });
    require(lines == 0, "turning the setting off set a system cursor");
    require(
        !SDL_CursorVisible() && SDL_GetCursor() == SDL_GetDefaultCursor(),
        "the system's pointer kept the game's cursor with the setting off"
    );
    require(drawn_at(second, 100) > 0, "the main menu draws no cursor with the setting off again");
    std::cout << "hardware cursor check: the main menu, off and on, and a moved pointer\n";

    // A skirmish. The pointer rests on the battlefield, away from the bars.
    sparks.reset();
    start_benchmark_skirmish();
    require(screen_ == Screen::match && match_ != nullptr, "the skirmish did not start");
    int window_w = 0;
    int window_h = 0;
    require(SDL_GetWindowSize(sdl_.window, &window_w, &window_h), "the window has no size");
    const layout::Point ground{window_w / 2 + 96, window_h / 2 - 64};
    const layout::Point other{window_w / 2 + 160, window_h / 2 - 96};
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, ground, 0);
    lines = written([&] { std::ignore = window(true); });
    require(lines == 0, "the match set a system cursor with the setting off");
    require(!SDL_CursorVisible(), "the system's pointer shows over the match");
    require(drawn_at(ground, 100) > 0, "the match draws no cursor with the setting off");

    lines = written([&] {
        choose(true, settings::CursorSize::size_100);
        std::ignore = window(true);
    });
    require(lines >= 1, "the match set no system cursor with the setting on");
    require(system_shows_game_cursor(), "the system's pointer is not the match's cursor");
    require(drawn_at(ground, 100) == 0, "the match still draws its cursor with the setting on");
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, other, 0);
    std::ignore = window(true);
    require(system_shows_game_cursor(), "the system's cursor did not follow the pointer");
    require(drawn_at(other, 100) == 0, "the match draws its cursor at the moved pointer");
    choose(true, settings::CursorSize::size_200);
    require(drawn_at(other, 200) == 0, "the match draws an enlarged cursor with the setting on");
    choose(true, settings::CursorSize::size_100);
    std::cout << "hardware cursor check: a skirmish, off and on, and a moved pointer\n";

    // A screen the system's pointer drives: the system's own arrow shows.
    system_pointer_screen_open_ = true;
    apply_system_pointer(false);
    std::ignore = window(true);
    require(!hardware_cursor_in_use(), "the game's cursor stayed over a system screen");
    require(system_shows_arrow(), "a system screen did not get the system's arrow");
    system_pointer_screen_open_ = false;
    apply_system_pointer(true);
    lines = written([&] { std::ignore = window(true); });
    require(
        lines >= 1 && system_shows_game_cursor(),
        "the game's cursor did not return from a system screen"
    );

    // A middle-click pan draws its own direction at the pointer.
    send_check_pointer(SDL_EVENT_MOUSE_BUTTON_DOWN, other, SDL_BUTTON_MIDDLE);
    send_check_pointer(SDL_EVENT_MOUSE_BUTTON_UP, other, SDL_BUTTON_MIDDLE);
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, ground, 0);
    std::ignore = window(true);
    require(middle_pan_shows_direction(), "the middle click started no pan");
    require(hardware_cursor_in_use(), "a pan gave the pointer back to the game");
    require(!SDL_CursorVisible(), "the system's cursor shows during a middle-click pan");
    middle_pan_ = {};
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, other, 0);
    std::ignore = window(true);
    require(system_shows_game_cursor(), "the system's cursor did not return after the pan");

    // Touch controls put the cursor at the finger: the game draws it there,
    // at any Cursor size, and the system's pointer is hidden with its own
    // cursor.
    {
        auto& dispatch = touch_state().dispatch;

        struct PutTouchBack {
            TouchDispatch& touch;
            const bool forced;
            const bool pointer_seen;
            const std::optional<std::array<float, 2>> finger_point;

            ~PutTouchBack() {
                touch.forced = forced;
                touch.pointer_seen = pointer_seen;
                touch.finger_point = finger_point;
            }
        } put_touch_back{dispatch, dispatch.forced, dispatch.pointer_seen, dispatch.finger_point};

        dispatch.forced = true;
        dispatch.pointer_seen = false;
        dispatch.finger_point = {static_cast<float>(ground.x), static_cast<float>(ground.y)};
        require(touch_cursor().replaces_pointer && touch_cursor().visible, "no touch cursor");
        for (const settings::CursorSize size :
             {settings::CursorSize::size_100, settings::CursorSize::size_200}) {
            const int32_t percent = settings::cursor_size_percent(size);
            choose(true, size);
            lines = written([&] { std::ignore = window(true); });
            require(!hardware_cursor_in_use(), "touch controls left the cursor to the system");
            require(lines == 0, "touch controls set a system cursor");
            require(
                !SDL_CursorVisible() && SDL_GetCursor() == SDL_GetDefaultCursor(),
                "the system's pointer shows with touch controls"
            );
            require(
                drawn_at(ground, percent) > 0,
                "the game draws no cursor at the finger at " + std::to_string(percent) + "%"
            );
        }
        choose(true, settings::CursorSize::size_100);
    }
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, other, 0);
    std::ignore = window(true);
    require(system_shows_game_cursor(), "the system's cursor did not return after touch");

    // A photo a gamepad frames shows no pointer; the mouse takes it back.
    require(enter_photo_mode(), "photo mode did not open");
    pad_state().ahead_of_mouse = true;
    require(photo_hides_pointer(), "a gamepad's photo shows a pointer");
    std::ignore = window(true);
    require(!SDL_CursorVisible(), "the system's cursor shows in a gamepad's photo");
    send_check_pointer(SDL_EVENT_MOUSE_MOTION, ground, 0);
    require(!photo_hides_pointer(), "the mouse did not take the pointer back");
    std::ignore = window(true);
    require(system_shows_game_cursor(), "the system's cursor did not return to the photo");
    leave_photo_mode(false, false);
    std::ignore = window(true);
    std::cout << "hardware cursor check: a system screen, a pan, touch and a photo\n";

    // The end screen shows no cursor until its panel does.
    match_outcome_ = sim::scenario::Outcome::victory;
    match_->state().game.outcome_flags |= sim::scenario::outcome_flag::won;
    match_finished_ = true;
    finish_match_outcome();
    require(screen_ == Screen::campaign_end, "the won skirmish did not end");
    require(end_screen_hides_cursor(), "the end screen shows its cursor before its panel");
    std::ignore = window(true);
    require(hardware_cursor_in_use(), "the end screen gave the pointer back to the game");
    require(!SDL_CursorVisible(), "the system's cursor shows on the end screen before its panel");
    choose(false, settings::CursorSize::size_100);
    std::ignore = window(true);
    require(
        !SDL_CursorVisible() && SDL_GetCursor() == SDL_GetDefaultCursor(),
        "the system's pointer kept the game's cursor at the end"
    );
    std::cout << "hardware cursor check: the end screen before its panel\n";
}

} // namespace oa::app
