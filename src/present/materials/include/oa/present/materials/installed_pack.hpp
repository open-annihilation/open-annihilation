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

/// Reads several installed pack folders into one lookup.
///
/// A folder whose supportedGames do not share a title with `playing_id` is
/// not installed. The others are installed in the order given. A higher
/// priority wins a shared name, and equal priority, the later folder wins.
/// A folder whose manifest or a file it names cannot be read refuses the
/// whole lookup. When every folder is for another game, the lookup is empty.
///
/// A playing id that is not a base game installs nothing. The lookup comes
/// back empty, `error` says the game is not known, and no folder is opened.
/// `totala`, `totala-demo`, `kingdoms` and `kingdoms-demo` are the base games.
///
/// When `programmable_materials` is false, the result is null, `error` is
/// cleared, and no folder is opened.
///
/// @param folders the installed pack folders
/// @param programmable_materials the picture claims programmable materials
/// @param playing_id the base game being played
/// @param[out] error why a folder for this game was not loaded; cleared on
///             success and when `programmable_materials` is false. Set when
///             `playing_id` is not a base game.
/// @return the lookup, or null when the claim is off or a folder for this
///         game cannot be read. Empty, and not null, when `playing_id` is
///         not a base game.
[[nodiscard]] std::unique_ptr<Lookup> lookup_from_installed_folders(
    std::span<const std::filesystem::path> folders,
    bool programmable_materials,
    std::string_view playing_id,
    std::string& error
);

} // namespace oa::present::materials
