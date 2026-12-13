// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Cached pictures, a packed sprite sample, and palette ramps. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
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

void check_render_core_03() {
    const auto names = oa::kingdoms::present::core::pending_render_core_03();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
