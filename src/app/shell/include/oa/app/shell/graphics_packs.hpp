// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player's installed graphics packs as Settings lists them, and the
// packs the player has turned off, which the picture's binding leaves out.
// Both games read and set them here.
#pragma once

#include "oa/ui/engine_settings/dialog.hpp"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// Lists the graphics packs Settings shows a switch for: those of the
/// player's Graphics folder that support the game in play, in the order
/// they are read, each id once. A pack for another game, and one whose
/// manifest cannot be read, are left out, and so is a pack a mod carries,
/// which is not in that folder. Only manifests are opened.
///
/// @param user the player's folder for this run
/// @param playing_id the base game in play (GameIdentity::id); one that is
///     not a base game lists nothing
/// @return the packs; empty when none is installed for the game in play
[[nodiscard]] std::vector<oa::ui::engine_settings::GraphicsPackRow>
graphics_pack_rows(const std::filesystem::path& user, std::string_view playing_id);

/// Puts the player's choice of graphics packs in effect. The binding
/// compares it with the choice it last read the folders with, so the next
/// frame is drawn without the packs named and with every other one.
///
/// @param ids the ids of the packs that are off
///     (EngineSettings::graphics_packs_off)
void set_graphics_packs_off(std::span<const std::string> ids);

/// Returns the graphics packs that are off: the choice in effect.
///
/// @return their ids, in ascending order, each once; empty until a choice is set
[[nodiscard]] std::span<const std::string> graphics_packs_off() noexcept;

/// Puts the player's choice of shader packages in effect, as
/// set_graphics_packs_off does the packs'.
///
/// @param on the Shaders folder's packages are read (EngineSettings::shader_packages)
void set_shader_packages(bool on) noexcept;

/// Tells whether the Shaders folder's packages are read: the choice in effect.
///
/// @return true until a choice turns them off
[[nodiscard]] bool shader_packages_on() noexcept;

} // namespace oa::app
