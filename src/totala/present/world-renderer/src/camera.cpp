// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/present/drawing/radar.hpp"
#include "oa/core/map_plot.h"

#include <cstdint>
#include <utility>

namespace oa::present::world_renderer {
namespace {

int32_t camera_x(const Game& game) noexcept {
    return static_cast<int32_t>(game.camera_x);
}

int32_t camera_y(const Game& game) noexcept {
    return static_cast<int32_t>(game.camera_y);
}

void set_camera_x(Game& game, int32_t v) noexcept {
    game.camera_x = static_cast<uint32_t>(v);
}

void set_camera_y(Game& game, int32_t v) noexcept {
    game.camera_y = static_cast<uint32_t>(v);
}

void mark_radar_redraw(Game& game) noexcept {
    game.radar_blink_flags = static_cast<uint16_t>(game.radar_blink_flags | radar_flag_redraw);
}

void invalidate_fog_mask(Game& game) noexcept {
    game.visibility_flags =
        static_cast<uint8_t>(game.visibility_flags & ~visibility_flag_fog_mask_current);
}

// Map pixel of a view dimension halved with C truncation.
int32_t half_view_width(const Game& game) noexcept {
    return game.viewport_width / 2;
}

int32_t half_view_height(const Game& game) noexcept {
    return game.viewport_height / 2;
}

// Clears the follow point countdown, the follow unit and the follow target.
void clear_follow(Game& game) noexcept {
    base::geometry::clear_view_focus([&](int16_t ticks, oa_ref32 unit, oa_ref32 object) {
        game.follow_point_ticks = ticks;
        game.follow_unit = unit;
        game.follow_target = object;
    });
}

} // namespace

uint8_t game_ui_color(const Game& game, int32_t index) noexcept {
    return game.ui_colors[index & 0xf];
}

void camera_stop_follow(Game& game) noexcept {
    clear_follow(game);
}

void camera_clamp_position(Game& game) noexcept {
    using base::geometry::clamp_view_axis;
    set_camera_x(game, clamp_view_axis(camera_x(game), game.map_pixel_width, game.viewport_width));
    set_camera_y(
        game, clamp_view_axis(camera_y(game), game.map_pixel_height, game.viewport_height)
    );
    Rect32 rect = game.radar_view_rect;
    if (radar_view_rect(game, rect))
        game.radar_view_rect = rect;
}

void camera_clamp_target(Game& game) noexcept {
    using base::geometry::clamp_view_axis;
    game.camera_target_x =
        clamp_view_axis(game.camera_target_x, game.map_pixel_width, game.viewport_width);
    game.camera_target_y =
        clamp_view_axis(game.camera_target_y, game.map_pixel_height, game.viewport_height);
}

void camera_set_position(Game& game, int32_t x, int32_t y, int32_t glide) noexcept {
    const auto move = [](Game& match, int32_t column, int32_t row) {
        set_camera_x(match, column);
        set_camera_y(match, row);
        mark_radar_redraw(match);
        camera_clamp_position(match);
        return std::pair{camera_x(match), camera_y(match)};
    };
    const auto target = [](Game& match, int32_t column, int32_t row) {
        match.camera_target_x = column;
        match.camera_target_y = row;
    };
    base::geometry::set_view_or_target(game, x, y, glide, move, target, camera_clamp_target);
    invalidate_fog_mask(game);
}

void camera_shake(Game& game, const RandomSource& random) noexcept {
    const uint8_t flags = game.camera_flags;
    if ((flags & camera_flag_shake) == 0)
        return;
    base::geometry::shake_view(
        game,
        game.shake_amplitude_x,
        game.shake_amplitude_y,
        random_range,
        [&] { game.camera_flags = static_cast<uint8_t>(flags & ~camera_flag_shake); },
        [&] { return random.next ? random.next(random.user) : 0; },
        [&](int32_t x, int32_t y) {
            game.camera_x += static_cast<uint32_t>(x);
            game.camera_y += static_cast<uint32_t>(y);
        }
    );
}

int32_t world_screen_x(const FixedVec3& position) noexcept {
    return base::geometry::view_pixel(position.x);
}

int32_t world_screen_y(const FixedVec3& position) noexcept {
    return base::geometry::view_row(position.y, position.z);
}

void camera_center(Game& game, int32_t x, int32_t y, int32_t glide) noexcept {
    camera_set_position(game, x - half_view_width(game), y - half_view_height(game), glide);
}

void camera_center_on_position(Game& game, const FixedVec3& position, int32_t glide) noexcept {
    camera_set_position(
        game,
        world_screen_x(position) - half_view_width(game),
        world_screen_y(position) - half_view_height(game),
        glide
    );
}

void camera_tick(Game& game, const CameraFollow& follow, const RandomSource& random) noexcept {
    using base::geometry::glide_axis;
    const auto hold = [&](int16_t ticks) {
        game.follow_point_ticks = ticks;
        const FixedVec3 point = game.follow_point;
        camera_center_on_position(game, point, 1);
    };
    const auto track = [&](oa_ref32) {
        if (follow.target)
            camera_center_on_position(game, *follow.target, 1);
    };
    const auto follow_unit = [&](oa_ref32) {
        if (!follow.unit || !(follow.unit->flags & OA_UNIT_FLAG_LIVE))
            return false;
        const FixedVec3 point = follow.unit->position;
        camera_center_on_position(game, point, 1);
        return true;
    };
    base::geometry::follow_view(
        game.follow_point_ticks,
        game.follow_target,
        game.follow_unit,
        hold,
        track,
        follow_unit,
        [&] { clear_follow(game); }
    );

    if (camera_x(game) != game.camera_target_x) {
        mark_radar_redraw(game);
        invalidate_fog_mask(game);
        set_camera_x(game, glide_axis(camera_x(game), game.camera_target_x, camera_glide_max_step));
    }
    if (camera_y(game) != game.camera_target_y) {
        mark_radar_redraw(game);
        invalidate_fog_mask(game);
        set_camera_y(game, glide_axis(camera_y(game), game.camera_target_y, camera_glide_max_step));
    }
    camera_shake(game, random);
    camera_clamp_position(game);
}

void mouse_look_begin(Game& game, const CursorSink& cursor) noexcept {
    clear_follow(game);
    if (cursor.poll != nullptr)
        cursor.poll(cursor.user, game);
    game.mouse_look_active = 1;
    for (int32_t word = 0; word < pointer_state_words; ++word)
        game.saved_pointer_state[word] = game.pointer_state[word];
    game.mouse_look_cell_x = camera_x(game) / OA_MAP_CELL_PIXELS;
    game.mouse_look_cell_y = camera_y(game) / OA_MAP_CELL_PIXELS;
    const auto width = cursor.screen_width != nullptr ? cursor.screen_width(cursor.user) : 0;
    game.mouse_look_anchor_x = width / 2;
    const auto height = cursor.screen_height != nullptr ? cursor.screen_height(cursor.user) : 0;
    game.mouse_look_anchor_y = height / 2;
    if (cursor.set_position != nullptr)
        cursor.set_position(cursor.user, width / 2, height / 2);
}

void mouse_look_end(Game& game, const CursorSink& cursor) noexcept {
    game.mouse_look_active = 0;
    if (cursor.set_position != nullptr)
        cursor.set_position(
            cursor.user,
            static_cast<int32_t>(game.saved_pointer_state[0]),
            static_cast<int32_t>(game.saved_pointer_state[1])
        );
    if (cursor.draw != nullptr)
        cursor.draw(cursor.user);
}

void mouse_look_update(Game& game, const CursorSink& cursor) noexcept {
    int32_t state[pointer_state_words];
    for (int32_t word = 0; word < pointer_state_words; ++word)
        state[word] = static_cast<int32_t>(game.pointer_state[word]);
    const int32_t anchor_x = game.mouse_look_anchor_x;
    const int32_t anchor_y = game.mouse_look_anchor_y;
    camera_set_position(
        game,
        ((state[0] - anchor_x) / mouse_look_pixels_per_cell + game.mouse_look_cell_x) *
            OA_MAP_CELL_PIXELS,
        ((state[1] - anchor_y) / mouse_look_pixels_per_cell + game.mouse_look_cell_y) *
            OA_MAP_CELL_PIXELS,
        0
    );
    game.mouse_look_cell_x = camera_x(game) / OA_MAP_CELL_PIXELS;
    game.mouse_look_cell_y = camera_y(game) / OA_MAP_CELL_PIXELS;
    if (cursor.set_position != nullptr)
        cursor.set_position(cursor.user, anchor_x, anchor_y);
    if ((static_cast<uint32_t>(state[2]) & pointer_button_look) == 0)
        mouse_look_end(game, cursor);
}

void camera_to_start_entry(Game& game, const StartEntry* entries, int32_t count) noexcept {
    base::geometry::camera_to_start_entry(
        entries,
        count,
        game.viewport_width,
        game.viewport_height,
        [](const StartEntry& entry) { return entry.index; },
        [](const StartEntry& entry) { return entry.y; },
        [&](int32_t x, int32_t y, int32_t glide) { camera_set_position(game, x, y, glide); }
    );
}

void camera_store_slot(Game& game, int32_t slot) noexcept {
    oa::base::geometry::store_camera_slot(game, slot, camera_x(game), camera_y(game));
}

void camera_recall_slot(Game& game, int32_t slot) noexcept {
    oa::base::geometry::recall_camera_slot(
        game,
        slot,
        [&] { clear_follow(game); },
        [&](int32_t x, int32_t y, int32_t glide) { camera_set_position(game, x, y, glide); }
    );
}

bool radar_view_rect(const Game& game, Rect32& rect) noexcept {
    const int32_t map_w = game.map_pixel_width;
    const int32_t map_h = game.map_pixel_height;
    if (map_w == 0 || map_h == 0)
        return false;
    const int32_t radar_w = game.radar_width;
    const int32_t radar_h = game.radar_height;
    // The shared fitted-picture projection; this game's rectangle is
    // inclusive, so its far edge is one pixel inside the span.
    const auto box = drawing::radar_view_box(
        camera_x(game),
        camera_y(game),
        game.view_cells_width,
        game.view_cells_height,
        OA_MAP_CELL_PIXELS,
        radar_w,
        radar_h,
        map_w,
        map_h,
        game.radar_offset_x,
        game.radar_offset_y
    );
    rect.x1 = box.x;
    rect.y1 = box.y;
    rect.x2 = box.x + box.width - 1;
    rect.y2 = box.y + box.height - 1;
    return true;
}

void project_unit_to_screen(
    const Game& game, const FixedVec3& position, int32_t& x, int32_t& y
) noexcept {
    using oa::base::game_math::signed_high_word;
    const int32_t cam_x = static_cast<int16_t>(game.camera_x);
    const int32_t cam_y = static_cast<int16_t>(game.camera_y);
    x = signed_high_word(position.x) - cam_x + battlefield_origin_x;
    y = signed_high_word(position.z) - cam_y - (signed_high_word(position.y) >> 1) +
        battlefield_origin_y;
}

} // namespace oa::present::world_renderer
