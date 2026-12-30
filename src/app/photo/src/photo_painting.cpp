// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A visit's look, scaled to a picture and painted on it. With no look on,
// nothing here runs.
#include "oa/app/photo/photo_painting.hpp"

#include "oa/app/photo/photo_saving.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/ui/photo_panel/crop.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;

/// A number with zeros before it. A negative one is all zeros.
std::string digits(int value, std::size_t width) {
    std::string text = std::to_string(std::max(value, 0));
    if (text.size() < width)
        text.insert(0, width - text.size(), '0');
    return text;
}

/// The faces a caption bar draws with. One stack for the process, opened
/// from the faces that ship with the engine. Null when they did not open:
/// the bar is still painted, with no letters.
oa::platform::text_font::FontStack* caption_fonts() {
    static std::unique_ptr<oa::platform::text_font::FontStack> stack =
        oa::platform::text_font::FontStack::open(oa::platform::text_font::bundled_font_directory());
    return stack.get();
}

/// Map position of picture pixel 0, in 256ths.
int32_t picture_origin(int32_t camera, int32_t crop, int32_t step) noexcept {
    const int64_t value = static_cast<int64_t>(camera) * 256 +
                          static_cast<int64_t>(crop) * static_cast<int64_t>(step);
    return static_cast<int32_t>(std::clamp(
        value,
        static_cast<int64_t>(std::numeric_limits<int32_t>::min()),
        static_cast<int64_t>(std::numeric_limits<int32_t>::max())
    ));
}

/// The visit's look with its sizes in the picture's pixels.
photo::Look look_of(const PhotoPaint& paint, int grain_times) {
    const PhotoVisit& visit = *paint.visit;
    photo::Look look;
    look.preset = static_cast<photo::Preset>(std::clamp(static_cast<int>(visit.look_preset), 0, 5));
    look.vignette = std::clamp(visit.look_vignette, 0, 100);
    look.roundness = std::clamp(visit.look_roundness, 0, 100);
    look.grain = std::clamp(visit.look_grain, 0, 100);
    look.grain_size = std::max(photo::photo_grain_size(visit.look_grain_size, grain_times), 1);
    look.seed = paint.tick;
    look.frame = static_cast<photo::Frame>(std::clamp(static_cast<int>(visit.look_frame), 0, 3));
    look.tilt_centre = std::clamp(visit.look_tilt_centre, 0, 100);
    look.tilt_width =
        photo::photo_tilt_width(std::clamp(visit.look_tilt_width, 0, 160), grain_times);
    look.tilt_radius =
        photo::photo_tilt_radius(std::clamp(visit.look_tilt_radius, 0, 32), grain_times);
    look.haze = paint.classic ? std::clamp(visit.look_haze, 0, 100) : 0;
    if (look.frame == photo::Frame::caption)
        look.caption = photo_caption(paint.map, paint.tick);
    return look;
}

} // namespace

bool photo_look_changes(const PhotoVisit& visit, bool classic) noexcept {
    return visit.look_preset != 0 || visit.look_vignette > 0 || visit.look_grain > 0 ||
           visit.look_frame != 0 || visit.look_tilt_radius > 0 || (classic && visit.look_haze > 0);
}

int photo_look_scale(int size_factor, uint32_t photo_width, int32_t field_width) noexcept {
    const int factor = size_factor < 1 ? 1 : size_factor;
    if (field_width <= 0 || photo_width == 0)
        return factor;
    const auto field = static_cast<uint32_t>(field_width);
    const uint64_t covered = static_cast<uint64_t>(field) * static_cast<uint64_t>(factor);
    if (static_cast<uint64_t>(photo_width) <= covered)
        return factor;
    const uint64_t scaled =
        (static_cast<uint64_t>(photo_width) + static_cast<uint64_t>(field) / 2U) / field;
    if (scaled <= static_cast<uint64_t>(factor))
        return factor;
    if (scaled > static_cast<uint64_t>(std::numeric_limits<int>::max()))
        return std::numeric_limits<int>::max();
    return static_cast<int>(scaled);
}

int32_t photo_map_step(int size_factor, float zoom) noexcept {
    const int factor = size_factor < 1 ? 1 : size_factor;
    const double times = static_cast<double>(factor) * static_cast<double>(zoom);
    if (!(times > 0.0))
        return 256;
    double step = 256.0 / times;
    if (step < 1.0)
        step = 1.0;
    if (step > static_cast<double>(std::numeric_limits<int32_t>::max()))
        return std::numeric_limits<int32_t>::max();
    return static_cast<int32_t>(step + 0.5);
}

std::string photo_caption(std::string_view map, uint32_t tick) {
    const photo::LocalMoment today = local_photo_moment();
    const std::string date =
        digits(today.year, 4) + "-" + digits(today.month, 2) + "-" + digits(today.day, 2);
    std::string line;
    if (!map.empty())
        line = std::string(map) + " \xC2\xB7 ";
    return line + photo_clock_text(tick) + " \xC2\xB7 " + date;
}

void paint_photo_look(
    photo::Picture picture, const PhotoPaint& paint, int32_t crop_x, int32_t crop_y
) {
    if (paint.visit == nullptr || !photo_look_changes(*paint.visit, paint.classic))
        return;
    // The caller passes the factor the picture was drawn at. A poster names
    // its own factor for grain and the tilt band: its pixels over the
    // preview's for the same ground, with no cap at 4. Haze stays on the
    // size factor.
    const int factor = std::clamp(paint.size_factor, 1, 4);
    const photo::Look look = look_of(paint, paint.grain_factor > 0 ? paint.grain_factor : factor);
    photo::HazeField field;
    const PhotoGround* ground = paint.ground;
    const bool hazing = look.haze > 0 && ground != nullptr && ground->heights != nullptr &&
                        ground->map_columns > 0 && ground->map_rows > 0;
    if (hazing) {
        const int32_t step = photo_map_step(factor, ground->zoom);
        field.amount = look.haze;
        field.column = ground->heights;
        field.fog = ground->fog;
        field.user = ground->user;
        field.map_columns = ground->map_columns;
        field.map_rows = ground->map_rows;
        field.origin_x_256 = picture_origin(ground->camera_x, crop_x, step);
        field.origin_row_256 = picture_origin(ground->camera_z, crop_y, step);
        field.step_256 = step;
    }
    photo::apply_look(picture, look, caption_fonts(), paint.pool, hazing ? &field : nullptr);
}

void paint_photo_preview(photo::Picture picture, const PhotoPaint& paint) {
    if (paint.visit == nullptr || picture.bytes == nullptr)
        return;
    const auto guide = static_cast<oa::ui::photo_panel::Guide>(paint.visit->guide);
    const oa::ui::kit::Rect crop =
        oa::ui::photo_panel::crop_bounds(picture.width, picture.height, guide);
    if (crop.width <= 0 || crop.height <= 0) {
        paint_photo_look(picture, paint, 0, 0);
        return;
    }
    picture.bytes += static_cast<std::size_t>(crop.y) * static_cast<std::size_t>(picture.stride) +
                     static_cast<std::size_t>(crop.x) * static_cast<std::size_t>(picture.channels);
    picture.width = crop.width;
    picture.height = crop.height;
    paint_photo_look(picture, paint, crop.x, crop.y);
}

} // namespace oa::app
