// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One reading of a Kingdoms map's overview. The Library's recordings and the
// map browser both call it, so a map is not decoded a second way.
#pragma once

#include "oa/data/limits.hpp"
#include "oa/ui/library/library.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

/// The size and the player counts a map's own description names.
struct MapFileFacts {
    std::string size{};       ///< width and height as the file writes them
    std::string numplayers{}; ///< the file's permitted counts, as written
    int32_t starts{};         ///< starting places marked on the map
};

/// Reads one map the rooms list and returns its overview in the kingdom's
/// colours. Empty when the map has no overview.
///
/// @param store mounted game files
/// @param name map name without a folder or extension
/// @param side the played profile's side, or null for the side the game ships
/// @param downloads folder that keeps maps other players sent, or empty
/// @return the picture
[[nodiscard]] oa::ui::library::MapPicture read_map_picture(
    const oa::AssetStore& store,
    const std::string& name,
    const oa::data::limits::MapSide* side,
    const std::filesystem::path& downloads = {}
);

/// Reads the size and the player counts from the map's own description, the
/// file View Map reads. Empty when that file is absent.
///
/// @param store mounted game files
/// @param name map name without a folder or extension
/// @param downloads folder that keeps maps other players sent, or empty
/// @return the facts
[[nodiscard]] MapFileFacts map_file_facts(
    const oa::AssetStore& store,
    const std::string& name,
    const std::filesystem::path& downloads = {}
);

} // namespace oa::kingdoms::app
