// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's side of the battle camera every game shares
// (docs/development/battle-camera.md): the facts its match supplies, and
// SDL's events as the camera takes them.
#pragma once

#include "oa/app/shell/battle_camera.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>

namespace oa::app {

class Runtime;

/// SDL's events and the renderer's reach as the battle camera takes them, read
/// as Runtime's friend. Runtime::make_battle_camera fills the adapter itself.
struct TaCamera {
    /// Returns what the renderer in use can draw for the camera.
    ///
    /// @param runtime the runtime
    [[nodiscard]] static CameraRenderer renderer(const Runtime& runtime) noexcept;

    /// Tells whether a question, a menu or text entry owns the pointer and
    /// the keys, so that no camera drag goes on.
    ///
    /// @param runtime the runtime
    [[nodiscard]] static bool input_owned(const Runtime& runtime);

    /// Returns a button in the numbering of the other side: SDL counts the
    /// middle button 2 and the right one 3, the chords the right one 2 and
    /// the middle one 3. The other buttons are the same on both.
    ///
    /// @param button a button in either numbering
    /// @return the same button in the other
    [[nodiscard]] static constexpr uint8_t renumber(uint8_t button) noexcept {
        return button == 2 ? uint8_t{3} : button == 3 ? uint8_t{2} : button;
    }

    /// Returns a key, button or wheel event as the camera takes it, with the
    /// modifiers held now.
    ///
    /// @param runtime the runtime
    /// @param event the SDL event
    /// @return the event; nothing for any other kind
    [[nodiscard]] static std::optional<ui::key_bindings::InputEvent>
    input(const Runtime& runtime, const SDL_Event& event);

    /// Returns where a pointer event is and what it did, in the coordinates
    /// the event holds.
    ///
    /// @param event the SDL event
    [[nodiscard]] static CameraPointer pointer(const SDL_Event& event) noexcept;
};

} // namespace oa::app
