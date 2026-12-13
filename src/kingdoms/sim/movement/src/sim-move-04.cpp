// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Motion flags, one carried or ground step, and the movement-class grids.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::movement {
namespace {

constexpr int32_t k_damp_numer = 0xf333;
constexpr int32_t k_damp_shift = 16;
constexpr double k_half = 0.5;
constexpr double k_neg_half = -0.5;
constexpr double k_hundred = 100.0;
constexpr double k_percent_scale = 0.00152587890625;
constexpr double k_inv_65536 = 1.52587890625e-05;
constexpr double k_scale_65536 = 65536.0;
constexpr float k_inv_65536_f = 1.52587890625e-05f;
constexpr float k_steer_floor = 8.0f;
constexpr double k_atan_scale = 10430.37835047;
constexpr double k_gravity_scale = 19.99877937137626;
constexpr int32_t k_class_walk = 32;
constexpr int32_t k_shore_count = 24;
constexpr int32_t k_slot_count = 24;
constexpr uint32_t k_near_lag = 10;
constexpr uint32_t k_far_lag = 0x96;
constexpr int32_t k_flyer_floor = 0x40000;
constexpr int32_t k_flyer_base = 0x10000;
constexpr int32_t k_grid_round = 7;
constexpr int32_t k_grid_shift = 3;
constexpr uint32_t k_position_written = 0x4000;
constexpr uint32_t k_road_bit = 0x800;
constexpr int k_road_shift = 11;
constexpr uint32_t k_drop_surface = 0xe7ff;
constexpr uint32_t k_band_clear = 0xfffffff3u;
constexpr uint32_t k_water_bit = 0x1000;
constexpr uint32_t k_blocked_bit = 4;
constexpr uint32_t k_first_block = 8;
constexpr uint32_t k_block_clear = 0xfff3;
constexpr uint32_t k_mode_mask = 3;
constexpr uint32_t k_flag_keep = 0xe001;
constexpr int32_t k_open_depth = 10000;
constexpr int32_t k_closed_depth = -10000;
constexpr int32_t k_cell_bias = 0x80000;
constexpr int32_t k_cell_shift = 20;
constexpr int32_t k_cell_half = 0x7ffff;
constexpr int32_t k_cell_tight = 0x40000;
constexpr int32_t k_div5_magic = 0x66666667;
constexpr uint32_t k_slope_open = 0xff;
constexpr int32_t k_wide_low = static_cast<int32_t>(0xfff80001);

[[noreturn]] void missing_record(const char* name) noexcept {
    std::fprintf(stderr, "missing record: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Function>
Function require_hook(Function function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

[[nodiscard]] int32_t mul_shift16(int32_t left, int32_t right) noexcept {
    const int64_t product = static_cast<int64_t>(left) * static_cast<int64_t>(right);
    return static_cast<int32_t>(product >> k_damp_shift);
}

[[nodiscard]] int32_t wrapping_neg(int32_t value) noexcept {
    return static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

[[nodiscard]] int32_t wrapping_abs(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t mask = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ mask) - mask);
}

[[nodiscard]] const KingdomsUnitDef* definition_of(const UnitLinks& links) {
    if (links.definition == nullptr) {
        missing_record("definition");
    }
    return links.definition;
}

[[nodiscard]] const KingdomsPlayer* seat_of(const UnitLinks& links) {
    if (links.seat == nullptr) {
        missing_record("seat");
    }
    return links.seat;
}

[[nodiscard]] const Motion* named_motion(const KingdomsUnit& unit, const UnitLinks& links) {
    if (unit.motion == 0 || links.motion == nullptr) {
        missing_record("motion");
    }
    return links.motion;
}

[[nodiscard]] int32_t length_of(int32_t first, int32_t second) noexcept {
    volatile double left = static_cast<double>(first);
    volatile double right = static_cast<double>(second);
    volatile double sum = left * left + right * right;
    volatile double root = std::sqrt(sum);
    return oa::base::game_math::truncate_low32(root);
}

[[nodiscard]] int32_t length_of(int32_t first, int32_t second, int32_t third) noexcept {
    volatile double a = static_cast<double>(first);
    volatile double b = static_cast<double>(second);
    volatile double c = static_cast<double>(third);
    volatile double sum = a * a + b * b + c * c;
    volatile double root = std::sqrt(sum);
    return oa::base::game_math::truncate_low32(root);
}

[[nodiscard]] int32_t
three_way(uint16_t flags, int32_t plain, int32_t road, int32_t water) noexcept {
    if ((flags & k_road_bit) != 0) {
        return mul_shift16(road, plain);
    }
    if ((flags & k_water_bit) != 0) {
        return mul_shift16(water, plain);
    }
    return plain;
}

[[nodiscard]] int32_t clamp_percent(int32_t value, int32_t limit) noexcept {
    if (value < -limit) {
        return -limit;
    }
    if (value > limit) {
        return limit;
    }
    return value;
}

[[nodiscard]] int32_t percent_of(int32_t numerator, int32_t divisor, double half) noexcept {
    volatile double numer = static_cast<double>(numerator) * k_percent_scale;
    volatile double denom = static_cast<double>(divisor) * k_inv_65536;
    volatile double ratio = numer / denom;
    volatile double biased = ratio + half;
    return oa::base::game_math::truncate_low32(biased);
}

[[nodiscard]] uint16_t heading_of(int32_t component, int32_t scale) noexcept {
    volatile double radians =
        std::atan2(static_cast<double>(component), static_cast<double>(scale));
    volatile double scaled = radians * k_atan_scale;
    const double nearest = std::nearbyint(scaled);
    if (!std::isfinite(nearest)) {
        return 0;
    }
    const auto bits = static_cast<int64_t>(nearest);
    return static_cast<uint16_t>(static_cast<uint32_t>(static_cast<int32_t>(bits)));
}

[[nodiscard]] int32_t half_toward_zero(int32_t value) noexcept {
    const int32_t sign = value < 0 ? -1 : 0;
    return (value - sign) >> 1;
}

[[nodiscard]] int32_t divide_by_five(int32_t value) noexcept {
    const int64_t wide = static_cast<int64_t>(value) * static_cast<int64_t>(k_div5_magic);
    int32_t high = static_cast<int32_t>(wide >> 32);
    high >>= 1;
    const int32_t sign = high < 0 ? 1 : 0;
    return high + sign;
}

[[nodiscard]] uint32_t load_u32(const void* bytes) noexcept {
    uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof value);
    return value;
}

void store_u32(void* bytes, uint32_t value) noexcept {
    std::memcpy(bytes, &value, sizeof value);
}

[[nodiscard]] int32_t
kept_word(const data::defs_movement::MovementClass& move_class, int index) noexcept {
    return static_cast<int32_t>(load_u32(move_class.kept + static_cast<std::size_t>(index) * 4u));
}

void store_kept_word(
    data::defs_movement::MovementClass& move_class, int index, int32_t value
) noexcept {
    store_u32(move_class.kept + static_cast<std::size_t>(index) * 4u, static_cast<uint32_t>(value));
}

void release_ref(uint32_t ref, const ClassMotionHooks& hooks) {
    if (ref == 0) {
        return;
    }
    require_hook(hooks.release_block, "release_block")(hooks.context, ref);
}

void release_triple(uint8_t* slot, const ClassMotionHooks& hooks) {
    release_ref(load_u32(slot), hooks);
    store_u32(slot, 0);
    store_u32(slot + 4, 0);
    store_u32(slot + 8, 0);
}

[[nodiscard]] int32_t grid_word_count(int32_t width, int32_t height) noexcept {
    const uint32_t groups =
        (static_cast<uint32_t>(height) + static_cast<uint32_t>(k_grid_round)) >> k_grid_shift;
    return static_cast<int32_t>(groups * static_cast<uint32_t>(width));
}

[[nodiscard]] uint32_t nibble_at(
    const data::defs_movement::MovementClass& move_class,
    const ClassGrid& grid,
    int32_t column,
    int32_t row
) {
    const int32_t group = row >> k_grid_shift;
    const uint32_t index =
        static_cast<uint32_t>(kept_word(move_class, 0)) * static_cast<uint32_t>(group) +
        static_cast<uint32_t>(column);
    const int32_t signed_index = static_cast<int32_t>(index);
    if (grid.cells.data() == nullptr || signed_index < 0 ||
        static_cast<std::size_t>(signed_index) >= grid.cells.size()) {
        missing_record("class_grid");
    }
    const uint32_t shift = (static_cast<uint32_t>(row) & 7u) * 4u;
    return (grid.cells[static_cast<std::size_t>(signed_index)] >> shift) & 7u;
}

void write_cost(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    int32_t column,
    int32_t row,
    uint32_t cost
) {
    (void)nibble_at(move_class, grid, column, row);
    map::map_store_packed_3bit(move_class, grid.cells.data(), column, row, cost);
}

[[nodiscard]] int32_t clamp_low(int32_t value) noexcept {
    return value < 0 ? 0 : value;
}

[[nodiscard]] int32_t clamp_high(int32_t value, uint32_t limit) noexcept {
    if (static_cast<uint32_t>(value) > limit) {
        return static_cast<int32_t>(limit);
    }
    return value;
}

[[nodiscard]] bool ascii_equal(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr) {
        return false;
    }
    while (*left != '\0' && *right != '\0') {
        auto a = static_cast<unsigned char>(*left++);
        auto b = static_cast<unsigned char>(*right++);
        if (a != b) {
            if (a >= 'A' && a <= 'Z') {
                a = static_cast<unsigned char>(a + 0x20);
            }
            if (b >= 'A' && b <= 'Z') {
                b = static_cast<unsigned char>(b + 0x20);
            }
            if (a != b) {
                return false;
            }
        }
    }
    return *left == *right;
}

void store_u16(uint8_t* bytes, uint16_t value) noexcept {
    std::memcpy(bytes, &value, sizeof value);
}

[[nodiscard]] uint32_t packed_cell(const KingdomsUnit& unit) noexcept {
    return load_u32(unit.cell);
}

[[nodiscard]] uint32_t packed_footprint(const KingdomsUnit& unit) noexcept {
    return load_u32(&unit.footprint_x);
}

[[nodiscard]] int32_t cell_index(int32_t position, int16_t footprint) noexcept {
    const uint32_t shifted = static_cast<uint32_t>(static_cast<int32_t>(footprint)) << 19;
    const int32_t pulled = static_cast<int32_t>(static_cast<uint32_t>(position) - shifted);
    return static_cast<int32_t>(
               static_cast<uint32_t>(pulled) + static_cast<uint32_t>(k_cell_bias)
           ) >>
           k_cell_shift;
}

[[nodiscard]] void* navigator_object(const Motion& motion, const LiveNavigator& live) {
    if (motion.navigator == 0 || live.object == nullptr) {
        missing_record("navigator");
    }
    return live.object;
}

void sample_class(
    data::defs_movement::MovementClass& move_class,
    const KingdomsUnit& unit,
    const ClassMotionHooks& hooks
) {
    require_hook(hooks.sample_passability, "sample_passability")(
        hooks.context, move_class, packed_cell(unit), packed_footprint(unit)
    );
}

void take_phase(KingdomsGame& game, const ClassMotionHooks& hooks, int32_t phase) {
    if (game.phase_timer.phase_marks == 0) {
        return;
    }
    require_hook(hooks.accumulate_phase, "accumulate_phase")(hooks.context, game, phase);
}

[[nodiscard]] int32_t scaled_rate(uint16_t rate, int32_t multiplier) noexcept {
    volatile double factor = static_cast<double>(multiplier);
    volatile double value = static_cast<double>(rate);
    volatile double product = factor * value;
    volatile double scaled = product * k_inv_65536;
    return oa::base::game_math::truncate_low32(scaled);
}

[[nodiscard]] int32_t
turn_divisor(uint16_t rate, uint16_t flags, const KingdomsUnitDef& def) noexcept {
    int32_t value = rate;
    if ((flags & k_road_bit) != 0) {
        value = scaled_rate(rate, def.road_multiplier);
    } else if ((flags & k_water_bit) != 0) {
        value = scaled_rate(rate, def.water_multiplier);
    }
    return value;
}

} // namespace

void sim_damp_and_bank(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const int32_t delta[3]
) {
    const int32_t damped_x = mul_shift16(motion.damped_x, k_damp_numer) + delta[0];
    const int32_t damped_y = mul_shift16(motion.damped_y, k_damp_numer) + delta[1];
    const int32_t damped_z = mul_shift16(motion.damped_z, k_damp_numer) + delta[2];
    motion.damped_x = damped_x;
    motion.damped_y = damped_y;
    motion.damped_z = damped_z;
    int32_t rotated_x = damped_x;
    int32_t rotated_z = damped_z;
    oa::base::game_math::rotate_xz(static_cast<int16_t>(unit.heading), &rotated_x, &rotated_z);
    const KingdomsUnitDef* definition = definition_of(links);
    volatile double gravity = static_cast<double>(game.gravity) * k_gravity_scale;
    const int32_t scale = oa::base::game_math::truncate_low32(gravity);
    const int32_t negated = wrapping_neg(rotated_x);
    unit.bank = heading_of(mul_shift16(definition->bank_scale, negated), scale);
    unit.pitch = heading_of(mul_shift16(definition->pitch_scale, negated), scale);
}

void sim_set_motion_mode(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    int32_t mode,
    const ClassMotionHooks& hooks
) {
    const uint16_t flags = motion.flags;
    if ((flags & k_mode_mask) == static_cast<uint32_t>(mode)) {
        return;
    }
    if (mode == 1) {
        motion.along = 0;
        motion.speed = 0;
        motion.cross = 0;
        motion.lateral = 0;
        const int32_t zero[3] = {};
        sim_damp_and_bank(motion, unit, game, links, zero);
        require_hook(hooks.send_activity, "send_activity")(hooks.context, unit, mode, 0);
    } else {
        require_hook(hooks.send_activity, "send_activity")(hooks.context, unit, 1, 1);
    }
    const auto low = static_cast<uint16_t>(static_cast<uint8_t>(mode));
    motion.flags = static_cast<uint16_t>(((flags ^ low) & k_mode_mask) ^ flags);
}

void sim_step_flyer_velocity(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks
) {
    if ((motion.flags & k_mode_mask) != 2) {
        motion.along = 0;
        motion.speed = 0;
        motion.turn = 0;
        motion.cross = 0;
        motion.lateral = 0;
        return;
    }
    const int32_t old_along = motion.along;
    const int32_t old_cross = motion.cross;
    const int32_t old_lateral = motion.lateral;
    int32_t goal[3] = {};
    int32_t desired[3] = {};
    uint16_t aim_heading = 0;
    require_hook(hooks.navigator_aim, "navigator_aim")(
        hooks.context, navigator_object(motion, navigator), goal, desired, &aim_heading
    );
    const KingdomsUnitDef* definition = definition_of(links);
    const Motion* named = named_motion(unit, links);
    (void)three_way(
        named->flags,
        definition->max_velocity,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const Motion* named_again = named_motion(unit, links);
    const int32_t cap_b = three_way(
        named_again->flags,
        definition->max_velocity,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const uint16_t scale_flags = named_motion(unit, links)->flags;
    const int32_t acceleration = three_way(
        scale_flags,
        definition->acceleration,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const int32_t chosen = acceleration < cap_b ? acceleration : cap_b;
    volatile float accel_f = static_cast<float>(chosen) * k_inv_65536_f;
    const Motion* third = named_motion(unit, links);
    const int32_t cap_c = three_way(
        third->flags,
        definition->max_velocity,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const Motion* fourth = named_motion(unit, links);
    const int32_t cap_d = three_way(
        fourth->flags,
        definition->max_velocity,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const uint16_t factor_flags = named_motion(unit, links)->flags;
    const int32_t acceleration_again = three_way(
        factor_flags,
        definition->acceleration,
        definition->road_multiplier,
        definition->water_multiplier
    );
    const int32_t factor_min = acceleration_again < cap_d ? acceleration_again : cap_d;
    volatile double min_d = static_cast<double>(factor_min);
    volatile double cap_d_value = static_cast<double>(cap_c);
    volatile double left = min_d * k_inv_65536;
    volatile double right = cap_d_value * k_inv_65536;
    volatile double quot = left / right;
    volatile double widened = quot * k_scale_65536;
    const int32_t factor = k_flyer_base - oa::base::game_math::truncate_low32(widened);
    motion.along = mul_shift16(motion.along, factor);
    motion.cross = mul_shift16(motion.cross, factor);
    motion.lateral = mul_shift16(motion.lateral, factor);
    volatile double along_d = static_cast<double>(motion.along);
    volatile double lateral_d = static_cast<double>(motion.lateral);
    volatile double hypot_root = std::sqrt(along_d * along_d + lateral_d * lateral_d);
    volatile float hypot_f = static_cast<float>(hypot_root) * k_inv_65536_f;
    const uint16_t brake_flags = named_motion(unit, links)->flags;
    const int32_t brake = three_way(
        brake_flags,
        definition->brake_rate,
        definition->road_multiplier,
        definition->water_multiplier
    );
    volatile float brake_f = static_cast<float>(brake) * k_inv_65536_f;
    if (hypot_f > brake_f) {
        volatile float brake_ratio = brake_f / hypot_f;
        volatile double brake_scale = static_cast<double>(brake_ratio) * k_scale_65536;
        const int32_t brake_factor = oa::base::game_math::truncate_low32(brake_scale);
        const int32_t lateral_before = motion.lateral;
        motion.along = mul_shift16(motion.along, brake_factor);
        motion.lateral = mul_shift16(lateral_before, brake_factor);
        volatile double excess_d = static_cast<double>(hypot_f - brake_f) * k_scale_65536;
        const int32_t excess = oa::base::game_math::truncate_low32(excess_d);
        motion.along += wrapping_neg(oa::base::game_math::sine_scaled(unit.heading, excess));
        motion.lateral += wrapping_neg(oa::base::game_math::cosine_scaled(unit.heading, excess));
    }
    const int32_t dx = unit.pos_x - goal[0];
    const int32_t dy = unit.pos_y - goal[1];
    const int32_t dz = unit.pos_z - goal[2];
    const int32_t along_delta = motion.along - desired[0];
    const int32_t lateral_delta = motion.lateral - desired[2];
    int32_t altitude = 0;
    std::memcpy(&altitude, unit.block_after_sight, sizeof altitude);
    if (altitude != game.altitude_limit) {
        const int32_t speed = motion.speed;
        const int32_t masked = speed & ~3;
        int32_t limit = masked < k_flyer_floor ? k_flyer_base : speed >> 2;
        if (dy > 0) {
            const int32_t quarter = dy >> 2;
            if (wrapping_abs(dx) < quarter && wrapping_abs(dz) < quarter) {
                limit += limit;
            }
        }
        const int32_t neg_limit = wrapping_neg(limit);
        if (dy <= neg_limit) {
            motion.cross = limit;
        } else if (dy >= limit) {
            motion.cross = neg_limit;
        } else {
            motion.cross = wrapping_neg(dy);
        }
    }
    const auto heading_delta =
        static_cast<uint32_t>(static_cast<uint16_t>(aim_heading - unit.heading));
    volatile float fdx = static_cast<float>(dx);
    volatile float fdz = static_cast<float>(dz);
    volatile float dist_sq = fdx * fdx + fdz * fdz;
    volatile float dist_f = std::sqrt(dist_sq) * k_inv_65536_f;
    require_hook(hooks.turn_direction, "turn_direction")(
        hooks.context, motion, unit, heading_delta, 0
    );
    volatile float floor = dist_f;
    if (!(dist_f >= k_steer_floor)) {
        floor = k_steer_floor;
    }
    volatile float doubled = accel_f + accel_f;
    volatile float steer_ratio = doubled / floor;
    volatile float steer = -std::sqrt(steer_ratio);
    volatile float x_scaled = static_cast<float>(dx) * steer;
    volatile float x_world = x_scaled * k_inv_65536_f;
    volatile float along_world = static_cast<float>(along_delta) * k_inv_65536_f;
    volatile float x_comp = x_world - along_world;
    volatile float z_scaled = static_cast<float>(dz) * steer;
    volatile float z_world = z_scaled * k_inv_65536_f;
    volatile float lateral_world = static_cast<float>(lateral_delta) * k_inv_65536_f;
    volatile float z_comp = z_world - lateral_world;
    volatile float hyp = std::sqrt(x_comp * x_comp + z_comp * z_comp);
    volatile float x_out = x_comp;
    volatile float z_out = z_comp;
    if (hyp > accel_f) {
        volatile float bring = accel_f / hyp;
        x_out = x_comp * bring;
        z_out = z_comp * bring;
    }
    volatile double x_fixed = static_cast<double>(x_out) * k_scale_65536;
    volatile double z_fixed = static_cast<double>(z_out) * k_scale_65536;
    motion.along += oa::base::game_math::truncate_low32(x_fixed);
    motion.lateral += oa::base::game_math::truncate_low32(z_fixed);
    motion.speed = length_of(motion.along, motion.cross, motion.lateral);
    const int32_t delta[3] = {
        motion.along - old_along, motion.cross - old_cross, motion.lateral - old_lateral
    };
    sim_damp_and_bank(motion, unit, game, links, delta);
}

namespace {

void rewrite_velocity(Motion& motion, KingdomsUnit& unit, const UnitLinks& links, int32_t limit) {
    if (motion.speed <= limit) {
        return;
    }
    const KingdomsUnitDef* definition = definition_of(links);
    const uint16_t flags = named_motion(unit, links)->flags;
    const int32_t again = three_way(
        flags, unit.speed_limit, definition->road_multiplier, definition->water_multiplier
    );
    const int32_t stored =
        (flags & k_blocked_bit) != 0 ? divide_by_five(again) : half_toward_zero(again);
    motion.speed = stored;
    motion.along = wrapping_neg(oa::base::game_math::sine_scaled(unit.heading, stored));
    motion.cross = 0;
    motion.lateral = wrapping_neg(oa::base::game_math::cosine_scaled(unit.heading, stored));
}

int32_t clamp_wide(int32_t value, int32_t base) noexcept {
    const int32_t high = base + k_cell_half;
    if (value > high) {
        return high;
    }
    const int32_t low = base + k_wide_low;
    if (value < low) {
        return low;
    }
    return value;
}

int32_t clamp_tight(int32_t value, int32_t base) noexcept {
    if (value > base + k_cell_tight) {
        return base + k_cell_half;
    }
    if (value < base - k_cell_tight) {
        return base + k_wide_low;
    }
    return value;
}

} // namespace

void sim_step_carried_or_ground(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const ClassMotionHooks& hooks,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
) {
    if (unit.carrier != 0) {
        if (links.carrier == nullptr) {
            missing_record("carrier");
        }
        const KingdomsUnitDef* definition = definition_of(links);
        int32_t piece[3] = {};
        const int32_t piece_index = unit.attach_piece;
        int32_t* written = require_hook(hooks.piece_world_position, "piece_world_position")(
            hooks.context, piece, *links.carrier, piece_index
        );
        if (written == nullptr) {
            missing_record("piece position");
        }
        int32_t place_x = written[0];
        int32_t place_y = written[1];
        int32_t place_z = written[2];
        if ((definition->trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0) {
            const uint32_t line = definition->waterline;
            const uint32_t sea = game.sea_level;
            const auto water_y = static_cast<int32_t>(((line << 16) - line + sea) << 16);
            if (place_y <= water_y) {
                place_y = water_y;
            }
        }
        const uint32_t occupy = motion.flags & k_mode_mask;
        map::sim_move_unit_cell(unit, place_x, place_y, place_z, occupy, world, footprint);
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & k_water_bit) == 0 &&
            unit.build_remaining == 0.0f) {
            PiecePose pose{};
            PiecePose* oriented = require_hook(hooks.piece_orientation, "piece_orientation")(
                hooks.context, &pose, *links.carrier, piece_index
            );
            if (oriented == nullptr) {
                missing_record("piece position");
            }
            unit.bank = static_cast<uint16_t>(oriented->bank_heading);
            unit.heading = static_cast<uint16_t>(oriented->bank_heading >> 16);
            unit.pitch = oriented->pitch;
        }
        if (links.carrier->motion != 0) {
            if (links.carrier_motion == nullptr) {
                missing_record("carrier motion");
            }
            motion.speed = links.carrier_motion->speed;
            motion.along = links.carrier_motion->along;
            motion.cross = links.carrier_motion->cross;
            motion.lateral = links.carrier_motion->lateral;
        } else {
            motion.speed = 0;
            motion.along = 0;
            motion.cross = 0;
            motion.lateral = 0;
        }
        unit.flags &= ~k_position_written;
        motion.flags = static_cast<uint16_t>(motion.flags & k_drop_surface);
        return;
    }
    const int32_t new_x = unit.pos_x + motion.along;
    const int32_t new_y = unit.pos_y + motion.cross;
    const int32_t new_z = unit.pos_z + motion.lateral;
    const int32_t mode = motion.flags & k_mode_mask;
    if (new_x == unit.pos_x && new_z == unit.pos_z && new_y == unit.pos_y &&
        (unit.flags & k_mode_mask) == static_cast<uint32_t>(mode)) {
        return;
    }
    motion.moved_tick = game.sim_tick;
    const int32_t cell_x = cell_index(new_x, unit.footprint_x);
    const int32_t cell_z = cell_index(new_z, unit.footprint_z);
    const auto cell_x16 = static_cast<int16_t>(cell_x);
    const auto cell_z16 = static_cast<int16_t>(cell_z);
    if (cell_x16 == unit.cell[0] && cell_z16 == unit.cell[1] &&
        (unit.flags & k_mode_mask) == static_cast<uint32_t>(mode)) {
        unit.pos_x = new_x;
        unit.pos_y = new_y;
        unit.pos_z = new_z;
        unit.flags |= k_position_written;
        return;
    }
    const KingdomsPlayer* seat = seat_of(links);
    if (seat->occupied != 0 && (seat->status == 1 || seat->status == 2)) {
        const KingdomsUnitDef* definition = definition_of(links);
        uint32_t packed = 0;
        const int16_t pair[2] = {cell_x16, cell_z16};
        std::memcpy(&packed, pair, sizeof packed);
        const int32_t clear = require_hook(hooks.test_move_cells, "test_move_cells")(
            hooks.context, *definition, unit.slot_index, packed, mode, 0
        );
        if (clear != 0) {
            motion.flags = static_cast<uint16_t>(motion.flags & k_block_clear);
        } else if ((motion.flags & k_first_block) != 0) {
            motion.flags = static_cast<uint16_t>(motion.flags | k_blocked_bit);
        } else {
            motion.flags = static_cast<uint16_t>(motion.flags | k_first_block);
        }
    }
    const uint16_t captured = motion.flags;
    int32_t stored_x = new_x;
    int32_t stored_z = new_z;
    if ((captured & k_blocked_bit) == 0 && (captured & k_first_block) == 0) {
        require_hook(hooks.clear_footprint_ids, "clear_footprint_ids")(hooks.context, unit);
        unit.cell[0] = cell_x16;
        unit.cell[1] = cell_z16;
        unit.flags = (unit.flags & ~k_mode_mask) | static_cast<uint32_t>(mode);
        unit.pos_x = new_x;
        unit.pos_y = new_y;
        unit.pos_z = new_z;
        require_hook(hooks.link_unit_plot, "link_unit_plot")(hooks.context, unit);
        unit.flags |= k_position_written;
        return;
    }
    const int32_t base_x =
        (static_cast<int32_t>(unit.footprint_x) + static_cast<int32_t>(unit.cell[0]) * 2) << 19;
    const int32_t base_z =
        (static_cast<int32_t>(unit.footprint_z) + static_cast<int32_t>(unit.cell[1]) * 2) << 19;
    if ((captured & k_blocked_bit) != 0) {
        stored_x = clamp_wide(new_x, base_x);
        stored_z = clamp_wide(new_z, base_z);
        const KingdomsUnitDef* definition = definition_of(links);
        const int32_t cap = three_way(
            named_motion(unit, links)->flags,
            unit.speed_limit,
            definition->road_multiplier,
            definition->water_multiplier
        );
        if (motion.speed > divide_by_five(cap)) {
            rewrite_velocity(motion, unit, links, divide_by_five(cap) - 1);
        }
    } else {
        stored_x = clamp_tight(new_x, base_x);
        stored_z = clamp_tight(new_z, base_z);
        const KingdomsUnitDef* definition = definition_of(links);
        const int32_t cap = three_way(
            named_motion(unit, links)->flags,
            unit.speed_limit,
            definition->road_multiplier,
            definition->water_multiplier
        );
        if (motion.speed > half_toward_zero(cap)) {
            rewrite_velocity(motion, unit, links, half_toward_zero(cap) - 1);
        }
    }
    unit.pos_x = stored_x;
    unit.pos_y = new_y;
    unit.pos_z = stored_z;
    unit.flags |= k_position_written;
}

void sim_set_move_rate(
    const Motion& motion, KingdomsUnit& unit, const UnitLinks& links, const ClassMotionHooks& hooks
) {
    const KingdomsUnitDef* definition = definition_of(links);
    const bool flyer = (definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    int32_t band = 0;
    const bool stopped = motion.speed == 0 && motion.turn == 0;
    if ((motion.flags & k_blocked_bit) == 0 && unit.carrier == 0 && !stopped) {
        const int32_t measured = flyer ? length_of(motion.along, motion.lateral) : motion.speed;
        const uint16_t flags = named_motion(unit, links)->flags;
        const int32_t first = three_way(
            flags,
            definition->move_rate_1,
            definition->road_multiplier,
            definition->water_multiplier
        );
        if (measured <= first) {
            band = 1;
        } else {
            const int32_t again = flyer ? length_of(motion.along, motion.lateral) : motion.speed;
            const int32_t second = three_way(
                flags,
                definition->move_rate_2,
                definition->road_multiplier,
                definition->water_multiplier
            );
            band = 2 + (again > second ? 1 : 0);
        }
    }
    const int32_t held = static_cast<int32_t>((unit.flags >> 2) & k_mode_mask);
    if (band == held) {
        return;
    }
    require_hook(hooks.move_rate, "move_rate")(hooks.context, unit.script, band);
    unit.flags = (unit.flags & k_band_clear) | (static_cast<uint32_t>(band & 3) << 2);
}

int32_t sim_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if ((motion.flags & k_blocked_bit) != 0 || unit.carrier != 0) {
        return 0;
    }
    const int32_t length = length_of(motion.along, motion.lateral);
    const KingdomsUnitDef* definition = definition_of(links);
    const uint16_t flags = named_motion(unit, links)->flags;
    const int32_t limit = three_way(
        flags, definition->max_velocity, definition->road_multiplier, definition->water_multiplier
    );
    const int32_t raw = percent_of(length, limit, k_half);
    if (raw < 0) {
        return 0;
    }
    return clamp_percent(raw, static_cast<int32_t>(k_hundred));
}

int32_t
sim_signed_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if ((motion.flags & k_blocked_bit) != 0 || unit.carrier != 0) {
        return 0;
    }
    const KingdomsUnitDef* definition = definition_of(links);
    const uint16_t flags = named_motion(unit, links)->flags;
    int32_t divisor = three_way(
        flags, definition->max_velocity, definition->road_multiplier, definition->water_multiplier
    );
    if ((definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) {
        const int32_t masked = divisor & ~3;
        if (masked < k_flyer_floor) {
            divisor = k_flyer_base + k_flyer_base;
        } else {
            const int32_t again = three_way(
                flags,
                definition->max_velocity,
                definition->road_multiplier,
                definition->water_multiplier
            );
            divisor = (again >> 2) + (again >> 2);
        }
    }
    const auto high = static_cast<int16_t>(static_cast<uint32_t>(motion.cross) >> 16);
    const double half = high < 0 ? k_neg_half : k_half;
    return clamp_percent(percent_of(motion.cross, divisor, half), static_cast<int32_t>(k_hundred));
}

int32_t
sim_turn_rate_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if (unit.carrier != 0) {
        return 0;
    }
    const KingdomsUnitDef* definition = definition_of(links);
    const uint16_t flags = named_motion(unit, links)->flags;
    const int32_t turn = turn_divisor(definition->turn_rate, flags, *definition);
    const int32_t standing = turn_divisor(definition->turn_in_place_rate, flags, *definition);
    const bool turn_wins = static_cast<uint16_t>(turn) > static_cast<uint16_t>(standing);
    const int32_t winner = turn_wins
                               ? turn_divisor(definition->turn_rate, flags, *definition)
                               : turn_divisor(definition->turn_in_place_rate, flags, *definition);
    const int32_t divisor = winner & 0xffff;
    const double half = motion.turn < 0 ? k_neg_half : k_half;
    volatile double numer = static_cast<double>(motion.turn) * k_hundred;
    volatile double denom = static_cast<double>(divisor);
    volatile double ratio = numer / denom;
    volatile double biased = ratio + half;
    return clamp_percent(
        oa::base::game_math::truncate_low32(biased), static_cast<int32_t>(k_hundred)
    );
}

Motion& sim_init_motion(
    Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const NavigatorOffer& offer,
    const UnitWindow& units
) {
    motion.along = 0;
    motion.speed = 0;
    motion.turn = 0;
    motion.started_degrees = 0;
    motion.cross = 0;
    motion.stamp = 0;
    motion.due = 0;
    motion.lateral = 0;
    motion.damped_x = 0;
    motion.damped_y = 0;
    motion.damped_z = 0;
    motion.flags = static_cast<uint16_t>((motion.flags & k_flag_keep) | 1u);
    const KingdomsUnitDef* definition = definition_of(links);
    motion.movement_class = definition->movement_class;
    const KingdomsPlayer* seat = seat_of(links);
    const bool remote = seat->occupied != 0 && seat->status == 3;
    const bool flyer = (definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    if (flyer) {
        if (offer.vtol == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_vtol_navigator(*offer.vtol, &unit, units);
    } else if (remote) {
        if (offer.remote == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_remote_path(*offer.remote, &unit, units);
    } else {
        if (offer.path == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_path_navigator(*offer.path, &unit, units);
    }
    motion.navigator = 1;
    return motion;
}

void sim_step_motion(
    Motion& motion,
    KingdomsUnit& unit,
    KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const map::PlotAtHooks& plots,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
) {
    const int32_t road = map::map_footprint_cells_marked(unit, plots) & 1;
    motion.flags = static_cast<uint16_t>(
        (motion.flags & ~k_road_bit) | (static_cast<uint32_t>(road) << k_road_shift)
    );
    const auto sea = static_cast<int16_t>(game.sea_level);
    const auto height = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_y) >> 16);
    if (height < sea) {
        motion.flags = static_cast<uint16_t>(motion.flags | k_water_bit);
    } else {
        motion.flags = static_cast<uint16_t>(motion.flags & ~k_water_bit);
    }
    take_phase(game, hooks, 0x26);
    require_hook(hooks.navigator_step, "navigator_step")(
        hooks.context, navigator_object(motion, navigator)
    );
    take_phase(game, hooks, 0x29);
    const uint32_t query = require_hook(hooks.navigator_query, "navigator_query")(
        hooks.context, navigator_object(motion, navigator)
    );
    if (query != 0 && game.sim_tick >= motion.due) {
        take_phase(game, hooks, 0x29);
        require_hook(hooks.orders_when_due, "orders_when_due")(hooks.context, motion, unit);
        take_phase(game, hooks, 0x19);
    }
    take_phase(game, hooks, 0x29);
    const KingdomsUnitDef* definition = definition_of(links);
    if ((definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) {
        sim_step_flyer_velocity(motion, unit, game, links, navigator, hooks);
        take_phase(game, hooks, 0x27);
    } else {
        require_hook(hooks.steer_toward_goal, "steer_toward_goal")(hooks.context, motion, unit);
        take_phase(game, hooks, 0x28);
    }
    sim_step_carried_or_ground(motion, unit, game, links, hooks, world, footprint);
    sim_set_move_rate(motion, unit, links, hooks);
    require_hook(hooks.update_sfx_occupy, "update_sfx_occupy")(hooks.context, unit);
}

data::defs_movement::MovementClass&
sim_init_movement_class(data::defs_movement::MovementClass& move_class) {
    sim_clear_movement_class(move_class);
    move_class.min_water_depth = static_cast<int16_t>(k_closed_depth);
    move_class.bad_min_water_depth = static_cast<int16_t>(k_closed_depth);
    move_class.name = 0;
    move_class.footprint_x = 0;
    move_class.footprint_z = 0;
    store_kept_word(move_class, 0, 0);
    store_kept_word(move_class, 1, 0);
    store_kept_word(move_class, 2, 0);
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    move_class.noted_unit = 0;
    move_class.max_water_depth = static_cast<int16_t>(k_open_depth);
    move_class.bad_max_water_depth = static_cast<int16_t>(k_open_depth);
    move_class.max_slope = static_cast<uint8_t>(k_slope_open);
    move_class.bad_slope = static_cast<uint8_t>(k_slope_open);
    move_class.max_water_slope = static_cast<uint8_t>(k_slope_open);
    move_class.bad_water_slope = static_cast<uint8_t>(k_slope_open);
    return move_class;
}

void sim_free_movement_class(
    data::defs_movement::MovementClass& move_class, const ClassMotionHooks& hooks
) {
    release_ref(move_class.name, hooks);
    release_ref(static_cast<uint32_t>(kept_word(move_class, 2)), hooks);
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        const int offset = 0x31c - slot * 0x10;
        release_triple(move_class.carried + offset, hooks);
    }
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        const int offset = 0x19c - slot * 0x10;
        release_triple(move_class.carried + offset, hooks);
    }
    release_triple(move_class.carried + 0x18, hooks);
    release_triple(move_class.carried + 0x8, hooks);
}

data::defs_movement::MovementClass*
sim_find_movement_class(data::defs_movement::MovementTable& table, const char* name) {
    for (int32_t slot = 0; slot < k_class_walk; ++slot) {
        if (table.classes[slot].name == 0) {
            continue;
        }
        if (ascii_equal(table.names[slot], name)) {
            return &table.classes[slot];
        }
    }
    return nullptr;
}

void sim_alloc_class_grid(
    data::defs_movement::MovementClass& move_class,
    int32_t width,
    int32_t height,
    ClassGrid& grid,
    const ClassMotionHooks& hooks
) {
    release_ref(static_cast<uint32_t>(kept_word(move_class, 2)), hooks);
    store_kept_word(move_class, 0, width);
    store_kept_word(move_class, 1, height);
    const int32_t count = grid_word_count(width, height);
    if (count == 0) {
        store_kept_word(move_class, 2, 0);
    } else if (count < 0 || grid.cells.size() < static_cast<std::size_t>(count)) {
        missing_record("class_grid");
    } else {
        store_kept_word(move_class, 2, 1);
    }
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    move_class.noted_unit = 0;
}

void sim_lower_class_rect(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t origin,
    uint32_t extent,
    uint32_t clear_interior
) {
    const int32_t origin_x = static_cast<int16_t>(origin);
    const int32_t origin_z = static_cast<int16_t>(origin >> 16);
    const int32_t extent_x = static_cast<int16_t>(extent);
    const int32_t extent_z = static_cast<int16_t>(extent >> 16);
    const int32_t raw_start_x = origin_x - move_class.footprint_x;
    const int32_t raw_start_z = origin_z - move_class.footprint_z;
    const int32_t raw_end_x = origin_x + extent_x + 1;
    const int32_t raw_end_z = origin_z + extent_z + 1;
    if (raw_start_x >= raw_end_x || raw_start_z >= raw_end_z) {
        return;
    }
    const auto width = static_cast<uint32_t>(kept_word(move_class, 0));
    const auto height = static_cast<uint32_t>(kept_word(move_class, 1));
    const int32_t start_x = clamp_low(raw_start_x);
    const int32_t start_z = clamp_low(raw_start_z);
    const int32_t end_x = clamp_high(raw_end_x, width);
    const int32_t end_z = clamp_high(raw_end_z, height);
    const int32_t inner_start_x = clamp_low(raw_start_x + 1);
    const int32_t inner_start_z = clamp_low(raw_start_z + 1);
    const int32_t inner_end_x = clamp_high(raw_end_x - 1, width);
    const int32_t inner_end_z = clamp_high(raw_end_z - 1, height);
    for (int32_t x = start_x; x < end_x; ++x) {
        if (nibble_at(move_class, grid, x, start_z) > 4) {
            write_cost(move_class, grid, x, start_z, 4);
        }
        if (nibble_at(move_class, grid, x, end_z - 1) > 4) {
            write_cost(move_class, grid, x, end_z - 1, 4);
        }
    }
    for (int32_t z = start_z + 1; z < end_z - 1; ++z) {
        if (nibble_at(move_class, grid, start_x, z) > 4) {
            write_cost(move_class, grid, start_x, z, 4);
        }
        if (nibble_at(move_class, grid, end_x - 1, z) > 4) {
            write_cost(move_class, grid, end_x - 1, z, 4);
        }
    }
    const bool clear = static_cast<uint8_t>(clear_interior) != 0;
    for (int32_t z = inner_start_z; z < inner_end_z; ++z) {
        for (int32_t x = inner_start_x; x < inner_end_x; ++x) {
            const uint32_t nibble = nibble_at(move_class, grid, x, z);
            if (clear) {
                if (nibble != 0) {
                    write_cost(move_class, grid, x, z, 0);
                }
            } else if (nibble > 2) {
                write_cost(move_class, grid, x, z, 2);
            }
        }
    }
}

void sim_clear_sample_24(PathShoreSample& sample) {
    auto* bytes = reinterpret_cast<uint8_t*>(&sample);
    bytes[0] = 0;
    store_u16(bytes + 1, 0xffff);
    store_u16(bytes + 3, 0xffff);
    for (int32_t shore = 0; shore < k_shore_count; ++shore) {
        const int base = 7 + shore * 4;
        store_u16(bytes + base - 2, 0xffff);
        store_u16(bytes + base, 0xffff);
    }
}

void sim_clear_movement_class(data::defs_movement::MovementClass& move_class) {
    uint8_t* carried = move_class.carried;
    carried[4] = 0;
    store_u32(carried + 8, 0);
    store_u32(carried + 0xc, 0);
    store_u32(carried + 0x10, 0);
    carried[0x14] = 0;
    store_u32(carried + 0x18, 0);
    store_u32(carried + 0x1c, 0);
    store_u32(carried + 0x20, 0);
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        uint8_t* group = carried + 0x28 + slot * 0x10;
        group[0] = 0;
        store_u32(group + 4, 0);
        store_u32(group + 8, 0);
        store_u32(group + 0xc, 0);
    }
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        uint8_t* group = carried + 0x1a8 + slot * 0x10;
        group[0] = 0;
        store_u32(group + 4, 0);
        store_u32(group + 8, 0);
        store_u32(group + 0xc, 0);
    }
    store_u32(carried, 0);
}

void sim_free_movement_classes(
    data::defs_movement::MovementTable& table, const ClassMotionHooks& hooks
) {
    for (int32_t slot = 0; slot < k_class_walk; ++slot) {
        data::defs_movement::MovementClass& move_class = table.classes[slot];
        if (move_class.name != 0) {
            release_ref(move_class.name, hooks);
        }
        move_class.name = 0;
        ClassGrid empty{};
        sim_alloc_class_grid(move_class, 0, 0, empty, hooks);
    }
}

void sim_stamp_unit_on_class_grids(
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    KingdomsUnit& unit,
    Motion* motion,
    const KingdomsGame& game,
    const ClassMotionHooks& hooks
) {
    if (unit.motion == 0) {
        for (int32_t slot = 0; slot < k_class_walk; ++slot) {
            if (classes[static_cast<std::size_t>(slot)].name != 0) {
                sample_class(classes[static_cast<std::size_t>(slot)], unit, hooks);
            }
        }
        return;
    }
    if (motion == nullptr) {
        missing_record("motion");
    }
    const uint32_t previous = motion->stamp;
    motion->stamp = game.sim_tick;
    if ((unit.flags & k_mode_mask) != 1) {
        return;
    }
    const uint32_t self = static_cast<uint32_t>(unit.slot_index) + 1u;
    for (int32_t slot = 0; slot < k_class_walk; ++slot) {
        data::defs_movement::MovementClass& move_class = classes[static_cast<std::size_t>(slot)];
        if (move_class.name == 0) {
            continue;
        }
        if (previous < move_class.near_tick && move_class.noted_unit != self) {
            sample_class(move_class, unit, hooks);
        }
    }
}

void sim_advance_class_windows(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit& unit,
    Motion& motion,
    std::span<KingdomsUnit> units,
    std::span<Motion*> motions,
    const KingdomsGame& game,
    int32_t restamp_every,
    const ClassMotionHooks& hooks
) {
    if (motions.size() != units.size()) {
        missing_record("motion");
    }
    const uint32_t old_near = move_class.near_tick;
    const uint32_t old_far = move_class.far_tick;
    const uint32_t tick = game.sim_tick;
    const uint32_t new_near = tick > k_near_lag ? tick - k_near_lag : 0;
    const uint32_t new_far = tick > k_far_lag ? tick - k_far_lag : 0;
    move_class.near_tick = new_near;
    move_class.far_tick = new_far;
    move_class.noted_unit = static_cast<uint32_t>(unit.slot_index) + 1u;
    bool sample_cursor = true;
    if (restamp_every == 0) {
        if (unit.motion == 0) {
            missing_record("motion");
        }
        if (motion.stamp >= old_near) {
            sample_cursor = false;
        }
    }
    if (sample_cursor) {
        sample_class(move_class, unit, hooks);
    }
    if (restamp_every != 0) {
        for (std::size_t index = 1; index < units.size(); ++index) {
            KingdomsUnit& walked = units[index];
            if ((walked.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || walked.motion == 0) {
                continue;
            }
            if (motions[index] == nullptr) {
                missing_record("motion");
            }
            sample_class(move_class, walked, hooks);
        }
        return;
    }
    if (new_near == old_near) {
        return;
    }
    for (std::size_t index = 1; index < units.size(); ++index) {
        KingdomsUnit& walked = units[index];
        if (&walked == &unit || (walked.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
            walked.motion == 0 || (walked.flags & k_mode_mask) != 1) {
            continue;
        }
        if (motions[index] == nullptr) {
            missing_record("motion");
        }
        const uint32_t stamp = motions[index]->stamp;
        const bool left_near = stamp >= old_near && stamp < new_near;
        const bool left_far = stamp >= old_far && stamp < new_far;
        if (!left_near && !left_far) {
            continue;
        }
        const uint32_t clear = stamp < new_far ? 1u : 0u;
        sim_lower_class_rect(
            move_class, grid, packed_cell(walked), packed_footprint(walked), clear
        );
    }
}

void sim_restamp_stale_unit(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit* unit,
    Motion* motion
) {
    move_class.noted_unit = 0;
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return;
    }
    if (unit->motion == 0 || motion == nullptr) {
        missing_record("motion");
    }
    if (motion->stamp >= move_class.near_tick) {
        return;
    }
    const uint32_t clear = motion->stamp < move_class.far_tick ? 1u : 0u;
    sim_lower_class_rect(move_class, grid, packed_cell(*unit), packed_footprint(*unit), clear);
}

} // namespace oa::kingdoms::sim::movement
