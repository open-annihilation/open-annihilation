// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::model {

/// Per-match texture table. Nonzero links are one-based indices into archives.
struct TextureFiles {
    std::vector<oa_ref32> links;
    std::vector<formats::gaf::Archive> archives;
};

/// File services for opening the texture table in directory order.
struct TextureSource {
    void* context{};
    /// Counts all matching directory entries before the walk begins.
    int32_t (*count)(void*, std::string_view pattern){};
    /// A failed search returns an empty list, even after a positive count.
    std::vector<FoundEntry> (*find)(void*, std::string_view pattern){};
    /// Opens a single file, returning its archive reference or zero on failure.
    oa_ref32 (*load)(void*, std::string_view path){};
};

/// Collects the unit texture archives and clears both animation playback fields.
///
/// @param[in,out] game receives the table link, file count and progress
/// @param[out] links storage for one reference per directory entry
/// @param list_ref match reference to the table
/// @param source directory search and archive owner
/// @quirk The count excludes one entry even when the logo is absent. Progress
///        includes skipped entries and stays unchanged when the search fails.
void render_load_logo_textures(
    KingdomsGame& game, std::vector<oa_ref32>& links, oa_ref32 list_ref, const TextureSource& source
);

/// Opens the texture table from the mounted game files.
///
/// @param[in,out] game current match
/// @param[out] files match-owned table and decoded archives
/// @param store mounted game files
/// @param variant directory suffix to try first for each file
void render_load_logo_textures(
    KingdomsGame& game, TextureFiles& files, const AssetStore& store, std::string_view variant = {}
);

} // namespace oa::kingdoms::present::model
