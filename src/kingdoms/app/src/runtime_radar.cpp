// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's radar: plotting and panning it, its textures and its layout in a
// saved game.

#include "match_setup.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/radar.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar_setup.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::app {

namespace {

using oa::base::game_math::wrap_add;

/// Gives the render profile the match's palettes. A side's is loaded when its first
/// unit is drawn.
void bind_picture_colours(Setup& setup) {
    namespace scene = present::scene;
    auto& profile = setup.profile;
    profile.sources.kingdom = &setup.ground.set;
    profile.sources.features = &setup.scenery_colours.set;
    profile.sources.effects = &setup.effect_colours.set;
    profile.sources.logos = &setup.logo_colours.set;
    profile.sources.cursors = &setup.cursor_colours.set;
    for (std::size_t side = 0; side < setup.model_colours.size(); ++side)
        profile.units[side] = &setup.model_colours[side].set;
    for (std::size_t side = 0; side < setup.build_colours.size(); ++side)
        profile.units[scene::build_colour_set(static_cast<uint8_t>(side))] =
            &setup.build_colours[side].set;
    profile.units[scene::feature_colour_set] = &setup.scenery_colours.set;
}

} // namespace

namespace match_calls {

ui::hud::Radar& battle_radar(Setup& setup, tick::EffectSlot& blink) {
    if (!setup.battle_map || &setup.battle_map->blink != &blink)
        records::not_implemented("battle map");
    return *setup.battle_map;
}

void plot_radar(void* owner, tick::EffectSlot& blink) {
    auto& active = match(owner);
    focus_snapshot(active);
    const auto& flying = active.shots;
    if (flying.count < 0 || flying.count > flying.limit())
        records::not_implemented("active radar shots");
    const ui::hud::RadarContacts contacts{
        std::span{active.slots}.first(static_cast<std::size_t>(active.env.unit_count)),
        active.definitions,
        active.info,
        std::span{flying.shots}.first(static_cast<std::size_t>(flying.count)),
        active.weapons,
        active.radar,
        active.sight.buffers,
        active.rules,
        active.radar_device.reveal
    };
    paint_displayed_colours(active);
    match_minimap_dots(active);
    const auto& radar = battle_radar(active, blink);
    auto markers = active.radar_images.markers();
    if (active.megamap.rules.enabled && radar.expanded) {
        markers.over_context = &active;
        markers.over = draw_over_megamap;
    }
    ui::hud::match_plot_visible_units(active.game, radar, contacts, markers);
}

void refresh_radar_picture(Setup& setup) {
    if (!setup.battle_map)
        return;
    auto& blink = setup.battle_map->blink;
    blink.mark = 1;
    setup.sight.arm_object(&setup, blink);
}

sim::orders::CommandArea battle_radar_area(const ui::hud::RadarPanel& panel) {
    sim::orders::CommandArea area{};
    area.origin_x = panel.x;
    area.origin_y = panel.y;
    area.pad_x = panel.inset_x;
    area.pad_y = panel.inset_y;
    area.extent_x = panel.map_width;
    area.extent_y = panel.map_height;
    return area;
}

int32_t on_battle_radar(void*, const sim::orders::CursorObject& map, int32_t x, int32_t y) {
    return static_cast<int32_t>(
        sim::orders::command_rect_contains(battle_radar_area(map.blink.panel), x, y)
    );
}

void pan_battle_radar(Setup& state) {
    sim::map::map_shift_saved_point_by_half_map(state.game, battle_view(state));
}

void bind_radar_textures(Setup& setup, RadarRenderer& renderer) {
    bind_picture_colours(setup);
    setup.software.emplace(setup.window_width, setup.window_height, setup.radar_images.access());
    setup.software->owner = &setup;
    setup.software->profile = &setup.profile.rules;
    setup.software->named = &setup.animations;
    // The match uses paired fills. Mixed shroud cells scale by the clear fraction.
    setup.software->backend.fast_fill = true;
    setup.software->bind_input(setup.battle);
    const auto& pixels = setup.software->backend.hooks.pixels;
    setup.label_ui.font_handler = pixels.refer(pixels.context, &setup.battle_fonts.font_handler());
    auto& hooks = setup.battle.hooks;
    hooks.text_lock = [](void* context) {
        auto& screen = *display_match(context).software;
        const auto& images = screen.backend.hooks.pixels;
        return images.refer(images.context, &screen.access);
    };
    hooks.enter = [](void* context, oa_ref32 lock) -> const KingdomsUi& {
        auto& state = display_match(context);
        const auto& images = state.software->backend.hooks.pixels;
        if (images.resolve(images.context, lock) !=
            reinterpret_cast<uint8_t*>(&state.software->access))
            records::not_implemented("battle text lock");
        // Text goes straight to the display, over what the walk has drawn so far.
        state.software->replay();
        state.software->access.lock();
        return state.label_ui;
    };
    hooks.leave = [](void* context, oa_ref32 lock) {
        auto& screen = *display_match(context).software;
        const auto& images = screen.backend.hooks.pixels;
        if (images.resolve(images.context, lock) != reinterpret_cast<uint8_t*>(&screen.access))
            records::not_implemented("battle text unlock");
        screen.access.unlock();
    };
    // The clock and slowing-down lines sit their own height above the bottom bar.
    setup.battle.text_handler = &setup.battle_text;
    setup.battle.text_hooks.context = &setup;
    setup.battle.text_hooks.font_handler =
        [](void* owner, const KingdomsTextHandler&) -> const KingdomsFontHandler* {
        return &match(owner).battle_fonts.font_handler();
    };
    setup.battle.text_hooks.measure_text = [](void* owner,
                                              const KingdomsFontHandler* handler,
                                              int32_t* width,
                                              int32_t* height,
                                              int32_t font,
                                              const char* text) {
        ui::text::fonts::gui_measure_font_text(
            *handler, match(owner).battle_fonts.font_store(), *width, *height, font, text
        );
    };
    setup.battle.text.context = &setup;
    setup.battle.text.draw_glyphs = [](void* owner,
                                       uint32_t font,
                                       int32_t x,
                                       int32_t y,
                                       int32_t slot,
                                       const char* label,
                                       int32_t limit) {
        auto& active = match(owner);
        if (font != active.label_ui.font_handler)
            records::not_implemented("battle font handler");
        PixelShift shift{};
        if (active.software)
            shift = label_shift_at(
                *active.software, active.slots, x, y, active.game.view_x, active.game.view_y
            );
        const auto problem = active.battle_fonts.draw_label(
            active.artwork,
            active.software->frame,
            wrap_add(x, shift.x),
            wrap_add(y, shift.y),
            slot,
            label,
            limit
        );
        if (!problem.empty())
            records::not_implemented(problem.c_str());
    };
    bind_messages(setup);
    setup.animations.bind_display(
        &*setup.software, [](void* owner, const formats::gaf::Sequence& sequence, bool argb4444) {
            static_cast<MatchSoftware*>(owner)->upload_animation(sequence, argb4444);
        }
    );
    renderer.draw = setup.software->drawing();
    renderer.set_key = [](void* owner, oa_ref32 device, int32_t index) {
        display_backend(display_match(owner), device).set_color8(static_cast<uint32_t>(index));
    };
    renderer.texture = [](void* owner,
                          oa_ref32 device,
                          int32_t format,
                          int32_t width,
                          int32_t height,
                          oa_ref32 pixels,
                          oa_ref32 palette,
                          const present::core::PictureAccess& access) {
        auto& state = display_match(owner);
        const auto* ramp = match_ramp(state, palette);
        if (!pixels || !ramp)
            records::not_implemented("radar pixels and palette");
        // The opened map lies over the battlefield, so its black must cover it.
        if (state.battle_map && state.battle_map->expanded) {
            auto& covering = state.opened_map_ramps[palette == state.game.fx_pcx];
            std::copy_n(ramp, covering.samples.size(), covering.samples.begin());
            cover_black(covering);
            ramp = covering.samples.data();
        }
        return display_backend(state, device)
            .bind_surface(format, width, height, pixels, access.refer(access.context, ramp));
    };
    renderer.upload = [](void* owner, oa_ref32 texture) {
        auto& state = display_match(owner);
        const auto& draw = state.radar_images.setup().draw;
        const auto device = draw.acquire(draw.context, draw.holder(draw.context));
        auto& backend = display_backend(state, device);
        backend.track_bytes(state.software->texture(texture));
        draw.leave(draw.context, draw.holder(draw.context));
    };
}

ui::hud::RadarLayout radar_layout(Setup& active) {
    return {
        active.radar_load,
        [](void* context) { ui::hud::cancel_hud_drag(&match(context).game, 0, {}); },
        active.sight.arm_object,
        active.sight.finish_object
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
