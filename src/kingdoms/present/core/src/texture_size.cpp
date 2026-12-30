// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The texture size a renderer accepts.
#include "oa/kingdoms/present/core.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr int32_t power_of_two = 1;
constexpr int32_t square = 2;
constexpr int32_t max_width = 7;
constexpr int32_t max_height = 8;
constexpr int32_t min_width = 9;
constexpr int32_t min_height = 10;
constexpr int32_t max_aspect = 11;

/// Rounds a requested side up, starting at one pixel.
int32_t rounded_side(int32_t pixels) noexcept {
    int32_t side = 1;
    while (side < pixels)
        side <<= 1;
    return side;
}

} // namespace

void render_round_surface_extent(
    const HandlerDrawHooks& draw,
    int32_t width,
    int32_t height,
    int32_t& width_out,
    int32_t& height_out
) {
    if (!draw.holder)
        not_implemented("draw holder");
    auto& holder = draw.holder(draw.context);
    if (!draw.acquire)
        not_implemented("acquire renderer");
    const auto device = draw.acquire(draw.context, holder);
    width_out = width;
    height_out = height;
    if (!draw.query_value)
        not_implemented("query_value");
    const auto query = [&](int32_t selector) {
        return draw.query_value(draw.context, device, selector);
    };
    if (query(power_of_two)) {
        width_out = rounded_side(width_out);
        height_out = rounded_side(height_out);
    }
    if (query(square)) {
        if (width_out < height_out)
            width_out = height_out;
        else
            height_out = width_out;
    }

    // Read the selected limit again when applying it, even for a repeated minimum.
    const auto clamp_side = [&](int32_t& side, int32_t minimum, int32_t maximum) {
        const auto lower_bound = [&] {
            const int32_t value = side;
            return value < query(minimum) ? query(minimum) : value;
        };
        const int32_t candidate = lower_bound();
        side = query(maximum) < candidate ? query(maximum) : lower_bound();
    };
    clamp_side(width_out, min_width, max_width);
    clamp_side(height_out, min_height, max_height);
    const int32_t aspect = query(max_aspect);
    if (width_out < height_out) {
        while (height_out / width_out > aspect)
            width_out <<= 1;
    } else if (width_out > height_out) {
        while (width_out / height_out > aspect)
            height_out <<= 1;
    }
    if (!draw.leave)
        not_implemented("leave renderer");
    draw.leave(draw.context, draw.holder(draw.context));
}

} // namespace oa::kingdoms::present::core
