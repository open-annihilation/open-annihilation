// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings Kingdoms plays with, in the profile both games share. Each
// setting has one key, which both games read and write. The engine limits
// and Developer's settings are each game's own, and Kingdoms keeps them
// under open-annihilation.kingdoms. The folder of its mod is kept there too,
// and is written by its Mods page.
#pragma once

#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace oa::ui::settings {

/// Moves what earlier versions stored for Kingdoms alone into the keys in use now.
///
/// A value moves only where its new key is absent, so a choice already
/// shared by the games stays as it is. The old keys are erased, so a later
/// start finds nothing to move.
///
/// @param[in,out] profile the player's preferences
/// @return true when a key was moved or erased
[[nodiscard]] bool move_old_kingdoms_settings(oa::platform::preferences::Values& profile);

/// Game-owned options stored alongside the engine preferences.
struct GameOptions {
    using Values = std::map<std::string, std::string>;
    /// Reads levels and flags at startup.
    void (*read)(const Values&, engine_settings::EngineSettings&){};
    /// Merges the accepted values without replacing unrelated settings.
    void (*write)(Values&, const engine_settings::EngineSettings&){};
};

/// What a profile says about the settings.
struct ProfileSettings {
    engine_settings::EngineSettings current{};
    /// What Restore defaults sets.
    engine_settings::EngineSettings defaults{};
    /// The renderer the player chose, which is stored under either of two
    /// keys. Empty when the profile holds neither.
    std::optional<engine_settings::Renderer> renderer{};
};

/// Reads the settings Kingdoms plays with.
///
/// @param profile the player's preferences
/// @param inputs what the defaults depend on, the same for both games
/// @return the settings
[[nodiscard]] ProfileSettings read_kingdoms_settings(
    const oa::platform::preferences::Values& profile, const engine_settings::Inputs& inputs
);

/// Writes the settings the player changed in Kingdoms.
///
/// @param[in,out] profile the player's preferences; other entries stay
/// @param opened the settings before the change
/// @param chosen the settings accepted
/// @param restored whether Restore defaults was pressed
void write_kingdoms_settings(
    oa::platform::preferences::Values& profile,
    const ProfileSettings& opened,
    const engine_settings::EngineSettings& chosen,
    bool restored
);

/// Saves the settings accepted in Kingdoms and makes them the current ones.
/// The profile is read again first, so entries written since stay. The
/// game's own options are written when one of them changed or Restore
/// defaults was pressed.
///
/// @param file the player's preferences; empty keeps the change in memory
/// @param[in,out] stored the settings before the change, then those accepted
/// @param chosen the settings accepted
/// @param restored whether Restore defaults was pressed
/// @param game the running game's own options
/// @return true when the player chose another renderer
[[nodiscard]] bool accept_kingdoms_settings(
    const std::filesystem::path& file,
    ProfileSettings& stored,
    const engine_settings::EngineSettings& chosen,
    bool restored,
    const GameOptions& game
);

} // namespace oa::ui::settings
