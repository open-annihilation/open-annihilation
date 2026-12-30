// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battlefield the card draws, as the picture the engine shows: both
// games run a battle's card frame through here.
#pragma once

#include "oa/present/card/executor.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

namespace oa::app {

namespace card = oa::present::card;

/// Registers the executor as the classic picture and draws a frame through
/// it.
///
/// @param renderer the renderer the player asked for
/// @param[in,out] executor the executor, open
/// @param frame the frame
/// @param target the texture drawn into; null for the window
/// @return false when the executor did not run the frame
[[nodiscard]] bool present_card(
    oa::ui::engine_settings::Renderer renderer,
    card::Executor& executor,
    const card::CardFrame& frame,
    SDL_Texture* target
);

} // namespace oa::app
