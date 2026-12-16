// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/key_bindings/held_keys.hpp"

#include <array>
#include <cstdint>

namespace oa::kingdoms::app {

/// @param code Kingdoms control code
/// @param state host query for the physical key
/// @param context keyboard owner
/// @return whether the key is held, false for an unrecognised code
[[nodiscard]] bool held_key(int32_t code, oa::ui::key_bindings::AsyncKeyState state, void* context);

/// The arrow keys, space and both sides of Shift and Control. Events update
/// the same state for the window and the input script.
struct BattleKeyboard {
    /// @param keycode key delivered by the input device
    /// @param down true on a press, false on release
    void update(int32_t keycode, bool down) noexcept;
    /// @param code Kingdoms control code
    /// @return whether either side of that control is down
    [[nodiscard]] bool held(int32_t code);

  private:

    std::array<bool, 9> pressed{};
};

} // namespace oa::kingdoms::app
