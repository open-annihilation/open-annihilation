// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The selected map's overview, for the battle rooms and their map dialogs.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace oa {
class AssetStore;
}

namespace oa::data::limits {
struct MapSide;
}

namespace oa::kingdoms::ui::screens_skirmish {

/// One map's description, its starting places and its overview in the
/// kingdom's colours. The local room and the network room both draw this one.
struct Preview {
    /// The map's own description, or the reason it cannot be played.
    std::string description{};
    /// Starting places marked on the map.
    int32_t capacity{};
    /// The overview the terrain file carries, empty when it cannot be read.
    formats::tnt::Minimap image{};
    /// Playable squares across, without the border.
    int32_t columns{};
    /// Playable squares down, without the border.
    int32_t rows{};
    /// The kingdom's colours.
    present::terrain::GroundPalette colours{};

    /// Reads a map from the mounted files or from its own package.
    /// @param store mounted game files
    /// @param name map name without a folder or extension
    /// @param map_side the played profile's side, or null for the side the original game ships
    /// @param downloads folder that keeps the maps other players sent, or empty
    void read(
        const AssetStore& store,
        const std::string& name,
        const oa::data::limits::MapSide* map_side,
        const std::filesystem::path& downloads = {}
    );

    /// Draws the overview centred in a control, over black, keeping the map's shape.
    /// Draws nothing without an overview or when the control leaves the frame.
    /// @param[in,out] frame menu canvas
    /// @param box the control, in canvas coordinates
    void draw(present::surface::Frame& frame, const formats::gui::Widget& box) const;
};

} // namespace oa::kingdoms::ui::screens_skirmish
