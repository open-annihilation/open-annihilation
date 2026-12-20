// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The start of a flight, a pitched speed limit, and steering.

#include "oa/kingdoms/sim/movement/ground.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/movement/surface_rates.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/sim/sight.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace oa::kingdoms::sim::movement {
namespace {

using rates::mul_shift;
using rates::road_scale;
using rates::scale_bits;
using rates::scale_ratio;
using rates::surface_rate;
using rates::unit_scale;
using rates::water_scale;
using script::calls::ScriptCallHooks;
using script::calls::TurnStep;

// The script turn reads the step and the degree count out of the motion record.
// Those two words sit at the same offsets in `TurnStep`. The script owner owns
// that overlay.
static_assert(offsetof(Motion, turn) == offsetof(TurnStep, clamped_step));
static_assert(offsetof(Motion, started_degrees) == offsetof(TurnStep, started_degrees));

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

/// Name played and posted when a flight is not suppressed.
constexpr const char* begin_flight = "BeginFlight";

/// Slot count cleared from the weapons at the start of a flight.
constexpr int32_t flight_weapon_slots = 3;

/// Activity words sent when a flight starts.
constexpr int32_t flight_activity = 1;

/// Piece, mode and flag of the link a flight sends.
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

/// Ends the program and names the routine and the record it would have read.
[[noreturn]] void missing_record(const char* routine, const char* record) noexcept {
    std::fprintf(stderr, "%s: %s\n", routine, record);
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

/// Second scale from this motion's mode bits. Any other mode leaves `value`.
[[nodiscard]] int32_t scale_mode(int32_t value, uint16_t flags) noexcept {
    const uint16_t mode = static_cast<uint16_t>(flags & mode_mask);
    if (mode == mode_fast)
        return mul_shift(value, mode_fast_mul);
    if (mode == mode_slow)
        return mul_shift(value, mode_slow_mul);
    return value;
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

/// Applies one turn. `steering` carries the road and water bits. A zero step does not read them.
void apply_turn(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint16_t steering,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& scripts
) {
    auto& turn = *reinterpret_cast<TurnStep*>(&motion);
    script::calls::turn_direction(turn, unit, definition, steering, step, in_place, scripts);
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

/// Road and water bits for a turn. A zero step leaves them unread.
[[nodiscard]] uint16_t turn_steering(Motion* unit_motion, int16_t step) noexcept {
    if (step == 0)
        return 0;
    if (unit_motion == nullptr)
        missing_record("sim_steer_toward_goal", "unit.motion");
    return unit_motion->flags;
}

struct Pace {
    int32_t brake{};
    int32_t accel{};
};

/// Near-aim brake and acceleration. Each limit site is one call.
[[nodiscard]] Pace pace_near(
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    const GroundHooks& hooks
) {
    const int32_t third = third_of(read_scaled(unit, hooks));
    if (unit_motion == nullptr)
        missing_record("sim_steer_toward_goal", "unit.motion");
    uint16_t flags = unit_motion->flags;
    const int32_t brake_s = surface_rate(flags, definition.brake_rate, definition);
    int32_t brake = 0;
    if (brake_s < third)
        brake = surface_rate(flags, definition.brake_rate, definition);
    else
        brake = third_of(read_scaled(unit, hooks));

    const int32_t third2 = third_of(read_scaled(unit, hooks));
    const int32_t limit = read_scaled(unit, hooks);
    flags = unit_motion->flags;
    const int32_t accel_s = surface_rate(flags, definition.acceleration, definition);
    const int32_t picked = accel_s < limit ? accel_s : limit;

    int32_t accel = 0;
    if (picked < third2) {
        const int32_t hooked = read_scaled(unit, hooks);
        flags = unit_motion->flags;
        const int32_t accel2 = surface_rate(flags, definition.acceleration, definition);
        accel = accel2 < hooked ? accel2 : hooked;
    } else {
        accel = third_of(read_scaled(unit, hooks));
    }
    return Pace{brake, accel};
}

/// Far-aim brake and acceleration. The first four surfaces share one flag read.
[[nodiscard]] Pace pace_far(
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    const GroundHooks& hooks
) {
    if (unit_motion == nullptr)
        missing_record("sim_steer_toward_goal", "unit.motion");
    uint16_t flags = unit_motion->flags;
    const int32_t limit = surface_rate(flags, unit.speed_limit, definition);
    const int32_t brake_s = surface_rate(flags, definition.brake_rate, definition);
    const int32_t brake = brake_s < limit ? surface_rate(flags, definition.brake_rate, definition)
                                          : surface_rate(flags, unit.speed_limit, definition);
    const int32_t local_limit = surface_rate(flags, unit.speed_limit, definition);

    const int32_t hooked = read_scaled(unit, hooks);
    flags = unit_motion->flags;
    const int32_t accel_s = surface_rate(flags, definition.acceleration, definition);
    const int32_t picked = accel_s < hooked ? accel_s : hooked;

    int32_t accel = 0;
    if (picked < local_limit) {
        const int32_t hooked2 = read_scaled(unit, hooks);
        flags = unit_motion->flags;
        const int32_t accel2 = surface_rate(flags, definition.acceleration, definition);
        accel = accel2 < hooked2 ? accel2 : hooked2;
    } else {
        flags = unit_motion->flags;
        accel = surface_rate(flags, unit.speed_limit, definition);
    }
    return Pace{brake, accel};
}

/// Asks the goal for one route span.
void read_route(
    const LiveNavigator& navigator, RouteSpan& out, int32_t index, const GroundHooks& hooks
) {
    require_hook(hooks.read_route, "read_route")(hooks.context, navigator, &out, index);
}

int32_t terrain_turn_rate(const KingdomsUnitDef& definition, uint16_t flags) noexcept {
    if (flags & road_scale)
        return scaled_turn_rate(definition.turn_rate, definition.road_multiplier);
    if (flags & water_scale)
        return scaled_turn_rate(definition.turn_rate, definition.water_multiplier);
    return definition.turn_rate;
}

/// Speed-up or brake from the two square highs, then the pitched speed.
void apply_pace(
    Motion& motion,
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    const LiveNavigator& navigator,
    const LiveNavigator& unit_navigator,
    const GroundHooks& hooks,
    const Pace& pace,
    int32_t goal_high,
    int32_t first_high,
    int32_t abs_delta
) {
    if (unit_motion == nullptr)
        missing_record("sim_steer_toward_goal", "unit.motion");
    const uint16_t flags = unit_motion->flags;
    const auto rate = terrain_turn_rate(definition, flags);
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
        motion, unit, unit_motion, definition, seat, delta, navigator, unit_navigator, hooks
    );
}

} // namespace

int32_t movement_probe_occupied_cell(
    KingdomsUnit& unit,
    const KingdomsPlayer& seat,
    const WorldPoint& point,
    const GroundProbe& probe
) {
    const auto cell = [](int32_t position, int16_t width) {
        return static_cast<uint16_t>(
            static_cast<int32_t>(
                static_cast<uint32_t>(position) + 0x80000u - static_cast<uint32_t>(width) * 0x80000u
            ) >>
            20
        );
    };
    const auto packed = static_cast<int32_t>(
        cell(point.x, unit.footprint_x) |
        (static_cast<uint32_t>(cell(point.z, unit.footprint_z)) << 16)
    );
    const auto seen = require_hook(probe.grade, "footprint grade")(
        probe.context, unit, packed, static_cast<int32_t>(unit.flags & 3u)
    );
    if (seen.grade == -1)
        return -1;
    const auto live = [&](uint16_t index) -> const KingdomsUnit* {
        if (!index || index >= probe.units.size())
            return nullptr;
        auto& other = probe.units[index];
        return (other.flags & OA_KINGDOMS_UNIT_ALIVE) ? &other : nullptr;
    };
    for (auto index : seen.ordinary) {
        const auto* other = live(index);
        if (!other)
            continue;
        if (!other->motion)
            return 0;
        if (!probe.ground || !unit.motion || unit.motion > probe.motions.size() ||
            other->motion > probe.motions.size())
            not_implemented("movement probe motion");
        const int32_t limit = mul_shift(read_scaled(unit, *probe.ground), 0xc000);
        const int32_t speed = probe.motions[other->motion - 1].speed;
        if (speed < limit || speed < probe.motions[unit.motion - 1].speed ||
            std::abs(static_cast<int32_t>(other->heading) - unit.heading) > 0x4000)
            return 2;
    }
    if (seen.gates.empty())
        return seen.grade;
    if (!seat.squad_group ||
        !require_hook(probe.can_open, "gate activation")(probe.context, seat.squad_group))
        return 0;
    for (auto index : seen.gates) {
        const auto* other = live(index);
        if (other && other->seat != unit.seat)
            return 0;
    }
    return 4;
}

namespace {
constexpr int32_t cell_step = 16 * 65536;
constexpr uint16_t surface_obstacles = 0x700u;
constexpr uint16_t route_probe_bits = 0x7e0u;
constexpr uint16_t adjacent_obstacle = 0x20u;

int32_t shift_coordinate(int32_t value, int32_t by) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) + static_cast<uint32_t>(by));
}

bool route_visible(
    const WorldPoint& point,
    const KingdomsPlayer& seat,
    const KingdomsGame& game,
    std::span<const uint16_t> grid
) {
    const std::array<uint32_t, 3> position{
        static_cast<uint32_t>(point.x),
        static_cast<uint32_t>(point.y),
        static_cast<uint32_t>(point.z),
    };
    const auto index = oa::sim::sight::point_index(position, seat.los_pitch, seat.los_rows);
    if (!index)
        return false;
    if (*index >= grid.size())
        not_implemented("movement sight grid");
    return oa::sim::sight::mapped_bit_set(grid[*index], game.periodic_seat);
}

void probe_surface(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsGame& game,
    const RouteSurvey& survey
) {
    WorldPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    const int32_t distance = (unit.footprint_x + 1) * 16 + definition.sight_distance;
    for (int32_t step = 0; step < distance; step += 16) {
        point.x =
            shift_coordinate(point.x, -oa::base::game_math::sine_scaled(unit.heading, cell_step));
        point.z =
            shift_coordinate(point.z, -oa::base::game_math::cosine_scaled(unit.heading, cell_step));
        const auto grade = survey.probe(survey.context, unit, seat, point);
        if (grade >= 5 && route_visible(point, seat, game, survey.sight))
            continue;
        const bool close = grade < 4 && step <= 160;
        motion.flags = static_cast<uint16_t>(motion.flags | (close ? 0x200u : 0x100u));
        motion.due += definition.speed_byte * (close ? 2u : 1u);
        return;
    }
}

template <class Path>
bool skip_waypoint(
    const Motion& motion,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    Path& path,
    bool floating
) {
    int32_t words[9]{};
    if constexpr (std::is_same_v<Path, RemotePath>)
        path_expand_remote_points(path, words, 3);
    else
        path_expand_waypoints(path, words, 3);
    const WorldPoint start{words[0], words[1], words[2]};
    const WorldPoint middle{words[3], words[4], words[5]};
    const WorldPoint end{words[6], words[7], words[8]};
    if (middle.x == end.x && middle.z == end.z && middle.y == end.y)
        return false;
    const WorldPoint here{unit.pos_x, unit.pos_y, unit.pos_z};
    const auto dx =
        static_cast<int32_t>(static_cast<uint32_t>(middle.x) - static_cast<uint32_t>(here.x));
    const auto dz =
        static_cast<int32_t>(static_cast<uint32_t>(middle.z) - static_cast<uint32_t>(here.z));
    const int32_t distance = hypot_low(dx, dz) >> 16;
    if (distance >= 144)
        return false;
    if (distance < 32)
        return true;
    const int32_t first = movement_segment_offset({start, middle}, here);
    const int32_t second = movement_segment_offset({middle, end}, here);
    const int32_t before =
        std::abs(static_cast<int32_t>(heading_step(unit, middle))) * (floating ? 5 : 1);
    int32_t after = std::abs(static_cast<int32_t>(heading_step(unit, end)));
    const auto rate = static_cast<uint16_t>(terrain_turn_rate(definition, motion.flags));
    if (rate >= 1000)
        after = 0;
    else if (rate >= 500)
        after /= 2;
    if (first >= second && before >= after)
        return true;
    if (static_cast<int32_t>(static_cast<uint32_t>(first) * 2u) >= second && before >= after * 2)
        return true;
    return floating && (motion.flags & surface_obstacles) == 0;
}
} // namespace

template <class Path>
void movement_step_around_cells(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const KingdomsGame& game,
    Path* path,
    const RouteSurvey& survey
) {
    const bool floating = unit.motion && (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) &&
                          definition.min_water_depth > 0;
    for (;;) {
        motion.flags = static_cast<uint16_t>(motion.flags & ~route_probe_bits);
        motion.due = game.sim_tick + definition.speed_byte;
        if (survey.disabled || (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY))
            return;
        require_hook(survey.probe, "route probe");
        if (floating)
            probe_surface(motion, unit, definition, seat, game, survey);
        for (int32_t x = -cell_step; x <= cell_step; x += cell_step) {
            for (int32_t z = -cell_step; z <= cell_step; z += cell_step) {
                if (!x && !z)
                    continue;
                const WorldPoint point{
                    shift_coordinate(unit.pos_x, x), unit.pos_y, shift_coordinate(unit.pos_z, z)
                };
                if (survey.probe(survey.context, unit, seat, point) < 4) {
                    motion.flags = static_cast<uint16_t>(motion.flags | adjacent_obstacle);
                    return;
                }
            }
        }
        if (!skip_waypoint(motion, unit, definition, *require_hook(path, "ground route"), floating))
            return;
        if constexpr (std::is_same_v<Path, RemotePath>)
            path_drop_remote_prefix(*path, 1);
        else
            path_drop_waypoint_prefix(*path, 1);
    }
}

template void movement_step_around_cells(
    Motion&,
    KingdomsUnit&,
    const KingdomsUnitDef&,
    const KingdomsPlayer&,
    const KingdomsGame&,
    Navigator*,
    const RouteSurvey&
);
template void movement_step_around_cells(
    Motion&,
    KingdomsUnit&,
    const KingdomsUnitDef&,
    const KingdomsPlayer&,
    const KingdomsGame&,
    RemotePath*,
    const RouteSurvey&
);

int32_t movement_segment_offset(const RouteSpan& line, const WorldPoint& point) noexcept {
    const auto& a = line.from;
    const auto& b = line.to;
    if (a.x == b.x || a.z == b.z) {
        const auto dx =
            static_cast<int32_t>(static_cast<uint32_t>(point.x) - static_cast<uint32_t>(a.x));
        const auto dz =
            static_cast<int32_t>(static_cast<uint32_t>(point.z) - static_cast<uint32_t>(a.z));
        return square_high(a.x == b.x ? dx : 0, a.z == b.z ? dz : 0);
    }
    const double ax = a.x / unit_scale;
    const double az = a.z / unit_scale;
    const double x = point.x / unit_scale;
    const double z = point.z / unit_scale;
    const double slope = (b.z / unit_scale - az) / (b.x / unit_scale - ax);
    const double reciprocal = 1.0 / slope;
    volatile double right = x * reciprocal;
    volatile double left = ax * slope;
    const double projected = (right + left + (z - az)) / (reciprocal + slope);
    const double dx = projected - x;
    volatile double height = dx * reciprocal;
    const double dz = (z - height) - z;
    volatile double zz = dz * dz;
    volatile double xx = dx * dx;
    return oa::base::game_math::truncate_low32(zz + xx);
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
            hooks.carry, unit, nullptr, flight_piece, flight_link_mode, flight_link_flag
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
        missing_record("sim_begin_flight", "unit.motion");
    if ((motion->flags & motion_mode_mask) == flight_from_mode)
        sim_set_motion_mode(*motion, unit, game, links, flight_next_mode, class_hooks);
}

void sim_limit_speed_by_pitch(
    Motion& motion,
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    int32_t speed_delta,
    const LiveNavigator& navigator,
    const LiveNavigator& unit_navigator,
    const GroundHooks& hooks
) {
    const int32_t summed = static_cast<int32_t>(
        static_cast<uint32_t>(motion.speed) + static_cast<uint32_t>(speed_delta)
    );
    motion.speed = summed < 0 ? 0 : summed;
    if (unit_motion == nullptr)
        missing_record("sim_limit_speed_by_pitch", "unit.motion");

    const uint16_t unit_flags = unit_motion->flags;
    int32_t limit = surface_rate(unit_flags, unit.speed_limit, definition);
    int32_t cap = surface_rate(unit_flags, definition.max_velocity, definition);
    limit = scale_mode(limit, motion.flags);
    cap = scale_mode(cap, motion.flags);

    if (motion.navigator != 0) {
        const int32_t enabled =
            require_hook(hooks.terrain_enabled, "terrain_enabled")(hooks.context, navigator);
        if (enabled != 0) {
            if (seat == nullptr)
                missing_record("sim_limit_speed_by_pitch", "unit.seat");
            int32_t factor = 0;
            bool have_factor = false;
            const int32_t squad = static_cast<int32_t>(unit.squad_index);
            if (seat->occupied != 0 && (seat->status == 1 || seat->status == 2)) {
                const int32_t present = require_hook(hooks.terrain_present, "terrain_present")(
                    hooks.context, seat, squad
                );
                if (present != 0) {
                    const bool water = (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0 &&
                                       definition.min_water_depth > 0;
                    if (water) {
                        factor = require_hook(hooks.terrain_water, "terrain_water")(
                            hooks.context, seat, squad
                        );
                    } else {
                        factor = require_hook(hooks.terrain_ground, "terrain_ground")(
                            hooks.context, seat, squad
                        );
                    }
                    have_factor = true;
                }
            } else {
                if (unit_motion->navigator == 0)
                    missing_record("sim_limit_speed_by_pitch", "unit.motion.navigator");
                int32_t slot = 0;
                int32_t* const returned = require_hook(hooks.terrain_factor, "terrain_factor")(
                    hooks.context, unit_navigator, &slot
                );
                if (returned == nullptr)
                    not_implemented("terrain_factor");
                factor = *returned;
                have_factor = true;
            }
            if (have_factor && factor > 0) {
                const uint16_t fresh = unit_motion->flags;
                const int32_t vmax = surface_rate(fresh, definition.max_velocity, definition);
                volatile double quarter = terrain_floor;
                const int32_t floor =
                    oa::base::game_math::truncate_low32(static_cast<double>(vmax) * quarter);
                if (factor < floor)
                    factor = floor;
                if (factor < cap) {
                    const int32_t vmax_now =
                        surface_rate(fresh, definition.max_velocity, definition);
                    if (vmax_now > 0) {
                        const int32_t limit_now = surface_rate(fresh, unit.speed_limit, definition);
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
    Motion& motion,
    KingdomsUnit& unit,
    Motion* unit_motion,
    const KingdomsUnitDef& definition,
    KingdomsPlayer* seat,
    const LiveNavigator& navigator,
    const LiveNavigator& unit_navigator,
    const GroundHooks& hooks,
    const ScriptCallHooks& scripts
) {
    if (motion.navigator == 0)
        missing_record("sim_steer_toward_goal", "motion.navigator");
    const int32_t goal = require_hook(hooks.goal_present, "goal_present")(hooks.context, navigator);
    if (goal == 0) {
        apply_turn(motion, unit, definition, 0, 0, 0, scripts);
        if (unit_motion == nullptr)
            missing_record("sim_steer_toward_goal", "unit.motion");
        const int32_t brake = surface_rate(unit_motion->flags, definition.brake_rate, definition);
        sim_limit_speed_by_pitch(
            motion, unit, unit_motion, definition, seat, -brake, navigator, unit_navigator, hooks
        );
        if ((motion.flags & motion_stop_and_face) != 0 && motion.speed == 0) {
            const int16_t step =
                static_cast<int16_t>(static_cast<uint16_t>(motion.rest_heading) - unit.heading);
            apply_turn(
                motion, unit, definition, turn_steering(unit_motion, step), step, step != 0, scripts
            );
        }
        return;
    }

    const int32_t field =
        (static_cast<int32_t>(motion.flags) >> motion_lookahead_shift) & lookahead_bits;
    const int32_t lookahead = field == 0 ? lookahead_far : lookahead_near;
    const int32_t radius = lookahead << radius_shift;

    RouteSpan first{};
    read_route(navigator, first, route_first, hooks);
    const int32_t dist = hypot_low(first.to.x - unit.pos_x, first.to.z - unit.pos_z);
    pull_back(first.to, first.from, dist, radius);
    const int16_t step = heading_step(unit, first.to);
    apply_turn(motion, unit, definition, turn_steering(unit_motion, step), step, 0, scripts);

    RouteSpan second{};
    read_route(navigator, second, route_second, hooks);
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
        navigator,
        unit_navigator,
        hooks,
        pace,
        goal_high,
        first_high,
        gap
    );
}

} // namespace oa::kingdoms::sim::movement
