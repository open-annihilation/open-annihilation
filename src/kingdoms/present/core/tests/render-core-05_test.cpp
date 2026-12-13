// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lines, rectangles, and a point-in-polygon test. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "render_draw_other_lut_line",
    "render_read_surface_pixel",
    "render_draw_polyline",
    "render_draw_polylines",
    "render_paint_clipped_rect",
    "render_point_in_polygon",
};

} // namespace

void check_render_core_05() {
    const auto names = oa::kingdoms::present::core::pending_render_core_05();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
