// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The keys overlay as a screen of the OA layer, for every game: the panel
// that lists the keys of a running match. What it lists comes through
// EngineServices::fill_keys_overlay, and its room through
// GameSurface::overlay_area.
#pragma once

#include "oa/ui/oa_layer.hpp"

#include <string>

namespace oa::ui::oa_layer {

/// What a game does for the keys overlay. The screen keeps a copy, so
/// `context` outlives the screen. Every callback is needed.
struct KeysOverlayHost {
    void* context{}; ///< passed back to every callback of this record
    /// The layer the overlay is pushed on.
    OaLayer* layer{};

    /// True while the match the overlay lists the keys of is played. The
    /// overlay closes when it no longer is.
    bool (*playing)(void* context){};

    /// Returns a text that changes whenever what the overlay lists would: the
    /// contexts, the bindings, the layout, the language and what is latched.
    std::string (*stamp)(void* context){};

    /// Opens the key editor over the match (EDIT KEYS…). Returns true when
    /// the overlay closes for it.
    bool (*edit_keys)(void* context){};
};

/// Closes the keys overlay when it is open. Otherwise opens it over a match
/// being played, where no modal screen shows and the layer has its fonts.
///
/// @param host what the game does for the overlay; copied
void toggle_keys_overlay(const KeysOverlayHost& host);

} // namespace oa::ui::oa_layer
