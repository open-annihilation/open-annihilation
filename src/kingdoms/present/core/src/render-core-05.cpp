// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines, rectangles, and a point-in-polygon test. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_05.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_draw_other_lut_line",
    "render_read_surface_pixel",
    "render_draw_polyline",
    "render_draw_polylines",
    "render_paint_clipped_rect",
    "render_point_in_polygon",
};

} // namespace

std::span<const std::string_view> pending_render_core_05() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
