// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The turned view of a battle: the picture both games' live renderer makes of
// the recorded battlefield, and what the player sees of the map in it.
#pragma once

#include "oa/app/shell/live_picture.hpp"
#include "oa/app/shell/turned_frame_log.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::kingdoms {
struct KingdomsGame;
struct KingdomsMatchSettings;
} // namespace oa::kingdoms

namespace oa::kingdoms::app {

/// How the picture made after the walk shows the battlefield, where it is
/// not laid pixel on pixel under this display.
struct CardAim {
    float zoom{1}; ///< its pixels to a map pixel
    /// The part of the map it shows, in map pixels from the camera.
    present::core::PictureRect reach{};
    present::core::PicturePoint size{}; ///< the battlefield's size on the screen
    /// The black before the map on each axis, in map pixels, where the
    /// battlefield is larger than the map at this zoom.
    present::core::PicturePoint beside{};
};

/// The battlefield as the live renderer shows it: turned, or from above where
/// a graphics pack's shader draws a unit, which the card scene cannot.
struct TurnedPicture {
    bool drawn{};      ///< `pixels`, or the card by `counts`, holds this frame's
    bool from_above{}; ///< the view was not turned
    /// A graphics pack's shader accepted this view from above. A failure then
    /// refuses that shader. A row drawn with no shader does not.
    bool pack_shaded{};
    int32_t width{}; ///< the picture's size
    int32_t height{};
    float zoom{1};                  ///< screen pixels to a map pixel
    std::vector<uint32_t> pixels{}; ///< an opaque XRGB pixel for each of the battlefield's
    oa::app::LiveCounts counts{};   ///< what it was drawn from
    oa::app::TurnedFrameLog log{};  ///< writes the run's first turned frame to the log
};

/// How a check that moves no camera turns the view: enough to show every side
/// of a model and the ground's relief, with the battlefield still on the map.
inline constexpr float check_yaw = -12.0F;
inline constexpr float check_pitch = -2.0F;

/// A player's sight of the map, for a picture drawn from any side.
struct TurnedSight {
    std::vector<uint16_t> coverage{}; ///< the seat's sight, a word for each of its bytes
    oa::app::LiveSight view{};        ///< that and the words, as a picture asks for them
};

/// Takes the sight of the seat the battle is seen through. A cell of the
/// picture's sight lies where the shroud draws it: the shroud's rows start
/// 64 map pixels above the map, so its first two are left out. Where the ground
/// ends level, the sight ends with the map the view from above shows, and past
/// it a picture is black.
///
/// @param game the match, for the map's size and the seat
/// @param rules the match's rules
/// @param words the players who have seen each cell, half as many as tiles to a row
/// @param bytes the seat's sight, in rows of its own length
/// @param plots the map's cells
/// @param[in,out] sight takes both; it borrows `words`
void fill_sight(
    const KingdomsGame& game,
    const KingdomsMatchSettings& rules,
    std::span<const uint16_t> words,
    std::span<const uint8_t> bytes,
    std::span<const sim::map::MapPlot> plots,
    TurnedSight& sight
);

} // namespace oa::kingdoms::app
