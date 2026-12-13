// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Overlay mesh, composite buffer and submitted quads.

#include "oa/kingdoms/ui/hud/overlay.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <string_view>

int main() {
    constexpr std::string_view expected[] = {
        "ui_hud_submit_overlay_quad",
        "ui_hud_bind_composite_buffer",
        "ui_hud_draw_overlay_layer",
        "ui_hud_draw_overlay_scene",
        "ui_hud_build_overlay_mesh",
    };
    const auto names = oa::kingdoms::ui::hud::not_implemented_overlay();
    OA_CHECK(names.size() == std::size(expected));
    for (std::size_t i = 0; i < names.size(); ++i)
        OA_CHECK(names[i] == expected[i]);
    return oa::test::check_exit_status();
}
