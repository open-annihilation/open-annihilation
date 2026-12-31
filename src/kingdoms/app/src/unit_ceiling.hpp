// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit limits Kingdoms' rooms offer, from the setting both games share and the mod's
// profile.
#pragma once

#include "oa/kingdoms/platform/options.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::data::limits {
struct KingdomsLimits;
}

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::kingdoms::app {

struct MenuEvent;
struct Runtime;

/// The units per player a room offers.
struct UnitRange {
    int32_t least{}; ///< the slider's near end
    int32_t most{};  ///< the slider's far end, at or above least
    int32_t start{}; ///< what a match has before anyone chooses, not held to the two ends
};

/// Returns the unit limits a mod's profile sets (limits.units-per-player).
///
/// A profile that keeps the original game's three numbers plays as one that names none: the
/// two have the same hash, so machines that play them must offer the same.
///
/// @param profile the profile the run plays, or null
/// @return the profile's limits, or null when it leaves the unit limit to the player
[[nodiscard]] const oa::data::limits::KingdomsLimits*
profile_unit_limits(const oa::data::mod_profile::ModProfile* profile);

/// Returns the units per player a room offers: up to the unit limit in Settings, between the
/// least and the most the mod's profile allows.
///
/// @param services the run's, which hold the settings
/// @param profile the profile the run plays, or null
[[nodiscard]] UnitRange unit_range(
    const oa::ui::game_switch::GameServices& services,
    const oa::data::mod_profile::ModProfile* profile
);

/// Returns the units per player the player last chose, held to what a room offers.
///
/// @param services the run's, which hold the settings
/// @param profile the profile the run plays, or null
/// @param options the player's preferences
/// @param section the preferences section of the match's rules
/// @return the units a new match starts with, the profile's or the game's own number without
///         a choice
[[nodiscard]] int32_t favorite_units(
    const oa::ui::game_switch::GameServices& services,
    const oa::data::mod_profile::ModProfile* profile,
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
