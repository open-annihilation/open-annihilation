// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/world_renderer/world_radar.hpp"

#include "oa/present/blit.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/polygon.hpp"
#include "oa/present/raster.hpp"
#include "oa/present/world_renderer/world_camera.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::present::world_renderer {

namespace {

/// TA uses the whole fitted map, without inside margins.
drawing::RadarProjection projection(const Game& game) noexcept {
    return {
        game.radar_width,
        game.radar_height,
        game.map_pixel_width,
        game.map_pixel_height,
        0,
        0,
        game.radar_offset_x,
        game.radar_offset_y
    };
}

// Picture radius of a map-pixel distance.
int32_t radar_radius(const Game& game, int32_t distance) noexcept {
    return game.radar_width * distance / game.map_pixel_width;
}

// Colour of a player, the frame index of its blip and shot icon.
int32_t player_color(const World& world, uint8_t player) noexcept {
    const Player* record = world_player(&world, player);
    const PlayerSetupInfo* info = record != nullptr ? world_player_info(&world, record) : nullptr;
    return info != nullptr ? info->color : -1;
}

void draw_sensor_rings(
    const Game& game, const UnitDef& def, ::oa::Surface& target, int32_t x, int32_t y
) noexcept {
    const auto sensor = game_ui_color(game, ui_color_sensor_range);
    const auto jammer = game_ui_color(game, ui_color_jammer_range);

    const struct {
        int16_t distance;
        uint8_t color;
    } rings[] = {
        {def.radar_distance, sensor},
        {def.sonar_distance, sensor},
        {def.radar_distance_jam, jammer},
        {def.sonar_distance_jam, jammer},
    };

    for (const auto& ring : rings)
        if (ring.distance != 0)
            ::oa::present::draw_range_ring(
                &target, x, y, radar_radius(game, ring.distance), ring.color
            );
}

void draw_interceptor_rings(
    const World& world,
    const Unit& unit,
    ::oa::Surface& target,
    int32_t x,
    int32_t y,
    bool whole_coverage
) noexcept {
    const Game& game = world.game;
    const auto color = game_ui_color(game, ui_color_interceptor_range);
    const int32_t inset = whole_coverage ? 0 : interceptor_ring_inset;
    for (const UnitWeapon& slot : unit.weapons) {
        const WeaponDef* weapon = world_weapon_def(&world, slot.def);
        if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_INTERCEPTOR) == 0)
            continue;
        const auto radius = radar_radius(game, weapon->coverage - inset);
        if (slot.stockpile == 0)
            ::oa::present::draw_range_ring(&target, x, y, radius, color);
        else
            ::oa::present::draw_dashed_range_ring(
                &target,
                x,
                y,
                radius,
                color,
                interceptor_ring_segments,
                game.radar_blink_flags & radar_flag_blink
            );
    }
}

void draw_projectiles(
    const World& world,
    ::oa::Surface& target,
    const RadarSprites& sprites,
    const RadarContactHost& host,
    uint8_t shot_colour
) noexcept {
    const Game& game = world.game;
    if (world.projectiles == nullptr)
        return;
    const auto viewer = game.viewpoint_player;
    const auto projectile_count = game.projectile_count;
    const auto count =
        std::min(projectile_count, static_cast<int32_t>(world_projectile_capacity(&world)));
    for (int32_t index = 0; index < count; ++index) {
        const Projectile& shot = world.projectiles[index];
        const WeaponDef* weapon = world_weapon_def(&world, shot.def);
        if (weapon == nullptr ||
            (host.projectile_hidden != nullptr && host.projectile_hidden(host.user, shot)))
            continue;
        const auto [x, y] =
            projection(game).project(shot.position.x, shot.position.y, shot.position.z);
        const bool seen =
            host.point_visible != nullptr && host.point_visible(host.user, shot.position);
        if ((weapon->flags & radar_icon_weapon_flags) == 0) {
            if ((weapon->flags & OA_WEAPON_FLAG_NO_RADAR) == 0 &&
                (seen || shot.owner_index == viewer))
                ::oa::present::draw_point(&target, x, y, shot_colour);
            continue;
        }
        const Unit* source = world_unit(&world, shot.source);
        if (seen || (source != nullptr && source->owner_index == viewer))
            ::oa::present::draw_sprite(
                &target,
                ::oa::present::gaf_frame(
                    sprites.weapon_logos, player_color(world, shot.owner_index)
                ),
                x,
                y
            );
    }
}

/// Tells whether a unit's blip shows as the viewer's own: its owner is the
/// viewer or, when allied units are shown, its owner allies the viewer.
bool shown_as_own(const World& world, const Unit& unit, uint8_t viewer, bool allied) noexcept {
    if (!allied)
        return unit.owner_index == viewer;
    const Player* owner = world_unit_owner(&world, &unit);
    return owner != nullptr && viewer < sizeof owner->alliance && owner->alliance[viewer] != 0;
}

} // namespace

void radar_init_surfaces(
    Game& game, RadarSurfaces& surfaces, const RadarSurfaceHost& host
) noexcept {
    if (host.build_picture != nullptr)
        host.build_picture(host.user, surfaces);
    const int32_t width = game.radar_width;
    const int32_t height = game.radar_height;
    if (host.create_surface != nullptr) {
        surfaces.final_image = host.create_surface(host.user, radar_final_name, width, height);
        surfaces.mapped = host.create_surface(host.user, radar_mapped_name, width, height);
    }
    game.radar_picture_rect = {
        game.radar_offset_x,
        game.radar_offset_y,
        width - 1 + game.radar_offset_x,
        height - 1 + game.radar_offset_y,
    };
    game.radar_blink_flags =
        static_cast<uint16_t>(game.radar_blink_flags | radar_flag_mapped_dirty);
    game.radar_blink_countdown = radar_blink_reload;
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags & ~radar_flag_blink);
}

scene::MinimapPicture radar_map_picture(
    const Game& game,
    const RadarPictureSource& map,
    std::vector<uint8_t>& mosaic,
    int32_t width,
    int32_t height
) {
    scene::MinimapPicture picture;
    const int32_t map_w = game.map_pixel_width;
    const int32_t map_h = game.map_pixel_height;
    if (width <= 0 || height <= 0 || map_w <= 0 || map_h <= 0)
        return picture;
    if (map.minimap != nullptr) {
        picture.width = width * 2;
        picture.height = height * 2;
        picture.stride = map.minimap_stride;
        picture.indices = {
            map.minimap,
            static_cast<std::size_t>(picture.stride) *
                    static_cast<std::size_t>(picture.height - 1) +
                static_cast<std::size_t>(picture.width)
        };
        return picture;
    }
    if (map.tile_map == nullptr || map.tile_pixels == nullptr)
        return picture;
    const auto fit = drawing::fit_radar(map_w, map_h, width, height);
    const int32_t mosaic_w = fit.width * 2;
    const int32_t mosaic_h = fit.height * 2;
    mosaic.resize(static_cast<std::size_t>(mosaic_w) * static_cast<std::size_t>(mosaic_h));
    const int32_t tiles_per_row = game.map_width / 2;
    auto out = mosaic.begin();
    for (int32_t y = 0; y < mosaic_h; ++y) {
        const int32_t map_y = map_h * y / mosaic_h;
        for (int32_t x = 0; x < mosaic_w; ++x) {
            const int32_t map_x = map_w * x / mosaic_w;
            int32_t tile =
                map.tile_map
                    [tiles_per_row * (map_y / radar_tile_pixels) + map_x / radar_tile_pixels];
            if (tile >= map.tile_count)
                tile = 0;
            *out++ =
                map.tile_pixels
                    [(tile * radar_tile_pixels + map_y % radar_tile_pixels) * radar_tile_pixels +
                     map_x % radar_tile_pixels];
        }
    }
    picture.width = mosaic_w;
    picture.height = mosaic_h;
    picture.stride = mosaic_w;
    picture.indices = mosaic;
    return picture;
}

void radar_build_picture(
    Game& game,
    RadarSurfaces& surfaces,
    const scene::MinimapSource& minimap,
    const ::oa::present::DisplayContext* display,
    const RadarSurfaceHost& host
) noexcept {
    const int32_t map_w = game.map_pixel_width;
    const int32_t map_h = game.map_pixel_height;
    if (map_w <= 0 || map_h <= 0 || host.create_surface == nullptr)
        return;
    // The halving takes the picture's own size, so the size fitted is not needed.
    const auto halve = [&](const scene::MinimapPicture& picture,
                           const drawing::RadarFit&,
                           const drawing::RadarFit& fit) {
        surfaces.picture =
            host.create_surface(host.user, radar_picture_name, fit.width, fit.height);
        if (surfaces.picture == nullptr || display == nullptr || picture.indices.empty())
            return;
        Sprite halved{};
        ::oa::present::sprite_from_surface(halved, *surfaces.picture);
        // The halving steps rows by the sprite's width.
        Sprite doubled{};
        doubled.width = static_cast<uint16_t>(picture.stride);
        doubled.height = static_cast<uint16_t>(picture.height);
        doubled.data = const_cast<uint8_t*>(picture.indices.data());
        ::oa::present::blend_downsample_sprite(*display, doubled, halved);
    };
    const auto fit = drawing::place_radar_picture(
        minimap, map_w, map_h, radar_picture_size, radar_picture_size, halve
    );
    game.radar_offset_x = static_cast<int16_t>(fit.x);
    game.radar_offset_y = static_cast<int16_t>(fit.y);
    game.radar_width = static_cast<int16_t>(fit.width);
    game.radar_height = static_cast<int16_t>(fit.height);
}

void radar_free_surfaces(RadarSurfaces& surfaces, const RadarSurfaceHost& host) noexcept {
    if (host.free_surface != nullptr) {
        drawing::release_radar_surfaces(
            surfaces.picture, surfaces.mapped, surfaces.final_image, [&](auto* surface) {
                host.free_surface(host.user, surface);
            }
        );
    }
    surfaces.picture = nullptr;
    surfaces.mapped = nullptr;
    surfaces.final_image = nullptr;
}

void radar_read_sight(
    const sim::visibility_state::PlayerSightGrid& sight,
    uint8_t viewer,
    std::span<const uint16_t> coverage,
    scene::FogOptions options,
    uint16_t explored_bit,
    int32_t grid_width,
    int32_t grid_height,
    std::vector<uint16_t>& sight_bits,
    std::vector<uint8_t>& covered
) {
    const auto cells = static_cast<std::size_t>(std::max(grid_width, 0)) *
                       static_cast<std::size_t>(std::max(grid_height, 0));
    sight_bits.assign(cells, options.mapping ? uint16_t{0} : explored_bit);
    const bool greys = scene::view_greys(options);
    covered.assign(cells, greys ? uint8_t{0} : uint8_t{1});
    if ((!options.mapping && !options.line_of_sight) || sight.width <= 0 || sight.height <= 0)
        return;
    // The viewer's mapped bit, and those of the players whose ground it is shown.
    const auto own_bit = static_cast<uint16_t>(1U << (viewer & 0x1fU));
    const auto viewer_bit = static_cast<uint16_t>(own_bit | options.shared_mapped);
    for (int32_t row = 0; row < grid_height; ++row) {
        const auto sight_row =
            static_cast<std::size_t>(static_cast<int64_t>(row) * sight.height / grid_height);
        for (int32_t column = 0; column < grid_width; ++column) {
            const auto sight_column =
                static_cast<std::size_t>(static_cast<int64_t>(column) * sight.width / grid_width);
            const auto index = sight_row * static_cast<std::size_t>(sight.width) + sight_column;
            const auto cell = static_cast<std::size_t>(row) * static_cast<std::size_t>(grid_width) +
                              static_cast<std::size_t>(column);
            if (options.mapping && index < sight.player_bits.size() &&
                (sight.player_bits[index] & viewer_bit) != 0)
                sight_bits[cell] = explored_bit;
            if (greys &&
                scene::cell_shown_in_sight(
                    index < coverage.size() ? coverage[index] : uint16_t{0},
                    index < sight.player_bits.size() ? sight.player_bits[index] : uint16_t{0},
                    own_bit,
                    options
                ))
                covered[cell] = 1;
        }
    }
}

void radar_fill_mapped(
    Game& game,
    const RadarSurfaces& surfaces,
    const RadarMapInputs& inputs,
    const scene::MinimapSource& minimap_source
) noexcept {
    if ((game.radar_blink_flags & radar_flag_mapped_dirty) == 0)
        return;
    game.radar_blink_flags =
        static_cast<uint16_t>(game.radar_blink_flags & ~radar_flag_mapped_dirty);
    if (surfaces.mapped == nullptr || surfaces.picture == nullptr || inputs.sight_grid == nullptr ||
        inputs.coverage == nullptr || inputs.gray_table == nullptr)
        return;
    const auto viewer_bit = static_cast<uint16_t>(1U << (game.viewpoint_player & 0x1f));
    drawing::map_radar_picture(
        surfaces.mapped->pixels,
        game.radar_width,
        surfaces.picture->pixels,
        game.radar_width,
        game.radar_width,
        game.radar_height,
        game.map_width / 2,
        game.map_height / 2,
        viewer_bit,
        minimap_source,
        inputs.sight_grid,
        inputs.coverage,
        inputs.gray_table
    );
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags | radar_flag_redraw);
}

uint32_t radar_compose_final(
    World& world,
    const RadarSurfaces& surfaces,
    const RadarSprites& sprites,
    const RadarContactHost& host,
    std::span<RadarHotUnit> hot_units,
    const scene::MinimapSource& minimap_source,
    bool whole_coverage
) noexcept {
    Game& game = world.game;
    uint32_t listed = 0;
    if (surfaces.final_image == nullptr || surfaces.mapped == nullptr ||
        game.map_pixel_width == 0 || game.map_pixel_height == 0)
        return listed;
    ::oa::Surface& target = *surfaces.final_image;
    const auto full_radar = (game.console_flags & console_flag_full_radar) != 0;
    const bool limited = (game.visibility_flags & visibility_flags_radar_limited) != 0;
    const auto viewer = game.viewpoint_player;
    const bool blink = (game.radar_blink_flags & radar_flag_blink) != 0;
    const auto visible = [&](const Unit& unit) {
        return unit.type_index != 0 &&
               (full_radar || !limited || (unit.flags & radar_contact_flags) != 0 ||
                shown_as_own(world, unit, viewer, host.allied_units_shown));
    };
    const auto draw = [&](const Unit& unit, int32_t x, int32_t y) {
        // A unit hit in the last few seconds flashes between its player's
        // blip and the bright one the unit under the cursor takes. 3.1c drew
        // nothing in place of the bright blip, which in a large battle took
        // most of a fighting army off the minimap at every other blink.
        const ::oa::Sprite* blip =
            ::oa::present::gaf_frame(sprites.unit_logos, player_color(world, unit.owner_index));
        if (unit.damage_countdown != 0 && !blink)
            if (const ::oa::Sprite* bright = ::oa::present::gaf_frame(sprites.cursor_logo, 0))
                blip = bright;
        ::oa::present::draw_sprite(&target, blip, x, y);
        if (unit.id == game.cursor_unit_id)
            ::oa::present::draw_sprite(
                &target, ::oa::present::gaf_frame(sprites.cursor_logo, 0), x, y
            );
        const UnitDef* def = world_unit_def_of(&world, &unit);
        if ((unit.flags & OA_UNIT_FLAG_SELECTED) != 0 && def != nullptr) {
            if ((unit.state_flags & OA_UNIT_STATE_ACTIVE) != 0 ||
                (def->abilities & OA_UNIT_DEF_ABILITY_ON_OFFABLE) == 0)
                draw_sensor_rings(game, *def, target, x, y);
            if ((def->flags & OA_UNIT_DEF_FLAG_ANTI_WEAPONS) != 0)
                draw_interceptor_rings(world, unit, target, x, y, whole_coverage);
        }
    };
    const auto append = [&](const Unit& unit, int32_t x, int32_t y) {
        if (listed < hot_units.size())
            hot_units[listed++] = {unit.id, x, y};
    };
    const drawing::Plane<uint8_t> target_plane{
        target.pixels, target.pitch, target.width, target.height
    };
    const drawing::Plane<uint8_t> mapped_plane{
        surfaces.mapped->pixels,
        surfaces.mapped->pitch,
        surfaces.mapped->width,
        surfaces.mapped->height
    };
    drawing::compose_radar_frame(
        minimap_source,
        target_plane,
        &mapped_plane,
        std::span<const Unit>{world.units, world.unit_slot_count},
        projection(game),
        visible,
        [](const Unit& unit) { return unit.position; },
        draw,
        append,
        [&](uint8_t shot_colour) { draw_projectiles(world, target, sprites, host, shot_colour); }
    );
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags | radar_flag_redraw);
    return listed;
}

void radar_draw(
    Game& game,
    const RadarSurfaces& surfaces,
    ::oa::Surface& target,
    const scene::MinimapSource& minimap_source,
    const drawing::RadarOutline* turned
) noexcept {
    if ((game.radar_blink_flags & radar_flag_redraw) == 0)
        return;
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags & ~radar_flag_redraw);
    if (surfaces.final_image == nullptr)
        return;
    ::oa::present::blit_surface(
        &target, surfaces.final_image, game.radar_offset_x, game.radar_offset_y
    );
    if (turned != nullptr) {
        for (std::size_t i = 0; i < turned->count; ++i) {
            const auto& from = turned->points[i];
            const auto& to = turned->points[(i + 1) % turned->count];
            ::oa::present::draw_clipped_line(
                &target, from.x, from.y, to.x, to.y, minimap_source.shot
            );
        }
        return;
    }
    // A view past the map's edges, or wider than the map, is marked as far
    // as the radar's picture reaches.
    Rect32 marked = game.radar_view_rect;
    const int32_t left = game.radar_offset_x;
    const int32_t top = game.radar_offset_y;
    const int32_t right = left + std::max<int32_t>(game.radar_width, 1) - 1;
    const int32_t bottom = top + std::max<int32_t>(game.radar_height, 1) - 1;
    marked.x1 = std::clamp(marked.x1, left, right);
    marked.x2 = std::clamp(marked.x2, left, right);
    marked.y1 = std::clamp(marked.y1, top, bottom);
    marked.y2 = std::clamp(marked.y2, top, bottom);
    ::oa::present::draw_rect_outline(&target, marked, minimap_source.shot);
}

void radar_step_blink(Game& game) noexcept {
    if (game.radar_blink_countdown > 0) {
        game.radar_blink_countdown = static_cast<int16_t>(game.radar_blink_countdown - 1);
        return;
    }
    game.radar_blink_countdown = radar_blink_reload;
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags ^ radar_flag_blink);
}

} // namespace oa::present::world_renderer
