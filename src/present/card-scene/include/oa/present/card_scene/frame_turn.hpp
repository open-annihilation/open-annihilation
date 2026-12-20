// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A turn of the frame's (oa/present/scene/frame.hpp) as the model runtime
// takes it, for the planner, the bands and the card's stages alike.
#pragma once

#include "oa/present/scene/frame.hpp"
#include "oa/sim/model_runtime/instance.hpp"

namespace oa::app::full {

/// Returns the model runtime's rotation words of a turn of the frame's.
///
/// @param turn the turn
/// @return the same three words
[[nodiscard]] inline oa::sim::model_runtime::RotationWords
rotation_words(const oa::present::scene::Turn& turn) noexcept {
    return {turn.xy, turn.xz, turn.yz};
}

} // namespace oa::app::full
