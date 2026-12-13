// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, the cursor holder and the radar picture widget. A call names the routine
// and ends the program.

#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_draw_world_line",        // Draws the segment between two world points.
    "ui_hud_store_shade_pair",       // Stores the two shade values and refreshes the picture.
    "ui_hud_copy_hover_unit_name",   // Copies the hovered unit's name.
    "RadarImage::construct",         // Constructs the radar picture widget.
    "RadarImage::class_name_is",     // Tests whether a class name is RadarImage.
    "ui_hud_load_mission_radar",     // Loads the mission radar picture.
    "ui_hud_load_saved_radar_image", // Loads a saved radar picture.
    "BuildButton::construct",        // Constructs a build button and sets its caption.
    "BuildButton::class_name_is",    // Tests whether a class name is BuildButton.
    "ui_hud_build_button_press",     // Handles a build-button press outside placement.
    "ui_hud_build_button_add",       // Adds one to the build queue on a hit.
    "ui_hud_build_button_subtract",  // Subtracts one from the build queue on a hit.
    "ui_hud_build_action",           // Changes the build queue by one step.
    "ui_hud_close_overlay",          // Restores the saved cursor and deletes the end-of-match text.
    "ui_hud_show_victory_text",      // Shows the victory text.
    "ui_hud_show_defeat_text",       // Shows the defeat text.
    "ui_hud_destroy_desktop",        // Destroys the in-game desktop.
    "ui_hud_clear_low_byte",         // Returns a pointer with its low byte cleared.
};

} // namespace

std::span<const std::string_view> not_implemented_battle_widgets() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
