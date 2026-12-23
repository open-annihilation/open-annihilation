// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Mods rows Kingdoms shows: No Mod, then each mod the Library installed
// or the player placed.
#pragma once

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::mods {

/// The preference that stores the chosen mod folder. The same key the
/// Kingdoms start already reads (open-annihilation.kingdoms.mod-directory).
inline constexpr std::string_view folder_preference = "open-annihilation.kingdoms.mod-directory";

/// The choice that plays the installation with no profile file.
inline constexpr std::string_view none_id = "none";

/// The rows publish_installed last built. The spans stay valid until the
/// next call. No Mod is first, with an empty folder.
struct InstalledMods {
    std::span<const std::string_view> ids{};     ///< choice ids, No Mod first
    std::span<const std::string_view> names{};   ///< the names the rows show
    std::span<const std::string_view> details{}; ///< the line under each name
    std::span<const std::string_view> folders{}; ///< absolute folder; empty for No Mod
};

/// Reads each folder's oamod.yaml and remembers the rows Settings can show.
///
/// A folder with no profile, a profile the loader refuses, an id that is not
/// a settings row word, and a repeated id are left out. The first of a
/// repeated id, in the order the folders are given, is the one kept.
/// Called from src/kingdoms/app/src/runtime.cpp (list_mods), which then publishes
/// the spans with set_kingdoms_mod_choices. Nothing here writes a file.
///
/// @param folders the mod folders, already listed; a missing Mods folder is empty
/// @return the rows, No Mod first
[[nodiscard]] InstalledMods publish_installed(std::span<const std::filesystem::path> folders);

} // namespace oa::kingdoms::data::mods
