// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// JPEG and PNG picture files. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_19.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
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

std::span<const std::string_view> pending_render_core_19() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
