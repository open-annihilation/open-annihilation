// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software backend's sprite draw, surface records, clip, points and lines. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_17.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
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

std::span<const std::string_view> pending_render_core_17() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
