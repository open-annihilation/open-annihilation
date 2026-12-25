// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window passed on between the setup, the choice of a game and the games.
#include "window_handover.hpp"

#include "oa/app/long_work.hpp"
#include "oa/app/shell/kept_window.hpp"
#include "oa/app/shell/tone_for_game.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/kit/theme.hpp"

#include <SDL3/SDL.h>

#include <string>
#include <string_view>

namespace oa::app {
namespace {

/// A phone or a tablet shows one window that fills the screen, and its system
/// draws the wait.
constexpr bool kOneWindowOnly = OA_TOUCH_FIRST != 0;

/// Shows that a game is starting.
///
/// The colours are the game's own; the ones in use, those of the part that
/// ends, are put back.
///
/// @param game the game that starts
/// @param window the window
/// @param renderer its renderer
/// @param host told of the presented frame; null is left untold
void show_game_starting(
    GameId game, SDL_Window* window, SDL_Renderer* renderer, RendererHost* host
) {
    std::string line{oa::data::languages::interface_text("Starting {game}…")};
    constexpr std::string_view place = "{game}";
    if (const auto at = line.find(place); at != std::string::npos)
        line.replace(at, place.size(), game_row(game).name);
    const oa::ui::kit::ToneSet before = oa::ui::kit::active_tone_set();
    select_tone_set(
        game == GameId::kingdoms ? &oa::platform::kingdoms() : &oa::platform::total_annihilation()
    );
    show_work_frame(
        window, renderer, host, oa::data::languages::interface_text("Open Annihilation"), line
    );
    oa::ui::kit::set_active_tone_set(before);
}

} // namespace

void keep_window_for_next_screen() {
    if constexpr (kOneWindowOnly)
        return;
    keep_window({});
}

void keep_window_for_game(GameId game) {
    if constexpr (kOneWindowOnly)
        return;
    keep_window([game](SDL_Window* window, SDL_Renderer* renderer, RendererHost* host) {
        show_game_starting(game, window, renderer, host);
    });
}

} // namespace oa::app
