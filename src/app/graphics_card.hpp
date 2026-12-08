// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Graphics card setting acted on: which card the game asks the system
// for, read once before the window opens, so that a change applies from the
// next start; and the machine's cards for the setting's row.
//
// - The graphics devices the game makes on SDL's GPU interface (the turned
//   view's, and the one the window presents through while it is shown) ask
//   SDL for the card (render_probe::create_gpu_device).
// - The window's renderer on macOS asks Metal for the built-in card or the
//   system's default one, and SDL's gpu renderer asks as the devices do.
// - On Windows, whose renderers take the adapter the system offers
//   first, the choice is the per-program value Windows' own graphics
//   settings write (user_gpu_preference.hpp), which overrides the values the
//   executable exports for the drivers.
// - On Linux, whose OpenGL renderer takes the card its drivers choose, the
//   choice is the drivers' own environment variables (gpu_environment.hpp),
//   set before the window opens when the machine lists two cards or more.
//
// Automatic leaves every one of them as it was before the setting.
#pragma once

#include "oa/platform/render_probe/graphics_cards.hpp"
#include "oa/ui/engine_settings.hpp"

#include <string>
#include <string_view>

namespace oa::app {

/// Asks for the card the setting chooses, for this run: before the window
/// and its renderer are made, and before any graphics device. On Linux, a
/// choice other than Automatic lists the machine's cards first
/// (machine_graphics_cards) and, with two or more, sets the drivers'
/// variables for the card (render_probe::linux_gpu_environment), logging
/// them; a variable the environment already has is left as it is. With the
/// player's own preferences file, a choice other than Automatic is also
/// written to Windows' value for the executable, which keeps it in step
/// where the game was moved or the value was cleared. Automatic asks for
/// nothing and leaves the value alone, as the player may have set it in
/// Windows' own settings.
///
/// @param card the setting read before the window opens
/// @param players_own_profile no --preferences-file was named
void ask_for_graphics_card(oa::ui::engine_settings::GraphicsCard card, bool players_own_profile);

/// Acts on a change of the setting made in the game: with the player's own
/// preferences file, writes Windows' value for the executable, Automatic
/// removing the game's choice from it. Everything else waits for the next
/// start, which reads the setting again.
///
/// @param card the setting chosen
/// @param players_own_profile no --preferences-file was named
void note_graphics_card_change(
    oa::ui::engine_settings::GraphicsCard card, bool players_own_profile
);

/// Returns the name of the card the window is drawn on when that is not
/// the card the setting asked the drivers for: the adapter's name shares
/// more words with another listed card's than with the card asked for.
/// Empty where no card was asked for (ask_for_graphics_card), where the
/// adapter is the card asked for, and where its name matches no one card.
///
/// @param adapter the adapter's name, as the "+stats" overlay names it
/// @return the other card's name, as the Graphics card row lists it
[[nodiscard]] std::string window_card_elsewhere(std::string_view adapter);

/// Logs, once the window's renderer is made, that the window is drawn on a
/// card other than the one asked for (window_card_elsewhere); says nothing
/// where it is the card asked for.
///
/// @param adapter the window's adapter, as the "+stats" overlay names it
void log_window_card(std::string_view adapter);

/// Returns the machine's graphics cards for the Graphics card row, asked of
/// the system the first time and kept for the run (render_probe::list_graphics_cards).
/// Call it on the main thread.
///
/// @return the cards; GraphicsCardList::single() locks the row on its one card
[[nodiscard]] const oa::platform::render_probe::GraphicsCardList& machine_graphics_cards();

} // namespace oa::app
