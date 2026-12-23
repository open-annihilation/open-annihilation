// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A touch-HUD colour read from the active tone set when the HUD draws it.
// The HUD keeps the token, not a copy of the channels taken at start-up.
#pragma once

#include "oa/ui/kit/theme.hpp"
#include "oa/ui/paint/painter.hpp"

namespace oa::app {

/// One touch-HUD colour. Drawing reads it from the tone set that is active then.
struct TouchHudColour {
    const oa::ui::kit::ToneToken* token{}; ///< the kit token this colour reads

    /// The colour in the tone set that is active now.
    ///
    /// @return red, green, blue and opacity
    [[nodiscard]] operator oa::ui::paint::Rgba() const noexcept {
        return {token->r, token->g, token->b, token->a};
    }
};

/// A HUD colour that follows a change of the active tone set.
///
/// @param token the kit token
/// @return the colour, read when it is drawn
[[nodiscard]] inline TouchHudColour touch_hud_colour(const oa::ui::kit::ToneToken& token) noexcept {
    return {&token};
}

} // namespace oa::app
