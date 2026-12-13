// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frames and the LZW decode. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_06.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "imagefile::release",
    "imagefile::construct",
    "Giffile::destroy",
    "Giffile::clear",
    "Giffile::step_frame",
    "render_read_gif",
    "render_read_gif_screen",
    "render_read_gif_descriptor",
    "render_read_gif_text",
    "render_read_gif_subblocks",
    "render_read_gif_comment",
    "render_read_gif_control",
    "render_read_gif_application",
    "render_decode_gif_image",
    "render_init_lzw",
    "render_decode_lzw",
    "render_read_counted_block",
    "render_read_gif_bits",
};

} // namespace

std::span<const std::string_view> pending_render_core_06() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
