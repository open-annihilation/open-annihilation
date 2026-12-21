// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The meta console's window on the painted territory map, and the small map
// beside it that moves the window.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"

#include <cstdint>
#include <optional>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {

/// Columns and rows of the painted map the console shows at once.
inline constexpr int32_t kMapWindowWidth = 412;
inline constexpr int32_t kMapWindowHeight = 262;
/// Columns and rows of the small map.
inline constexpr int32_t kSmallMapWidth = 160;
inline constexpr int32_t kSmallMapHeight = 103;

/// A place on a map: a column and a row.
struct MapPlace {
    int32_t x{};
    int32_t y{};
    friend bool operator==(const MapPlace&, const MapPlace&) = default;
};

/// Columns and rows of the console's panel.
inline constexpr int32_t kPanelWidth = 640;
inline constexpr int32_t kPanelHeight = 480;

/// Pixels the map window moves in one tick when the pointer comes to an edge.
inline constexpr float kFirstPanSpeed = 1.0F;

/// Red, green and blue added to the pixels of a territory in the map window.
struct MapTint {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    friend bool operator==(const MapTint&, const MapTint&) = default;
};

/// The tint of the selected territory while it is lit.
inline constexpr MapTint kLitTint{0, 16, 48};

/// The selected territory's flash: its tint goes on and off a few times.
struct MapFlash {
    bool kept{};    ///< the tint stays as it is, without a flash
    bool lit{true}; ///< the tint is on
    int32_t left{}; ///< changes still to come
    int32_t wait{}; ///< ticks before the next one
    friend bool operator==(const MapFlash&, const MapFlash&) = default;
};

/// Changes a flash makes from its beginning.
inline constexpr int32_t kFlashChanges = 4;
/// Ticks before a flash's first change.
inline constexpr int32_t kFlashWait = 10;
/// Ticks before the first change of the flash the console opens with.
inline constexpr int32_t kOpeningFlashWait = 30;

/// Returns the territory under a place of the map window. The window's right
/// and bottom edges count as inside.
///
/// @param map the painted map
/// @param view the map's place at the window's corner
/// @param at the place, from the window's corner
/// @return the territory's place in the map; nothing outside the window or
///     where no territory was painted
[[nodiscard]] std::optional<uint16_t>
territory_at(const kingdoms_crusades::PaintedMap& map, MapPlace view, MapPlace at) noexcept;

/// Moves the map window to a press on the small map, whose place becomes the
/// middle of the window's frame. The frame stays on the small map; at the
/// right the window reaches the map's edge, and at the bottom it stops five
/// rows short of it.
///
/// @param map the painted map
/// @param frame columns and rows of the window's frame on the small map
/// @param at the press, from the small map's corner
/// @return the map's place at the window's corner; nothing for a press off
///     the small map, or a map smaller than the window
[[nodiscard]] std::optional<MapPlace>
aim_view(const kingdoms_crusades::PaintedMap& map, MapPlace frame, MapPlace at) noexcept;

/// Moves the map window one tick while the pointer rests at an edge or in a
/// corner of the panel. The window goes faster the longer it stays there, and
/// begins again slowly once it cannot move.
///
/// @param map the painted map
/// @param[in,out] view the map's place at the window's corner
/// @param pointer the pointer's place on the panel
/// @param[in,out] speed pixels a tick moves it
/// @return true when it moved
bool pan_view(
    const kingdoms_crusades::PaintedMap& map, MapPlace& view, MapPlace pointer, float& speed
) noexcept;

/// Moves the map window by an arrow key, five times a tick's pixels. It stays
/// where it is when the map ends sooner.
///
/// @param map the painted map
/// @param[in,out] view the map's place at the window's corner
/// @param across -1 for left, 1 for right, 0 for neither
/// @param down -1 for up, 1 for down, 0 for neither
/// @param speed pixels a tick moves it
/// @return true when it moved
bool step_view(
    const kingdoms_crusades::PaintedMap& map,
    MapPlace& view,
    int32_t across,
    int32_t down,
    float speed
) noexcept;

/// Takes a flash one tick on. The tint stays on for twenty ticks and off for one.
///
/// @param[in,out] flash the flash
/// @return true when it made a change
bool step_flash(MapFlash& flash) noexcept;

/// Tints one territory's pixels in the map window. Nothing is tinted while
/// the territory's fire lies far from the window.
///
/// @param[in,out] window the map window's picture
/// @param map the painted map
/// @param view the map's place at the window's corner
/// @param territory the territory
/// @param tint what is added to each pixel
void tint_territory(
    kingdoms_crusades::ColourPicture& window,
    const kingdoms_crusades::PaintedMap& map,
    MapPlace view,
    const kingdoms_crusades::Territory& territory,
    MapTint tint
);

/// Returns where a place of the painted map lies on the small map.
///
/// @param map the painted map
/// @param at the place
[[nodiscard]] MapPlace on_small_map(const kingdoms_crusades::PaintedMap& map, MapPlace at) noexcept;

/// Returns the part of the painted map the window shows.
///
/// @param map the painted map
/// @param view the map's place at the window's corner
[[nodiscard]] kingdoms_crusades::ColourPicture
map_window(const kingdoms_crusades::PaintedMap& map, MapPlace view);

/// Makes the small map: each pixel is the mean of the painted pixels it
/// stands for, and those of the selected territory are tinted.
///
/// @param map the painted map
/// @param selected the selected territory's place in the map; negative for none
/// @param width columns of the small map
/// @param height rows of the small map
/// @return the small map; empty when the painted map is smaller
[[nodiscard]] kingdoms_crusades::ColourPicture small_map(
    const kingdoms_crusades::PaintedMap& map, int32_t selected, int32_t width, int32_t height
);

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
