// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_preview.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/ui/hud.hpp"

namespace oa::kingdoms::ui::hud {

std::unique_ptr<uint8_t[]> render_load_effect_palette(
    const KingdomsGame& game,
    Radar& radar,
    const RadarLayout& layout,
    const RadarDisplay& display,
    const present::palette::Ramp& terrain,
    const present::palette::Ramp& effects,
    uint32_t& width,
    uint32_t& height
) {
    if (!display.surface || !display.pixels.resolve)
        not_implemented("radar preview surfaces");
    const auto expanded = radar.expanded;
    set_radar_expanded(game, radar, 0, layout);
    const auto& map = display.surface(display.context, radar.mapped_surface);
    const auto& front = display.surface(display.context, radar.final_surface);
    // The compact panel fits in one texture, capped by render_radar_rectangles.
    if (map.width <= 0 || map.height <= 0 || map.width > 512 || map.height > 512 ||
        front.width != map.width || front.height != map.height)
        not_implemented("compact radar dimensions");
    width = static_cast<uint32_t>(map.width);
    height = static_cast<uint32_t>(map.height);
    const auto* ground = display.pixels.resolve(display.pixels.context, map.pixels);
    const auto* markers = display.pixels.resolve(display.pixels.context, front.pixels);
    if (!ground || !markers)
        not_implemented("radar preview pixels");

    RadarMinimapContext minimap_context{&game, &radar, &display};
    const auto minimap_source = radar_minimap_source(minimap_context);
    const auto count = width * height;
    auto image = std::make_unique_for_overwrite<uint8_t[]>(count * 2);
    // Both radar planes are contiguous. A clear marker shows the terrain
    // underneath, while clear terrain itself has a fixed grey background.
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t sample = 0xc210;
        if (markers[i] != minimap_source.empty)
            sample = effects.samples[markers[i]] | 0x8000;
        else if (ground[i] != minimap_source.empty)
            sample = terrain.samples[ground[i]] | 0x8000;
        oa::base::bytes::store_le16(image.get() + i * 2, sample);
    }
    set_radar_expanded(game, radar, expanded, layout);
    return image;
}

} // namespace oa::kingdoms::ui::hud
