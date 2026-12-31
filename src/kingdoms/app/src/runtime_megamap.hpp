// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a battle keeps for ui.megamap.
#pragma once

#include "oa/data/mod_profile.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace oa::kingdoms::app {

/// The map drawn from its ground at one size.
struct RedrawnMap {
    std::vector<uint8_t> pixels{};    ///< ground palette indices, row by row
    present::core::Picture picture{}; ///< names them, sized zero before the first drawing
    uint64_t ground{};                ///< the map drawn (TerrainSource::revision)
};

/// The full map of ui.megamap in one battle.
struct MegamapState {
    oa::data::mod_profile::UiMegamap rules{};
    /// Mouse wheel zoom is on, so the wheel zooms the battlefield and the
    /// small map keeps the game's own picture.
    bool wheel_zooms{true};
    /// The small map's picture, then the full map's.
    std::array<RedrawnMap, 2> pictures{};
};

} // namespace oa::kingdoms::app
