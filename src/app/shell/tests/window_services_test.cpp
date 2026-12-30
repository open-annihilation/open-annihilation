// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window members of EngineServices, filled for a game that says how its
// window stands (window_services.hpp): each answers from the record of the
// moment it is asked, a field of the layer starts the system's text input at
// its place in the window, and a run without a window is only told.
#include "oa/app/shell/window_services.hpp"

#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/screen_size.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <string>

namespace {

namespace app = oa::app;

/// A game: its window, and what it says of it.
struct Game {
    app::GameWindow window{};
    std::array<uint8_t, 256> levels{};
    std::string composition{};
    bool typing{};
    bool finger{};
    bool plain_gamma{true};
    oa::ui::display_layout::Point pointer{};

    /// Returns the window as it stands now.
    static app::LayerWindow shown(void* context) {
        auto& game = *static_cast<Game*>(context);
        app::LayerWindow shown = app::layer_window(&game.window);
        shown.gamma = {game.levels, game.plain_gamma};
        shown.pointer = game.pointer;
        shown.finger = game.finger;
        shown.touch_controls = game.finger;
        shown.composition = &game.composition;
        shown.typing = &game.typing;
        return shown;
    }
};

/// Every member shared by the games is filled, and the three a game measures
/// are left to it.
void check_members(const app::EngineServices& engine) {
    OA_CHECK(engine.window != nullptr && engine.renderer != nullptr);
    OA_CHECK(engine.texture_limit != nullptr && engine.menu_scaling != nullptr);
    OA_CHECK(engine.gamma != nullptr && engine.apply_gamma != nullptr);
    OA_CHECK(engine.frame_without_cursor != nullptr && engine.window_placement != nullptr);
    OA_CHECK(engine.touch_controls_active != nullptr && engine.finger_pointer != nullptr);
    OA_CHECK(engine.pointer != nullptr);
    OA_CHECK(engine.start_text_input != nullptr && engine.stop_text_input != nullptr);
    OA_CHECK(engine.one_to_one_scale_mode == nullptr && engine.touch_phone_class == nullptr);
    OA_CHECK(engine.finger_reach == nullptr);
}

/// A run without a window answers with none, and its game is still told that
/// a field opened and closed.
void check_without_window(Game& game, const app::EngineServices& engine) {
    OA_CHECK(engine.window(&game) == nullptr && engine.renderer(&game) == nullptr);
    OA_CHECK(engine.texture_limit(&game) == 0);
    app::automation::WindowPlacement placement;
    OA_CHECK(!engine.window_placement(&game, placement));
    game.composition = "half";
    engine.start_text_input(&game, {10, 20, 30, 40});
    OA_CHECK(game.typing && game.composition.empty());
    engine.stop_text_input(&game);
    OA_CHECK(!game.typing);
}

/// The gamma changes three bytes of each pixel, and none when it is plain.
void check_gamma(Game& game, const app::EngineServices& engine) {
    for (std::size_t level = 0; level < game.levels.size(); ++level)
        game.levels[level] = static_cast<uint8_t>(255 - level);
    const std::array<uint8_t, 8> before{0, 1, 2, 77, 253, 254, 255, 78};
    auto pixels = before;
    engine.apply_gamma(&game, pixels.data(), 2, 4);
    OA_CHECK(pixels == before);
    game.plain_gamma = false;
    engine.apply_gamma(&game, pixels.data(), 2, 4);
    OA_CHECK((pixels == std::array<uint8_t, 8>{255, 254, 253, 77, 2, 1, 0, 78}));
}

/// The open window's members, as they stand when asked.
void check_window(Game& game, const app::EngineServices& engine) {
    app::WindowStart start;
    start.width = 640;
    start.height = 480;
    app::OpenRequest request;
    request.flags = app::game_window_flags(false, false);
    game.window.open("window services", start, request);
    OA_CHECK(engine.window(&game) == game.window.window() && engine.window(&game) != nullptr);
    OA_CHECK(engine.renderer(&game) == game.window.renderer());
    app::automation::WindowPlacement placement;
    OA_CHECK(engine.window_placement(&game, placement));
    OA_CHECK(placement.window == game.window.window());
    game.pointer = {12, 34};
    game.finger = true;
    OA_CHECK(engine.pointer(&game).x == 12 && engine.pointer(&game).y == 34);
    OA_CHECK(engine.finger_pointer(&game) && engine.touch_controls_active(&game));
}

/// A field starts the system's text input, whose area is the field's place in
/// the window under the frame's presentation, and its close stops it.
void check_text(Game& game, const app::EngineServices& engine) {
    SDL_Window* window = game.window.window();
    OA_CHECK(!SDL_TextInputActive(window));
    // A frame of half the window's size, so a frame pixel is two of the window's.
    OA_CHECK(SDL_SetRenderLogicalPresentation(
        game.window.renderer(), 320, 240, SDL_LOGICAL_PRESENTATION_LETTERBOX
    ));
    engine.start_text_input(&game, {10, 20, 30, 40});
    OA_CHECK(SDL_TextInputActive(window) && game.typing);
    SDL_Rect area{};
    int cursor = -1;
    OA_CHECK(SDL_GetTextInputArea(window, &area, &cursor));
    OA_CHECK(area.x == 20 && area.y == 40 && area.w == 60 && area.h == 80 && cursor == 0);
    engine.stop_text_input(&game);
    OA_CHECK(!SDL_TextInputActive(window) && !game.typing);
}

} // namespace

int main() {
    OA_CHECK(SDL_Init(SDL_INIT_VIDEO));
    {
        Game game;
        app::EngineServices engine;
        engine.context = &game;
        app::bind_window_services<&Game::shown>(engine);
        check_members(engine);
        check_without_window(game, engine);
        check_gamma(game, engine);
        check_window(game, engine);
        check_text(game, engine);
    }
    SDL_Quit();
    return oa::test::check_exit_status();
}
