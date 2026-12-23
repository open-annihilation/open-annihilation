// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text input with the field's place given to the system, so that an
// on-screen keyboard (Steam's in Game Mode, the system's on a desktop)
// opens clear of it, and an input method's candidates stand beside it.
#include "oa/app/runtime.hpp"
#include "oa/app/shell/text_input_area.hpp"
#include "oa/app/shell/window_services.hpp"

#include "oa/present/typed_text.hpp"
#include <SDL3/SDL.h>

namespace oa::app {

void set_focused_text_field(Runtime& runtime, const TextField* field) {
    if (runtime.sdl_.window != nullptr)
        set_window_text_field(runtime.sdl_.window, runtime.sdl_.renderer, field);
}

void Runtime::start_text_input(std::optional<oa::ui::display_layout::Rect> field) {
    LayerWindow shown;
    shown.window = sdl_.window;
    shown.renderer = sdl_.renderer;
    shown.composition = &text_composition_;
    start_layer_text_input(shown, field.value_or(oa::ui::display_layout::Rect{}));
}

void Runtime::stop_text_input() {
    LayerWindow shown;
    shown.window = sdl_.window;
    shown.composition = &text_composition_;
    stop_layer_text_input(shown);
}

bool Runtime::take_composition_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_TEXT_EDITING)
        text_composition_ = oa::present::typed_characters(
            event.edit.text != nullptr ? event.edit.text : "", oa::present::TypedCharacters::text
        );
    else if (event.type == SDL_EVENT_TEXT_INPUT)
        text_composition_.clear();
    return event.type == SDL_EVENT_KEY_DOWN && !text_composition_.empty() &&
           event.key.key != SDLK_ESCAPE;
}

} // namespace oa::app
