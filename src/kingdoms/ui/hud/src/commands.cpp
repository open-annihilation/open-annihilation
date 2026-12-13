// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menu, command buttons and the progress readout. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/commands.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_query_desktop_panel",   // The in-game desktop panel.
    "ui_hud_query_desktop",         // The in-game desktop window.
    "ui_hud_find_progress_bar",     // The progress bar widget.
    "ui_hud_find_progress",         // Stores a value on the progress widget.
    "ui_hud_find_progress_widget",  // Stores a second value on the progress widget.
    "ui_hud_load_build_buttons",    // Loads the build-button pictures.
    "ui_hud_close_build_menu",      // Hides the build menu and keeps its origin.
    "ui_hud_refresh_build_menu",    // Destroys the build menu's children and hides it.
    "ui_hud_merge_selected_orders", // Folds the selected units into one command summary.
    "ui_hud_build_command_menu",    // Fills the command buttons for that summary.
    "ui_hud_set_unit_menu_help",    // Hides unit-menu children that are not the help texts.
    "ui_hud_sync_patrol_buttons",   // Matches the patrol buttons to the summary.
    "ui_hud_sync_command_buttons",  // Matches the command buttons to the summary.
};

} // namespace

std::span<const std::string_view> not_implemented_commands() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
