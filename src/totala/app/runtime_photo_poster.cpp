// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A poster: the view, an area the player marks, or the whole map, at one
// map pixel a picture pixel. Off and Basic draw it in strips on the
// processor. Full classic draws it in tiles. The turned view draws none.
// The draw puts the window back, and it does not write the Game block:
// sight, the clock and the message lines stay as the player left them.
#include "oa/app/runtime.hpp"

#include "full_presentation.hpp"
#include "photo_state.hpp"

#include "oa/app/photo/photo_sizing.hpp"
#include "oa/present/photo/photo_poster.hpp"
#include "oa/present/world_renderer.hpp"
#include "oa/ui/display_layout.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;

} // namespace

PhotoView Runtime::photo_view() const {
    PhotoView view;
    view.x = match_camera_x_;
    view.z = match_camera_z_;
    if (match_ != nullptr) {
        const float zoom = match_zoom();
        view.width = photo_map_span(match_layout_.battlefield_width(), zoom);
        view.height = photo_map_span(match_layout_.battlefield_height(), zoom);
        view.map_width = match_->state().game.map_pixel_width;
        view.map_height = match_->state().game.map_pixel_height;
    }
    return view;
}

photo::PosterPlan Runtime::photo_poster_plan(const photo::Machine& machine) {
    return photo_poster_offers(
        photo_.get(), photo_view(), photo_frozen(), photo_picture_held(), machine
    );
}

void Runtime::set_photo_poster(bool on) {
    if (photo_ == nullptr)
        return;
    if (on)
        choose_photo_poster(*photo_, photo_poster_plan(photo_capture_machine()));
    else
        drop_photo_poster(*photo_);
}

void Runtime::set_photo_poster_extent(int extent) {
    if (photo_ != nullptr)
        choose_photo_poster_extent(*photo_, photo_poster_plan(photo_capture_machine()), extent);
}

void Runtime::set_photo_poster_rect(int32_t x, int32_t z, int32_t width, int32_t height) {
    if (photo_ == nullptr)
        return;
    photo_->poster_mark_x = x;
    photo_->poster_mark_z = z;
    photo_->poster_mark_w = width;
    photo_->poster_mark_h = height;
    set_photo_poster_extent(static_cast<int>(photo::PosterExtent::marked));
}

void Runtime::photo_mark_area() {
    if (photo_ == nullptr || match_ == nullptr || photo_picture_held())
        return;
    mark_photo_view(*photo_, photo_view());
    set_photo_poster_extent(static_cast<int>(photo::PosterExtent::marked));
}

void Runtime::photo_poster_grow(int across, int down, int32_t step) {
    if (photo_ != nullptr && match_ != nullptr)
        grow_photo_mark(*photo_, photo_view(), across, down, step);
}

bool Runtime::photo_poster_takes_drag() const {
    return photo_ != nullptr && photo_marks_area(*photo_);
}

void Runtime::photo_poster_drag_begin(float x, float y) {
    if (photo_ == nullptr)
        return;
    if (const std::optional<std::array<int32_t, 2>> map = poster_map_at(x, y))
        begin_photo_mark(*photo_, x, y, *map);
}

void Runtime::photo_poster_drag_move(float x, float y) {
    if (photo_ == nullptr || match_ == nullptr || !photo_mark_moves(*photo_, x, y))
        return;
    if (const std::optional<std::array<int32_t, 2>> map = poster_map_at(x, y))
        move_photo_mark(*photo_, photo_view(), *map);
}

void Runtime::photo_poster_drag_end() {
    if (photo_ != nullptr)
        end_photo_mark(*photo_);
}

std::string Runtime::photo_poster_reason(photo::SizeLock lock, int32_t limit) {
    return photo_poster_words(lock, limit, bound_chord_text("camera.classic-view"));
}

bool Runtime::draw_poster_strips(
    const photo::PosterArea& area,
    int32_t strip_width,
    int32_t strip_height,
    const std::function<bool(const photo::PosterStrip&, const std::vector<uint8_t>&)>& take
) {
    if (match_ == nullptr || !selected_tnt_)
        return false;
    const std::vector<photo::PosterStrip> strips =
        photo::poster_strips(area, strip_width, strip_height);
    if (strips.empty())
        return false;
    try {
        return restoring_photo_window([&] {
            for (const photo::PosterStrip& strip : strips) {
                const int32_t draw_height = strip.height + strip.skip_rows;
                if (strip.width <= 0 || draw_height <= 0 || strip.width > photo::kProcessorEdge ||
                    draw_height > photo::kProcessorEdge)
                    return false;
                match_camera_x_ = strip.camera_x;
                match_camera_z_ = strip.camera_z;
                exact_view_.held = false;
                std::vector<uint8_t> drawn;
                if (!draw_processor_photo(drawn, strip.width, draw_height, 1.0))
                    return false;
                if (!take(strip, drawn))
                    return false;
            }
            return true;
        });
    } catch (const std::exception&) {
        return false;
    }
}

bool Runtime::capture_poster(std::vector<uint8_t>& rgb, uint32_t& width, uint32_t& height) {
    rgb.clear();
    width = 0;
    height = 0;
    if (photo_ == nullptr || match_ == nullptr || !selected_tnt_)
        return false;
    photo_->poster_recorded = false;
    // A poster is the map from above. The turned view, and a shared match,
    // are not offered. The processor draws strips; Full draws tiles. Neither
    // path enters the cheat's poster scene.
    const photo::Machine machine = photo_capture_machine();
    const photo::PosterPlan plan = photo_poster_plan(machine);
    if (plan.button != photo::SizeLock::open)
        return false;
    const int extent = std::clamp(static_cast<int>(photo_->poster_extent), 0, 2);
    const photo::PosterOffer& chosen = photo_poster_extent(plan, extent);
    if (!chosen.offered || chosen.area.width <= 0 || chosen.area.height <= 0)
        return false;
    if (chosen.area.width > photo::kProcessorEdge || chosen.area.height > photo::kProcessorEdge)
        return false;
    const uint64_t pixels =
        static_cast<uint64_t>(chosen.area.width) * static_cast<uint64_t>(chosen.area.height);
    if (pixels > std::numeric_limits<std::size_t>::max() / 3U)
        return false;

    if (machine.kind == photo::CaptureKind::processor) {
        std::vector<uint8_t> picture(static_cast<std::size_t>(pixels) * 3U, 0);
        const bool drew = draw_poster_strips(
            chosen.area,
            plan.view.area.width,
            plan.view.area.height,
            [&](const photo::PosterStrip& strip, const std::vector<uint8_t>& drawn) {
                return lay_photo_strip(picture, chosen.area.width, strip, drawn);
            }
        );
        if (!drew)
            return false;
        rgb = std::move(picture);
    } else if (machine.kind == photo::CaptureKind::full) {
        std::vector<uint8_t> picture;
        bool drew = false;
        try {
            drew = restoring_photo_window([&] {
                match_camera_x_ = chosen.area.x;
                match_camera_z_ = chosen.area.z;
                match_zoom_ = 1.0F;
                match_zoom_target_ = 1.0F;
                exact_view_.held = false;
                match_layout_ = oa::ui::display_layout::make_battlefield_layout(
                    chosen.area.width, chosen.area.height
                );
                return draw_full_rgb(picture, chosen.area.width, chosen.area.height, 1.0F, machine);
            });
        } catch (const std::exception&) {
            return false;
        }
        if (!drew)
            return false;
        rgb = std::move(picture);
        photo_->sized_by_full = true;
        photo_->sized_supersample = full_ != nullptr ? full_->supersample : uint32_t{1};
    } else
        return false;

    if (rgb.size() != static_cast<std::size_t>(pixels) * 3U)
        return false;
    width = static_cast<uint32_t>(chosen.area.width);
    height = static_cast<uint32_t>(chosen.area.height);
    photo_->poster_recorded = true;
    photo_->poster_recorded_x = chosen.area.x;
    photo_->poster_recorded_z = chosen.area.z;
    return true;
}

std::optional<std::array<int32_t, 2>> Runtime::poster_map_at(float x, float y) const {
    if (match_ == nullptr)
        return std::nullopt;
    const int32_t field_left = match_layout_.left;
    const int32_t field_top = match_layout_.top;
    const int32_t field_right = field_left + match_layout_.battlefield_width() - 1;
    const int32_t field_bottom = field_top + match_layout_.battlefield_height() - 1;
    if (field_right < field_left || field_bottom < field_top)
        return std::nullopt;
    const auto viewport = live_viewport(match_camera_x_, match_camera_z_);
    const oa::present::world_renderer::ScreenPoint pointer{
        std::clamp(static_cast<int32_t>(std::lround(x)), field_left, field_right),
        std::clamp(static_cast<int32_t>(std::lround(y)), field_top, field_bottom)
    };
    const auto map = map_pixel_drawn_at(viewport, pointer);
    if (!map)
        return std::nullopt;
    return std::array<int32_t, 2>{static_cast<int32_t>(map->x), static_cast<int32_t>(map->y)};
}

std::optional<std::array<int32_t, 4>> Runtime::poster_mark_window() const {
    if (photo_ == nullptr || photo_->poster_mark_w <= 1 || photo_->poster_mark_h <= 1)
        return std::nullopt;
    auto viewport = live_viewport(match_camera_x_, match_camera_z_);
    const auto offset = view_offset();
    const auto shift = view_shift();
    if (shift[0] != 0.0 || shift[1] != 0.0) {
        const auto scale = static_cast<double>(viewport.scale > 0.0F ? viewport.scale : 1.0F);
        const double across = offset.x - shift[0] / scale;
        const double down = offset.y - shift[1] / scale;
        viewport.source_x += static_cast<int32_t>(std::floor(across));
        viewport.source_y += static_cast<int32_t>(std::floor(down));
    }
    const oa::present::world_renderer::ScreenPoint corner =
        oa::present::world_renderer::map_pixel_to_screen(
            viewport, {photo_->poster_mark_x, photo_->poster_mark_z}
        );
    const int32_t span_w =
        oa::present::world_renderer::screen_span(viewport, photo_->poster_mark_w);
    const int32_t span_h =
        oa::present::world_renderer::screen_span(viewport, photo_->poster_mark_h);
    return std::array<int32_t, 4>{corner.x, corner.y, span_w, span_h};
}

} // namespace oa::app
