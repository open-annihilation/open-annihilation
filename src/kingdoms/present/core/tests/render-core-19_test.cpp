// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// JPEG and PNG picture files. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "render_jpeg_open_file",
    "render_claim_image_slot",
    "render_claim_image_slot_from_lookup",
    "render_read_image_slot_field",
    "JPGFile::destroy",
    "JPGFile::load",
    "JPGFile::clear",
    "pngfile::read_image",
    "pngfile::pack_rgb565",
};

} // namespace

void check_render_core_19() {
    const auto names = oa::kingdoms::present::core::pending_render_core_19();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
