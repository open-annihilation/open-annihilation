// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A held palette, a frame index, a picture header and load, and a picture-or-children draw. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_21.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_replace_held_palette",
    "render_release_held_palette",
    "render_store_frame_index",
    "render_picture_header_size",
    "render_load_picture",
    "render_blit_picture_or_children",
};

} // namespace

std::span<const std::string_view> pending_render_core_21() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
