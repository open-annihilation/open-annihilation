// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a frame is drawn in the window.

#include "oa/present/output.hpp"

#include <cmath>

namespace oa::present::output {

Place place(
    int output_width, int output_height, int frame_width, int frame_height, bool whole_steps
) noexcept {
    Place placed;
    if (output_width <= 0 || output_height <= 0 || frame_width <= 0 || frame_height <= 0)
        return placed;
    const float output_w = static_cast<float>(output_width);
    const float output_h = static_cast<float>(output_height);
    const float logical_w = static_cast<float>(frame_width);
    const float logical_h = static_cast<float>(frame_height);
    const float want_aspect = logical_w / logical_h;
    const float real_aspect = output_w / output_h;
    if (whole_steps) {
        // The same integer division SDL uses for INTEGER_SCALE.
        float scale = want_aspect > real_aspect ? static_cast<float>(output_width / frame_width)
                                                : static_cast<float>(output_height / frame_height);
        if (scale < 1.0F)
            scale = 1.0F;
        placed.width = std::floor(logical_w * scale);
        placed.height = std::floor(logical_h * scale);
        placed.x = (output_w - placed.width) / 2.0F;
        placed.y = (output_h - placed.height) / 2.0F;
        return placed;
    }
    if (std::fabs(want_aspect - real_aspect) < 0.0001F) {
        placed.width = output_w;
        placed.height = output_h;
        return placed;
    }
    if (want_aspect > real_aspect) {
        const float scale = output_w / logical_w;
        placed.width = output_w;
        placed.height = std::floor(logical_h * scale);
        placed.y = (output_h - placed.height) / 2.0F;
        return placed;
    }
    const float scale = output_h / logical_h;
    placed.height = output_h;
    placed.width = std::floor(logical_w * scale);
    placed.x = (output_w - placed.width) / 2.0F;
    return placed;
}

} // namespace oa::present::output
