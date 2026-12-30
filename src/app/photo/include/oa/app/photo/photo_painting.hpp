// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A visit's look painted on the preview and on the picture that is saved,
// after the player's gamma. A game gives the ground's heights for the haze.
#pragma once

#include "oa/app/photo/photo_visit.hpp"
#include "oa/present/photo/looks.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::app {

/// The ground under a picture, for the haze.
struct PhotoGround {
    /// Writes one map column's heights (oa::present::photo::HazeField::column).
    void (*heights)(
        void* user, int32_t map_x, int32_t first_row, int32_t* heights, int32_t count
    ){};
    /// Marks what the fog of war draws black (HazeField::fog), or null.
    void (*fog)(void* user, int32_t map_x, int32_t first_row, uint8_t* black, int32_t count){};
    void* user{};          ///< passed to both; it outlives the painting
    int32_t map_columns{}; ///< the ground's width, in map pixels; 0 hazes nothing
    int32_t map_rows{};    ///< and its height
    int32_t camera_x{};    ///< the view's left map column
    int32_t camera_z{};    ///< and its top map row
    float zoom{1.0F};      ///< battlefield pixels a map pixel
};

/// What one picture's look is painted from.
struct PhotoPaint {
    const PhotoVisit* visit{};   ///< the visit whose look it is
    std::string_view map{};      ///< the map a caption names
    uint32_t tick{};             ///< the match's tick, which seeds the grain
    bool classic{};              ///< the view from above, whose haze follows the ground
    const PhotoGround* ground{}; ///< that ground, or null for no haze
    int size_factor{1};          ///< the picture's pixels a battlefield pixel, 1 to 4
    /// The same for the grain and the sharp band; 0 takes size_factor.
    int grain_factor{};
    oa::platform::job_pool::Pool* pool{}; ///< the painting's threads, or null
};

/// Tells whether the visit's look changes a picture.
///
/// @param visit the visit
/// @param classic the view from above, the only one hazed here
[[nodiscard]] bool photo_look_changes(const PhotoVisit& visit, bool classic) noexcept;

/// The pixels of a photo for each of the battlefield's, to the nearest whole
/// one. A window at a density above 1 has more of them than its layout.
///
/// @param size_factor the size chosen, which is the least it returns
/// @param photo_width the photo's width, before a guide crops it
/// @param field_width the battlefield's width
[[nodiscard]] int
photo_look_scale(int size_factor, uint32_t photo_width, int32_t field_width) noexcept;

/// Map pixels a picture pixel, in 256ths, never below 1.
///
/// @param size_factor the picture's pixels a battlefield pixel
/// @param zoom the battlefield's pixels a map pixel
[[nodiscard]] int32_t photo_map_step(int size_factor, float zoom) noexcept;

/// The line a caption bar draws: the map, the clock and today's date.
[[nodiscard]] std::string photo_caption(std::string_view map, uint32_t tick);

/// Paints the look over a whole picture.
///
/// @param picture the pixels
/// @param paint the look and what it is painted from
/// @param crop_x the picture's left edge in the one it was cut from
/// @param crop_y its top edge there
void paint_photo_look(
    oa::present::photo::Picture picture, const PhotoPaint& paint, int32_t crop_x, int32_t crop_y
);

/// Paints the look over what the visit's guide keeps of a preview. The photo
/// is cropped before its look is painted, so its preview shows it there.
///
/// @param picture the pixels, whose stride is set
/// @param paint the look and what it is painted from
void paint_photo_preview(oa::present::photo::Picture picture, const PhotoPaint& paint);

} // namespace oa::app
