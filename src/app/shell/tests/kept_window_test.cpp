// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window kept from one part of the program to the next, on SDL's dummy
// video driver: the same window opens again with the picture of the wait on
// it, a press meant for the part that ended is dropped, a close is not, the
// next part is told where the pointer is, and a window nobody asked to keep, or
// that cannot be used, closes.
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/kept_window.hpp"

#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <tuple>
#include <vector>

namespace {

namespace app = oa::app;

app::WindowStart start_of(int width, int height) {
    app::WindowStart start;
    start.width = width;
    start.height = height;
    return start;
}

app::OpenRequest request_of(SDL_WindowFlags more = 0) {
    app::OpenRequest request;
    request.flags = app::game_window_flags(false, false) | more;
    return request;
}

/// Opens a part's window, as the setup and each game do.
void open_part(app::GameWindow& part, const char* title, SDL_WindowFlags more = 0) {
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    part.open(title, start_of(640, 480), request_of(more));
}

/// Ends a part as each of them ends: the next one's wait, the window, SDL.
void end_part(app::GameWindow& part) {
    part.show_next_wait();
    part.close();
    app::quit_sdl();
}

int windows_open() {
    int count = 0;
    SDL_free(SDL_GetWindows(&count));
    return count;
}

/// Counts how often the wait is drawn, and on which window.
struct Wait {
    int drawn{};
    SDL_WindowID on{};

    app::WaitingPicture picture() {
        return [this](SDL_Window* window, SDL_Renderer* renderer, app::RendererHost*) {
            OA_CHECK(renderer != nullptr);
            ++drawn;
            on = SDL_GetWindowID(window);
        };
    }
};

void the_next_part_takes_the_window_over() {
    Wait wait;
    app::GameWindow setup;
    open_part(setup, "setup");
    OA_CHECK(!setup.took_over());
    const SDL_WindowID id = SDL_GetWindowID(setup.window());
    OA_CHECK(SDL_SetWindowSize(setup.window(), 800, 600));
    app::keep_window(wait.picture());
    // Drawn before the old renderer goes, then left on the screen.
    end_part(setup);
    OA_CHECK(wait.drawn == 1 && wait.on == id);
    OA_CHECK(app::window_parked());
    OA_CHECK(windows_open() == 1);

    app::GameWindow game;
    open_part(game, "game");
    OA_CHECK(game.took_over());
    OA_CHECK(SDL_GetWindowID(game.window()) == id);
    OA_CHECK(std::string(SDL_GetWindowTitle(game.window())) == "game");
    // The player's size stays, and the wait is there again with the renderer.
    SDL_Point size{};
    OA_CHECK(SDL_GetWindowSize(game.window(), &size.x, &size.y));
    OA_CHECK(size.x == 800 && size.y == 600);
    OA_CHECK(wait.drawn == 2 && wait.on == id);
    game.redraw_wait();
    OA_CHECK(wait.drawn == 3);
    OA_CHECK(!app::window_parked());
    // Kept once: the game's own end closes it.
    end_part(game);
    OA_CHECK(wait.drawn == 3);
    OA_CHECK(!app::window_parked());
    OA_CHECK(SDL_WasInit(0) == 0);
}

void presses_for_the_part_that_ended_are_dropped() {
    app::GameWindow setup;
    open_part(setup, "setup");
    app::keep_window({});
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_RETURN;
    SDL_Event press{};
    press.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    SDL_Event close{};
    close.type = SDL_EVENT_QUIT;
    OA_CHECK(SDL_PushEvent(&key) && SDL_PushEvent(&press) && SDL_PushEvent(&close));
    end_part(setup);
    OA_CHECK(!SDL_HasEvent(SDL_EVENT_KEY_DOWN));
    OA_CHECK(!SDL_HasEvent(SDL_EVENT_MOUSE_BUTTON_DOWN));
    // The player's wish to leave is not lost.
    OA_CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
    app::GameWindow game;
    open_part(game, "game");
    OA_CHECK(SDL_HasEvent(SDL_EVENT_QUIT));
    end_part(game);
}

/// Reads the events waiting for a part.
///
/// @param part the part's window
/// @return its pointer events, in the order they came
std::vector<SDL_Event> pointer_events(app::GameWindow& part) {
    std::vector<SDL_Event> read;
    SDL_Event event{};
    app::InputEvent input;
    while (part.poll(event, input, 0))
        if (event.type >= SDL_EVENT_MOUSE_MOTION && event.type <= SDL_EVENT_MOUSE_WHEEL)
            read.push_back(event);
    return read;
}

void the_next_part_is_told_where_the_pointer_is() {
    app::GameWindow setup;
    open_part(setup, "setup");
    // The dummy driver has the pointer over a window it shows.
    OA_CHECK(SDL_GetMouseFocus() == setup.window());
    SDL_WarpMouseInWindow(setup.window(), 123, 45);
    app::keep_window({});
    end_part(setup);

    app::GameWindow game;
    open_part(game, "game");
    OA_CHECK(game.took_over());
    // The hand rests, so nothing says where the pointer is until it is asked.
    OA_CHECK(pointer_events(game).empty());
    game.tell_pointer();
    const auto told = pointer_events(game);
    OA_CHECK(told.size() == 1);
    if (!told.empty()) {
        const SDL_Event& first = told.front();
        OA_CHECK(first.type == SDL_EVENT_MOUSE_MOTION);
        OA_CHECK(first.motion.windowID == SDL_GetWindowID(game.window()));
        OA_CHECK(first.motion.x == 123 && first.motion.y == 45);
    }

    // The pointer is over no window once this one is hidden.
    OA_CHECK(SDL_HideWindow(game.window()));
    OA_CHECK(SDL_GetMouseFocus() == nullptr);
    std::ignore = pointer_events(game);
    game.tell_pointer();
    OA_CHECK(pointer_events(game).empty());
    end_part(game);
}

void a_window_nobody_keeps_closes() {
    app::GameWindow setup;
    open_part(setup, "setup");
    end_part(setup);
    OA_CHECK(!app::window_parked());
    OA_CHECK(SDL_WasInit(0) == 0);
    // Asked for and then given up, as when the program ends instead.
    open_part(setup, "setup");
    app::keep_window({});
    end_part(setup);
    OA_CHECK(app::window_parked());
    app::drop_parked_window();
    OA_CHECK(!app::window_parked());
    OA_CHECK(SDL_WasInit(0) == 0);
}

void a_window_that_must_start_hidden_is_a_new_one() {
    app::GameWindow setup;
    open_part(setup, "setup");
    const SDL_WindowID id = SDL_GetWindowID(setup.window());
    app::keep_window({});
    end_part(setup);
    app::GameWindow hidden;
    open_part(hidden, "hidden", SDL_WINDOW_HIDDEN);
    OA_CHECK(!hidden.took_over());
    OA_CHECK(SDL_GetWindowID(hidden.window()) != id);
    // The old one is gone once the new one is there.
    OA_CHECK(windows_open() == 1);
    end_part(hidden);
}

} // namespace

int main() {
    the_next_part_takes_the_window_over();
    presses_for_the_part_that_ended_are_dropped();
    the_next_part_is_told_where_the_pointer_is();
    a_window_nobody_keeps_closes();
    a_window_that_must_start_hidden_is_a_new_one();
    return oa::test::check_exit_status();
}
