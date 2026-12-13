// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A click that accepts or refuses a building site. This unit declares no routine.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::construction {

/// No named routine of this unit is implemented yet.
inline constexpr std::array<std::string_view, 0> site_click_not_implemented = {};

/// KingdomsGame.order_mode while a click plays a building-site sound.
inline constexpr uint8_t build_order_mode = 0x0e;

/// KingdomsGame.command_flags bit set when the site under the pointer was accepted.
///
/// A clear bit plays refused_site_sound. A set bit plays accepted_site_sound.
inline constexpr uint32_t placement_accepted = 1u << 7;

/// Sound played when placement_accepted is clear.
inline constexpr std::string_view refused_site_sound = "notoktobuild";

/// Sound played when placement_accepted is set.
inline constexpr std::string_view accepted_site_sound = "oktobuild";

/// Loudness of either site sound, from 0 to 127.
inline constexpr int32_t site_sound_volume = 127;

/// Priority passed with either site sound.
inline constexpr int32_t site_sound_priority = 7;

/// Flag passed with either site sound.
///
/// Zero leaves the voice free for another sound to replace.
inline constexpr int32_t site_sound_flag = 0;

} // namespace oa::kingdoms::sim::construction
