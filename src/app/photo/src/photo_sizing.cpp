// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The next photo's size and poster, and the area a poster is marked by.
#include "oa/app/photo/photo_sizing.hpp"

#include "oa/app/photo/photo_saving.hpp"
#include "oa/app/shell/middle_pan.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/photo_panel/words.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;
namespace words = oa::ui::photo_panel::words;

/// A mark is at least this many map pixels on a side.
constexpr int32_t kMarkLeast = 64;

/// Widens a mark to 64 map pixels on a side around its centre. The
/// rectangle stays on the map. A drag marks only what the view shows, so
/// the floor is not the view: that would turn every drag into a mark the
/// view's size.
///
/// @param[in,out] area the mark
/// @param map_w the map's pixels across
/// @param map_h the map's pixels down
void floor_mark(photo::PosterArea& area, int32_t map_w, int32_t map_h) {
    int32_t width = std::max(area.width, kMarkLeast);
    int32_t height = std::max(area.height, kMarkLeast);
    if (map_w > 0)
        width = std::min(width, map_w);
    if (map_h > 0)
        height = std::min(height, map_h);
    if (width < 1)
        width = 1;
    if (height < 1)
        height = 1;
    const int32_t centre_x = area.x + area.width / 2;
    const int32_t centre_z = area.z + area.height / 2;
    int32_t x = centre_x - width / 2;
    int32_t z = centre_z - height / 2;
    if (map_w > 0) {
        if (x < 0)
            x = 0;
        if (x > map_w - width)
            x = std::max(map_w - width, int32_t{0});
    }
    if (map_h > 0) {
        if (z < 0)
            z = 0;
        if (z > map_h - height)
            z = std::max(map_h - height, int32_t{0});
    }
    area.x = x;
    area.z = z;
    area.width = width;
    area.height = height;
}

/// The rectangle from one corner to another, at least one pixel.
///
/// @param from_x the first column
/// @param from_z the first row
/// @param to_x the other column
/// @param to_z the other row
/// @param[out] area the rectangle
void mark_between(
    int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z, photo::PosterArea& area
) {
    const int32_t mark_left = std::min(from_x, to_x);
    const int32_t mark_top = std::min(from_z, to_z);
    const int32_t mark_right = std::max(from_x, to_x);
    const int32_t mark_bottom = std::max(from_z, to_z);
    area.x = mark_left;
    area.z = mark_top;
    area.width = mark_right - mark_left + 1;
    area.height = mark_bottom - mark_top + 1;
}

/// The factor the offers keep: the chosen one when it is offered, else the
/// greatest that is.
///
/// @param chosen the factor stored
/// @param offers the row
/// @param count how many offers
/// @return the factor to store
int kept_offer(int chosen, const photo::Offer* offers, int count) {
    int greatest = chosen;
    bool open = false;
    bool any = false;
    for (int index = 0; index < count; ++index) {
        if (!offers[index].offered)
            continue;
        any = true;
        greatest = offers[index].factor;
        if (offers[index].factor == chosen)
            open = true;
    }
    if (open || !any)
        return chosen;
    return greatest;
}

/// The visit's mark as a rectangle.
photo::PosterArea mark_of(const PhotoVisit& visit) noexcept {
    return {visit.poster_mark_x, visit.poster_mark_z, visit.poster_mark_w, visit.poster_mark_h};
}

/// Keeps a rectangle as the visit's mark, floored and on the map.
void keep_mark(PhotoVisit& visit, const PhotoView& view, photo::PosterArea area) {
    floor_mark(area, view.map_width, view.map_height);
    visit.poster_mark_x = area.x;
    visit.poster_mark_z = area.z;
    visit.poster_mark_w = area.width;
    visit.poster_mark_h = area.height;
}

/// A catalogue sentence with its pixel cap filled in.
std::string limit_words(std::string_view key, int32_t limit) {
    return fill_photo_words(
        oa::data::languages::interface_text(key), "{limit}", std::to_string(limit)
    );
}

} // namespace

void keep_offered_photo(
    PhotoVisit& visit,
    const std::function<photo::Plan(int size, int smooth)>& plan,
    const std::function<photo::PosterPlan()>& poster
) {
    for (int pass = 0; pass < 2; ++pass) {
        const photo::Plan at_size = plan(visit.size_factor, visit.smooth_factor);
        visit.size_factor = kept_offer(visit.size_factor, at_size.sizes, 4);
        const photo::Plan at_smooth = plan(visit.size_factor, visit.smooth_factor);
        visit.smooth_factor = kept_offer(visit.smooth_factor, at_smooth.smooth, 3);
    }
    if (!visit.poster)
        return;
    // Off, unless its extent or another one can still be taken.
    const photo::PosterPlan offered = poster();
    const bool marking = visit.poster_marking;
    drop_photo_poster(visit);
    choose_photo_poster(visit, offered);
    visit.poster_marking = marking && visit.poster;
}

bool choose_photo_size(PhotoVisit& visit, const photo::Plan& plan, int factor) {
    for (const photo::Offer& offer : plan.sizes) {
        if (offer.factor != factor || !offer.offered)
            continue;
        visit.size_factor = factor;
        drop_photo_poster(visit);
        return true;
    }
    return false;
}

bool choose_photo_smooth(PhotoVisit& visit, const photo::Plan& plan, int factor) {
    for (const photo::Offer& offer : plan.smooth) {
        if (offer.factor != factor || !offer.offered)
            continue;
        visit.smooth_factor = factor;
        return true;
    }
    return false;
}

void drop_photo_poster(PhotoVisit& visit) noexcept {
    visit.poster = false;
    visit.poster_marking = false;
}

void choose_photo_poster(PhotoVisit& visit, const photo::PosterPlan& plan) {
    if (plan.button != photo::SizeLock::open)
        return;
    const int current = std::clamp(static_cast<int>(visit.poster_extent), 0, 2);
    for (const int extent : {current, 0, 1, 2}) {
        if (!photo_poster_extent(plan, extent).offered)
            continue;
        visit.poster_extent = static_cast<uint8_t>(extent);
        visit.poster = true;
        return;
    }
}

void choose_photo_poster_extent(PhotoVisit& visit, const photo::PosterPlan& plan, int extent) {
    if (extent < 0 || extent > 2 || plan.button != photo::SizeLock::open ||
        !photo_poster_extent(plan, extent).offered)
        return;
    visit.poster_extent = static_cast<uint8_t>(extent);
    visit.poster = true;
}

const photo::PosterOffer& photo_poster_extent(const photo::PosterPlan& plan, int extent) noexcept {
    if (extent == static_cast<int>(photo::PosterExtent::marked))
        return plan.marked;
    if (extent == static_cast<int>(photo::PosterExtent::map))
        return plan.map;
    return plan.view;
}

int32_t photo_map_span(int32_t draw, float zoom) {
    if (!(zoom > 0.0F) || !std::isfinite(zoom) || draw <= 0)
        return 1;
    const double pixels = static_cast<double>(draw) / static_cast<double>(zoom);
    if (!(pixels > 0.0) || pixels > static_cast<double>(std::numeric_limits<int32_t>::max()))
        return 1;
    const long rounded = std::lround(pixels);
    if (rounded < 1 || rounded > std::numeric_limits<int32_t>::max())
        return 1;
    return static_cast<int32_t>(rounded);
}

photo::PosterPlan photo_poster_offers(
    const PhotoVisit* visit,
    const PhotoView& view,
    bool frozen,
    bool held,
    const photo::Machine& machine
) {
    photo::PosterAsk ask;
    ask.view_width = view.width;
    ask.view_height = view.height;
    ask.map_width = view.map_width;
    ask.map_height = view.map_height;
    ask.camera_x = view.x;
    ask.camera_z = view.z;
    if (visit != nullptr) {
        ask.marked = mark_of(*visit);
        ask.frozen = frozen;
        ask.held = held;
    }
    return photo::plan_poster(ask, machine);
}

void mark_photo_view(PhotoVisit& visit, const PhotoView& view) {
    visit.poster_marking = false;
    keep_mark(visit, view, {view.x, view.z, view.width, view.height});
}

void grow_photo_mark(PhotoVisit& visit, const PhotoView& view, int across, int down, int32_t step) {
    if (!photo_marks_area(visit) || (across == 0 && down == 0))
        return;
    int32_t grow = step;
    if (grow < 1)
        grow = std::max(kMarkLeast, std::max(view.width, view.height) / 8);
    photo::PosterArea area = mark_of(visit);
    if (area.width < 1 || area.height < 1)
        area = {view.x, view.z, view.width, view.height};
    // Only the edge asked for moves, and it stops at the map's edge: Left
    // at the map's left edge leaves the mark as it is.
    const int64_t map_w = view.map_width;
    const int64_t map_h = view.map_height;
    int64_t left = area.x;
    int64_t top = area.z;
    int64_t right = left + area.width;
    int64_t bottom = top + area.height;
    if (across < 0)
        left -= grow;
    else if (across > 0)
        right += grow;
    if (down < 0)
        top -= grow;
    else if (down > 0)
        bottom += grow;
    if (map_w > 0) {
        left = std::max(left, int64_t{0});
        right = std::min(right, map_w);
    }
    if (map_h > 0) {
        top = std::max(top, int64_t{0});
        bottom = std::min(bottom, map_h);
    }
    const int64_t most = std::numeric_limits<int32_t>::max();
    area.x = static_cast<int32_t>(std::clamp(left, -most, most));
    area.z = static_cast<int32_t>(std::clamp(top, -most, most));
    area.width = static_cast<int32_t>(std::clamp(right - left, int64_t{1}, most));
    area.height = static_cast<int32_t>(std::clamp(bottom - top, int64_t{1}, most));
    keep_mark(visit, view, area);
}

bool photo_marks_area(const PhotoVisit& visit) noexcept {
    return visit.poster && !visit.picture_held &&
           visit.poster_extent == static_cast<uint8_t>(photo::PosterExtent::marked);
}

void begin_photo_mark(PhotoVisit& visit, float x, float y, std::array<int32_t, 2> map) {
    visit.poster_marking = true;
    visit.poster_mark_moved = false;
    visit.poster_press_x = x;
    visit.poster_press_y = y;
    visit.poster_anchor_x = map[0];
    visit.poster_anchor_z = map[1];
    visit.poster_saved_x = visit.poster_mark_x;
    visit.poster_saved_z = visit.poster_mark_z;
    visit.poster_saved_w = visit.poster_mark_w;
    visit.poster_saved_h = visit.poster_mark_h;
}

bool photo_mark_moves(const PhotoVisit& visit, float x, float y) noexcept {
    if (!visit.poster_marking)
        return false;
    const float dx = x - visit.poster_press_x;
    const float dy = y - visit.poster_press_y;
    const float slop = middle_pan::kClickSlop;
    return visit.poster_mark_moved || dx * dx + dy * dy > slop * slop;
}

void move_photo_mark(PhotoVisit& visit, const PhotoView& view, std::array<int32_t, 2> map) {
    visit.poster_mark_moved = true;
    photo::PosterArea area;
    mark_between(visit.poster_anchor_x, visit.poster_anchor_z, map[0], map[1], area);
    keep_mark(visit, view, area);
}

void end_photo_mark(PhotoVisit& visit) noexcept {
    if (visit.poster_marking && !visit.poster_mark_moved) {
        visit.poster_mark_x = visit.poster_saved_x;
        visit.poster_mark_z = visit.poster_saved_z;
        visit.poster_mark_w = visit.poster_saved_w;
        visit.poster_mark_h = visit.poster_saved_h;
    }
    visit.poster_marking = false;
    visit.poster_mark_moved = false;
}

std::string photo_offer_words(photo::CaptureKind kind, const photo::Offer& offer) {
    if (offer.offered || offer.lock == photo::SizeLock::open)
        return {};
    if (offer.lock == photo::SizeLock::pixels)
        return std::string(oa::data::languages::interface_text(words::whole_pixels));
    if (offer.lock == photo::SizeLock::shared)
        return std::string(oa::data::languages::interface_text(words::shared_game));
    if (offer.lock == photo::SizeLock::memory)
        return std::string(oa::data::languages::interface_text(words::not_enough_memory));
    const std::string_view key = kind == photo::CaptureKind::full     ? words::card_edge
                                 : kind == photo::CaptureKind::turned ? words::turned_edge
                                                                      : words::photo_edge;
    return limit_words(key, offer.limit);
}

std::string photo_poster_words(photo::SizeLock lock, int32_t limit, std::string_view classic_key) {
    const auto said = [](std::string_view key) {
        return std::string(oa::data::languages::interface_text(key));
    };
    switch (lock) {
    case photo::SizeLock::shared:
        return said(words::shared_game);
    case photo::SizeLock::held:
        return said(words::held_picture);
    case photo::SizeLock::above:
        return fill_photo_words(
            said(words::poster_above), "{key}", classic_key.empty() ? "Alt+R" : classic_key
        );
    case photo::SizeLock::moving:
        return said(words::freeze_the_picture);
    case photo::SizeLock::memory:
        return said(words::not_enough_memory);
    case photo::SizeLock::edge:
        return limit_words(words::photo_edge, limit);
    default:
        return {};
    }
}

bool reduce_photo(
    const photo::Draw& draw,
    std::vector<uint8_t>& drawn,
    std::vector<uint8_t>& rgb,
    uint32_t& width,
    uint32_t& height
) {
    if (draw.width <= 0 || draw.height <= 0)
        return false;
    if (draw.smooth <= 1) {
        const std::size_t bytes =
            static_cast<std::size_t>(draw.width) * static_cast<std::size_t>(draw.height) * 3U;
        if (drawn.size() != bytes)
            return false;
        width = static_cast<uint32_t>(draw.width);
        height = static_cast<uint32_t>(draw.height);
        rgb = std::move(drawn);
        return true;
    }
    std::vector<uint8_t> reduced;
    int32_t out_width = 0;
    int32_t out_height = 0;
    if (!photo::box_reduce(
            drawn.data(),
            drawn.size(),
            draw.draw_width,
            draw.draw_height,
            draw.smooth,
            reduced,
            out_width,
            out_height
        ) ||
        out_width != draw.width || out_height != draw.height)
        return false;
    width = static_cast<uint32_t>(out_width);
    height = static_cast<uint32_t>(out_height);
    rgb = std::move(reduced);
    return true;
}

bool lay_photo_strip(
    std::vector<uint8_t>& picture,
    int32_t poster_width,
    const photo::PosterStrip& strip,
    const std::vector<uint8_t>& drawn
) {
    const int32_t draw_height = strip.height + strip.skip_rows;
    if (strip.width <= 0 || strip.height <= 0 || draw_height <= 0 || poster_width <= 0)
        return false;
    if (strip.dest_x > poster_width - strip.width)
        return false;
    const std::size_t draw_bytes =
        static_cast<std::size_t>(strip.width) * static_cast<std::size_t>(draw_height) * 3U;
    if (drawn.size() != draw_bytes)
        return false;
    for (int32_t row = 0; row < strip.height; ++row) {
        const std::size_t from = (static_cast<std::size_t>(row + strip.skip_rows) *
                                  static_cast<std::size_t>(strip.width)) *
                                 3U;
        const std::size_t to =
            (static_cast<std::size_t>(strip.dest_y + row) * static_cast<std::size_t>(poster_width) +
             static_cast<std::size_t>(strip.dest_x)) *
            3U;
        if (to + static_cast<std::size_t>(strip.width) * 3U > picture.size())
            return false;
        std::memcpy(
            picture.data() + to, drawn.data() + from, static_cast<std::size_t>(strip.width) * 3U
        );
    }
    return true;
}

} // namespace oa::app
