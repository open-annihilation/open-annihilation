// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Escape does in a battle, in both games: it takes back one thing at a
// time, and opens the game menu once nothing is left to take back.

#pragma once

#include <cstdint>

namespace oa::ui::engine_settings {

/// What a battle has for Escape to take back.
struct EscapeState {
    bool panel_open{};  ///< a panel over the battle has the keyboard
    bool order_armed{}; ///< an order or a building waits for its place
    bool selected{};    ///< the player has units selected
};

/// What one press of Escape does in a battle.
enum class EscapeStep : uint8_t {
    none,            ///< nothing to take back, and the setting is off
    close_panel,     ///< closes the panel
    cancel_order,    ///< cancels the order and keeps the selection
    clear_selection, ///< drops the selection
    open_menu,       ///< opens the game menu
};

/// Chooses what a press of Escape does in a battle.
///
/// @param state what there is to take back
/// @param opens_menu Escape opens the game menu (EngineSettings::escape_opens_menu)
/// @return the one thing this press does
[[nodiscard]] constexpr EscapeStep escape_step(const EscapeState& state, bool opens_menu) noexcept {
    if (state.panel_open)
        return EscapeStep::close_panel;
    if (state.order_armed)
        return EscapeStep::cancel_order;
    if (state.selected)
        return EscapeStep::clear_selection;
    return opens_menu ? EscapeStep::open_menu : EscapeStep::none;
}

} // namespace oa::ui::engine_settings
