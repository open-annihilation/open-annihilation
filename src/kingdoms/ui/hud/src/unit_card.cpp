// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bottom bar, unit card and the desktop that holds them. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/unit_card.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_set_weapon_buttons",      // Shows the weapon buttons the selected unit can use.
    "BottomBar::construct",           // Builds the bottom bar and places the unit bars.
    "ui_hud_place_unit_bars",         // Places the health bar, the mana bar and the unit info.
    "ui_hud_update_unit_info_text",   // Writes the action text and the crystal-ball help.
    "ui_hud_fill_selected_unit_card", // Fills the selected unit's card, bars and picture.
    "ui_hud_fill_unit_bars",          // Hides the bars and writes the unit text.
    "ui_hud_query_desktop_child",     // Attaches a hidden child to the in-game desktop.
    "ui_hud_find_group_box",          // Clears each numbered group box.
    "ui_hud_query_desktop_layer",     // Finds the in-game desktop and resets its summary.
    "ui_hud_load_ingame_desktop",     // Resets the desktop and rebuilds it from the selection.
    "ui_hud_query_desktop_slot",      // Finds the in-game desktop and clears one slot flag.
    "ui_hud_load_unit_info_art",      // Loads the unit-info screen and the build-button pictures.
    "ui_hud_open_unit_info",          // Opens the unit-info dialog on the desktop.
    "ui_hud_format_motion_stats",     // Formats speed and turn rate for the unit card.
};

} // namespace

std::span<const std::string_view> not_implemented_unit_card() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
