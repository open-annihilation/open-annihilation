// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Atlas of Darien, made from the player's install into the application's
// data folder. The game folder is only read. Flash movies become still
// pictures, the Java map becomes a scrolling picture, and the pages that only
// asked whether Flash was installed are left out.
#pragma once

#include <filesystem>
#include <string>

namespace oa::formats::atlas {

/// How the converted Atlas is shown.
enum class OpenKind {
    /// The system's browser, on a desktop.
    browser,
    /// A page inside the game, on iPhone and iPad.
    web_view,
    /// A notice that names the converted folder. Steam's Game Mode has no
    /// browser to hand the pages to.
    game_mode_notice,
};

/// The converted Atlas, or why it could not be made.
struct Prepared {
    /// True when `index` is the converted index page.
    bool ok = false;
    /// True when this call wrote the pages. False when they were already
    /// current for this install.
    bool rewritten = false;
    /// The converted index, when `ok` is true.
    std::filesystem::path index{};
    /// Why `ok` is false. Empty when the pages are ready.
    std::string problem{};
};

/// The folder that receives the converted pages.
///
/// `data_directory` is the application's data folder, never a game folder
/// and never the managed copy of an install. The pages are `kingdoms-atlas`
/// inside it.
///
/// @param data_directory the application's data folder
/// @return the converted-pages folder
[[nodiscard]] std::filesystem::path pages_folder(const std::filesystem::path& data_directory);

/// Copies the Atlas into `destination`, replacing movies and the Java map.
///
/// `install_atlas` is the install's `atlas` folder. `destination` must not be
/// that folder, inside it, or a folder that contains it. The comparison
/// ignores the case of each path part, and two paths that name the same
/// directory are the same folder. A folder that is not already a converted
/// Atlas is left untouched. A later call writes again only when the install's
/// files have changed. Class files and the Flash detection pages are not
/// copied. Scripts are left out of every copied page.
///
/// @param install_atlas the install's atlas folder
/// @param destination the folder that receives the converted pages
/// @return the index, or a problem
[[nodiscard]] Prepared
prepare(const std::filesystem::path& install_atlas, const std::filesystem::path& destination);

/// Chooses how a converted Atlas is opened.
///
/// Game Mode wins over the phone: the notice is shown there even on a
/// handheld. A phone that is not in Game Mode uses the in-game page.
///
/// @param phone true on iPhone and iPad, where the game is touch-first
/// @param steam_game_mode true while Steam is in Game Mode
/// @return the way the page is shown
[[nodiscard]] OpenKind open_kind(bool phone, bool steam_game_mode) noexcept;

} // namespace oa::formats::atlas
