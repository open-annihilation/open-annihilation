// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap source the radar tests draw with, filled as the application
// fills the match's.
#pragma once

#include "oa/core/world.h"
#include "oa/present/scene/minimap_source.hpp"
#include "oa/present/world_renderer/world_radar.hpp"

#include <cstdint>
#include <vector>

/// A map's picture data with the Game block that sizes it.
struct TestMap {
    const oa::Game& game;
    oa::present::world_renderer::RadarPictureSource source{};
    std::vector<uint8_t> mosaic{};

    /// Gives the radar a source over this map, with the game block's colours
    /// as they stand.
    ///
    /// @return the source, which reads this map
    [[nodiscard]] oa::present::scene::MinimapSource minimap() {
        namespace wr = oa::present::world_renderer;
        oa::present::scene::MinimapSource result;
        result.context = this;
        result.picture = [](void* user, int32_t width, int32_t height) {
            auto& map = *static_cast<TestMap*>(user);
            return wr::radar_map_picture(map.game, map.source, map.mosaic, width, height);
        };
        result.unexplored = game.ui_colors[wr::ui_color_unexplored];
        result.shot = game.ui_colors[wr::ui_color_radar_marks];
        return result;
    }
};
