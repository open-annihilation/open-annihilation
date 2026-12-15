// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Retiring the battle map's pictures and animation data.
#include "oa/kingdoms/ui/hud.hpp"

namespace oa::kingdoms::ui::hud {

void ui_hud_release_radar(
    Radar& radar, std::span<std::unique_ptr<uint8_t[]>> archives, const RadarHooks& hooks
) {
    if (hooks.release_pictures == nullptr)
        not_implemented("release_radar_pictures");
    hooks.release_pictures(hooks.context, radar);

    for (std::size_t i = 0; i < radar_styles; ++i)
        radar.blips[i] = 0;
    for (std::size_t i = 0; i < radar_styles; ++i)
        radar.highlights[i] = 0;

    const oa_ref32 slot = radar.archive;
    if (slot != 0) {
        if (slot >= archives.size())
            not_implemented("radar archive slot");
        archives[slot].reset();
        radar.archive = 0;
    }
}

} // namespace oa::kingdoms::ui::hud
