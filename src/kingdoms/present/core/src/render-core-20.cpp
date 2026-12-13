// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Halved, blended, and stretched pictures. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_20.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_halve_picture",
    "render_blit_picture_blended",
    "render_stretch_keyed_sprite",
};

} // namespace

std::span<const std::string_view> pending_render_core_20() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
