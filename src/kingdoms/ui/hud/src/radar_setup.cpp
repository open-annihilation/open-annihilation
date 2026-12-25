// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_setup.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/core/render_core_14.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/present/drawing/radar.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::hud {

namespace {
/// Fits the camera marker to the current map image.
void project_camera(const KingdomsGame& game, Radar& radar) {
    auto& panel = radar.blink.panel;
    const auto box = radar_camera_box(game, panel);
    panel.camera_x = box.x;
    panel.camera_y = box.y;
    panel.camera_width = box.width;
    panel.camera_height = box.height;
}

/// Recomputes the display rectangles through the active renderer.
void resize_panel(Radar& radar, const RadarLoad& load) {
    if (!load.rectangles)
        not_implemented("radar layout");
    load.rectangles(load.context, radar);
}
} // namespace

void prime_chapter_minimap(std::span<uint8_t> pixels) noexcept {
    // The small map reuses the chapter picture decoder's workspace. Palette
    // index zero leaves the destination intact, showing bytes of the four
    // JPEG colour tables. Rebuild those values in the 32-bit layout, leaving
    // unrelated storage (including old pointers) clear.
    constexpr std::size_t table_start = 3956;
    constexpr int32_t samples = 256, centre = samples / 2;
    constexpr int shift = 16;
    constexpr int32_t half = 1 << (shift - 1);
    constexpr int32_t red_cr = 91881, blue_cb = 116130, green_cr = -46802, green_cb = -22554;
    constexpr std::size_t stride = samples * sizeof(uint32_t);
    if (pixels.size() < table_start + 4 * stride)
        return;
    auto* out = pixels.data() + table_start;
    for (int32_t value = -centre; value < centre; ++value, out += sizeof(uint32_t)) {
        using oa::base::bytes::store_le32;
        store_le32(out, static_cast<uint32_t>((red_cr * value + half) >> shift));
        store_le32(out + stride, static_cast<uint32_t>((blue_cb * value + half) >> shift));
        store_le32(out + 2 * stride, static_cast<uint32_t>(green_cr * value));
        store_le32(out + 3 * stride, static_cast<uint32_t>(green_cb * value + half));
    }
}

void set_radar_expanded(
    const KingdomsGame& game, Radar& radar, uint8_t expanded, const RadarLayout& layout
) {
    if (expanded == radar.expanded)
        return;
    const auto& load = layout.load;
    if (!layout.cancel_drag || !load.pictures || !layout.mapped || !layout.markers)
        not_implemented("radar mode change");
    layout.cancel_drag(load.context);
    radar.expanded = expanded;
    resize_panel(radar, load);
    load.pictures(load.context, radar);
    layout.mapped(load.context, radar.blink);
    layout.markers(load.context, radar.blink);
    project_camera(game, radar);
}

void render_set_radar_view_mode(const KingdomsGame& game, Radar& radar, const RadarLayout& layout) {
    if (!radar.expanded) {
        resize_panel(radar, layout.load);
        return;
    }
    radar.expanded = 0;
    set_radar_expanded(game, radar, 1, layout);
}

void render_radar_rectangles(
    const KingdomsGame& game,
    Radar& radar,
    int32_t window_width,
    int32_t window_height,
    const present::core::HandlerDrawHooks& draw
) {
    auto& panel = radar.blink.panel;
    const auto width = static_cast<uint32_t>(window_width);
    const auto height = static_cast<uint32_t>(window_height);
    panel.frame_x = static_cast<int32_t>(width - 127u);
    panel.frame_y = 1;
    panel.frame_width = 126;
    panel.frame_height = 126;
    panel.x = radar.expanded ? 0 : panel.frame_x;
    panel.y = radar.expanded ? 0 : panel.frame_y;
    panel.width = radar.expanded ? static_cast<int32_t>(width - 128u) : panel.frame_width;
    panel.height = radar.expanded ? static_cast<int32_t>(height - 48u) : panel.frame_height;
    int32_t tile_width{};
    int32_t tile_height{};
    present::core::render_round_surface_extent(
        draw, panel.width, panel.height, tile_width, tile_height
    );
    panel.tile_width = std::min(tile_width, 512);
    panel.tile_height = std::min(tile_height, 512);

    project_camera(game, radar);
}

namespace {
namespace core = oa::kingdoms::present::core;
namespace drawing = oa::present::drawing;

/// Checks all renderer services before taking a reference.
auto lock_radar(const core::HandlerDrawHooks& draw) {
    if (!draw.holder || !draw.acquire || !draw.leave)
        not_implemented("radar renderer");
    return core::DrawingLock(draw, not_implemented);
}

/// Allocates the header and pixels, then records the surface in the display's store.
oa_ref32 make_image(const RadarSetup& setup, const char* label, int32_t width, int32_t height) {
    const auto& access = setup.display.pixels;
    auto* surface =
        core::create_surface(label, width, height, access, setup.allocate, setup.display.context);
    if (!surface)
        not_implemented("radar image allocation");
    return access.refer(access.context, surface);
}

/// Resolves one of this widget's owned memory surfaces.
core::PictureSurface& image(const RadarDisplay& display, oa_ref32 slot) {
    if (!slot || !display.surface)
        not_implemented("radar surface");
    return display.surface(display.context, slot);
}

/// Draws the map's picture centred in the panel through the game's picture draw.
drawing::RadarFit blit_radar_picture(
    const KingdomsGame& game,
    const RadarPanel& panel,
    core::PictureSurface& target,
    const oa::present::scene::MinimapSource& source,
    const RadarSetup& setup
) {
    const auto& pixels = setup.display.pixels;
    const auto scale = [&](const oa::present::scene::MinimapPicture& map,
                           const drawing::RadarFit& shown,
                           const drawing::RadarFit& fit) {
        (void)core::render_fill_surface(pixels, target, source.empty);
        if (map.indices.empty() || !setup.blit || !pixels.refer)
            not_implemented("scaled radar map");
        core::Picture picture{};
        picture.width = static_cast<uint16_t>(map.width);
        picture.height = static_cast<uint16_t>(map.height);
        picture.data = pixels.refer(pixels.context, map.indices.data());
        setup.blit(
            setup.display.context,
            target,
            picture,
            fit.x,
            fit.y,
            static_cast<double>(fit.width) / shown.width,
            static_cast<double>(fit.height) / shown.height,
            pixels
        );
    };
    return drawing::place_radar_picture(
        source, game.screen_div_x, game.screen_div_y, panel.width, panel.height, scale
    );
}

/// Stores the fitted map after the draw, leaving the camera marker unchanged.
void fit_radar_picture(RadarPanel& panel, drawing::RadarFit fit) noexcept {
    panel.inset_x = fit.x;
    panel.inset_y = fit.y;
    panel.map_width = fit.width;
    panel.map_height = fit.height;
}
} // namespace

void release_radar_pictures(Radar& radar, const RadarSetup& setup) {
    const auto& draw = setup.draw;
    const auto lock = lock_radar(draw);
    const auto device = lock.device;
    const auto release = [&](oa_ref32 texture) {
        if (texture) {
            if (!draw.release_surface)
                not_implemented("release radar texture");
            draw.release_surface(draw.context, device, texture);
        }
        return texture;
    };
    radar.mapped_texture = release(radar.mapped_texture);
    radar.final_texture = release(radar.final_texture);
    drawing::release_radar_surfaces(
        radar.picture_surface, radar.mapped_surface, radar.final_surface, [&](oa_ref32 slot) {
            if (slot)
                (void)core::release_picture_surface(&image(setup.display, slot));
        }
    );
    radar.picture_surface = 0;
    radar.mapped_surface = 0;
    radar.final_surface = 0;
}

void render_size_radar_pictures(const KingdomsGame& game, Radar& radar, const RadarSetup& setup) {
    release_radar_pictures(radar, setup);
    auto& panel = radar.blink.panel;
    const bool tiled = panel.width > panel.tile_width || panel.height > panel.tile_height;
    const int32_t width = tiled ? panel.width : panel.tile_width;
    const int32_t height = tiled ? panel.height : panel.tile_height;
    radar.picture_surface = make_image(setup, "RADAR_PICTURE", width, height);
    radar.final_surface = make_image(setup, "RADAR FINAL", width, height);
    radar.mapped_surface = make_image(setup, "RADAR MAPPED", width, height);

    if (!setup.picture)
        not_implemented("radar picture lookup");
    const auto& display = setup.display;
    RadarMinimapContext minimap_context{&game, &radar, &display, setup.picture, display.context};
    const auto minimap_source = radar_minimap_source(minimap_context);
    auto& picture = image(display, radar.picture_surface);
    const auto fit = blit_radar_picture(game, panel, picture, minimap_source, setup);
    fit_radar_picture(panel, fit);
    auto& mapped = image(display, radar.mapped_surface);
    (void)core::render_fill_surface(display.pixels, mapped, minimap_source.empty);
    auto& final_image = image(display, radar.final_surface);
    (void)core::render_fill_surface(display.pixels, final_image, minimap_source.empty);

    const auto& draw = setup.draw;
    const auto lock = lock_radar(draw);
    const auto device = lock.device;
    if (!setup.set_key || !draw.set_state || !setup.texture || !setup.tiles)
        not_implemented("radar texture setup");
    setup.set_key(display.context, device, minimap_source.empty);
    draw.set_state(draw.context, device, 8);
    const auto texture = [&](oa_ref32 pixels, oa_ref32 palette) {
        return setup.texture(
            display.context,
            device,
            6,
            panel.tile_width,
            panel.tile_height,
            tiled ? game.radar_tile_pixels : pixels,
            palette
        );
    };
    const auto& tiles = setup.tiles(display.context, game.terrain_tile_set);
    radar.mapped_texture = texture(mapped.pixels, tiles.palette);
    radar.final_texture = texture(final_image.pixels, game.fx_pcx);
    radar.blink.mark = 1;
}

} // namespace oa::kingdoms::ui::hud
