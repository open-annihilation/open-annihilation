// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The next photo's size, its smooth edges and its poster, chosen among what
// is offered, the area a poster is marked by, and why a choice is locked.
#pragma once

#include "oa/app/photo/photo_visit.hpp"
#include "oa/present/photo/photo_poster.hpp"
#include "oa/present/photo/photo_sizes.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The largest byte count a machine allows, or every byte when it allows
/// any count that fits in the search.
///
/// @param allows true when a draw of that many bytes still fits
/// @return the count, 0 when one byte does not fit
template <class Allows>
[[nodiscard]] uint64_t largest_photo_room(const Allows& allows) {
    if (!allows(uint64_t{1}))
        return 0;
    uint64_t low = 1;
    uint64_t high = 1;
    while (allows(high)) {
        if (high > (uint64_t{1} << 62))
            return ~uint64_t{0};
        low = high;
        high *= 2;
    }
    while (low + 1 < high) {
        const uint64_t mid = low + (high - low) / 2;
        if (allows(mid))
            low = mid;
        else
            high = mid;
    }
    return low;
}

/// Brings the visit's size, smooth step and poster to ones that are offered.
///
/// @param[in,out] visit the visit
/// @param plan the sizes offered for a size and a smooth step
/// @param poster the posters offered
void keep_offered_photo(
    PhotoVisit& visit,
    const std::function<oa::present::photo::Plan(int size, int smooth)>& plan,
    const std::function<oa::present::photo::PosterPlan()>& poster
);

/// Chooses a size, which turns a poster off. A size that is not offered
/// changes nothing.
///
/// @return true when it was chosen
bool choose_photo_size(PhotoVisit& visit, const oa::present::photo::Plan& plan, int factor);

/// Chooses smooth edges. A step that is not offered changes nothing.
///
/// @return true when it was chosen
bool choose_photo_smooth(PhotoVisit& visit, const oa::present::photo::Plan& plan, int factor);

/// Turns the poster on, at the visit's extent or the first one offered.
void choose_photo_poster(PhotoVisit& visit, const oa::present::photo::PosterPlan& plan);

/// Turns the poster off, and a mark's drag with it.
void drop_photo_poster(PhotoVisit& visit) noexcept;

/// Chooses a poster's extent, and the poster with it, where it is offered.
///
/// @param extent 0 the view, 1 the marked area, 2 the map
void choose_photo_poster_extent(
    PhotoVisit& visit, const oa::present::photo::PosterPlan& plan, int extent
);

/// The offer of one extent.
[[nodiscard]] const oa::present::photo::PosterOffer&
photo_poster_extent(const oa::present::photo::PosterPlan& plan, int extent) noexcept;

/// Map pixels a draw shows at a zoom. A zoom that is not a view returns 1.
///
/// @param draw the draw's pixels on this axis
/// @param zoom output pixels a map pixel
/// @return the map pixels, at least 1
[[nodiscard]] int32_t photo_map_span(int32_t draw, float zoom);

/// What a poster is marked on: the map the view shows.
struct PhotoView {
    int32_t x{};          ///< the view's left map column
    int32_t z{};          ///< its top map row
    int32_t width{};      ///< map pixels across it
    int32_t height{};     ///< map pixels down it
    int32_t map_width{};  ///< the whole map
    int32_t map_height{}; ///< the whole map
};

/// Returns the posters the view, the visit's mark and the map offer.
///
/// @param visit the visit, or null
/// @param view what the view shows
/// @param frozen the match's clock is held
/// @param held a copied picture shows
/// @param machine what draws and the memory there is
[[nodiscard]] oa::present::photo::PosterPlan photo_poster_offers(
    const PhotoVisit* visit,
    const PhotoView& view,
    bool frozen,
    bool held,
    const oa::present::photo::Machine& machine
);

/// Marks the view's own area.
void mark_photo_view(PhotoVisit& visit, const PhotoView& view);

/// Moves one edge of the mark outward, and stops it at the map's edge.
///
/// @param across below 0 the left edge, above 0 the right one
/// @param down below 0 the top edge, above 0 the bottom one
/// @param step map pixels, or 0 for an eighth of the view
void grow_photo_mark(
    PhotoVisit& visit, const PhotoView& view, int across, int down, int32_t step = 0
);

/// @return true while a drag on the battlefield marks a poster's area
[[nodiscard]] bool photo_marks_area(const PhotoVisit& visit) noexcept;

/// Starts a drag that marks an area.
///
/// @param x the pointer on the window
/// @param y the pointer on the window
/// @param map the map pixel under it
void begin_photo_mark(PhotoVisit& visit, float x, float y, std::array<int32_t, 2> map);

/// Tells whether a drag has gone past a click, so it marks.
[[nodiscard]] bool photo_mark_moves(const PhotoVisit& visit, float x, float y) noexcept;

/// Marks from where the drag began to a map pixel.
void move_photo_mark(PhotoVisit& visit, const PhotoView& view, std::array<int32_t, 2> map);

/// Ends the drag. A click puts back the mark there was.
void end_photo_mark(PhotoVisit& visit) noexcept;

/// Why a size or a smooth step is locked, in the player's language, or empty.
[[nodiscard]] std::string
photo_offer_words(oa::present::photo::CaptureKind kind, const oa::present::photo::Offer& offer);

/// Why a poster is locked, in the player's language, or empty.
///
/// @param lock the lock
/// @param limit the pixel cap an edge names
/// @param classic_key the key that straightens the view
[[nodiscard]] std::string
photo_poster_words(oa::present::photo::SizeLock lock, int32_t limit, std::string_view classic_key);

/// Box-reduces a draw into the picture the player asked for. A smooth step
/// of 1 keeps the draw.
///
/// @param draw the plan's picture and draw
/// @param[in,out] drawn the draw, whose pixels may be taken
/// @param[out] rgb the picture
/// @param[out] width its width
/// @param[out] height its height
/// @return false when the draw is not a whole number of blocks
bool reduce_photo(
    const oa::present::photo::Draw& draw,
    std::vector<uint8_t>& drawn,
    std::vector<uint8_t>& rgb,
    uint32_t& width,
    uint32_t& height
);

/// Copies a strip's kept rows into its poster.
///
/// @param[in,out] picture the poster, three bytes a pixel
/// @param poster_width the poster's width
/// @param strip the strip
/// @param drawn the strip's draw
/// @return false when the draw is not the strip
bool lay_photo_strip(
    std::vector<uint8_t>& picture,
    int32_t poster_width,
    const oa::present::photo::PosterStrip& strip,
    const std::vector<uint8_t>& drawn
);

} // namespace oa::app
