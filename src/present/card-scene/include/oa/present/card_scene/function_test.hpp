// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The function test a renderer passes before the card draws a battle on it:
// both games run it once on each renderer they open the executor on.
#pragma once

#include "oa/present/card/executor.hpp"

#include <SDL3/SDL.h>

#include <string>

namespace oa::app::card_scene {

namespace card = oa::present::card;

/// Runs the Full function test on an executor, four batches into one
/// target read back once: (i) an opaque page of two levels drawn 1:1
/// NEAREST reads back equal to the page; (ii) the page's level 1 drawn
/// twice its size LINEAR reads back within test_blend_most_difference of
/// the enlargement computed exactly, or, on SDL's software renderer, which
/// may sample geometry NEAREST, exactly as NEAREST; (iii) a white quad at
/// alpha one half blended over a known colour reads back within
/// test_blend_most_difference of the blend; and (iv) a triangle with red,
/// green and blue corners shows their mean at its centroid pixel within
/// test_centroid_most_difference. Its page and target are destroyed and the
/// render target set back to the window when it ends.
///
/// @param[in,out] executor the executor, open
/// @param renderer the renderer the executor is open on
/// @param software_renderer the renderer is SDL's software renderer
/// @return what failed; empty when it passed
[[nodiscard]] std::string
run_full_function_test(card::Executor& executor, SDL_Renderer* renderer, bool software_renderer);

} // namespace oa::app::card_scene
