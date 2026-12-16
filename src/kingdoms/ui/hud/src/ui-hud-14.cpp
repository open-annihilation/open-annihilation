// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle map lifetime, pictures and animation data.
#include "oa/kingdoms/ui/hud.hpp"

#include <new>

namespace oa::kingdoms::ui::hud {
namespace {

/// The small map rectangle is set later, when the window dimensions are known.
void render_zero_effect_object(Radar& radar) {
    const auto saved = radar.blink.panel;
    radar = {};
    radar.blink.panel.frame_x = saved.frame_x;
    radar.blink.panel.frame_y = saved.frame_y;
    radar.blink.panel.frame_width = saved.frame_width;
    radar.blink.panel.frame_height = saved.frame_height;
}

} // namespace

Radar*
render_effect_singleton(std::unique_ptr<Radar>& slot, RadarAllocator allocate, void* context) {
    if (!slot) {
        slot = allocate ? allocate(context) : std::unique_ptr<Radar>(new (std::nothrow) Radar{});
        if (slot)
            render_zero_effect_object(*slot);
    }
    return slot.get();
}

void render_load_radar_blips(Radar& radar, const RadarLoad& source) {
    radar.expanded = 0;
    if (!source.rectangles)
        not_implemented("radar rectangles");
    source.rectangles(source.context, radar);
    if (!source.pictures)
        not_implemented("render_size_radar_pictures");
    source.pictures(source.context, radar);
    if (!source.load)
        not_implemented("radar archive");
    radar.archive = source.load(source.context, "anims\\blips.gaf");
    if (!source.find)
        not_implemented("radar sequence");
    char marker[] = "radblips01";
    char highlight[] = "radhilite01";
    for (std::size_t i = 0; i < radar_styles; ++i) {
        marker[sizeof marker - 2] = highlight[sizeof highlight - 2] = static_cast<char>('1' + i);
        radar.blips[i] = source.find(source.context, radar.archive, marker);
        radar.highlights[i] = source.find(source.context, radar.archive, highlight);
    }
    radar.blink.mark = 1;
    radar.blink.countdown = 7;
    radar.blink.toggle = 0;
}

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
