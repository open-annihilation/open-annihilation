// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures installed for the frame the live picture is about to build.
#pragma once

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::app {

/// Binds the pictures installed under the player's Graphics folder, and the
/// packs the mod being played carries, for the module that is about to build
/// the frame. Legacy 3D states that it takes no replacement. Full 3D reads
/// the folders once for a Graphics folder and list of carried packs, and
/// only while its picture claims programmable materials; another mod's list
/// reads them again. The carried packs rank below the Graphics folder's at
/// equal priority (load_installed_replacements). No pack binds nothing. The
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

/// Forgets the pictures read for the player's Graphics folder and the mod's
/// packs, so the next bind reads the folders again.
void forget_live_picture_replacements();

} // namespace oa::app
