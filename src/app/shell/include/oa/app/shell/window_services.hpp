// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The window members of EngineServices (engine_services.hpp), for whichever
// game is running: the window and its renderer, the gamma, the pointer, touch
// and the system's text input. They hold no game. A game says how its window
// stands now in one record, LayerWindow, whose window, renderer and texture
// limit layer_window reads from its GameWindow, and bind_window_services
// fills the members from it, the same way for every game.
//
// Three members stay the game's, which measures its own drawing for them:
// one_to_one_scale_mode, touch_phone_class and finger_reach.
#pragma once

#include "oa/app/shell/engine_services.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace oa::app {

class GameWindow;

/// How a game's window stands now, as the OA layer over it needs it.
struct LayerWindow {
    SDL_Window* window{};     ///< the window; null for a run without one
    SDL_Renderer* renderer{}; ///< the renderer that presents it; null without one
    uint32_t texture_limit{}; ///< the renderer's largest texture side; 0 when unknown
    /// How the front end's picture is fitted to the window.
    oa::ui::engine_settings::MenuScaling menu_scaling{};
    PresentGamma gamma{};                    ///< the correction of what is presented
    bool frame_without_cursor{};             ///< the frame is a picture without the cursor
    oa::ui::display_layout::Point pointer{}; ///< the pointer, where input arrives
    bool touch_controls{};                   ///< the touch controls are on
    bool finger{};                           ///< the last pointer was a finger
    /// The text an input method is composing, emptied as a field opens or
    /// closes. Null for a game that keeps none.
    std::string* composition{};
    /// Set while a field of the layer takes text, for a game that settles the
    /// window's text input itself each frame. Null tells nobody.
    bool* typing{};
};

/// Returns a window's own part of the record.
///
/// @param window the game's window; null, or one that is not open, for none
/// @return the window, its renderer and its host's texture limit
[[nodiscard]] LayerWindow layer_window(const GameWindow* window);

/// Corrects pixels by a gamma, in place (EngineServices::apply_gamma).
///
/// @param gamma the gamma
/// @param[in,out] rgb the first pixel's red
/// @param pixels how many pixels
/// @param stride the bytes from a pixel to the next
void correct_gamma(const PresentGamma& gamma, uint8_t* rgb, std::size_t pixels, std::size_t stride);

/// Starts a window's text input for a field, whose place the system is told
/// first (EngineServices::start_text_input).
///
/// @param shown the window; without one only the game is told
/// @param field the field, where input arrives; an empty one has no place
void start_layer_text_input(const LayerWindow& shown, const oa::ui::display_layout::Rect& field);

/// Stops the text input start_layer_text_input started.
///
/// @param shown the window; without one only the game is told
void stop_layer_text_input(const LayerWindow& shown);

/// Fills the window members of an EngineServices.
///
/// @tparam Of returns the window as it stands now, from the record's context
/// @param[in,out] engine the record
template <LayerWindow (*Of)(void* context)>
void bind_window_services(EngineServices& engine) {
    engine.window = [](void* context) { return Of(context).window; };
    engine.renderer = [](void* context) { return Of(context).renderer; };
    engine.texture_limit = [](void* context) { return Of(context).texture_limit; };
    engine.gamma = [](void* context) { return Of(context).gamma; };
    engine.apply_gamma = [](void* context, uint8_t* rgb, std::size_t pixels, std::size_t stride) {
        correct_gamma(Of(context).gamma, rgb, pixels, stride);
    };
    engine.menu_scaling = [](void* context) { return Of(context).menu_scaling; };
    engine.frame_without_cursor = [](void* context) { return Of(context).frame_without_cursor; };
    engine.window_placement = [](void* context, automation::WindowPlacement& placement) {
        placement = automation::placement_of(Of(context).window);
        return placement.window != nullptr;
    };
    engine.touch_controls_active = [](void* context) { return Of(context).touch_controls; };
    engine.finger_pointer = [](void* context) { return Of(context).finger; };
    engine.pointer = [](void* context) { return Of(context).pointer; };
    engine.start_text_input = [](void* context, oa::ui::display_layout::Rect field) {
        start_layer_text_input(Of(context), field);
    };
    engine.stop_text_input = [](void* context) { stop_layer_text_input(Of(context)); };
}

} // namespace oa::app
