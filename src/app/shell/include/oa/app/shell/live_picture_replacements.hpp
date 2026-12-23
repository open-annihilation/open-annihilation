// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics packs installed for the frame a renderer is about to build.
#pragma once

#include "oa/ui/engine_settings.hpp"

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::app {

/// Binds what a renderer draws of the player's Graphics packs and the mod's
/// packs. Every renderer that claims replacement models draws a pack's
/// models, with their pictures and the owner's colour; the other parts are
/// Full 3D's.
///
/// Full 3D binds the packs whole, with the standalone Shaders; its turned
/// view's other module, which only checks still ask for, skips the shaders
/// and keeps only the sun. Software and Hardware 2D
/// read only the packs' models and the pictures their surfaces name
/// (oa::present::materials::PackParts::models), and bind those for the
/// units the processor draws; with no pack that gives a model they bind
/// nothing, and a call that finds the folders already read opens no file
/// and allocates nothing.
///
/// A change of player folder, game, renderer, list of carried packs or of
/// the packs the player turned off (graphics_packs_off) reads the folders
/// again, and a line of the log then says what is held of each part. A pack
/// that is off is left out before the lookup is made, for every renderer, so
/// a pack of lower priority that replaces the same name shows. The carried
/// packs rank below the Graphics folder's at equal priority
/// (load_installed_replacements). For Full 3D the sun of `played_map` is
/// bound on every call, including when the folders were already read.
///
/// @param renderer the renderer building the frame
/// @param user the player's folder for this run
/// @param played_map the map being played; empty leaves the sun off
/// @param carried the pack folders the mod being played carries; empty for none
/// @param game the id of the game the packs must list; empty for the game
///             the program plays when no other is named
/// @param other_module the turned view's other module builds Full 3D's frame
void bind_live_picture_replacements(
    oa::ui::engine_settings::Renderer renderer,
    const std::filesystem::path& user,
    std::string_view played_map = {},
    std::span<const std::filesystem::path> carried = {},
    std::string_view game = {},
    bool other_module = false
);

/// Forgets the player's installed pictures and shaders and the mod's
/// packs, so the next bind reads the folders again.
void forget_live_picture_replacements();

/// Binds a card's picture again at once when the packs the player turned off
/// (graphics_packs_off) are not those the bound lookup was read with: the
/// folders are read again and the lookup bound for the same map, so the next
/// frame is drawn with the packs that are on, whichever point of a frame the
/// renderer binds at. While no renderer is registered on the live picture,
/// the processor draws the frames of a card's renderer, as it does far out,
/// and only the models are bound; the card's next bind adds the rest.
/// Nothing is done before the first bind, after
/// forget_live_picture_replacements, where the last bind left the installed
/// pictures off, or while Software or Hardware 2D draws the battlefield,
/// whose frame binds before its units are planned: the next bind then makes
/// the read.
void rebind_live_picture_replacements();

} // namespace oa::app
