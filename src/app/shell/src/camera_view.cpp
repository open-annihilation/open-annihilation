// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/camera_view.hpp"

#include <algorithm>
#include <cmath>

namespace oa::app {

float whole_map_zoom(
    int32_t map_width, int32_t map_height, int32_t battlefield_width, int32_t battlefield_height
) noexcept {
    if (map_width <= 0 || map_height <= 0 || battlefield_width <= 0 || battlefield_height <= 0)
        return 0.0F;
    return static_cast<float>(std::min(
        static_cast<double>(battlefield_width) / static_cast<double>(map_width),
        static_cast<double>(battlefield_height) / static_cast<double>(map_height)
    ));
}

float least_battlefield_zoom(
    oa::ui::engine_settings::ZoomOutLimit limit,
    float automatic_floor,
    int32_t map_width,
    int32_t map_height,
    int32_t battlefield_width,
    int32_t battlefield_height
) noexcept {
    const auto share = oa::ui::engine_settings::zoom_out_share(limit);
    if (!share)
        return automatic_floor;
    const float fit = whole_map_zoom(map_width, map_height, battlefield_width, battlefield_height);
    if (!(fit > 0.0F))
        return automatic_floor;
    return std::min(1.0F, std::max({*share, fit, furthest_battlefield_zoom}));
}

ViewCentreSpan view_centre_span(double map, double visible, double share) noexcept {
    // No wider than the map, the view's centre keeps the rest of the view's
    // half on the map's side of each edge; wider, the map's centre keeps
    // within the share of the view of the view's centre.
    if (visible <= map) {
        const double inside = (0.5 - share) * visible;
        return {inside, map - inside};
    }
    const double middle = map / 2.0;
    const double reach = share * visible;
    return {middle - reach, middle + reach};
}

double held_view(
    double view, double visible, double map, double share, std::optional<double> from
) noexcept {
    auto span = view_centre_span(map, visible, share);
    if (from) {
        span.least = std::min(span.least, *from);
        span.most = std::max(span.most, *from);
    }
    const double half_view = visible / 2.0;
    return std::clamp(view + half_view, span.least, span.most) - half_view;
}

int32_t held_camera(
    int32_t camera, double visible, double map, double share, std::optional<double> from
) noexcept {
    const auto exact = static_cast<double>(camera);
    const double held = held_view(exact, visible, map, share, from);
    // A camera is taken from the view's exact place, to the nearest whole
    // map pixel or the one before it: within a map pixel of a place the
    // limits hold, it is held already.
    if (std::abs(held - exact) < 1.0)
        return camera;
    // Rounded toward the inside of the limits, so that the camera stays
    // within them.
    return static_cast<int32_t>(held > exact ? std::ceil(held) : std::floor(held));
}

int32_t visible_map_pixels(int32_t battlefield, float zoom) noexcept {
    return std::max(
        1,
        static_cast<int32_t>(
            std::lround(static_cast<double>(battlefield) / static_cast<double>(zoom))
        )
    );
}

} // namespace oa::app
