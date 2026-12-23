// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Turns one installed graphics-pack folder into a lookup. Called only when
// the picture claims programmable materials. With that claim off, nothing
// is read and nothing is allocated.

#pragma once

#include "oa/present/materials.hpp"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::materials {

/// Reads an installed pack folder into a lookup.
///
/// `folder` is the pack's own folder, the one that holds `oagfx.yaml`, not
/// the Graphics folder above it. Each asset is installed under its original
/// with the pack's id and priority. The shader file, when named, is read
/// and discarded: the text is stored by the pack and is not run.
///
/// A `file` or `shader` path that contains a colon, a backslash, or a `.`
/// or `..` segment is refused before it is joined onto `folder`.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and the folder is not opened.
///
/// @param folder the installed pack folder
/// @param programmable_materials the picture claims programmable materials
/// @param[out] error why the folder was not loaded; cleared on success and
///             when `programmable_materials` is false
/// @param installed_byte_cap how many picture bytes the lookup stores. A
///        surface whose pictures do not fit is refused.
/// @return the lookup, or null when the claim is off or the folder cannot be read
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folder(
    const std::filesystem::path& folder,
    bool programmable_materials,
    std::string& error,
    std::size_t installed_byte_cap = max_installed_bytes
);

/// Lists the installed graphics packs and optional standalone shaders.
///
/// @param graphics the player's Graphics folder; one that is not there has none
/// @param shaders the player's Shaders folder, or empty to omit standalone shaders
/// @return the folders holding the corresponding manifest, in path order
[[nodiscard]] std::vector<std::filesystem::path> installed_pack_folders(
    const std::filesystem::path& graphics, const std::filesystem::path& shaders = {}
);

/// Reads graphics packs and standalone shader packages into one lookup.
///
/// A folder with just a shader manifest contributes a shader for this game.
/// Those shaders precede the graphics packs' shaders in ascending id order.
/// A broken package adds one note naming its folder and the problem.
///
/// A folder whose supportedGames do not share a title with `playing_id` is
/// not installed. The others are installed in the order given. A higher
/// priority wins a shared name, and equal priority, the later folder wins.
/// A folder whose manifest cannot be read is passed over, and the others are
/// installed. Within a pack, an asset, surface, sun or shader that cannot be
/// read or stored is passed over alone, so the game draws its own picture or
/// model for that name and every other name keeps the pack's. Each pack or
/// part passed over adds one line to `notes`, of the form
/// "graphics pack PACK: PART: WHY", naming the pack by its id (by its folder
/// when the manifest cannot be read). When every folder is for another game,
/// the lookup is empty.
///
/// A playing id that is not a base game installs nothing. The lookup comes
/// back empty, `error` says the game is not known, and no folder is opened.
/// `totala`, `totala-demo`, `kingdoms` and `kingdoms-demo` are the base games.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and no folder is opened.
///
/// @param folders the installed graphics pack and shader package folders
/// @param programmable_materials the picture claims programmable materials
/// @param playing_id the base game being played
/// @param[out] error cleared when the folders were read and when
///             `programmable_materials` is false. Set when `playing_id` is
///             not a base game.
/// @param[out] notes where each pack or part passed over is noted; null
///             keeps no notes
/// @return the lookup, or null when the claim is off. Empty, and not null,
///         when `playing_id` is not a base game.
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folders(
    std::span<const std::filesystem::path> folders,
    bool programmable_materials,
    std::string_view playing_id,
    std::string& error,
    std::vector<std::string>* notes = nullptr
);

} // namespace oa::present::materials
