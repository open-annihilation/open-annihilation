// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings Kingdoms plays with, in the profile both games share. Each
// setting has one key, which both games read and write, the unit limit among
// them. The path search limit, Enhanced Mode, Developer's settings and the
// four water rows are each game's own, and Kingdoms keeps them under
// open-annihilation.kingdoms. The folder of its mod is kept there too, and
// is written by its Mods page.
#pragma once

#include "oa/platform/preferences.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <optional>
#include <string_view>

namespace oa::ui::settings {

/// Moves what earlier versions stored for Kingdoms alone into the keys in use now.
///
/// A value moves only where its new key is absent, so a choice already
/// shared by the games stays as it is. The old keys are erased, so a later
/// start finds nothing to move. The size Kingdoms' own options stored
/// becomes the Screen size both games use, unless it was no usable size.
///
/// @param[in,out] profile the player's preferences
/// @return true when a key was moved or erased
[[nodiscard]] bool move_old_profile_settings(oa::platform::preferences::Values& profile);

/// Where Kingdoms keeps the settings each game has for itself
/// (engine_settings::Inputs::own_keys).
inline constexpr std::string_view own_key_prefix = "open-annihilation.kingdoms.";

/// What a profile says about the settings.
struct ProfileSettings {
    engine_settings::EngineSettings current{};
    /// What Restore defaults sets.
    engine_settings::EngineSettings defaults{};
    /// The renderer the player chose, which is stored under either of two
    /// keys. Empty when the profile holds neither.
    std::optional<engine_settings::Renderer> renderer{};
};

/// The renderers Kingdoms offers, in the order Settings shows them.
inline constexpr std::array<engine_settings::Renderer, 3> profile_renderers{
    engine_settings::Renderer::software,
    engine_settings::Renderer::hardware_2d,
    engine_settings::Renderer::full_3d,
};

/// Reads the settings Kingdoms plays with.
///
/// Without a stored Screen size the size is Desktop on every machine: the
/// game then opens at its own size. Use modern fonts for game text is read as
/// On whatever is stored: it is for the other game's text, and Kingdoms offers
/// every Interface size without it.
///
/// @param profile the player's preferences
/// @param inputs what the defaults depend on: the machine, and the unit limits the game gives;
///     its own_keys are Kingdoms' whatever they hold
/// @return the settings
[[nodiscard]] ProfileSettings read_profile_settings(
    const oa::platform::preferences::Values& profile, engine_settings::Inputs inputs
);

/// Returns the renderer a start of Kingdoms draws with when the command line
/// names none: the player's stored choice, else, for someone at the game on
/// their own profile, the default both games share.
///
/// @param stored the settings the profile holds
/// @param own_profile_attended someone is there to play, on the player's own
///     profile rather than a preferences file the run was given
/// @return the renderer, one of profile_renderers; empty for the game's own
[[nodiscard]] std::optional<engine_settings::Renderer>
starting_renderer(const ProfileSettings& stored, bool own_profile_attended);

} // namespace oa::ui::settings
