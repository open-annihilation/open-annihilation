// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path-node heap, the start of a flight, a pitched speed limit, and steering.

#include "oa/kingdoms/sim/movement/ground.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::movement {
namespace {

using script::calls::ScriptCallHooks;
using script::calls::TurnStep;

static_assert(offsetof(GroundMotion, turn) == offsetof(TurnStep, clamped_step));
static_assert(offsetof(GroundMotion, started_degrees) == offsetof(TurnStep, started_degrees));
static_assert(path_node_bytes == static_cast<int32_t>(sizeof(PathNode)));

/// Road bit on a motion flag word. It wins over the water bit.
constexpr uint16_t road_scale = 0x800;

/// Water bit on a motion flag word. Used when the road bit is clear.
constexpr uint16_t water_scale = 0x1000;

/// Bits that select a second scale of the speed limit and the top speed.
constexpr uint16_t mode_mask = 0x700;

/// Mode that scales by `mode_fast_mul`.
constexpr uint16_t mode_fast = 0x100;

/// Mode that scales by `mode_slow_mul`.
constexpr uint16_t mode_slow = 0x200;

/// 16.16 scale for mode 0x100. 0x10000 becomes 43712.
constexpr int32_t mode_fast_mul = 0xaac0;

/// 16.16 scale for mode 0x200. 0x10000 becomes 21823.
constexpr int32_t mode_slow_mul = 0x553f;

/// Shift that turns a 16.16 product into a whole number, toward zero.
constexpr int32_t scale_bits = 16;

/// Pitch index is the signed pitch shifted by this many bits.
constexpr int32_t pitch_shift = 11;

/// Lowest pitch index. A lower index uses this row.
constexpr int32_t pitch_min = -5;

/// Highest pitch index. A higher index uses this row.
constexpr int32_t pitch_max = 5;

/// Percent of the limit kept at each pitch index from -5 through 5.
constexpr int32_t pitch_percent_table[] = {25, 55, 70, 85, 100, 100, 75, 50, 25, 20, 15};

/// One hundredth. The pitch percent is scaled through this.
constexpr double speed_percent = 0.01;

/// A terrain factor below this fraction of the top speed is raised to it.
constexpr double terrain_floor = 0.25;

/// World-unit scale used when a ratio is taken in 16.16.
constexpr double unit_scale = 65536.0;

/// One third, at 53-bit precision. The low bit of the repeating field is 1.
constexpr double one_third = 0x1.5555555555555p-2;

/// Cells of lookahead when the lookahead field is zero.
constexpr int32_t lookahead_far = 5;

/// Cells of lookahead when the lookahead field is anything else.
constexpr int32_t lookahead_near = 1;

/// Bits of the lookahead field after the shift.
constexpr int32_t lookahead_bits = 7;

/// How far a lookahead cell reaches, as a shift of the cell count.
constexpr int32_t radius_shift = 20;

/// A segment shorter than one world unit is not pulled back.
constexpr int32_t segment_minimum = 0x10000;

/// A second aim farther than this is the far speed choice.
constexpr int32_t far_span = 0x500000;

/// First route index asked of the goal.
constexpr int32_t route_first = 2;

/// Second route index asked of the goal.
constexpr int32_t route_second = 3;

/// Added to the capacity, on top of half the capacity, when a grow expands.
constexpr int32_t grow_extra = 0x10;

/// Name played and posted when a flight is not suppressed.
constexpr const char* begin_flight = "BeginFlight";

/// Slot count cleared from the weapons at the start of a flight.
constexpr int32_t flight_weapon_slots = 3;

/// Activity words sent when a flight starts.
constexpr int32_t flight_activity = 1;

/// Parent, piece, mode and flag of the link a flight sends.
constexpr int32_t flight_parent = 0;
constexpr int32_t flight_piece = -1;
constexpr int32_t flight_link_mode = 2;
constexpr int32_t flight_link_flag = 1;

/// Play arguments that follow the BeginFlight name.
constexpr int32_t flight_play_arg0 = 0;
constexpr int32_t flight_play_arg1 = 1;

/// Mode stored when a flight finds mode 1.
constexpr int32_t flight_next_mode = 2;

/// Mode whose low two bits make a flight change the mode.
constexpr uint16_t flight_from_mode = 1;

/// Names `name` and ends the program. Nothing past the store is written.
[[noreturn]] void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Ends the program and names `name` when the hook is missing.
template <typename Fn>
Fn* require_hook(Fn* hook, const char* name) {
    if (hook == nullptr)
        not_implemented(name);
    return hook;
}

/// Square root of the sum of squares, truncated toward zero at 53-bit precision.
[[nodiscard]] int32_t hypot_low(int32_t dx, int32_t dz) noexcept {
    const double x = static_cast<double>(dx);
    const double z = static_cast<double>(dz);
    volatile double xx = x * x;
    volatile double zz = z * z;
    volatile double sum = xx + zz;
    return oa::base::game_math::truncate_low32(std::sqrt(sum));
}

/// High 32 bits of a signed 64-bit product.
[[nodiscard]] int32_t high32(int64_t value) noexcept {
    return static_cast<int32_t>(static_cast<uint64_t>(value) >> 32);
}

/// `value * multiplier / 65536`, truncated toward zero.
[[nodiscard]] int32_t mul_shift(int32_t value, int32_t multiplier) noexcept {
    return static_cast<int32_t>((static_cast<int64_t>(value) * multiplier) >> scale_bits);
}

/// Road scale, else water scale, else `value` unchanged.
[[nodiscard]] int32_t
surface(uint16_t flags, int32_t value, const KingdomsUnitDef& definition) noexcept {
    if ((flags & road_scale) != 0)
        return mul_shift(value, definition.road_multiplier);
    if ((flags & water_scale) != 0)
        return mul_shift(value, definition.water_multiplier);
    return value;
}

/// Second scale from this motion's mode bits. Any other mode leaves `value`.
[[nodiscard]] int32_t scale_mode(int32_t value, uint16_t flags) noexcept {
    const uint16_t mode = static_cast<uint16_t>(flags & mode_mask);
    if (mode == mode_fast)
        return mul_shift(value, mode_fast_mul);
    if (mode == mode_slow)
        return mul_shift(value, mode_slow_mul);
    return value;
}

/// `numer / denom` in world units, back into 16.16, truncated toward zero.
[[nodiscard]] int32_t scale_ratio(int32_t numer, int32_t denom) noexcept {
    volatile double inv = 1.0 / unit_scale;
    const double left = static_cast<double>(numer) * inv;
    const double right = static_cast<double>(denom) * inv;
    volatile double quotient = left / right;
    return oa::base::game_math::truncate_low32(quotient * unit_scale);
}

/// One third of `value`, truncated toward zero.
[[nodiscard]] int32_t third_of(int32_t value) noexcept {
    volatile double third = one_third;
    return oa::base::game_math::truncate_low32(static_cast<double>(value) * third);
}

/// Turn rate times a multiplier, truncated toward zero.
[[nodiscard]] int32_t scaled_turn_rate(uint16_t rate, int32_t multiplier) noexcept {
    volatile double inv = 1.0 / unit_scale;
    volatile double product = static_cast<double>(rate) * static_cast<double>(multiplier);
    return oa::base::game_math::truncate_low32(product * inv);
}

/// The scaled speed limit. One call, then the caller reads the flags again.
[[nodiscard]] int32_t read_scaled(KingdomsUnit& unit, const GroundHooks& hooks) {
    int32_t slot = 0;
    int32_t* const returned =
        require_hook(hooks.scaled_speed_limit, "scaled_speed_limit")(hooks.context, &unit, &slot);
    if (returned == nullptr)
        not_implemented("scaled_speed_limit");
    return *returned;
}

/// High halves of dx^2 and dz^2, added, with no carry from the low halves.
[[nodiscard]] int32_t square_high(int32_t dx, int32_t dz) noexcept {
    const int32_t hx = high32(static_cast<int64_t>(dx) * dx);
    const int32_t hz = high32(static_cast<int64_t>(dz) * dz);
    return static_cast<int32_t>(static_cast<uint32_t>(hx) + static_cast<uint32_t>(hz));
}

/// Pulls `to` back along the segment when `dist` is past `radius`.
void pull_back(WorldPoint& to, const WorldPoint& from, int32_t dist, int32_t radius) noexcept {
    if (dist <= radius)
        return;
    const int32_t seg_dx =
        static_cast<int32_t>(static_cast<uint32_t>(to.x) - static_cast<uint32_t>(from.x));
    const int32_t seg_dz =
        static_cast<int32_t>(static_cast<uint32_t>(to.z) - static_cast<uint32_t>(from.z));
    const int32_t seg_len = hypot_low(seg_dx, seg_dz);
    if (seg_len < segment_minimum)
        return;
    const int32_t unit_x =
        static_cast<int32_t>((static_cast<int64_t>(seg_dx) << scale_bits) / seg_len);
    const int32_t unit_z =
        static_cast<int32_t>((static_cast<int64_t>(seg_dz) << scale_bits) / seg_len);
    int32_t pull = dist - radius;
    if (pull > seg_len)
        pull = seg_len;
    to.x -= mul_shift(unit_x, pull);
    to.z -= mul_shift(unit_z, pull);
}

/// Applies one turn. `steering` is this motion's flag word.
void apply_turn(
    GroundMotion& motion,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& scripts
) {
    auto& turn = *reinterpret_cast<TurnStep*>(&motion);
    script::calls::turn_direction(turn, unit, definition, motion.flags, step, in_place, scripts);
}

/// Wrapped 16-bit heading step from the unit toward `aim`.
[[nodiscard]] int16_t heading_step(const KingdomsUnit& unit, const WorldPoint& aim) noexcept {
    const WorldPoint from{unit.pos_x, unit.pos_y, unit.pos_z};
    const int32_t turned = sim_heading_between_points(from, aim);
    return static_cast<int16_t>(static_cast<uint16_t>(turned) - unit.heading);
}

/// Absolute 32-bit difference of two headings widened with zeros.
[[nodiscard]] int32_t heading_gap(const KingdomsUnit& unit, const WorldPoint& aim) noexcept {
    const WorldPoint from{unit.pos_x, unit.pos_y, unit.pos_z};
    const int32_t aim_heading =
        static_cast<int32_t>(static_cast<uint16_t>(sim_heading_between_points(from, aim)));
    const int32_t delta = aim_heading - static_cast<int32_t>(unit.heading);
    const int32_t mask = delta >> 31;
    return (delta ^ mask) - mask;
}

struct Pace {
    int32_t brake{};
    int32_t accel{};
};

/// Near-aim brake and acceleration. Each limit site is one call.
[[nodiscard]] Pace pace_near(
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    const GroundHooks& hooks
) {
    const int32_t third = third_of(read_scaled(unit, hooks));
    if (unit_motion == nullptr)
        not_implemented("unit.motion");
    uint16_t flags = unit_motion->flags;
    const int32_t brake_s = surface(flags, definition.brake_rate, definition);
    int32_t brake = 0;
    if (brake_s < third)
        brake = surface(flags, definition.brake_rate, definition);
    else
        brake = third_of(read_scaled(unit, hooks));

    const int32_t third2 = third_of(read_scaled(unit, hooks));
    const int32_t limit = read_scaled(unit, hooks);
    flags = unit_motion->flags;
    const int32_t accel_s = surface(flags, definition.acceleration, definition);
    const int32_t picked = accel_s < limit ? accel_s : limit;

    int32_t accel = 0;
    if (picked < third2) {
        const int32_t hooked = read_scaled(unit, hooks);
        flags = unit_motion->flags;
        const int32_t accel2 = surface(flags, definition.acceleration, definition);
        accel = accel2 < hooked ? accel2 : hooked;
    } else {
        accel = third_of(read_scaled(unit, hooks));
    }
    return Pace{brake, accel};
}

/// Far-aim brake and acceleration. The first four surfaces share one flag read.
[[nodiscard]] Pace pace_far(
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    const GroundHooks& hooks
) {
    if (unit_motion == nullptr)
        not_implemented("unit.motion");
    uint16_t flags = unit_motion->flags;
    const int32_t limit = surface(flags, unit.speed_limit, definition);
    const int32_t brake_s = surface(flags, definition.brake_rate, definition);
    const int32_t brake = brake_s < limit ? surface(flags, definition.brake_rate, definition)
                                          : surface(flags, unit.speed_limit, definition);
    const int32_t local_limit = surface(flags, unit.speed_limit, definition);

    const int32_t hooked = read_scaled(unit, hooks);
    flags = unit_motion->flags;
    const int32_t accel_s = surface(flags, definition.acceleration, definition);
    const int32_t picked = accel_s < hooked ? accel_s : hooked;

    int32_t accel = 0;
    if (picked < local_limit) {
        const int32_t hooked2 = read_scaled(unit, hooks);
        flags = unit_motion->flags;
        const int32_t accel2 = surface(flags, definition.acceleration, definition);
        accel = accel2 < hooked2 ? accel2 : hooked2;
    } else {
        flags = unit_motion->flags;
        accel = surface(flags, unit.speed_limit, definition);
    }
    return Pace{brake, accel};
}

/// Asks the goal for one route span.
void read_route(GroundMotion& motion, RouteSpan& out, int32_t index, const GroundHooks& hooks) {
    if (motion.navigator == 0)
        not_implemented("motion.navigator");
    require_hook(hooks.read_route, "read_route")(hooks.context, motion.navigator, &out, index);
}

/// Speed-up or brake from the two square highs, then the pitched speed.
void apply_pace(
    GroundMotion& motion,
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t class_index,
    const GroundHooks& hooks,
    const Pace& pace,
    int32_t goal_high,
    int32_t first_high,
    int32_t abs_delta
) {
    if (unit_motion == nullptr)
        not_implemented("unit.motion");
    const uint16_t flags = unit_motion->flags;
    int32_t rate = 0;
    if ((flags & road_scale) != 0)
        rate = scaled_turn_rate(definition.turn_rate, definition.road_multiplier);
    else if ((flags & water_scale) != 0)
        rate = scaled_turn_rate(definition.turn_rate, definition.water_multiplier);
    else
        rate = static_cast<int32_t>(definition.turn_rate);

    int32_t quot = 0;
    const uint32_t rate16 = static_cast<uint32_t>(rate) & 0xffffu;
    if (rate16 != 0) {
        const int64_t product =
            static_cast<int64_t>(motion.speed) * static_cast<int32_t>(abs_delta & 0xffff);
        quot = static_cast<int32_t>(product / static_cast<int64_t>(rate16));
    }
    const int32_t quot_high = high32(static_cast<int64_t>(quot) * quot);

    int32_t ratio = 0;
    if (pace.brake > 0) {
        const int32_t doubled = static_cast<int32_t>(static_cast<uint32_t>(pace.brake) << 1);
        const int32_t shifted =
            static_cast<int32_t>((static_cast<int64_t>(motion.speed) * motion.speed) >> scale_bits);
        ratio = scale_ratio(shifted, doubled);
    }
    const int32_t ratio_high = high32(static_cast<int64_t>(ratio) * ratio);
    const int32_t four = static_cast<int32_t>(static_cast<uint32_t>(quot_high) << 2);
    const int32_t delta = (goal_high > four && first_high > ratio_high) ? pace.accel : -pace.brake;
    sim_limit_speed_by_pitch(
        motion, unit, unit_motion, definition, seat, delta, class_index, hooks
    );
}

} // namespace

void path_sift_heap_down(PathNodeHeap& heap, int32_t index) {
    PathNode* const node = heap.order[index];
    const int32_t count = heap.heap_count;
    while (true) {
        const int32_t left = index + index + 1;
        const int32_t right = index + index + 2;
        if (right < count) {
            PathNode* const right_node = heap.order[right];
            PathNode* const left_node = heap.order[left];
            if (right_node->key < left_node->key) {
                if (right_node->key >= node->key)
                    break;
                heap.order[index] = right_node;
                right_node->heap_slot = index;
                index = right;
            } else {
                if (left_node->key >= node->key)
                    break;
                heap.order[index] = left_node;
                left_node->heap_slot = index;
                index = left;
            }
        } else if (left < count) {
            PathNode* const left_node = heap.order[left];
            if (left_node->key >= node->key)
                break;
            heap.order[index] = left_node;
            left_node->heap_slot = index;
            index = left;
        } else {
            break;
        }
    }
    heap.order[index] = node;
    node->heap_slot = index;
}

void path_grow_node_heap(
    PathNodeHeap& heap,
    std::span<PathNode> node_store,
    std::span<PathNode*> order_store,
    int32_t requested
) {
    int32_t new_cap = requested;
    if (requested < heap.capacity) {
        const int64_t grown =
            static_cast<int64_t>(heap.capacity) + (heap.capacity >> 1) + grow_extra;
        if (grown < 0 || grown > path_node_limit)
            end_list_full("path_nodes");
        new_cap = static_cast<int32_t>(grown);
    }
    if (new_cap < 0 || new_cap > path_node_limit)
        end_list_full("path_nodes");
    if (static_cast<std::size_t>(new_cap) > node_store.size() ||
        static_cast<std::size_t>(new_cap) > order_store.size())
        end_list_full("path_nodes");
    if (heap.nodes != node_store.data() || heap.order != order_store.data())
        end_list_full("path_nodes");
    if (heap.node_count < 0 || heap.heap_count < 0 || heap.node_count > new_cap ||
        heap.heap_count > new_cap)
        end_list_full("path_nodes");

    PathNode* const old_base = heap.nodes;
    for (int32_t i = 0; i < heap.node_count; ++i) {
        const PathNode node = node_store[static_cast<std::size_t>(i)];
        node_store[static_cast<std::size_t>(i)] = node;
    }
    for (int32_t i = 0; i < heap.heap_count; ++i) {
        const char* const old_ptr = reinterpret_cast<const char*>(heap.order[i]);
        const std::ptrdiff_t delta = old_ptr - reinterpret_cast<const char*>(old_base);
        const int32_t node_index = static_cast<int32_t>(delta / path_node_bytes);
        heap.order[i] = reinterpret_cast<PathNode*>(
            reinterpret_cast<char*>(heap.nodes) +
            static_cast<std::ptrdiff_t>(node_index) * path_node_bytes
        );
    }
    heap.capacity = new_cap;
}

void sim_begin_flight(
    KingdomsUnit& unit,
    int32_t kept_second,
    int32_t kept_third,
    int32_t suppress,
    Motion* motion,
    const KingdomsGame& game,
    const UnitLinks& links,
    const ClassMotionHooks& class_hooks,
    const GroundHooks& hooks
) {
    (void)kept_second;
    (void)kept_third;
    require_hook(hooks.clear_weapon_busy, "clear_weapon_busy")(
        hooks.context, &unit, flight_weapon_slots
    );
    if (unit.carrier != 0) {
        require_hook(hooks.send_carry_link, "send_carry_link")(
            hooks.context, &unit, flight_parent, flight_piece, flight_link_mode, flight_link_flag
        );
    }
    require_hook(hooks.toggle_activity, "toggle_activity")(
        hooks.context, &unit, flight_activity, flight_activity
    );
    if (suppress == 0) {
        require_hook(hooks.play_and_post, "play_and_post")(
            hooks.context, unit.script, begin_flight, flight_play_arg0, flight_play_arg1
        );
        require_hook(hooks.post_script_event, "post_script_event")(
            hooks.context, &unit, begin_flight
        );
    }
    if (motion == nullptr)
        not_implemented("unit.motion");
    if ((motion->flags & motion_mode_mask) == flight_from_mode)
        sim_set_motion_mode(*motion, unit, game, links, flight_next_mode, class_hooks);
}

void sim_limit_speed_by_pitch(
    GroundMotion& motion,
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t speed_delta,
    int32_t class_index,
    const GroundHooks& hooks
) {
    const int32_t summed = static_cast<int32_t>(
        static_cast<uint32_t>(motion.speed) + static_cast<uint32_t>(speed_delta)
    );
    motion.speed = summed < 0 ? 0 : summed;
    if (unit_motion == nullptr)
        not_implemented("unit.motion");

    const uint16_t unit_flags = unit_motion->flags;
    int32_t limit = surface(unit_flags, unit.speed_limit, definition);
    int32_t cap = surface(unit_flags, definition.max_velocity, definition);
    limit = scale_mode(limit, motion.flags);
    cap = scale_mode(cap, motion.flags);

    if (motion.navigator != 0) {
        const int32_t enabled =
            require_hook(hooks.terrain_enabled, "terrain_enabled")(hooks.context, motion.navigator);
        if (enabled != 0) {
            if (seat == nullptr)
                not_implemented("unit.seat");
            int32_t factor = 0;
            bool have_factor = false;
            if (seat->occupied != 0 && (seat->status == 1 || seat->status == 2)) {
                const int32_t present = require_hook(hooks.terrain_present, "terrain_present")(
                    hooks.context, seat, class_index
                );
                if (present != 0) {
                    const bool water = unit_motion != nullptr &&
                                       (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0 &&
                                       definition.min_water_depth > 0;
                    if (water) {
                        factor = require_hook(hooks.terrain_water, "terrain_water")(
                            hooks.context, seat, class_index
                        );
                    } else {
                        factor = require_hook(hooks.terrain_ground, "terrain_ground")(
                            hooks.context, seat, class_index
                        );
                    }
                    have_factor = true;
                }
            } else {
                int32_t slot = 0;
                int32_t* const returned = require_hook(hooks.terrain_factor, "terrain_factor")(
                    hooks.context, unit_motion->navigator, &slot
                );
                if (returned == nullptr)
                    not_implemented("terrain_factor");
                factor = *returned;
                have_factor = true;
            }
            if (have_factor && factor > 0) {
                const uint16_t fresh = unit_motion->flags;
                const int32_t vmax = surface(fresh, definition.max_velocity, definition);
                volatile double quarter = terrain_floor;
                const int32_t floor =
                    oa::base::game_math::truncate_low32(static_cast<double>(vmax) * quarter);
                if (factor < floor)
                    factor = floor;
                if (factor < cap) {
                    const int32_t vmax_now = surface(fresh, definition.max_velocity, definition);
                    if (vmax_now > 0) {
                        const int32_t limit_now = surface(fresh, unit.speed_limit, definition);
                        const int32_t ratio = scale_ratio(limit_now, vmax_now);
                        limit = mul_shift(ratio, factor);
                    }
                }
            }
        }
    }

    int32_t pitch_index = static_cast<int32_t>(static_cast<int16_t>(unit.pitch)) >> pitch_shift;
    if (pitch_index < pitch_min)
        pitch_index = pitch_min;
    if (pitch_index > pitch_max)
        pitch_index = pitch_max;
    const int32_t percent = pitch_percent_table[pitch_index - pitch_min];
    const int32_t scaled_percent = percent << scale_bits;
    volatile double hundredth = speed_percent;
    const int32_t trunc =
        oa::base::game_math::truncate_low32(static_cast<double>(scaled_percent) * hundredth);
    const int32_t product = mul_shift(trunc, limit);
    if (motion.speed > product)
        motion.speed = product;

    const int32_t speed = motion.speed;
    const uint16_t heading = unit.heading;
    motion.along = -oa::base::game_math::sine_scaled(heading, speed);
    motion.cross = 0;
    motion.lateral = -oa::base::game_math::cosine_scaled(heading, speed);
}

void sim_steer_toward_goal(
    GroundMotion& motion,
    KingdomsUnit& unit,
    GroundMotion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t class_index,
    const GroundHooks& hooks,
    const ScriptCallHooks& scripts
) {
    if (motion.navigator == 0)
        not_implemented("motion.navigator");
    const int32_t goal =
        require_hook(hooks.goal_present, "goal_present")(hooks.context, motion.navigator);
    if (goal == 0) {
        apply_turn(motion, unit, definition, 0, 0, scripts);
        if (unit_motion == nullptr)
            not_implemented("unit.motion");
        const int32_t brake = surface(unit_motion->flags, definition.brake_rate, definition);
        sim_limit_speed_by_pitch(
            motion, unit, unit_motion, definition, seat, -brake, class_index, hooks
        );
        if ((motion.flags & motion_stop_and_face) != 0 && motion.speed == 0) {
            const int16_t step =
                static_cast<int16_t>(static_cast<uint16_t>(motion.rest_heading) - unit.heading);
            apply_turn(motion, unit, definition, step, 1, scripts);
        }
        return;
    }

    const int32_t field =
        (static_cast<int32_t>(motion.flags) >> motion_lookahead_shift) & lookahead_bits;
    const int32_t lookahead = field == 0 ? lookahead_far : lookahead_near;
    const int32_t radius = lookahead << radius_shift;

    RouteSpan first{};
    read_route(motion, first, route_first, hooks);
    const int32_t dist = hypot_low(first.to.x - unit.pos_x, first.to.z - unit.pos_z);
    pull_back(first.to, first.from, dist, radius);
    apply_turn(motion, unit, definition, heading_step(unit, first.to), 0, scripts);

    RouteSpan second{};
    read_route(motion, second, route_second, hooks);
    const int32_t dist2 = hypot_low(second.to.x - unit.pos_x, second.to.z - unit.pos_z);
    const bool near = dist2 <= far_span;
    if (!near)
        pull_back(second.to, second.from, dist2, far_span);

    const int32_t goal_high = square_high(second.to.x - unit.pos_x, second.to.z - unit.pos_z);
    const int32_t first_high = square_high(first.to.x - unit.pos_x, first.to.z - unit.pos_z);
    const int32_t gap = heading_gap(unit, second.to);
    const Pace pace = near ? pace_near(unit, unit_motion, definition, hooks)
                           : pace_far(unit, unit_motion, definition, hooks);
    apply_pace(
        motion,
        unit,
        unit_motion,
        definition,
        seat,
        class_index,
        hooks,
        pace,
        goal_high,
        first_high,
        gap
    );
}

} // namespace oa::kingdoms::sim::movement
