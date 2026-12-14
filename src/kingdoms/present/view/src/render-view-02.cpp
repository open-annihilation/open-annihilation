// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/view/camera.hpp"

#include "oa/kingdoms/present/view.hpp"

namespace oa::kingdoms::present::view {

void render_zero_camera_block(KingdomsGame&) noexcept {
    not_implemented(__func__);
}

std::span<const std::string_view> camera_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_write_screenshot",
        "render_zero_camera_block",
        "render_load_camera_presets",
        "render_save_camera_presets",
        "render_draw_clipped_beam",
    };
    return names;
}

} // namespace oa::kingdoms::present::view
