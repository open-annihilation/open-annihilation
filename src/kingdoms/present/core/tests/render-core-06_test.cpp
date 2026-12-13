// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frames and the LZW decode. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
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

void check_render_core_06() {
    const auto names = oa::kingdoms::present::core::pending_render_core_06();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
