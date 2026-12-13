// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Cached pictures, a packed sprite sample, and palette ramps. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_03.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_free_picture_cache",
    "render_upload_cached_image",
    "render_release_cached_pictures",
    "render_log_texture_counts",
    "render_pack_tmpsurf_edges",
    "render_average_tmpsurf_block",
    "render_blit_sprite_rgb565",
    "render_draw_alpha_marker",
    "render_read_renderinfo",
    "render_bitmap_path",
    "render_release_surface",
    "render_clear_palette",
    "render_copy_palette_256",
    "render_write_palette_ramp",
};

} // namespace

std::span<const std::string_view> pending_render_core_03() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
