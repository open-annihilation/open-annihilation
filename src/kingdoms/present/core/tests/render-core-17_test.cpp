// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software backend's sprite draw, surface records, clip, points and lines. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "SoftwareBackend::blit_sprite",
    "SoftwareBackend::fill_span",
    "SoftwareBackend::track_create",
    "SoftwareBackend::bind_surface",
    "SoftwareBackend::track_bytes",
    "SoftwareBackend::release_surface",
    "SoftwareBackend::pack_palette",
    "SoftwareBackend::free_block",
    "SoftwareBackend::plot_points",
    "SoftwareBackend::plot_indexed_points",
    "render_clip_outcode",
    "render_clip_segment",
    "SoftwareBackend::draw_line",
    "SoftwareBackend::draw_lines",
    "SoftwareBackend::draw_indexed_lines",
    "SoftwareBackend::draw_line_strip",
    "SoftwareBackend::draw_indexed_strip",
    "SoftwareBackend::draw_batch",
    "SoftwareBackend::draw_indexed_batch",
};

} // namespace

void check_render_core_17() {
    const auto names = oa::kingdoms::present::core::pending_render_core_17();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
