// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the window members of EngineServices do (window_services.hpp).
#include "oa/app/shell/window_services.hpp"

#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/text_input_area.hpp"

#include <tuple>

namespace oa::app {

namespace {

/// Tells the game that a field opened or closed.
void note_field(const LayerWindow& shown, bool open) {
    if (shown.composition != nullptr)
        shown.composition->clear();
    if (shown.typing != nullptr)
        *shown.typing = open;
}

} // namespace

LayerWindow layer_window(const GameWindow* window) {
    LayerWindow shown;
    if (window == nullptr)
        return shown;
    shown.window = window->window();
    shown.renderer = window->renderer();
    if (window->host() != nullptr)
        shown.texture_limit = window->host()->texture_limit();
    return shown;
}

void correct_gamma(
    const PresentGamma& gamma, uint8_t* rgb, std::size_t pixels, std::size_t stride
) {
    if (gamma.identity)
        return;
    for (std::size_t at = 0; at < pixels; ++at, rgb += stride)
        for (std::size_t channel = 0; channel < 3; ++channel)
            if (rgb[channel] < gamma.levels.size())
                rgb[channel] = gamma.levels[rgb[channel]];
}

void start_layer_text_input(const LayerWindow& shown, const oa::ui::display_layout::Rect& field) {
    note_field(shown, true);
    if (shown.window == nullptr)
        return;
    // The field's place first, so that a keyboard opening with the input
    // already knows where not to stand. The caret is told as the field's
    // start: neither the game nor the layer says where in the line it is.
    const TextField placed{field.x, field.y, field.width, field.height, 0};
    set_window_text_field(shown.window, shown.renderer, &placed);
    std::ignore = SDL_StartTextInput(shown.window);
}

void stop_layer_text_input(const LayerWindow& shown) {
    note_field(shown, false);
    if (shown.window != nullptr)
        std::ignore = SDL_StopTextInput(shown.window);
}

} // namespace oa::app
