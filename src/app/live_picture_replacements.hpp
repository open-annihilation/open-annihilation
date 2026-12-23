// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures installed for the frame the live picture is about to build.
#pragma once

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::app {

/// Binds the player's Graphics packs, standalone Shaders and the mod's packs
/// for Full 3D. Legacy 3D skips standalone shaders and keeps only the sun.
/// A change of player folder, game, renderer or list of carried packs reads
/// the folders again. The carried packs rank below the Graphics folder's at
/// equal priority (load_installed_replacements). The
/// sun of `played_map` is bound on every call, including when the folders
/// were already read.
///
/// @param legacy the module building the frame is Legacy 3D
/// @param user the player's folder for this run
/// @param played_map the map being played; empty leaves the sun off
/// @param carried the pack folders the mod being played carries; empty for none
void bind_live_picture_replacements(
    bool legacy,
    const std::filesystem::path& user,
    std::string_view played_map = {},
    std::span<const std::filesystem::path> carried = {}
);

/// Forgets the player's installed pictures and shaders and the mod's
/// packs, so the next bind reads the folders again.
void forget_live_picture_replacements();

} // namespace oa::app
