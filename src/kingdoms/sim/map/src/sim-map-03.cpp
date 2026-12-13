// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap picture, the view point shifted by half the map, and the match
// record created for a new game.

#include "oa/kingdoms/sim/map/minimap.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace oa::kingdoms::sim::map {
namespace {

namespace math = oa::base::game_math;
using visibility::Shroud;
using visibility::ShroudCorner;

/// Pixels per sight cell.
constexpr int32_t cell_pixels = 32;

/// Added to the view's vertical position before the window is measured.
constexpr int32_t view_bias = 0x40;

/// Cells pulled back from the raw window, and cells added past its far edge.
constexpr int32_t window_back = 1;
constexpr int32_t window_pad = 2;

/// Cells kept off the far edge of the tile map. Half the tile count, then this.
constexpr int32_t window_limit_back = 2;

/// Bytes of one row in the sight-class table, and the whole table.
constexpr int32_t tile_row_bytes = 0x40;
constexpr int32_t tile_table_bytes = 0x1000;

/// Bytes of one texel row, where a blended row begins, and the copied band.
constexpr int32_t texel_row_bytes = 0x200;
constexpr int32_t texel_row_origin = 0x304;
constexpr int32_t copied_row = 0x100;
constexpr int32_t saved_row = 0x200;

/// Added to the row width to reach the right-hand texel of a blended row.
constexpr int32_t right_edge_bias = 0x2fe;

/// Quads along one edge of the minimap, and the last border index that still moves.
constexpr int32_t grid_edge = 6;
constexpr int32_t border_last = 5;

/// Seat records prepared for a new match.
constexpr int32_t seat_count = 11;

/// Bytes of one match record, the size asked of the zeroed tail.
constexpr uint32_t match_record_bytes = 0x19f98;

/// Sight classes written into the tile table.
constexpr uint8_t mark_unseen = 0xf0;
constexpr uint8_t mark_explored = 0x8f;
constexpr uint8_t mark_visible = 0x0f;

/// Weights of the four sight bytes, and the divisor applied to each nibble.
constexpr int32_t weight_first = 0x13;
constexpr int32_t weight_second = 5;
constexpr int32_t weight_third = 5;
constexpr int32_t weight_fourth = 3;
constexpr int32_t weight_divisor = 32;

/// Low eight bits of a sight byte, and the shift from one nibble to the next.
constexpr int32_t byte_mask = 0xff;
constexpr int32_t nibble_shift = 4;
constexpr int32_t nibble_mask = 0xf;

/// How the high nibble is placed in front of the low nibble, three times.
constexpr int32_t pack_shift = 4;
constexpr int32_t pack_times = 3;

/// One sixth, as carried for the quad weights. Not computed as a division.
constexpr uint32_t sixth_bits = 0x3e2aaaabu;

/// One texel per 2048 world units.
constexpr uint32_t texel_scale_bits = 0x3a000000u;

/// Radians of one world unit inside the wave.
constexpr float cell_radians = 0.03125f;

/// The wave product is lifted from -1..1 into 0..1 with these two factors.
constexpr double wave_one = 1.0;
constexpr double wave_half = 0.5;

/// Added to the time before the third sine of a position offset.
constexpr uint64_t wave_shift_bits = 0x3ff3333333333333ull;

/// High byte kept in front of the red channel.
constexpr uint32_t tint_high = 0xffffff00u;

/// Divisor that takes half of a map origin, toward zero.
constexpr int32_t half_divisor = 2;

/// Pass values that bracket the textured quads.
constexpr int32_t pass_begin = 7;
constexpr int32_t pass_end = 4;

/// Draw kind and corner count of one minimap quad.
constexpr int32_t draw_kind = 6;
constexpr int32_t draw_count = 4;

/// Device states stored around the draw, and the values paired with them.
constexpr int32_t state_blend = 0x11;
constexpr int32_t state_blend_clear = 2;
constexpr int32_t state_blend_set = 1;
constexpr int32_t state_source = 0x15;
constexpr int32_t state_source_value = 2;
constexpr int32_t state_alpha = 0x1b;
constexpr int32_t state_alpha_value = 1;
constexpr int32_t state_address_u = 0x13;
constexpr int32_t state_address_u_value = 5;
constexpr int32_t state_address_v = 0x14;
constexpr int32_t state_address_v_value = 6;
constexpr int32_t state_mag = 0x2c;
constexpr int32_t state_min = 0x2d;
constexpr int32_t state_filter_linear = 3;
constexpr int32_t state_filter_point = 1;
constexpr int32_t state_texture = 1;
constexpr int32_t state_blend_done = 1;

static_assert(OA_KINGDOMS_PLAYER_RECORD_COUNT == seat_count);
static_assert(minimap_picture_bytes == 0x8000);
static_assert(sizeof(KingdomsGame) == match_record_bytes);

[[noreturn]] void not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

[[nodiscard]] int32_t whole_bits(float value) noexcept {
    int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

[[nodiscard]] float float_bits(uint32_t bits) noexcept {
    float value = 0.f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

[[nodiscard]] double wave_shift() noexcept {
    double value = 0.0;
    std::memcpy(&value, &wave_shift_bits, sizeof value);
    return value;
}

[[nodiscard]] uint16_t load_word(const uint8_t* bytes, int32_t offset) {
    if (offset < 0 || static_cast<std::size_t>(offset) > minimap_picture_bytes - sizeof(uint16_t)) {
        not_implemented("minimap picture");
    }
    uint16_t value = 0;
    std::memcpy(&value, bytes + offset, sizeof value);
    return value;
}

void store_word(uint8_t* bytes, int32_t offset, uint16_t value) {
    if (offset < 0 || static_cast<std::size_t>(offset) > minimap_picture_bytes - sizeof value) {
        not_implemented("minimap picture");
    }
    std::memcpy(bytes + offset, &value, sizeof value);
}

void copy_forward(uint8_t* picture, int64_t dest, int64_t src, int64_t bytes) {
    if (bytes < 0 || dest < 0 || src < 0 || dest > static_cast<int64_t>(minimap_picture_bytes) ||
        src > static_cast<int64_t>(minimap_picture_bytes) ||
        bytes > static_cast<int64_t>(minimap_picture_bytes) - dest ||
        bytes > static_cast<int64_t>(minimap_picture_bytes) - src) {
        not_implemented("minimap picture");
    }
    auto* out = picture + dest;
    const auto* in = picture + src;
    for (int64_t index = 0; index < bytes; ++index) {
        out[index] = in[index];
    }
}

[[nodiscard]] uint8_t tile_byte(const uint8_t* tiles, int32_t index) {
    if (index < 0 || index >= tile_table_bytes) {
        not_implemented("minimap tiles");
    }
    return tiles[index];
}

[[nodiscard]] int32_t toward_zero_div(int32_t value, int32_t divisor) noexcept {
    return value / divisor;
}

[[nodiscard]] int32_t cell_index(int32_t value) noexcept {
    return toward_zero_div(value, cell_pixels);
}

[[nodiscard]] int32_t cell_remainder(int32_t value) noexcept {
    return value % cell_pixels;
}

struct Window {
    int32_t column = 0;
    int32_t row = 0;
    int32_t column_end = 0;
    int32_t row_end = 0;
    int32_t pixel_x = 0;
    int32_t pixel_y = 0;
    bool clamp_x = false;
    bool clamp_y = false;
};

[[nodiscard]] Window view_window(const KingdomsGame& game) noexcept {
    const int32_t biased_y = game.view_y + view_bias;
    const int32_t map_x = whole_bits(game.map_x);
    const int32_t map_y = whole_bits(game.map_y);
    int32_t column = cell_index(game.view_x) - window_back;
    int32_t row = cell_index(biased_y) - window_back;
    int32_t column_end = cell_index(map_x + game.view_x) + window_pad;
    int32_t row_end = cell_index(map_y + biased_y) + window_pad;
    int32_t pixel_x = cell_remainder(game.view_x) + cell_pixels;
    int32_t pixel_y = cell_remainder(biased_y) + cell_pixels;
    if (column < 0) {
        column = 0;
        pixel_x -= cell_pixels;
    }
    if (row < 0) {
        row = 0;
    }
    bool clamp_x = false;
    bool clamp_y = false;
    const int32_t limit_x = toward_zero_div(game.map_tiles_x, half_divisor) - window_limit_back;
    const int32_t limit_y = toward_zero_div(game.map_tiles_y, half_divisor) - window_limit_back;
    if (column_end > limit_x) {
        column_end = limit_x;
        clamp_x = true;
    }
    if (row_end > limit_y) {
        row_end = limit_y;
        clamp_y = true;
    }
    return {column, row, column_end, row_end, pixel_x, pixel_y, clamp_x, clamp_y};
}

void class_sight(
    uint8_t* tiles,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    const KingdomsPlayer& seat,
    uint32_t seat_bit,
    const Window& window
) {
    if (window.row > window.row_end) {
        return;
    }
    const int32_t half = toward_zero_div(game.map_tiles_x, half_divisor);
    for (int32_t row = window.row; row <= window.row_end; ++row) {
        if (window.column > window.column_end) {
            continue;
        }
        for (int32_t column = window.column; column <= window.column_end; ++column) {
            const int32_t packed = (row - window.row) * tile_row_bytes + (column - window.column);
            if (packed < 0 || packed >= tile_table_bytes) {
                not_implemented("minimap tiles");
            }
            if (grid == nullptr) {
                not_implemented("sight grid");
            }
            const int64_t word_index = static_cast<int64_t>(row) * half + column;
            if (word_index < 0) {
                not_implemented("sight grid");
            }
            const uint16_t word = grid[word_index];
            uint8_t mark = mark_visible;
            if ((word & seat_bit) == 0) {
                mark = mark_unseen;
            } else if (settings.los_on != 0) {
                if (los == nullptr) {
                    not_implemented("seat bytes");
                }
                const int64_t los_index =
                    static_cast<int64_t>(static_cast<int32_t>(seat.los_pitch)) * row + column;
                if (los_index < 0) {
                    not_implemented("seat bytes");
                }
                if (los[los_index] == 0) {
                    mark = mark_explored;
                }
            }
            tiles[packed] = mark;
        }
    }
}

void blend_row(uint8_t* picture, const uint8_t* tiles, int32_t src, int32_t dest, int32_t width) {
    if (width <= 1) {
        return;
    }
    for (int32_t column = 0; column < width - 1; ++column) {
        const int32_t at = src + column;
        const int32_t out = dest + column * 4;
        const uint32_t above = tile_byte(tiles, at + tile_row_bytes);
        const uint32_t above_left = tile_byte(tiles, at + tile_row_bytes - 1);
        const uint32_t above_right = tile_byte(tiles, at + tile_row_bytes + 1);
        const uint32_t here = tile_byte(tiles, at);
        const uint32_t left = tile_byte(tiles, at - 1);
        const uint32_t right = tile_byte(tiles, at + 1);
        const uint32_t below = tile_byte(tiles, at + tile_row_bytes * 2);
        const uint32_t below_left = tile_byte(tiles, at + tile_row_bytes * 2 - 1);
        const uint32_t below_right = tile_byte(tiles, at + tile_row_bytes * 2 + 1);
        store_word(
            picture, out - copied_row, map_blend_sight_nibbles(above, above_left, here, left)
        );
        store_word(
            picture, out - copied_row + 2, map_blend_sight_nibbles(above, above_right, here, right)
        );
        store_word(picture, out, map_blend_sight_nibbles(above, above_left, below, below_left));
        store_word(
            picture, out + 2, map_blend_sight_nibbles(above, above_right, below, below_right)
        );
    }
}

void repeat_edges(uint8_t* picture, int32_t row_out, int32_t right, bool clamp_x) {
    const uint16_t upper = load_word(picture, row_out - copied_row);
    store_word(picture, row_out - copied_row - 2, upper);
    store_word(picture, row_out - copied_row - 4, upper);
    const uint16_t lower = load_word(picture, row_out);
    store_word(picture, row_out - 2, lower);
    store_word(picture, row_out - 4, lower);
    const uint16_t right_upper = load_word(picture, right - copied_row);
    const uint16_t right_lower = load_word(picture, right);
    store_word(picture, right - copied_row + 2, right_upper);
    store_word(picture, right + 2, right_lower);
    if (clamp_x) {
        store_word(picture, right - copied_row + 4, right_upper);
        store_word(picture, right - copied_row + 6, right_upper);
        store_word(picture, right + 4, right_lower);
        store_word(picture, right + 6, right_lower);
    }
}

void blend_window(uint8_t* picture, const uint8_t* tiles, const Window& window) {
    const int32_t width = window.column_end - window.column;
    const int32_t height = window.row_end - window.row;
    if (height <= 1) {
        return;
    }
    // The row start is kept so the blended word on the left is the one repeated.
    int32_t src = 1;
    int32_t dest = texel_row_origin;
    int32_t right = width * 4 + right_edge_bias;
    for (int32_t row = 0; row < height - 1; ++row) {
        const int32_t row_out = dest;
        blend_row(picture, tiles, src, dest, width);
        repeat_edges(picture, row_out, right, window.clamp_x);
        src += tile_row_bytes;
        dest += texel_row_bytes;
        right += texel_row_bytes;
    }
}

void copy_edges(uint8_t* picture, const Window& window) {
    const int32_t width = window.column_end - window.column;
    const int32_t height = window.row_end - window.row;
    const int64_t bytes = static_cast<int64_t>(width) * 4;
    copy_forward(picture, copied_row, saved_row, bytes);
    if (window.clamp_y) {
        const int64_t dest = static_cast<int64_t>(height) * texel_row_bytes;
        copy_forward(picture, dest, dest - copied_row, bytes);
    }
}

[[nodiscard]] uint32_t packed_rgb(const Shroud& wave) noexcept {
    const uint32_t red = wave.red;
    const uint32_t green = wave.green;
    const uint32_t blue = wave.blue;
    return ((red | tint_high) << 8 | green) << 8 | blue;
}

/// Samples one spatial wave at the current time and position.
[[nodiscard]] math::Extended axis_wave(float lead, double time, double place) noexcept {
    return math::sine(static_cast<double>(lead) * time + place);
}

/// Modulates the rounded spatial product with the full precision time sine.
[[nodiscard]] double modulate_wave(math::Extended spatial, double time_angle) noexcept {
    return math::to_double(
        math::multiply(spatial, math::sine(time_angle), math::Precision::bits_53)
    );
}

[[nodiscard]] double place_of(int32_t view, float corner, float scale) noexcept {
    return (static_cast<double>(view) + static_cast<double>(corner)) *
           static_cast<double>(cell_radians) * static_cast<double>(scale);
}

void paint_quads(
    MinimapPicture& picture,
    const KingdomsGame& game,
    const ShroudCorner& from,
    const ShroudCorner& to,
    const MinimapDevice& device,
    void* dev
) {
    const double now = need(device.time, "time")(device.context);
    const float sixth = float_bits(sixth_bits);
    const Shroud& wave = picture.shroud;
    for (int32_t row = 0; row < grid_edge; ++row) {
        const float down = static_cast<float>(row) * sixth;
        const float down_next = static_cast<float>(row + 1) * sixth;
        for (int32_t column = 0; column < grid_edge; ++column) {
            const float across = static_cast<float>(column) * sixth;
            const float across_next = static_cast<float>(column + 1) * sixth;
            ShroudCorner quad[draw_count];
            util_lerp_quad_corner(quad[0], from, to, across, down);
            util_lerp_quad_corner(quad[1], from, to, across_next, down);
            util_lerp_quad_corner(quad[2], from, to, across_next, down_next);
            util_lerp_quad_corner(quad[3], from, to, across, down_next);
            if (wave.flag_third != 0) {
                for (ShroudCorner& corner : quad) {
                    map_pack_wave_rgb(wave, corner, game.view_x, game.view_y, now);
                }
            } else {
                const uint32_t color = packed_rgb(wave);
                for (ShroudCorner& corner : quad) {
                    corner.color = color;
                }
            }
            if (wave.flag_second != 0) {
                if (column > 0) {
                    map_add_wave_offset_x(wave, quad[0], game.view_x, game.view_y, now);
                    map_add_wave_offset_x(wave, quad[3], game.view_x, game.view_y, now);
                }
                if (column < border_last) {
                    map_add_wave_offset_x(wave, quad[1], game.view_x, game.view_y, now);
                    map_add_wave_offset_x(wave, quad[2], game.view_x, game.view_y, now);
                }
                if (row > 0) {
                    map_add_wave_offset_y(wave, quad[0], game.view_x, game.view_y, now);
                    map_add_wave_offset_y(wave, quad[1], game.view_x, game.view_y, now);
                }
                if (row < border_last) {
                    map_add_wave_offset_y(wave, quad[2], game.view_x, game.view_y, now);
                    map_add_wave_offset_y(wave, quad[3], game.view_x, game.view_y, now);
                }
            }
            need(device.draw, "draw")(device.context, dev, draw_kind, quad, draw_count);
        }
    }
}

void open_states(const MinimapPicture& picture, const MinimapDevice& device, void* dev) {
    const int32_t blend = picture.shroud.flag_first == 0 ? state_blend_clear : state_blend_set;
    need(device.set_pass, "set_pass")(device.context, dev, pass_begin);
    need(device.set_state, "set_state")(device.context, dev, state_blend, blend);
    need(device.set_state, "set_state")(device.context, dev, state_source, state_source_value);
    need(device.set_state, "set_state")(device.context, dev, state_alpha, state_alpha_value);
    need(device.set_state, "set_state")(
        device.context, dev, state_address_u, state_address_u_value
    );
    need(device.set_state, "set_state")(
        device.context, dev, state_address_v, state_address_v_value
    );
    need(device.set_state, "set_state")(device.context, dev, state_mag, state_filter_linear);
    need(device.set_state, "set_state")(device.context, dev, state_min, state_filter_linear);
}

void close_states(const MinimapDevice& device, void* dev) {
    need(device.set_pass, "set_pass")(device.context, dev, pass_end);
    need(device.set_state, "set_state")(device.context, dev, state_mag, state_filter_point);
    need(device.set_state, "set_state")(device.context, dev, state_min, state_filter_point);
    need(device.set_state, "set_state")(device.context, dev, state_blend, state_blend_done);
    void* token = need(device.enter, "enter")(device.context);
    need(device.leave, "leave")(device.context, token);
}

// The span stays wide, and the corner rounds only when it is stored.
[[nodiscard]] float mix_axis(float from, float to, float weight) noexcept {
    const double start = static_cast<double>(from);
    const double end = static_cast<double>(to);
    const double span = (end - start) * static_cast<double>(weight);
    return static_cast<float>(start + span);
}

[[nodiscard]] int32_t
channel(int32_t first, int32_t second, int32_t third, int32_t fourth) noexcept {
    const int32_t sum = first * weight_first + second * weight_second + third * weight_third +
                        fourth * weight_fourth;
    return sum / weight_divisor;
}

[[nodiscard]] int32_t nibble_of(uint32_t byte, bool high) noexcept {
    const int32_t masked = static_cast<int32_t>(byte & static_cast<uint32_t>(byte_mask));
    if (high) {
        return (masked >> nibble_shift) & nibble_mask;
    }
    return masked & nibble_mask;
}

} // namespace

std::span<const std::string_view> minimap_not_implemented() noexcept {
    return {};
}

uint16_t
map_blend_sight_nibbles(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) noexcept {
    const int32_t low = channel(
        nibble_of(first, false),
        nibble_of(second, false),
        nibble_of(third, false),
        nibble_of(fourth, false)
    );
    const int32_t high = channel(
        nibble_of(first, true),
        nibble_of(second, true),
        nibble_of(third, true),
        nibble_of(fourth, true)
    );
    uint32_t packed = static_cast<uint32_t>(high);
    const uint32_t low_bits = static_cast<uint32_t>(low);
    for (int32_t step = 0; step < pack_times; ++step) {
        packed = (packed << pack_shift) | low_bits;
    }
    return static_cast<uint16_t>(packed);
}

ShroudCorner& util_lerp_quad_corner(
    ShroudCorner& dest, const ShroudCorner& from, const ShroudCorner& to, float across, float down
) noexcept {
    const ShroudCorner start = from;
    const ShroudCorner end = to;
    ShroudCorner blended = start;
    blended.x = mix_axis(start.x, end.x, across);
    blended.y = mix_axis(start.y, end.y, down);
    blended.s = mix_axis(start.s, end.s, across);
    blended.t = mix_axis(start.t, end.t, down);
    dest = blended;
    return dest;
}

void map_pack_wave_rgb(
    const Shroud& wave, ShroudCorner& corner, int32_t view_x, int32_t view_y, double time
) noexcept {
    const double vertical = place_of(view_y, corner.y, wave.rise);
    const double horizontal = place_of(view_x, corner.x, wave.down);
    const auto first = axis_wave(wave.across, time, vertical);
    const auto second = axis_wave(wave.lift, time, horizontal);
    const auto spatial = math::multiply(first, second, math::Precision::bits_53);
    const double sample = modulate_wave(spatial, static_cast<double>(wave.half) * time);
    const double scaled = (sample + wave_one) * wave_half;
    const int32_t red = static_cast<int32_t>(std::trunc(scaled * static_cast<double>(wave.red)));
    const int32_t green =
        static_cast<int32_t>(std::trunc(scaled * static_cast<double>(wave.green))) & byte_mask;
    const int32_t blue =
        static_cast<int32_t>(std::trunc(scaled * static_cast<double>(wave.blue))) & byte_mask;
    corner.color = static_cast<uint32_t>(red) | tint_high;
    corner.color =
        (corner.color << 8 | static_cast<uint32_t>(green)) << 8 | static_cast<uint32_t>(blue);
}

void map_add_wave_offset_x(
    const Shroud& wave, ShroudCorner& corner, int32_t view_x, int32_t view_y, double time
) noexcept {
    const double vertical = place_of(view_y, corner.y, wave.rise);
    const double horizontal = place_of(view_x, corner.x, wave.down);
    const auto first = axis_wave(wave.across, time, vertical);
    const auto second = axis_wave(wave.lift, time, horizontal);
    const auto spatial = math::multiply(first, second, math::Precision::bits_53);
    const double sample =
        modulate_wave(spatial, (time + wave_shift()) * static_cast<double>(wave.half));
    const double moved = static_cast<double>(corner.x) + sample * static_cast<double>(wave.spread);
    corner.x = static_cast<float>(moved);
}

void map_add_wave_offset_y(
    const Shroud& wave, ShroudCorner& corner, int32_t view_x, int32_t view_y, double time
) noexcept {
    const double horizontal = place_of(view_x, corner.x, wave.down);
    const double vertical = place_of(view_y, corner.y, wave.rise);
    const auto first = axis_wave(wave.lift, time, horizontal);
    const auto second = axis_wave(wave.across, time, vertical);
    const auto spatial = math::multiply(first, second, math::Precision::bits_53);
    const double sample =
        modulate_wave(spatial, (time + wave_shift()) * static_cast<double>(wave.half));
    const double moved = static_cast<double>(corner.y) + sample * static_cast<double>(wave.spread);
    corner.y = static_cast<float>(moved);
}

void map_shift_point_by_half_map(
    KingdomsGame& game, int32_t x, int32_t y, int32_t aim_at_target, const ViewShiftHooks& hooks
) {
    const int32_t half_x = toward_zero_div(whole_bits(game.map_x), half_divisor);
    const int32_t half_y = toward_zero_div(whole_bits(game.map_y), half_divisor);
    const int32_t shifted_x =
        static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(half_x));
    const int32_t shifted_y =
        static_cast<int32_t>(static_cast<uint32_t>(y) - static_cast<uint32_t>(half_y));
    need(hooks.place_view, "place_view")(hooks.context, game, shifted_x, shifted_y, aim_at_target);
}

void map_shift_saved_point_by_half_map(KingdomsGame& game, const ViewShiftHooks& hooks) {
    void* effect = need(hooks.effect, "effect")(hooks.context);
    int32_t x = 0;
    int32_t y = 0;
    need(hooks.project, "project")(hooks.context, effect, game, x, y);
    const int32_t half_x = toward_zero_div(whole_bits(game.map_x), half_divisor);
    const int32_t half_y = toward_zero_div(whole_bits(game.map_y), half_divisor);
    const int32_t shifted_x =
        static_cast<int32_t>(static_cast<uint32_t>(x) - static_cast<uint32_t>(half_x));
    const int32_t shifted_y =
        static_cast<int32_t>(static_cast<uint32_t>(y) - static_cast<uint32_t>(half_y));
    need(hooks.place_view, "place_view")(hooks.context, game, shifted_x, shifted_y, 0);
    need(hooks.clear_focus, "clear_focus")(hooks.context, game);
}

KingdomsGame* sim_alloc_game_object(
    TailStore& store,
    const TailClockHooks& clock,
    core::phases::CycleSnapshots& snapshots,
    const MatchAllocHooks& hooks
) {
    auto* game =
        reinterpret_cast<KingdomsGame*>(util_alloc_zeroed_tail(store, match_record_bytes, clock));
    need(hooks.build_labels, "build_labels")(hooks.context, game->build_date, game->build_time);
    for (int32_t seat = 0; seat < seat_count; ++seat) {
        need(hooks.prepare_seat, "prepare_seat")(hooks.context, game->players[seat]);
    }
    // The zeroed tail supplies the unset byte and three zero words in each
    // of the three groups after the selected weapon and one after the animation list.
    // The directory reference passes through unchanged and is discarded.
    static_cast<void>(keep_passed_value(offsetof(KingdomsGame, base_dir)));
    const KingdomsPhaseTimer timer = game->phase_timer;
    auto phases = std::bit_cast<core::phases::PhaseClock>(timer);
    need(hooks.reset_phase_timer, "sim_reset_phase_timer")(phases, snapshots);
    game->phase_timer = std::bit_cast<KingdomsPhaseTimer>(phases);
    game->height_columns = 0;
    game->height_rows = 0;
    game->height_bytes = 0;
    game->unit_grid_x = 0;
    game->unit_grid_y = 0;
    game->unit_grid = 0;
    // The tail also clears one reserved word after height_rows and three
    // after unit_grid_y.
    return game;
}

void map_draw_minimap(
    MinimapPicture& picture,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    const MinimapDevice& device
) {
    if (game.periodic_seat >= seat_count) {
        not_implemented("seat");
    }
    const uint32_t seat_bit = 1u << (game.periodic_seat & 31);
    const KingdomsPlayer& seat = game.players[game.periodic_seat];

    void* token = need(device.enter, "enter")(device.context);
    void* dev = need(device.open, "open")(device.context, token);
    open_states(picture, device, dev);

    const Window window = view_window(game);
    uint8_t tiles[tile_table_bytes]{};
    class_sight(tiles, game, settings, grid, los, seat, seat_bit, window);
    blend_window(picture.pixels, tiles, window);
    copy_edges(picture.pixels, window);

    const uint32_t handle = picture.shroud.texture;
    need(device.bind_texture, "bind_texture")(device.context, dev, handle);
    need(device.set_state, "set_state")(
        device.context, dev, state_texture, static_cast<int32_t>(handle)
    );

    const float scale = float_bits(texel_scale_bits);
    const double map_x = whole_bits(game.map_x);
    const double map_y = whole_bits(game.map_y);
    ShroudCorner from{};
    from.w = 1.f;
    from.color = 0xffffffffu;
    from.gap = 0;
    from.s = static_cast<float>(window.pixel_x) * scale;
    from.t = static_cast<float>(window.pixel_y) * scale;
    ShroudCorner to{};
    to.x = static_cast<float>(map_x);
    to.y = static_cast<float>(map_y);
    to.w = 1.f;
    to.color = 0xffffffffu;
    to.gap = 0;
    to.s = static_cast<float>(map_x * scale + from.s);
    to.t = static_cast<float>(map_y * scale + from.t);
    paint_quads(picture, game, from, to, device, dev);
    close_states(device, dev);
}

} // namespace oa::kingdoms::sim::map
