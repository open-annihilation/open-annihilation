// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pictures installed for the frame the live picture is about to build.
#pragma once

#include <filesystem>
#include <string_view>

namespace oa::app {

/// Binds the pictures installed under the player's Graphics folder for the
/// module that is about to build the frame. Legacy 3D states that it takes
/// no replacement. Full 3D reads the folder once for a path, and only while
/// its picture claims programmable materials. An empty folder binds nothing.
/// The sun of `played_map` is bound on every call, including when the folder
/// was already read.
///
/// @param legacy the module building the frame is Legacy 3D
/// @param user the player's folder for this run
/// @param played_map the map being played; empty leaves the sun off
void bind_live_picture_replacements(
    bool legacy, const std::filesystem::path& user, std::string_view played_map = {}
);

/// Forgets the pictures read for the player's Graphics folder, so the next
/// bind reads the folder again.
void forget_live_picture_replacements();

} // namespace oa::app
