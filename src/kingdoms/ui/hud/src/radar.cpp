// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar.hpp"

#include "oa/base/geometry/camera.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/shape_marks.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

/// A picture row here is exactly the surface width, even for a different pitch.
uint8_t* first_pixel(
    const RadarPanel& panel,
    const present::core::PictureSurface& surface,
    const present::core::PictureAccess& access
) {
    if (panel.inset_x < 0 || panel.inset_y < 0 || panel.map_width > surface.width - panel.inset_x ||
        panel.map_height > surface.height - panel.inset_y || !access.resolve)
        not_implemented("radar picture bounds");
    auto* pixels = access.resolve(access.context, surface.pixels);
    if (!pixels)
        not_implemented("radar picture pixels");
    return pixels + panel.inset_y * surface.width + panel.inset_x;
}

} // namespace

oa::present::scene::MinimapSource radar_minimap_source(RadarMinimapContext& context) {
    oa::present::scene::MinimapSource source;
    source.context = &context;
    source.picture = [](void* raw, int32_t, int32_t) {
        auto& ctx = *static_cast<RadarMinimapContext*>(raw);
        oa::present::scene::MinimapPicture picture;
        if (!ctx.lookup || !ctx.game || !ctx.radar || !ctx.display)
            return picture;
        const auto slot = ctx.radar->expanded && ctx.game->full_screen_radar
                              ? ctx.game->full_screen_radar
                              : ctx.game->minimap;
        const auto& chosen = ctx.redrawn ? *ctx.redrawn : ctx.lookup(ctx.lookup_context, slot);
        if (chosen.child_count || chosen.encoding != present::core::picture_encoding_pixels ||
            !chosen.data)
            return picture;
        picture.indices = {
            ctx.display->pixels.pixels(chosen),
            static_cast<std::size_t>(chosen.width) * static_cast<std::size_t>(chosen.height)
        };
        picture.width = chosen.width;
        picture.height = chosen.height;
        picture.stride = chosen.width;
        return picture;
    };
    source.unexplored = 0;
    source.empty = 9;
    source.shot = 255;
    return source;
}

namespace {

/// Updates one texture after its picture is complete.
void upload(const RadarDisplay& display, oa_ref32 texture) {
    if (!display.upload)
        not_implemented("upload radar texture");
    display.upload(display.context, texture);
}

} // namespace

oa::present::drawing::RadarViewBox radar_box_at(
    const KingdomsGame& game, const RadarPanel& panel, int32_t view_x, int32_t view_y
) noexcept {
    constexpr int32_t cell_pixels = 16;
    return oa::present::drawing::radar_view_box(
        view_x,
        view_y,
        game.view_columns,
        game.view_rows,
        cell_pixels,
        panel.map_width,
        panel.map_height,
        game.screen_div_x,
        game.screen_div_y,
        panel.x,
        panel.y,
        panel.inset_x,
        panel.inset_y
    );
}

oa::present::drawing::RadarViewBox
radar_camera_box(const KingdomsGame& game, const RadarPanel& panel) noexcept {
    return radar_box_at(game, panel, game.view_x, game.view_y);
}

void render_project_view_to_widget(const KingdomsGame& game, Radar& radar) noexcept {
    auto& panel = radar.blink.panel;
    const auto box = radar_camera_box(game, panel);
    panel.camera_x = box.x;
    panel.camera_y = box.y;
}

present::core::PicturePoint render_project_widget_to_world(
    const KingdomsGame& game, const RadarPanel& panel, present::core::PicturePoint mouse
) noexcept {
    using oa::base::geometry::unproject_view_axis;
    return {
        unproject_view_axis(mouse.x, panel.map_width, game.screen_div_x, panel.x, panel.inset_x),
        unproject_view_axis(mouse.y, panel.map_height, game.screen_div_y, panel.y, panel.inset_y)
    };
}

void radar_fill_mapped(
    const KingdomsGame& game,
    Radar& radar,
    const sim::visibility::SightBuffers& sight,
    const uint8_t* grey,
    const RadarDisplay& display
) {
    if (!radar.blink.mark)
        return;
    radar.blink.mark = 0;
    const auto& panel = radar.blink.panel;
    RadarMinimapContext minimap_context{&game, &radar, &display};
    const auto minimap_source = radar_minimap_source(minimap_context);
    if (panel.map_width > 0 && panel.map_height > 0) {
        const auto seat = game.periodic_seat;
        if (seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT || !sight.grid || !sight.los[seat] || !grey ||
            !display.surface)
            not_implemented("mapped radar picture");
        const auto& target = display.surface(display.context, radar.mapped_surface);
        const auto& source = display.surface(display.context, radar.picture_surface);
        oa::present::drawing::map_radar_picture(
            first_pixel(panel, target, display.pixels),
            target.width,
            first_pixel(panel, source, display.pixels),
            source.width,
            panel.map_width,
            panel.map_height,
            game.map_tiles_x / 2,
            game.map_tiles_y / 2,
            static_cast<uint16_t>(1U << seat),
            minimap_source,
            sight.grid,
            sight.los[seat],
            grey
        );
    }
    upload(display, radar.mapped_texture);
}

namespace {

/// Selects the blip pair. Flight takes precedence over flotation.
std::size_t
marker_style(const Radar& radar, const RadarContacts& contacts, const KingdomsUnit& unit) {
    if (!radar.expanded)
        return 0;
    if (!unit.def || unit.def >= contacts.definitions.size())
        not_implemented("radar unit definition");
    const auto flags = contacts.definitions[unit.def].trait_flags;
    if (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE)
        return (flags & OA_KINGDOMS_TRAIT_BUILDER) ? 3 : 1;
    if (flags & OA_KINGDOMS_TRAIT_CAN_FLY)
        return 4;
    return (flags & OA_KINGDOMS_TRAIT_FLOATER) ? 2 : 0;
}

/// Paints a weapon marker if it belongs to the viewer or is in sight.
void plot_shots(
    const KingdomsGame& game,
    const RadarContacts& contacts,
    const oa::present::drawing::RadarProjection& map,
    present::core::PictureSurface& target,
    const present::core::PictureAccess& access,
    uint8_t colour
) {
    constexpr uint32_t show_on_radar = 0x10;
    const auto viewer = game.periodic_seat;
    for (const auto& shot : contacts.shots) {
        if (!shot.weapon || shot.weapon >= contacts.weapons.size())
            not_implemented("radar weapon");
        if (!(contacts.weapons[shot.weapon].flags & show_on_radar))
            continue;
        if (viewer >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("radar viewer");
        const auto& sight = contacts.sight;
        const KingdomsPoint point{shot.live_x, shot.live_y, shot.live_z};
        if (!sim::visibility::local_seat_sees_point(
                game.players[viewer],
                point,
                contacts.settings,
                sight.grid,
                sight.los[viewer],
                viewer
            ) &&
            shot.owner_byte != viewer)
            continue;
        const auto [x, y] = map.project(point.x, point.y, point.z);
        present::core::render_draw_point(access, target, x, y, colour);
    }
}

constexpr uint8_t kStockDots[oa::present::colour_vision::kPlayerCount] = {
    227, 212, 80, 235, 108, 219, 208, 93, 130, 67
};

/// The ink a seat's dot shows. Colour vision off keeps the stock dot.
uint8_t dot_ink(uint8_t colour) {
    namespace vision = oa::present::colour_vision;
    if (colour >= vision::kPlayerCount || vision::active_mode() == vision::Mode::off)
        return colour < vision::kPlayerCount ? kStockDots[colour] : 0;
    return vision::player_dot(colour);
}

/// Recolours one blip's opaque texels as it is drawn. The map under it stays.
void colour_radar_dot(
    const RadarDisplay& display,
    present::core::PictureSurface& target,
    const RadarMarkers& markers,
    oa_ref32 sequence,
    uint8_t colour,
    int32_t x,
    int32_t y
) {
    namespace vision = oa::present::colour_vision;
    if (vision::active_mode() == vision::Mode::off)
        return;
    const uint8_t ink = dot_ink(colour);
    const present::core::Picture* frame = nullptr;
    if (markers.frame)
        frame = markers.frame(display.context, sequence, colour);
    const auto paint = [&](int32_t column, int32_t row) {
        present::core::render_draw_point(display.pixels, target, column, row, ink);
    };
    bool walked = false;
    if (frame != nullptr && frame->child_count == 0 &&
        frame->encoding == present::core::picture_encoding_pixels && frame->data &&
        display.pixels.resolve) {
        const uint8_t* indices = display.pixels.resolve(display.pixels.context, frame->data);
        if (indices != nullptr) {
            walked = true;
            for (int32_t row = 0; row < frame->height; ++row) {
                for (int32_t column = 0; column < frame->width; ++column) {
                    const uint8_t index = indices
                        [static_cast<std::size_t>(row) * frame->width +
                         static_cast<std::size_t>(column)];
                    if (index == frame->key)
                        continue;
                    paint(x - frame->origin_x + column, y - frame->origin_y + row);
                }
            }
        }
    }
    if (walked)
        return;
    for (int32_t row = -1; row <= 1; ++row)
        for (int32_t column = -1; column <= 1; ++column)
            paint(x + column, y + row);
}

/// Draws the seat's compact marker on the dot while shape cues are on.
void stamp_radar_marker(
    const RadarDisplay& display,
    present::core::PictureSurface& target,
    uint8_t seat,
    uint8_t colour,
    int32_t x,
    int32_t y
) {
    namespace vision = oa::present::colour_vision;
    namespace marks = oa::present::shape_marks;
    if (!vision::shape_cues_active() || seat >= vision::kPlayerCount)
        return;
    const uint8_t ink = dot_ink(colour);
    for (int32_t row = 0; row < marks::kCompactMarkerSide; ++row) {
        for (int32_t column = 0; column < marks::kCompactMarkerSide; ++column) {
            const auto kind = marks::compact_marker_pixel(seat, column, row);
            if (kind != marks::MarkerPixel::shape && kind != marks::MarkerPixel::outline)
                continue;
            present::core::render_draw_point(
                display.pixels,
                target,
                x + column - marks::kCompactMarkerCentre,
                y + row - marks::kCompactMarkerCentre,
                kind == marks::MarkerPixel::shape ? ink : 0
            );
        }
    }
}

} // namespace

void match_plot_visible_units(
    KingdomsGame& game,
    const Radar& radar,
    const RadarContacts& contacts,
    const RadarMarkers& markers
) {
    constexpr uint32_t visible_flag = 0x100;
    const auto& display = markers.display;
    if (!display.surface)
        not_implemented("radar marker surface");
    auto& target = display.surface(display.context, radar.final_surface);
    const auto& settings = contacts.settings;
    const bool reveal = (!settings.mapping_on && !settings.los_on) || contacts.reveal;
    game.plot_count = 0;
    const auto& panel = radar.blink.panel;
    const oa::present::drawing::RadarProjection map{
        panel.map_width,
        panel.map_height,
        game.screen_div_x,
        game.screen_div_y,
        panel.inset_x,
        panel.inset_y,
        panel.x,
        panel.y
    };
    const auto visible = [&](const KingdomsUnit& unit) {
        return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) && (reveal || (unit.flags & visible_flag)) &&
               !unit.carrier;
    };
    const auto position = [](const KingdomsUnit& unit) {
        return KingdomsPoint{unit.pos_x, unit.pos_y, unit.pos_z};
    };
    const auto draw = [&](const KingdomsUnit& unit, int32_t x, int32_t y) {
        const auto style = marker_style(radar, contacts, unit);
        const auto blit = [&](oa_ref32 sequence, int32_t index, bool required) {
            if (!markers.frame)
                not_implemented("radar marker frame");
            const auto* frame = markers.frame(display.context, sequence, index);
            if (!frame) {
                if (required)
                    not_implemented("radar highlight frame");
                return;
            }
            present::core::render_blit_frame_tree(
                target, *frame, x, y, 0, display.pixels, markers.palette, markers.pictures
            );
        };
        if (!unit.attach_extra || radar.blink.toggle) {
            if (unit.seat_byte >= contacts.players.size())
                not_implemented("radar player colour");
            const uint8_t colour = contacts.players[unit.seat_byte].colour;
            blit(radar.blips[style], colour, false);
            colour_radar_dot(display, target, markers, radar.blips[style], colour, x, y);
            stamp_radar_marker(display, target, unit.seat_byte, colour, x, y);
        }
        const auto hover = game.hover_unit;
        if (hover && hover < contacts.units.size() && &unit == &contacts.units[hover])
            blit(radar.highlights[style], 0, true);
    };
    const auto append = [&](const KingdomsUnit& unit, int32_t x, int32_t y) {
        const auto n = static_cast<std::size_t>(game.plot_count);
        if (n >= contacts.plots.size())
            not_implemented("radar plot list full");
        contacts.plots[n] = {unit.slot_index, x, y};
        game.plot_count += 1;
    };
    RadarMinimapContext minimap_context{&game, &radar, &display};
    const auto minimap_source = radar_minimap_source(minimap_context);
    oa::present::drawing::compose_radar_frame(
        minimap_source,
        {display.pixels.pixels(target), target.pitch, target.width, target.height},
        nullptr,
        contacts.units,
        map,
        visible,
        position,
        draw,
        append,
        [&](uint8_t shot) { plot_shots(game, contacts, map, target, display.pixels, shot); }
    );
    if (markers.over)
        markers.over(markers.over_context, target, map);
    upload(display, radar.final_texture);
}

} // namespace oa::kingdoms::ui::hud
