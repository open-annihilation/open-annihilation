// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics card Windows starts the game on, as Windows' own graphics
// settings choose it for a program: a text value under
// HKEY_CURRENT_USER\Software\Microsoft\DirectX\UserGpuPreferences named by
// the executable's full path, whose GpuPreference field asks for the card
// that uses the least power (1) or the fastest (2). Windows 10 from its 1803
// release reads it as a program starts, so a change applies from the game's
// next start, and it wins over the values the executable exports for the
// drivers (graphics_preference.cpp). Other systems keep no such value.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::platform::user_gpu_preference {

/// The registry key that holds a value for each program, under
/// HKEY_CURRENT_USER.
inline constexpr std::string_view key_path = "Software\\Microsoft\\DirectX\\UserGpuPreferences";
/// The field of a program's value that names its graphics card.
inline constexpr std::string_view field_name = "GpuPreference";

/// The graphics card asked for.
enum class Choice : uint8_t {
    system,           ///< no field of the game's: the system and the drivers choose
    power_saving,     ///< GpuPreference=1: the card that uses the least power
    high_performance, ///< GpuPreference=2: the fastest card
};

/// Returns the text a program's value holds once a choice is applied to it.
///
/// The value is a list of `Name=Value;` fields, which Windows' graphics
/// settings may fill with others of its own, such as
/// SwapEffectUpgradeEnable: those stay as they are, in their order. The
/// GpuPreference field takes the choice's number where it stood, or after
/// the others; for Choice::system it goes, and with it every GpuPreference
/// field. Each field ends with a semicolon.
///
/// @param existing the value's text; empty where there is no value
/// @param choice the choice
/// @return the text to write; empty where the value goes
[[nodiscard]] std::string apply_choice(std::string_view existing, Choice choice);

/// What write_choice did.
enum class Outcome : uint8_t {
    unchanged,   ///< the value already held the choice, or none was there to remove
    written,     ///< the value was written
    removed,     ///< the value was removed
    unsupported, ///< this system keeps no such value
    failed,      ///< the registry refused, or the value held text the game cannot read
};

/// Applies a choice to the value of the running executable (apply_choice):
/// writes it, or removes the value where nothing else is left in it. On
/// systems other than Windows it does nothing.
///
/// @param choice the choice
/// @param[out] error why it failed, for Outcome::failed
/// @return what it did
Outcome write_choice(Choice choice, std::string& error);

} // namespace oa::platform::user_gpu_preference
