// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/shell/ground_picture.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include <vector>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

struct BattleKeyboard;

/// The selected presenter and its packed display pixels, empty without a presenter.
struct GroundPicture {
    oa::app::GroundPresenter presenter{};
    std::vector<uint32_t> pixels{};
    /// Resting pointer on the battle desktop, absent until a move arrives.
    std::optional<std::pair<int32_t, int32_t>> pointer{};
    /// Follow the specified live unit through the owning seat's sight on the last frame.
    std::optional<std::size_t> view_unit{};
};

/// Checks a map and optionally draws the ground around StartPos1, in the
/// colours of the map's kingdom (`palettes/<kingdom>.pcx`).
///
/// @param keyboard live keys from the window or input script
/// @param store the installation with its archives mounted
/// @param name the map name under maps, without an extension
/// @param snapshot whether to draw the ground
/// @param match_ticks ticks requested for a skirmish, empty for the ground alone
/// @param[out] frame the terrain picture or the last load screen when no snapshot was requested
/// @param[out] report the map and view coordinates on success
/// @param[out] match_completed true only after both commanders and the tick budget were verified
/// @param[out] picture optional display picture for the requested view
/// @param seed optional random seed for a match
/// @param give_orders send the local commander toward the middle of the map
/// @param trace_digest destination for a match trace, empty for none
/// @return the reason the view could not be drawn, empty on success
[[nodiscard]] std::string check_terrain(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& name,
    bool snapshot,
    std::optional<std::size_t> match_ticks,
    std::optional<present::surface::Frame>& frame,
    std::string& report,
    bool& match_completed,
    std::optional<uint32_t> seed = {},
    const std::filesystem::path& trace_digest = {},
    bool give_orders = false,
    GroundPicture* picture = nullptr
);

} // namespace oa::kingdoms::app
