// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plot lookup, ground height, metal nibbles, placement, area damage and the
// terrain and segment pictures.

#include "oa/kingdoms/sim/map/terrain.hpp"

#include "oa/base/game_math.hpp"
#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/surface_rates.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace oa::kingdoms::sim::map {
namespace {

constexpr int32_t world_cell_shift = 20;
constexpr int32_t height_shift = 16;
constexpr int32_t subcell_shift = 4;
constexpr int32_t frac_mask = 0xf;
constexpr int32_t frac_divisor = 16;
constexpr int32_t average_divisor = 16;
constexpr uint32_t clamp_addend = 0xffffu;
constexpr int32_t pick_half_cell = 0x80;
constexpr int32_t pick_step_drop = 0x10;
constexpr int32_t pick_world_step = 0x100000;
constexpr int32_t pick_nibble = 0x0f;
constexpr uint32_t interpolate_span = 0xfffu;
constexpr int32_t interpolate_shift = 20;
constexpr int32_t nibble_pair = 2;
constexpr int32_t nibble_shift = 4;
constexpr uint32_t nibble_mask = 0x0fu;
constexpr float world_to_cell = 1.0f / 65536.0f;
constexpr float kind_one = 1.0f;
constexpr uint32_t height_scale = 0x10000u;
constexpr uint32_t floater_scale = 0xffffu;
constexpr uint32_t settle_flag = 0x4000u;
constexpr uint32_t occupy_bits = 3u;
constexpr uint32_t ground_occupy = 1u;
constexpr uint32_t attack_skip = 0x1000u;
constexpr int32_t track_cruise_distance = 0xa00000;
constexpr int32_t track_heading_distance = 0x1400000;
constexpr int32_t track_heading_hold = 0x100000;
constexpr int32_t cruise_kind_select = 3;
constexpr int32_t notice_code = 0x100;
constexpr uint32_t attribute_mask = 0xffffu;
constexpr float attribute_scale = 1.0f;
constexpr int32_t wide_area = 0x11;
constexpr uint8_t skip_status = 3;
constexpr int32_t sound_channel = 4;
constexpr uint32_t flash_flag = 0x80u;
constexpr int32_t shake_half = 2;
constexpr int32_t spawn_once = 1;
constexpr double phase_scale = 1000.0;
constexpr double phase_step = 0.001;
constexpr uint32_t colour_lift = 0x40u;
constexpr uint32_t dry_colour = 0xff404040u;
constexpr uint32_t grey_colour = 0xffc0c0c0u;
constexpr uint32_t white_colour = 0xffffffffu;
constexpr int32_t wave_modulus = 0xab;
constexpr int32_t corner_count = 4;
constexpr int32_t cell_pixels = 32;
constexpr float cell_pixels_f = 32.0f;
constexpr int32_t index_past_last = 1;
constexpr int32_t row_half = 2;
constexpr int32_t plot_step = 2;
constexpr int32_t tile_period_shift = 5;
constexpr int32_t dry_limit = 1;
constexpr int32_t terrain_pass = 7;
constexpr int32_t segment_pass = 5;
constexpr int32_t draw_kind = 6;
constexpr int32_t state_alpha = 0x15;
constexpr int32_t state_src = 0x13;
constexpr int32_t state_fog = 0x1b;
constexpr int32_t state_texture = 1;
constexpr int32_t state_blend = 0x14;
constexpr int32_t alpha_on = 2;
constexpr int32_t src_modulate = 2;
constexpr int32_t fog_on = 1;
constexpr int32_t blend_on = 1;
constexpr int32_t blend_water = 2;
constexpr int32_t src_after = 5;
constexpr int32_t blend_after = 6;
constexpr int32_t fog_off = 0;
constexpr int32_t detail_query = 4;
constexpr float rhw_one = 1.0f;
constexpr float uv_one = 1.0f;
constexpr int32_t div32_mask = 31;
constexpr int32_t div32_shift = 5;
constexpr uint32_t remainder_mask = 0x8000001fu;
constexpr uint32_t remainder_fill = 0xffffffe0u;
constexpr char account_name[] = "PlayerFeatures";
constexpr char blob_name[] = "Plotmap";

[[noreturn]] void end_named(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn require_call(Fn call, const char* name) {
    if (call == nullptr) {
        end_named(name);
    }
    return call;
}

int32_t high_half(int32_t value) noexcept {
    return value >> height_shift;
}

int32_t shift_up(int32_t value) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << height_shift);
}

int32_t diff32(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

int32_t low32_trunc(double value) noexcept {
    const auto wide = static_cast<int64_t>(std::trunc(value));
    return static_cast<int32_t>(static_cast<uint32_t>(wide));
}

int32_t toward_zero_div32(int32_t value) noexcept {
    return (value + (value >> 31 & div32_mask)) >> div32_shift;
}

int32_t signed_remainder(int32_t value) noexcept {
    uint32_t bits = static_cast<uint32_t>(value) & remainder_mask;
    if (static_cast<int32_t>(bits) < 0) {
        bits = (bits - 1) | remainder_fill;
        bits += 1;
    }
    return static_cast<int32_t>(bits);
}

int32_t float_bits(float value) noexcept {
    int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

int32_t nibble_count(const KingdomsGame& game) noexcept {
    return (game.map_tiles_y * game.map_tiles_x) / nibble_pair;
}

const MapPlot*
plot_at(const KingdomsGame& game, std::span<const MapPlot> plots, int32_t x, int32_t z) {
    if (x < 0 || z < 0 || x >= game.map_tiles_x || z >= game.map_tiles_y) {
        return nullptr;
    }
    const int32_t index = game.map_tiles_x * z + x;
    if (index < 0 || static_cast<std::size_t>(index) >= plots.size()) {
        end_named("plot");
    }
    return &plots[static_cast<std::size_t>(index)];
}

void scale_work(
    float& work,
    bool attack,
    const KingdomsUnit& source,
    const KingdomsUnit& target,
    const KingdomsAdjust& adjust,
    const KingdomsPlayer& source_seat,
    const KingdomsPlayer& target_seat
) {
    if (source.type_index == target.type_index) {
        return;
    }
    if ((source.flags & occupy_bits) == 0) {
        return;
    }
    if (attack) {
        if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
            return;
        }
        if ((target.flags & attack_skip) != 0) {
            return;
        }
    }
    if (target_seat.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
        end_named("seat");
    }
    const bool allied = source_seat.allied[target_seat.index] != 0;
    const bool enemy = adjust.affects_enemy != 0;
    if (allied == enemy) {
        return;
    }
    const int32_t dx = static_cast<int32_t>(
        static_cast<uint32_t>(source.pos_x) - static_cast<uint32_t>(target.pos_x)
    );
    const int32_t dz = static_cast<int32_t>(
        static_cast<uint32_t>(source.pos_z) - static_cast<uint32_t>(target.pos_z)
    );
    const double gap = oa::base::game_math::square_root(
                           static_cast<double>(dx) * dx + static_cast<double>(dz) * dz
                       ) *
                       static_cast<double>(world_to_cell) / static_cast<double>(adjust.radius);
    const double edge = adjust.edge_effectiveness;
    double factor = (static_cast<double>(kind_one) - edge) * gap + edge;
    if (adjust.kind == 0) {
        factor *= adjust.adjustment;
    } else {
        factor = (static_cast<double>(adjust.adjustment) - kind_one) * factor + kind_one;
    }
    work = static_cast<float>(factor * static_cast<double>(work));
}

void clamp_axis(int32_t& axis, int32_t pixels) noexcept {
    if (axis < 0) {
        axis = 0;
        return;
    }
    const auto limit = static_cast<int32_t>(static_cast<uint32_t>(pixels) << height_shift);
    if (axis >= limit) {
        axis = static_cast<int32_t>((static_cast<uint32_t>(pixels) + clamp_addend) << height_shift);
    }
}

int32_t clamp_pixel(int32_t pixel, int32_t limit) noexcept {
    if (pixel < 0) {
        return 0;
    }
    if (pixel >= limit) {
        return limit - 1;
    }
    return pixel;
}

uint32_t wave_colour(int32_t lifted) noexcept {
    const auto bits = static_cast<uint32_t>(lifted);
    const uint32_t channel = bits & 0xffu;
    return ((bits | 0xffffff00u) << 8 | channel) << 8 | channel;
}

void write_vertex(
    TerrainVertex& vertex, float x, float y, float u, float v, uint32_t colour
) noexcept {
    vertex.x = x;
    vertex.y = y;
    vertex.z = 0.0f;
    vertex.rhw = rhw_one;
    vertex.colour = colour;
    vertex.specular = 0;
    vertex.u = u;
    vertex.v = v;
}

void fill_quad(
    TerrainVertex* quad,
    float x0,
    float y0,
    float x1,
    float y1,
    float u0,
    float v0,
    float u1,
    float v1,
    uint32_t colour
) noexcept {
    write_vertex(quad[0], x0, y0, u0, v0, colour);
    write_vertex(quad[1], x1, y0, u1, v0, colour);
    write_vertex(quad[2], x1, y1, u1, v1, colour);
    write_vertex(quad[3], x0, y1, u0, v1, colour);
}

const TerrainTexel& texel_at(std::span<const TerrainTexel> texels, int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= texels.size()) {
        end_named("texel");
    }
    return texels[static_cast<std::size_t>(index)];
}

const TerrainTile& tile_at(std::span<const TerrainTile> tiles, uint16_t id) {
    if (static_cast<std::size_t>(id) >= tiles.size()) {
        end_named("tile");
    }
    return tiles[id];
}

void tile_scales(const TerrainTile& tile, float& u_scale, float& v_scale) {
    const int32_t u_div = static_cast<int32_t>(tile.u_period >> tile_period_shift);
    const int32_t v_div = static_cast<int32_t>(tile.v_period >> tile_period_shift);
    if (u_div == 0 || v_div == 0) {
        end_named("tile scale");
    }
    u_scale = uv_one / static_cast<float>(u_div);
    v_scale = uv_one / static_cast<float>(v_div);
}

float wave_sample(std::span<const float> table, int32_t index) {
    const int32_t remainder = index % wave_modulus;
    if (remainder < 0 || static_cast<std::size_t>(remainder) >= table.size()) {
        end_named("wave table");
    }
    return table[static_cast<std::size_t>(remainder)];
}

int32_t corner_index(int32_t corner, int32_t column, int32_t row, int32_t tiles_x) noexcept {
    const int32_t mixed = (corner & 1) ^ (corner >> 1);
    const int32_t along = (row + (corner >> 1)) * tiles_x / row_half;
    return mixed + column + along;
}

uint32_t sine_colour(
    int32_t index,
    int32_t scaled,
    double amplitude,
    double phase,
    std::span<const float> wave_a,
    std::span<const float> wave_b
) {
    const double swing = static_cast<double>(wave_sample(wave_a, index)) * amplitude * phase;
    const double first = std::sin(static_cast<double>(index) + swing);
    const double second = std::sin(static_cast<double>(wave_sample(wave_b, index)) + swing);
    const double product = first * first * second * static_cast<double>(scaled);
    const auto chopped = static_cast<int32_t>(std::trunc(product));
    return wave_colour(static_cast<int32_t>(static_cast<uint32_t>(chopped) + colour_lift));
}

bool seat_sees_end(
    const KingdomsGame& game,
    const KingdomsPlayer& seat,
    const CellPoint& pos,
    const KingdomsMatchSettings& settings,
    std::span<const uint16_t> sight_words,
    std::span<const uint8_t> sight_bytes
) {
    const oa::kingdoms::sim::visibility::MapPoint point{pos.x, pos.y, pos.z};
    return oa::kingdoms::sim::visibility::local_seat_sees_point(
        seat, point, settings, sight_words.data(), sight_bytes.data(), game.periodic_seat
    );
}

void draw_merged(
    const TerrainDrawHooks& hooks,
    int32_t texture,
    int32_t screen_x,
    int32_t screen_y,
    int32_t run,
    uint8_t u,
    uint8_t v,
    float u_scale,
    float v_scale
) {
    const int32_t x0_i = screen_x + run * -cell_pixels;
    const float x0 = static_cast<float>(x0_i);
    const float x1 = static_cast<float>((run + 1) * cell_pixels) + x0;
    const float y0 = static_cast<float>(screen_y);
    const float y1 = y0 + cell_pixels_f;
    const auto back = static_cast<int32_t>(static_cast<uint32_t>(u) - static_cast<uint32_t>(run));
    const double u_back = static_cast<double>(back) * static_cast<double>(u_scale);
    const double u_span = static_cast<double>(run + 1) * static_cast<double>(u_scale);
    const float u0 = static_cast<float>(u_back);
    const float u1 = static_cast<float>(u_span + u_back);
    const double v_back = static_cast<double>(v) * static_cast<double>(v_scale);
    const float v0 = static_cast<float>(v_back);
    const float v1 = static_cast<float>(v_back + static_cast<double>(v_scale));
    TerrainVertex quad[corner_count]{};
    fill_quad(quad, x0, y0, x1, y1, u0, v0, u1, v1, white_colour);
    require_call(hooks.draw_textured, "draw_textured")(hooks.context, texture, quad);
}

void draw_detail_cell(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    const TerrainDrawHooks& hooks,
    const WaveSettings& waves,
    std::span<const float> wave_a,
    std::span<const float> wave_b,
    double phase,
    int32_t column,
    int32_t row,
    int32_t screen_x,
    int32_t screen_y,
    const TerrainTexel& texel,
    float u_scale,
    float v_scale
) {
    const float u0 = static_cast<float>(texel.u) * u_scale;
    const float v0 = static_cast<float>(texel.v) * v_scale;
    const float u1 = u0 + u_scale;
    const float v1 = v0 + v_scale;
    const float x0 = static_cast<float>(screen_x);
    const float x1 = static_cast<float>(screen_x + cell_pixels);
    const float y0 = static_cast<float>(screen_y);
    const float y1 = static_cast<float>(screen_y + cell_pixels);
    const int32_t plot_x = column * plot_step;
    const int32_t plot_z = row * plot_step;
    if (map_plot_cell(game, plots, plot_x, plot_z) == nullptr) {
        end_named("plot");
    }
    const int32_t origin = game.map_tiles_x * plot_z + plot_x;
    const int32_t row_span = game.map_tiles_x * plot_step;
    const int32_t corner_at[corner_count] = {
        origin,
        origin + plot_step,
        origin + row_span + plot_step,
        origin + row_span,
    };
    int32_t height[corner_count] = {};
    for (int32_t corner = 0; corner < corner_count; ++corner) {
        const int32_t index = corner_at[corner];
        if (index < 0 || static_cast<std::size_t>(index) >= plots.size()) {
            end_named("plot");
        }
        height[corner] = plots[static_cast<std::size_t>(index)].height;
    }
    const int32_t sea = static_cast<int32_t>(game.sea_level);
    int32_t depth[corner_count] = {
        sea - height[0],
        sea - height[1],
        sea - height[2],
        sea - height[3],
    };
    TerrainVertex quad[corner_count]{};
    if (depth[0] < dry_limit && depth[1] < dry_limit && depth[2] < dry_limit &&
        depth[3] < dry_limit) {
        fill_quad(quad, x0, y0, x1, y1, u0, v0, u1, v1, white_colour);
        require_call(hooks.draw_vertices, "draw_vertices")(
            hooks.context, draw_kind, quad, corner_count
        );
        return;
    }
    fill_quad(quad, x0, y0, x1, y1, u0, v0, u1, v1, grey_colour);
    require_call(hooks.draw_vertices, "draw_vertices")(
        hooks.context, draw_kind, quad, corner_count
    );
    require_call(hooks.set_state, "set_state")(hooks.context, state_blend, blend_water);
    for (int32_t corner = 0; corner < corner_count; ++corner) {
        uint32_t colour = dry_colour;
        if (depth[corner] >= dry_limit) {
            if (sea == 0) {
                end_named("sea level");
            }
            const int32_t scaled = depth[corner] * waves.depth_scale / sea;
            const int32_t index = corner_index(corner, column, row, game.map_tiles_x);
            colour = sine_colour(index, scaled, waves.amplitude, phase, wave_a, wave_b);
        }
        quad[corner].colour = colour;
    }
    require_call(hooks.draw_vertices, "draw_vertices")(
        hooks.context, draw_kind, quad, corner_count
    );
}

} // namespace

uint32_t keep_passed_value(uint32_t value) noexcept {
    return value;
}

const MapPlot*
map_plot_cell(const KingdomsGame& game, std::span<const MapPlot> plots, int32_t x, int32_t z) {
    return plot_at(game, plots, x, z);
}

const MapPlot* map_plot_cell_at_world(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
) {
    return plot_at(game, plots, pos.x >> world_cell_shift, pos.z >> world_cell_shift);
}

const MapPlot* map_plot_cell_follow_feature(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
) {
    const MapPlot* plot = map_plot_cell_at_world(game, plots, pos);
    if (plot == nullptr || plot->feature != feature_continuation) {
        return plot;
    }
    const int32_t cell_x = pos.x >> world_cell_shift;
    const int32_t cell_z = pos.z >> world_cell_shift;
    return plot_at(
        game,
        plots,
        cell_x - static_cast<int32_t>(plot->back_x),
        cell_z - static_cast<int32_t>(plot->back_z)
    );
}

int32_t
map_cell_height_byte(const KingdomsGame& game, std::span<const MapPlot> plots, CellIndex cell) {
    const MapPlot* plot = plot_at(game, plots, cell.x, cell.z);
    if (plot == nullptr) {
        return 0;
    }
    return plot->height;
}

int32_t sampled_height(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos, int32_t sea
) {
    int32_t sample = sea;
    const int32_t height = map_ground_height(game, plots, pos);
    if (sea < height) {
        sample = map_ground_height(game, plots, pos);
    }
    return sample;
}

int32_t
map_ground_height(const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos) {
    const int32_t high_x = high_half(pos.x);
    const int32_t high_z = high_half(pos.z);
    const int32_t cell_x = high_x >> subcell_shift;
    const int32_t cell_z = high_z >> subcell_shift;
    const int32_t frac_x = high_x & frac_mask;
    const int32_t frac_z = high_z & frac_mask;
    if (cell_x < 0 || cell_z < 0 || cell_x + 1 >= game.map_tiles_x ||
        cell_z + 1 >= game.map_tiles_y) {
        return -1;
    }
    const int32_t h00 = plot_at(game, plots, cell_x, cell_z)->height;
    const int32_t h10 = plot_at(game, plots, cell_x + 1, cell_z)->height;
    const int32_t h01 = plot_at(game, plots, cell_x, cell_z + 1)->height;
    const int32_t h11 = plot_at(game, plots, cell_x + 1, cell_z + 1)->height;
    const int32_t north = h00 + (h10 - h00) * frac_x / frac_divisor;
    const int32_t south = h01 + (h11 - h01) * frac_x / frac_divisor;
    return north + (south - north) * frac_z / frac_divisor;
}

int32_t map_average_cell_bytes(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
) {
    const int32_t cell_x = high_half(pos.x) / average_divisor;
    const int32_t cell_z = high_half(pos.z) / average_divisor;
    const MapPlot* plot = plot_at(game, plots, cell_x, cell_z);
    if (plot == nullptr) {
        return -1;
    }
    return (static_cast<int32_t>(plot->high_height) + static_cast<int32_t>(plot->low_height)) >> 1;
}

void map_write_cell_position(
    const KingdomsGame& game, std::span<const MapPlot> plots, int32_t x, int32_t z, CellPoint& pos
) {
    const MapPlot* plot = plot_at(game, plots, x, z);
    if (plot == nullptr) {
        return;
    }
    const auto store_high = [](int32_t& word, int16_t high) noexcept {
        word = static_cast<int32_t>(
            static_cast<uint32_t>(static_cast<uint16_t>(high)) << height_shift
        );
    };
    store_high(pos.x, static_cast<int16_t>(x << subcell_shift));
    store_high(pos.y, static_cast<int16_t>(static_cast<int32_t>(plot->height)));
    store_high(pos.z, static_cast<int16_t>(z << subcell_shift));
}

void map_clamp_xz_to_pixels(const KingdomsGame& game, CellPoint& pos) noexcept {
    clamp_axis(pos.x, game.map_pixels_x);
    clamp_axis(pos.z, game.map_pixels_y);
}

void map_pick_point_on_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    int32_t pixel_x,
    int32_t pixel_z,
    CellPoint& pos
) {
    pixel_x = clamp_pixel(pixel_x, game.map_pixels_x);
    pixel_z = clamp_pixel(pixel_z, game.map_pixels_y);
    const auto world_x = static_cast<int32_t>(static_cast<uint32_t>(pixel_x) << height_shift);
    int32_t step = pick_half_cell;
    int32_t world_z = static_cast<int32_t>(
        (static_cast<uint32_t>(pixel_z & ~pick_nibble) + static_cast<uint32_t>(pick_half_cell))
        << height_shift
    );
    const int32_t sea = static_cast<int32_t>(game.sea_level);
    const int32_t query = pixel_z;
    for (;;) {
        CellPoint sample_pos{world_x, 0, world_z};
        const int32_t sample = sampled_height(game, plots, sample_pos, sea);
        const int32_t y = shift_up(sample);
        const int32_t projected = high_half(world_z) - (high_half(y) >> 1);
        if (projected > query) {
            step -= pick_step_drop;
            if (step < 0) {
                // No height map reaches this exit: the ninth sample is already
                // at or north of the query. The stored z is the one just sampled.
                pos = {world_x, y, world_z};
                return;
            }
            world_z -= pick_world_step;
            continue;
        }
        const int32_t ahead_z = world_z + pick_world_step;
        CellPoint ahead_pos{world_x, 0, ahead_z};
        const int32_t ahead_sample = sampled_height(game, plots, ahead_pos, sea);
        const int32_t ahead_y = shift_up(ahead_sample);
        const int32_t ahead = high_half(ahead_z) - (high_half(ahead_y) >> 1);
        int32_t stored_y = y;
        if ((projected < ahead && projected <= query) || query <= ahead) {
            const int32_t span = ahead - projected;
            if (span == 0) {
                end_named("height step");
            }
            const uint32_t mixed =
                static_cast<uint32_t>(projected) * interpolate_span + static_cast<uint32_t>(query);
            const auto numer = static_cast<int32_t>(mixed << interpolate_shift);
            world_z += numer / span;
            CellPoint landed{world_x, 0, world_z};
            stored_y = shift_up(sampled_height(game, plots, landed, sea));
        }
        pos = {world_x, stored_y, world_z};
        return;
    }
}

void map_set_hover_or_ground_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def
) {
    const CellPoint pos{unit.pos_x, unit.pos_y, unit.pos_z};
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER) == 0) {
        unit.pos_y = shift_up(map_ground_height(game, plots, pos));
        return;
    }
    const auto water = static_cast<int32_t>(
        static_cast<uint32_t>(game.sea_level) - static_cast<uint32_t>(def.waterline)
    );
    int32_t height = map_ground_height(game, plots, pos);
    if (water < height) {
        height = map_ground_height(game, plots, pos);
        unit.pos_y = shift_up(height);
        return;
    }
    unit.pos_y = static_cast<int32_t>(static_cast<uint32_t>(water) * height_scale);
}

namespace {
/// The vertical excursion falls with speed and fades over the first sixty stationary ticks.
int32_t hover_offset(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const movement::Motion& motion,
    uint32_t corner,
    uint32_t clock
) {
    constexpr uint32_t fade_ticks = 60;
    const auto angle =
        static_cast<uint16_t>(unit.drawn_word + ((clock & 31u) + corner * 8u) * 2048u);
    const int32_t half = movement::rates::surface_rate(motion.flags, unit.speed_limit, def) / 2;
    const auto ratio =
        movement::rates::scale_ratio(std::min(half, static_cast<int32_t>(motion.speed)), half);
    const uint32_t amplitude =
        2u - static_cast<uint32_t>((static_cast<int64_t>(ratio) * 2) >> height_shift);
    const auto elapsed = std::min(fade_ticks, game.sim_tick - motion.moved_tick);
    return oa::base::game_math::cosine_scaled(
        angle, static_cast<int32_t>(amplitude - elapsed * amplitude / fade_ticks)
    );
}

/// Scale the whole world units between the unrotated vertices.
int32_t slope_span(int32_t a, int32_t b, int32_t scale) {
    const int32_t delta = diff32(a, b);
    const auto distance = static_cast<int16_t>(high_half(delta < 0 ? diff32(0, delta) : delta));
    return static_cast<int32_t>((static_cast<int64_t>(distance) * scale) / height_scale);
}
} // namespace

void map_settle_pieces(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const KingdomsPoint> corners,
    const movement::Motion* motion,
    void* context,
    uint32_t (*clock)(void*)
) {
    if (corners.empty())
        return;
    std::array<int32_t, 4> heights{};
    if (corners.size() != heights.size())
        end_named("selection corners");
    constexpr uint32_t held = 0x1000u;
    const bool hover = (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER) != 0 &&
                       (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | held)) == OA_KINGDOMS_UNIT_ALIVE;
    for (uint32_t n = 0; n < heights.size(); ++n) {
        auto x = corners[n].x;
        auto z = corners[n].z;
        oa::base::game_math::rotate_xz(static_cast<int16_t>(unit.heading), &x, &z);
        CellPoint pos{};
        pos.x = static_cast<int32_t>(static_cast<uint32_t>(unit.pos_x) + static_cast<uint32_t>(x));
        pos.z = diff32(unit.pos_z, z);
        int32_t height = map_ground_height(game, plots, pos);
        if (height < 0)
            return;
        if (hover) {
            const auto now = require_call(clock, "display clock")(context);
            if (!motion)
                end_named("hover motion");
            height = std::max(height, static_cast<int32_t>(game.sea_level)) +
                     hover_offset(game, unit, def, *motion, n, now);
        }
        heights[n] = height;
    }
    const auto first = (heights[0] + heights[1]) / 2;
    const auto last = (heights[2] + heights[3]) / 2;
    unit.pos_y = static_cast<int32_t>(
        (static_cast<uint32_t>(unit.pos_y) & 0xffffu) |
        static_cast<uint32_t>(shift_up((first + last) / 2))
    );
    unit.pitch = oa::base::game_math::direction(
        last - first, slope_span(corners[0].z, corners[3].z, def.pitch_scale)
    );
    unit.bank = oa::base::game_math::direction(
        heights[0] - heights[1], slope_span(corners[0].x, corners[1].x, def.bank_scale)
    );
}

void map_settle_placed_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const SettleHooks& hooks
) {
    const uint32_t flags = unit.flags;
    if ((flags & settle_flag) == 0 && (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER) == 0) {
        return;
    }
    unit.flags = flags & ~settle_flag;
    if (unit.motion == 0 || (flags & occupy_bits) != ground_occupy) {
        return;
    }
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_UPRIGHT) != 0) {
        map_set_hover_or_ground_height(game, plots, unit, def);
        return;
    }
    if ((def.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0) {
        const uint32_t mixed =
            static_cast<uint32_t>(def.waterline) * floater_scale + game.sea_level;
        unit.pos_y = static_cast<int32_t>(mixed << height_shift);
        return;
    }
    require_call(hooks.settle_pieces, "settle_pieces")(hooks.context, unit);
}

void sim_scale_armor_work_by_distance(
    const KingdomsUnit& source,
    KingdomsUnit& target,
    const KingdomsAdjust& adjust,
    const KingdomsPlayer& source_seat,
    const KingdomsPlayer& target_seat
) {
    scale_work(target.armor_work, false, source, target, adjust, source_seat, target_seat);
}

void sim_scale_attack_work_by_distance(
    const KingdomsUnit& source,
    KingdomsUnit& target,
    const KingdomsAdjust& adjust,
    const KingdomsPlayer& source_seat,
    const KingdomsPlayer& target_seat
) {
    scale_work(target.attack_work, true, source, target, adjust, source_seat, target_seat);
}

void sim_refresh_tracked_point(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint8_t cruise_byte,
    const void* tracked,
    TrackedPoint& point,
    const TrackHooks& hooks
) {
    if (tracked == nullptr) {
        return;
    }
    const CellPoint previous = point.point;
    require_call(hooks.write_point, "write_point")(hooks.context, point.point);
    point.delta_x = diff32(point.point.x, previous.x);
    point.delta_y = diff32(point.point.y, previous.y);
    point.delta_z = diff32(point.point.z, previous.z);
    const double dx = static_cast<double>(static_cast<int32_t>(
        static_cast<uint32_t>(unit.pos_x) - static_cast<uint32_t>(point.point.x)
    ));
    const double dz = static_cast<double>(static_cast<int32_t>(
        static_cast<uint32_t>(unit.pos_z) - static_cast<uint32_t>(point.point.z)
    ));
    const int32_t distance = low32_trunc(oa::base::game_math::square_root(dx * dx + dz * dz));
    bool cruise = distance > track_cruise_distance;
    if (!cruise) {
        const int32_t kind = require_call(hooks.cruise_kind, "cruise_kind")(hooks.context);
        cruise = kind == cruise_kind_select;
    }
    if (cruise) {
        int32_t sum = static_cast<int32_t>(cruise_byte) + def.cruise_alt;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_CRUISE_SIGNED) != 0) {
            sum = def.cruise_alt + static_cast<int32_t>(game.sea_level);
        }
        point.point.y = shift_up(sum);
    }
    bool rewrite = distance > track_heading_distance;
    if (!rewrite) {
        const int32_t held =
            require_call(hooks.hold_heading, "hold_heading")(hooks.context, &point.heading);
        rewrite = held == 0 && distance > track_heading_hold;
    }
    if (rewrite) {
        const CellPoint from{unit.pos_x, unit.pos_y, unit.pos_z};
        const int32_t heading =
            oa::kingdoms::sim::movement::sim_heading_between_points(from, point.point);
        point.heading = static_cast<uint16_t>(heading);
    }
    if (require_call(hooks.notice, "notice")(hooks.context, unit) != 0) {
        require_call(hooks.emit_notice, "emit_notice")(hooks.context, notice_code);
        if (require_call(hooks.notice_done, "notice_done")(hooks.context) == 0) {
            require_call(hooks.release, "release")(hooks.context, 0);
        }
    }
}

void map_save_plot_nibbles(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    std::span<uint8_t> packed,
    oa::data::save_bank::Bank* bank
) {
    oa::data::save_bank::bank_open_account(bank, account_name);
    const int32_t count = nibble_count(game);
    if (packed.data() == nullptr) {
        return;
    }
    if (count > 0 && packed.size() < static_cast<std::size_t>(count)) {
        end_named("buffer");
    }
    for (int32_t index = 0; index < count; ++index) {
        const auto slot = static_cast<std::size_t>(index);
        const auto first = static_cast<std::size_t>(index * nibble_pair);
        if (first + 1 >= plots.size()) {
            end_named("plot");
        }
        const uint32_t high = static_cast<uint32_t>(plots[first].metal) << nibble_shift;
        packed[slot] = static_cast<uint8_t>(high | plots[first + 1].metal);
    }
    oa::data::save_bank::bank_open_blob_name(bank, blob_name);
    oa::data::save_bank::bank_blob_write(bank, packed.data(), static_cast<uint32_t>(count));
}

void map_load_plot_nibbles(
    const KingdomsGame& game,
    std::span<MapPlot> plots,
    std::span<uint8_t> packed,
    oa::data::save_bank::Bank* bank
) {
    if (!oa::data::save_bank::bank_open_account(bank, account_name)) {
        return;
    }
    if (!oa::data::save_bank::bank_open_blob_name(bank, blob_name)) {
        return;
    }
    const int32_t count = nibble_count(game);
    const uint32_t count_bits = static_cast<uint32_t>(count);
    if (static_cast<uint32_t>(oa::data::save_bank::bank_blob_size(bank)) != count_bits) {
        return;
    }
    if (packed.data() == nullptr) {
        return;
    }
    if (count > 0 && packed.size() < static_cast<std::size_t>(count)) {
        return;
    }
    const uint32_t got = oa::data::save_bank::bank_blob_read(bank, packed.data(), count_bits);
    if (got < count_bits || count <= 0) {
        return;
    }
    for (int32_t index = 0; index < count; ++index) {
        const auto slot = static_cast<std::size_t>(index);
        const auto first = static_cast<std::size_t>(index * nibble_pair);
        if (first + 1 >= plots.size()) {
            end_named("plot");
        }
        plots[first].metal = static_cast<uint8_t>(packed[slot] >> nibble_shift);
        plots[first + 1].metal = static_cast<uint8_t>(packed[slot] & nibble_mask);
    }
}

void sim_attribute_impact_value(
    KingdomsShot& shot,
    KingdomsUnit& unit,
    const KingdomsPlayer* owner_seat,
    ImpactScore score,
    const ImpactHooks& hooks
) {
    int32_t value = 0;
    if (score == nullptr) {
        value = require_call(hooks.scatter, "scatter")(hooks.context, shot, unit, attribute_scale);
    } else {
        value = score(hooks.context, shot, unit, attribute_scale);
    }
    value = static_cast<int32_t>(static_cast<uint32_t>(value) & attribute_mask);
    if (shot.owner == 0) {
        return;
    }
    if (owner_seat == nullptr) {
        end_named("owner");
    }
    int32_t second = value;
    int32_t third = 0;
    if (shot.owner_byte == unit.seat_byte) {
        second = 0;
        third = value;
    }
    require_call(hooks.mark, "mark")(hooks.context, owner_seat->squad_group, shot, second, third);
}

void sim_resolve_area_impact(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsShot& shot,
    const KingdomsWeapon& weapon,
    KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const KingdomsPlayer* owner_seat,
    int32_t mission_suppress,
    uint8_t prepare,
    uint8_t spawn,
    ImpactScore score,
    const ImpactHooks& hooks
) {
    const CellPoint pos{shot.live_x, shot.live_y, shot.live_z};
    bool underwater = false;
    const MapPlot* plot = map_plot_cell_at_world(game, plots, pos);
    if (plot != nullptr) {
        underwater = plot->high_height < game.sea_level;
    }
    if (prepare != 0) {
        require_call(hooks.prepare, "prepare")(hooks.context, shot);
    }
    if (mission_suppress != 0 && underwater && unit == nullptr) {
        if (prepare == 0) {
            return;
        }
        require_call(hooks.prepare, "prepare")(hooks.context, shot);
        return;
    }
    if (weapon.shake_duration != 0) {
        const int32_t visible =
            require_call(hooks.shake_visible, "shake_visible")(hooks.context, pos);
        int32_t radius = weapon.shake_magnitude;
        if (visible == 0) {
            radius /= shake_half;
        }
        require_call(hooks.shake, "shake")(hooks.context, radius, weapon.shake_duration);
    }
    int32_t effect = weapon.explosion_class;
    if (underwater && unit == nullptr) {
        require_call(hooks.play_sound, "play_sound")(
            hooks.context, weapon.sound_water, sound_channel, pos
        );
        effect = weapon.water_or_lava_class;
    } else {
        if (weapon.sound_hit_class == OA_KINGDOMS_SOUND_CLASS_NONE) {
            require_call(hooks.play_sound, "play_sound")(
                hooks.context, weapon.sound_hit, sound_channel, pos
            );
        } else {
            const char* body = nullptr;
            if (unit != nullptr) {
                if (def == nullptr) {
                    end_named("definition");
                }
                body = def->body_type;
            }
            require_call(hooks.play_class, "play_class")(
                hooks.context,
                static_cast<int32_t>(weapon.sound_hit_class),
                body,
                sound_channel,
                pos
            );
        }
        if ((weapon.flags & flash_flag) != 0) {
            require_call(hooks.mark_flash, "mark_flash")(hooks.context, pos, 0);
            effect = OA_KINGDOMS_NO_EXPLOSION;
            spawn = 0;
        } else {
            effect = weapon.explosion_class;
        }
    }
    if (effect != OA_KINGDOMS_NO_EXPLOSION && spawn == spawn_once) {
        require_call(hooks.spawn_effect, "spawn_effect")(
            hooks.context, pos, effect, weapon.lightmap
        );
    }
    if (shot.owner_byte == OA_KINGDOMS_PLAYER_COUNT) {
        return;
    }
    if (shot.owner_byte >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
        end_named("seat");
    }
    const KingdomsPlayer& seat = game.players[shot.owner_byte];
    if (seat.occupied != 0 && seat.status == skip_status) {
        return;
    }
    if (weapon.area_of_effect < wide_area && unit != nullptr) {
        sim_attribute_impact_value(shot, *unit, owner_seat, score, hooks);
        return;
    }
    require_call(hooks.scatter_wide, "scatter_wide")(hooks, shot, score);
}

void map_draw_terrain(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    std::span<const TerrainTexel> texels,
    std::span<const TerrainTile> tiles,
    std::span<const float> wave_a,
    std::span<const float> wave_b,
    const WaveSettings& waves,
    int32_t screen_w,
    int32_t screen_h,
    const TerrainDrawHooks& hooks
) {
    const int32_t view_x = game.view_x;
    const int32_t view_y = game.view_y;
    const int32_t map_x = float_bits(game.map_x);
    const int32_t map_y = float_bits(game.map_y);
    const int32_t column0 = toward_zero_div32(view_x);
    const int32_t column1 = toward_zero_div32(map_x - 1 + view_x);
    const int32_t row0 = toward_zero_div32(view_y);
    const int32_t row1 = toward_zero_div32(map_y - 1 + view_y);
    int32_t screen_x0 = screen_w - signed_remainder(view_x);
    int32_t screen_y = screen_h - signed_remainder(view_y);
    require_call(hooks.begin_scene, "begin_scene")(hooks.context);
    if (require_call(hooks.device, "device")(hooks.context) == nullptr) {
        end_named("terrain device");
    }
    require_call(hooks.begin_pass, "begin_pass")(hooks.context, terrain_pass);
    const bool detail =
        waves.detail != 0 &&
        require_call(hooks.detail_ready, "detail_ready")(hooks.context, detail_query) != 0;
    double phase = 0.0;
    if (detail) {
        require_call(hooks.set_state, "set_state")(hooks.context, state_alpha, alpha_on);
        require_call(hooks.set_state, "set_state")(hooks.context, state_src, src_modulate);
        require_call(hooks.set_state, "set_state")(hooks.context, state_fog, fog_on);
        const double ratio = require_call(hooks.clock_ratio, "clock_ratio")(hooks.context);
        const auto chopped = static_cast<uint32_t>(low32_trunc(ratio * phase_scale));
        phase = static_cast<double>(chopped) * phase_step;
    }
    for (int32_t row = row0; row < row1 + index_past_last; ++row) {
        const int32_t base = game.map_tiles_x * row / row_half + column0;
        const TerrainTexel& row_texel = texel_at(texels, base);
        float u_scale = 0.0f;
        float v_scale = 0.0f;
        tile_scales(tile_at(tiles, row_texel.tile), u_scale, v_scale);
        int32_t screen_x = screen_x0;
        int32_t run = 0;
        for (int32_t column = column0; column < column1 + index_past_last; ++column) {
            const int32_t index = base + (column - column0);
            const TerrainTexel& texel = texel_at(texels, index);
            if (detail) {
                const TerrainTile& tile = tile_at(tiles, texel.tile);
                require_call(hooks.set_state, "set_state")(
                    hooks.context, state_texture, static_cast<int32_t>(tile.texture)
                );
                require_call(hooks.set_state, "set_state")(hooks.context, state_blend, blend_on);
                draw_detail_cell(
                    game,
                    plots,
                    hooks,
                    waves,
                    wave_a,
                    wave_b,
                    phase,
                    column,
                    row,
                    screen_x,
                    screen_y,
                    texel,
                    u_scale,
                    v_scale
                );
            } else {
                const int32_t next = column + 1;
                const bool past = next >= column1 + index_past_last;
                bool split = past;
                if (!past) {
                    const TerrainTexel& following = texel_at(texels, index + 1);
                    const uint32_t next_u = following.u;
                    split = texel.tile != following.tile ||
                            static_cast<uint32_t>(texel.u) + 1u != next_u || texel.v != following.v;
                }
                if (split) {
                    const TerrainTile& tile = tile_at(tiles, texel.tile);
                    draw_merged(
                        hooks,
                        static_cast<int32_t>(tile.texture),
                        screen_x,
                        screen_y,
                        run,
                        texel.u,
                        texel.v,
                        u_scale,
                        v_scale
                    );
                    run = 0;
                } else {
                    ++run;
                }
            }
            screen_x += cell_pixels;
        }
        screen_y += cell_pixels;
    }
    if (detail) {
        require_call(hooks.set_state, "set_state")(hooks.context, state_src, src_after);
        require_call(hooks.set_state, "set_state")(hooks.context, state_blend, blend_after);
        require_call(hooks.set_state, "set_state")(hooks.context, state_fog, fog_off);
    }
    require_call(hooks.begin_scene, "begin_scene")(hooks.context);
    require_call(hooks.end_scene, "end_scene")(hooks.context);
}

void map_draw_segment_if_visible(
    const KingdomsGame& game,
    const SegmentEnds& ends,
    const KingdomsMatchSettings& settings,
    std::span<const uint16_t> sight_words,
    std::span<const uint8_t> sight_bytes,
    int32_t scene_mark,
    const SegmentMark* mark,
    const SegmentHooks& hooks
) {
    const int32_t first =
        require_call(hooks.endpoint_visible, "endpoint_visible")(hooks.context, ends.first);
    if (first == 0 &&
        require_call(hooks.endpoint_visible, "endpoint_visible")(hooks.context, ends.second) == 0) {
        return;
    }
    if (game.periodic_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
        end_named("seat");
    }
    const KingdomsPlayer& seat = game.players[game.periodic_seat];
    if (!seat_sees_end(game, seat, ends.first, settings, sight_words, sight_bytes) &&
        !seat_sees_end(game, seat, ends.second, settings, sight_words, sight_bytes)) {
        return;
    }
    if (scene_mark != 0) {
        const int32_t dx = high_half(ends.hud.x) - game.view_x;
        const int32_t dy = (high_half(ends.hud.z) - (high_half(ends.hud.y) >> 1)) - game.view_y;
        const int32_t key = require_call(hooks.hud_key, "hud_key")(hooks.context, mark);
        require_call(hooks.draw_hud, "draw_hud")(hooks.context, key, dx, dy, 0, 0, 0);
    }
    require_call(hooks.begin_scene, "begin_scene")(hooks.context);
    if (require_call(hooks.device, "device")(hooks.context) == nullptr) {
        end_named("terrain device");
    }
    require_call(hooks.begin_pass, "begin_pass")(hooks.context, segment_pass);
    require_call(hooks.draw_object, "draw_object")(hooks.context);
    require_call(hooks.begin_scene, "begin_scene")(hooks.context);
    require_call(hooks.end_scene, "end_scene")(hooks.context);
}

std::span<const std::string_view> terrain_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::map
