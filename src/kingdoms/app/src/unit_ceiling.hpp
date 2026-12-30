// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit limits Kingdoms' rooms offer, from the setting both games share.
#pragma once

#include "oa/kingdoms/platform/options.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::kingdoms::app {

struct MenuEvent;
struct Runtime;

/// Returns the most units per player a room offers: the unit limit in Settings, held to
/// the limits a match can have.
///
/// @param services the run's, which hold the settings
[[nodiscard]] int32_t settings_unit_ceiling(const oa::ui::game_switch::GameServices& services);

/// Returns the units per player the player last chose, held to what a room offers.
///
/// @param services the run's, which hold the settings
/// @param options the player's preferences
/// @param section the preferences section of the match's rules
/// @return the units a new match starts with, the game's own number without a choice
[[nodiscard]] int32_t favorite_units(
    const oa::ui::game_switch::GameServices& services,
    const platform::Options& options,
    std::string_view section
);

/// The control that sets the units per player in the battle rooms.
inline constexpr std::string_view units_slider_name = "MaxUnits";

/// Gives a pointer event to a slider of the network room: the unit slider of the player
/// who hosts it, or the bar of the online room's chat. The unit limit goes to the other
/// players when its slider is let go.
///
/// @param[in,out] runtime the run
/// @param event the event
/// @return whether the frame changed, or nothing when neither slider takes the event
[[nodiscard]] std::optional<bool> take_room_slider(Runtime& runtime, const MenuEvent& event);

/// Repeats the arrow of the room's slider the player holds down.
///
/// @param[in,out] runtime the run
/// @return whether the frame changed
bool repeat_room_slider(Runtime& runtime);

} // namespace oa::kingdoms::app
