// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"

#include <array>
#include <cmath>

namespace oa::kingdoms::sim::combat {
namespace {
namespace math = oa::base::game_math;

constexpr uint16_t unreachable = 0x8000;
constexpr int16_t downward = -16384;
constexpr double word_per_radian = 10430.378350470464;
constexpr double fixed_unit = 65536.0;
constexpr uint32_t slot_mask = 3;
constexpr uint32_t disabled = 0x1000;
constexpr int32_t off_map = 1;
constexpr int32_t contact = 2;

/// Requires the match to supply the named operation or record.
template <class T>
T require(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Resolves a weapon slot in the match table.
const KingdomsWeapon& weapon_at(const ShotEnv& env, oa_ref32 ref) {
    if (!ref || !env.weapons.items || ref >= static_cast<uint32_t>(env.weapons.count))
        not_implemented("weapon");
    return env.weapons.items[ref];
}

/// Subtracts coordinates with wraparound at either world edge.
int32_t difference(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Rounds the unit's near edge and compares distances between cell centres.
bool inside_axis(int32_t origin, int16_t size, int32_t point) noexcept {
    constexpr uint32_t half_cell = 0x80000;
    constexpr uint32_t cell = 0x100000;
    constexpr int cell_shift = 20;
    const uint32_t radius = static_cast<uint32_t>(size) * half_cell;
    const int32_t edge = static_cast<int32_t>(static_cast<uint32_t>(origin) - radius + half_cell);
    const uint32_t centre = static_cast<uint32_t>(edge >> cell_shift) * cell + radius;
    const uint32_t other = static_cast<uint32_t>(point >> cell_shift) * cell + half_cell;
    const uint32_t delta = centre - other;
    const auto sign = static_cast<uint32_t>(static_cast<int32_t>(delta) >> 31);
    const uint32_t distance = (delta ^ sign) - sign;
    return static_cast<int32_t>(distance - radius - half_cell) < static_cast<int32_t>(half_cell);
}

/// Converts radians to a truncated angle word after rounding the product to double.
uint16_t angle_word(math::Extended angle) noexcept {
    const auto scaled =
        math::multiply(angle, math::to_extended(word_per_radian), math::Precision::bits_53);
    return static_cast<uint16_t>(math::truncate_low32(math::to_double(scaled)));
}

/// Combines all the steps in a tick before converting the speed.
uint16_t pitch_for(
    const KingdomsBallisticBehavior& arc,
    base::geometry::Vec3f delta,
    const KingdomsWeapon& weapon,
    const KingdomsGame& game
) noexcept {
    const auto speed =
        static_cast<int32_t>(weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor));
    return sim_ballistic_elevation(
        arc,
        {static_cast<float>(delta.x / fixed_unit),
         static_cast<float>(delta.y / fixed_unit),
         static_cast<float>(delta.z / fixed_unit)},
        static_cast<float>(speed / fixed_unit),
        game
    );
}

/// Measures displacement from the firing unit to a world point.
base::geometry::Vec3f displacement(const KingdomsUnit& unit, map::CellPoint point) noexcept {
    return base::geometry::vec3f_int_delta(
        unit.pos_x, unit.pos_y, unit.pos_z, point.x, point.y, point.z
    );
}

/// Releases the shot and its pictures through the match.
void release(ShotEnv& env, KingdomsShot& shot) {
    require(env.calls.release_shot, "release_shot")(env.calls.context, shot);
}

/// Resolves the unit's definition through the same table for launch and impact.
const KingdomsUnitDef& definition(const ShotEnv& env, const KingdomsUnit& unit) {
    if (!unit.def || unit.def >= static_cast<uint32_t>(env.definitions.count))
        not_implemented("unit_def");
    return require(env.definitions.items, "definitions")[unit.def];
}

/// Resolves a normal weapon hit through the map's area and attribution rules.
void strike(KingdomsShot& shot, ShotEnv& env, bool prepare) {
    map::ImpactHooks hooks{env.effects};
    hooks.context = &env;
    hooks.prepare = [](void* context, KingdomsShot& hit) {
        release(*static_cast<ShotEnv*>(context), hit);
    };
    hooks.scatter = [](void* context, KingdomsShot& hit, KingdomsUnit& unit, float scale) {
        return sim_scatter_weapon_damage(hit, unit, scale, *static_cast<ShotEnv*>(context));
    };
    hooks.mark = [](void* context, oa_ref32, KingdomsShot& hit, int32_t second, int32_t third) {
        sim_mark_weapon_bits(hit, second, third, *static_cast<ShotEnv*>(context));
    };
    auto* unit = unit_from(env.units, shot.hit_unit);
    const auto* def = unit ? &definition(env, *unit) : nullptr;
    const auto& game = *require(env.game, "game");
    const auto* owner = unit_from(env.units, shot.owner);
    const auto seat_ref = owner ? owner->seat : 0u;
    const auto* seat = seat_ref && seat_ref <= OA_KINGDOMS_PLAYER_RECORD_COUNT
                           ? &game.players[seat_ref - 1]
                           : nullptr;
    map::sim_resolve_area_impact(
        game,
        env.plots,
        shot,
        weapon_at(env, shot.weapon),
        unit,
        def,
        seat,
        static_cast<int32_t>(env.mission_water),
        prepare,
        1,
        nullptr,
        hooks
    );
}

/// Starts or advances the two pictures independently.
void pictures(KingdomsShot& shot, ShotEnv& env, bool start) {
    auto apply = [&](uint8_t* state, oa_ref32 art) {
        if (art == 0)
            return;
        if (start)
            require(env.calls.start_art, "start_art")(env.calls.context, state, art, 0);
        else
            require(env.calls.step_art, "step_art")(env.calls.context, state);
    };
    apply(shot.weapon_art_state, weapon_at(env, shot.weapon).weapon_art);
    apply(shot.weapon_shadow_state, weapon_at(env, shot.weapon).shadow);
}

/// Selects the regular or veteran model and binds the side's palette reference.
const KingdomsSide& appearance(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeapon& weapon,
    const LaunchSite& site,
    ShotEnv& env,
    bool start
) {
    shot.model = weapon.model;
    if (shot.model &&
        require(env.calls.veteran_level, "veteran_level")(env.calls.context, unit) >=
            weapon.veteran_level &&
        weapon.veteran_model)
        shot.model = weapon.veteran_model;
    if (start)
        pictures(shot, env, true);
    const auto slot = definition(env, unit).side;
    if (!slot || slot > site.sides.size())
        not_implemented("side");
    const auto& entry = site.sides[slot - 1];
    const auto& side = *require(entry.side, "side");
    shot.palette = require(entry.palette, "side_palette");
    return side;
}

/// Sets the live position without changing the original aim point.
void place_shot(KingdomsShot& shot, map::CellPoint point) {
    shot.live_x = point.x;
    shot.live_y = point.y;
    shot.live_z = point.z;
}

/// Sets the first smoke tick and queries the firing piece in world space.
void launch_position(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    const ShotEnv& env
) {
    sim_stamp_shot(shot, env);
    const auto point = script::calls::query_weapon_world(
        unit, site.pieces, slot.flags & slot_mask, -1, site.script_calls
    );
    place_shot(shot, point);
}

/// Resolves velocity using the world yaw and returns the horizontal speed.
int32_t set_velocity(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    int32_t speed,
    bool timed
) {
    const auto y = math::sine_scaled(slot.aim_b, speed);
    shot.step_y = timed ? difference(0, y) : y;
    const auto horizontal = math::cosine_scaled(slot.aim_b, speed);
    const auto yaw = static_cast<uint16_t>(unit.heading + slot.aim_a);
    shot.step_component_a = math::sine_scaled(yaw, horizontal);
    shot.step_component_b = math::cosine_scaled(yaw, horizontal);
    shot.roll = 0;
    shot.spray_base = static_cast<int16_t>(timed ? slot.aim_a : yaw);
    shot.spray_heading = static_cast<int16_t>(timed ? -slot.aim_b : slot.aim_b);
    return horizontal;
}

/// Rotates by one substep, wrapping each angle at a full turn.
void turn(KingdomsShot& shot, const KingdomsWeapon& weapon) noexcept {
    shot.spray_heading = static_cast<int16_t>(shot.spray_heading + weapon.spin_pitch);
    shot.spray_base = static_cast<int16_t>(shot.spray_base + weapon.spin_heading);
    shot.roll = static_cast<int16_t>(shot.roll + weapon.spin_roll);
}

/// Adds one step to all three coordinates modulo 2 to the power 32.
void move_shot(KingdomsShot& shot) noexcept {
    shot.live_x = static_cast<int32_t>(
        static_cast<uint32_t>(shot.live_x) + static_cast<uint32_t>(shot.step_component_a)
    );
    shot.live_y = static_cast<int32_t>(
        static_cast<uint32_t>(shot.live_y) + static_cast<uint32_t>(shot.step_y)
    );
    shot.live_z = static_cast<int32_t>(
        static_cast<uint32_t>(shot.live_z) + static_cast<uint32_t>(shot.step_component_b)
    );
}

using base::geometry::Vec3f;

/// Sums the X and Y squares first, as for the pitch of a ballistic shot.
double flight_length(Vec3f v) noexcept {
    return base::geometry::vec3f_length({v.z, v.y, v.x});
}

/// Keeps the flight length's summation order when normalizing a direction.
Vec3f flight_direction(Vec3f v) noexcept {
    const auto normal = base::geometry::vec3f_normalize({v.z, v.y, v.x});
    return {normal.z, normal.y, normal.x};
}

/// Returns the product along the step, combining depth and height first.
double defs_dot_product(Vec3f a, Vec3f b) noexcept {
    return static_cast<double>(a.z) * b.z + static_cast<double>(a.y) * b.y +
           static_cast<double>(a.x) * b.x;
}

/// Scales the normalized rotation axis.
Vec3f defs_scale_vector(Vec3f v, float scale) noexcept {
    return {v.x * scale, v.y * scale, v.z * scale};
}

/// Forms the scalar and axis components of one turn.
std::array<float, 4> defs_quat_from_axis_angle(Vec3f axis, float turn) noexcept {
    const auto half = math::sine_cosine(turn * 0.5);
    const auto vector =
        defs_scale_vector(flight_direction(axis), static_cast<float>(math::to_double(half.sine)));
    return {static_cast<float>(math::to_double(half.cosine)), vector.x, vector.y, vector.z};
}

/// Builds the three rotation axes. The heading products and the common diagonal
/// term pass through single precision before the other axes use them.
std::array<Vec3f, 3> defs_matrix_from_quat(std::array<float, 4> rotation) noexcept {
    const double w = rotation[0], x = rotation[1], y = rotation[2], z = rotation[3];
    const auto xz = static_cast<float>(x * z);
    const auto yw = static_cast<float>(y * w);
    const auto diagonal = static_cast<float>(1 - 2 * (x * x));
    const double yy = 2 * (y * y);
    const double zz = 2 * (z * z);
    return {
        {{static_cast<float>(1 - yy - zz),
          static_cast<float>(2 * (x * y - z * w)),
          static_cast<float>(2 * (xz + y * w))},
         {static_cast<float>(2 * (x * y + z * w)),
          static_cast<float>(diagonal - zz),
          static_cast<float>(2 * (y * z - x * w))},
         {static_cast<float>(2 * (static_cast<double>(xz) - yw)),
          static_cast<float>(2 * (y * z + x * w)),
          static_cast<float>(diagonal - yy)}}
    };
}

/// Reads the step as three floating point components.
Vec3f shot_velocity(const KingdomsShot& shot) noexcept {
    return {
        static_cast<float>(shot.step_component_a),
        static_cast<float>(shot.step_y),
        static_cast<float>(shot.step_component_b)
    };
}

/// Follows the velocity's slope.
int16_t slope(Vec3f direction) noexcept {
    const double y = direction.y;
    if (std::isnan(y))
        return 0;
    return static_cast<int16_t>(
        angle_word(math::arctangent(y, math::square_root((1 + y) * (1 - y))))
    );
}

/// Steers toward a live piece. A partial turn keeps the current speed, while
/// reaching the target bearing restores the weapon's full speed.
void steer(KingdomsShot& shot, const ShotEnv& env, const map::CellPoint& point, float limit) {
    constexpr float pixel = 1.0f / static_cast<float>(fixed_unit);
    const auto step = defs_scale_vector(shot_velocity(shot), pixel);
    const Vec3f target{
        static_cast<float>(difference(point.x, shot.live_x)) * pixel,
        static_cast<float>(difference(point.y, shot.live_y)) * pixel,
        static_cast<float>(difference(point.z, shot.live_z)) * pixel
    };
    const auto angle = defs_angle_between_vectors(step, target);
    if (angle == 0)
        return;
    if (angle > limit) {
        const auto axis = base::geometry::vec3f_cross(target, step);
        const auto basis = defs_matrix_from_quat(defs_quat_from_axis_angle(axis, limit));
        // Only the first component stays at full precision until conversion.
        const double x = defs_dot_product(step, {basis[0].x, basis[1].x, basis[2].x});
        const auto y =
            static_cast<float>(defs_dot_product(step, {basis[0].y, basis[1].y, basis[2].y}));
        const auto z =
            static_cast<float>(defs_dot_product(step, {basis[0].z, basis[1].z, basis[2].z}));
        shot.step_component_a = math::truncate_low32(x * fixed_unit);
        shot.step_y = math::truncate_low32(y * fixed_unit);
        shot.step_component_b = math::truncate_low32(z * fixed_unit);
        return;
    }
    const auto& weapon = weapon_at(env, shot.weapon);
    const double speed =
        static_cast<int32_t>(weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor));
    const auto direction = flight_direction(target);
    shot.step_component_a = math::truncate_low32(direction.x * speed);
    shot.step_y = math::truncate_low32(direction.y * speed);
    shot.step_component_b = math::truncate_low32(direction.z * speed);
}
} // namespace

double defs_angle_between_vectors(Vec3f step, Vec3f target) noexcept {
    const auto speed = static_cast<float>(flight_length(step));
    const double distance = flight_length(target);
    if (!speed || !distance)
        return 0;
    const auto dot = static_cast<float>(defs_dot_product(step, target));
    const double ratio = dot / (speed * distance);
    if (ratio > 1)
        return 0;
    const auto cosine = static_cast<float>(ratio);
    if (cosine < -1)
        return 0x1.921fb6p+1f;
    return math::to_double(*math::arccosine(cosine));
}

void sim_step_idle_shots(ShotEnv& env, const FlightHooks& hooks) {
    auto& pool = *require(env.pool, "shot_pool");
    for (int32_t i = 0; i < pool.count; ++i) {
        auto& shot = pool.shots[i];
        if (shot.burst_left == 0)
            require(hooks.step, "step_shot")(
                hooks.context, weapon_at(env, shot.weapon).behavior, shot
            );
    }
}

int32_t sim_point_in_footprint(const KingdomsUnit& unit, const map::CellPoint& point) noexcept {
    return inside_axis(unit.pos_x, unit.footprint_x, point.x) &&
           inside_axis(unit.pos_z, unit.footprint_z, point.z);
}

void sim_strike_and_release(KingdomsShot& shot, ShotEnv& env) {
    if (sim_probe_shot_cell(shot, env) == contact)
        strike(shot, env, true);
    release(env, shot);
}

uint16_t sim_ballistic_elevation(
    const KingdomsBallisticBehavior& arc,
    base::geometry::Vec3f delta,
    float speed,
    const KingdomsGame& game
) noexcept {
    const double x = delta.x, z = delta.z;
    const double square = x * x + z * z;
    if (square == 0)
        return unreachable;
    const double distance = math::square_root(square);
    const double gravity = game.gravity / fixed_unit * arc.gravity_adjustment;
    const double ratio = static_cast<double>(speed) * speed / (gravity * distance);
    const double height = delta.y * ratio;
    const double discriminant = ratio * ratio - (height + height) / distance - 1.0;
    if (!(discriminant >= 0))
        return unreachable;
    // With zero gravity and a drop, one angle is vertical and the other
    // is undefined. A selected undefined angle contributes a zero word.
    if (std::isinf(ratio)) {
        const bool high = arc.lob_preferred != 0;
        if (high != std::signbit(ratio))
            return 0;
        return angle_word(math::arctangent(std::copysign(1.0, ratio), 0.0));
    }
    const double root = math::square_root(discriminant);
    const auto first = math::arctangent(ratio + root, 1.0);
    const auto second = math::to_extended(math::to_double(math::arctangent(ratio - root, 1.0)));
    const int order = math::compare(first, second);
    return angle_word((arc.lob_preferred ? order > 0 : order < 0) ? first : second);
}

int32_t sim_ballistic_point_in_range(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    const map::CellPoint& point,
    const KingdomsWeapon& weapon,
    const KingdomsGame& game
) noexcept {
    if (pitch_for(arc, displacement(unit, point), weapon, game) == unreachable)
        return 0;
    const int32_t position[] = {point.x, point.y, point.z};
    return sim_point_in_weapon_range(unit, position, weapon);
}

int32_t sim_ballistic_target_in_range(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    const KingdomsWeapon& weapon,
    const KingdomsGame& game
) noexcept {
    const map::CellPoint point{target.pos_x, target.pos_y, target.pos_z};
    if (pitch_for(arc, displacement(unit, point), weapon, game) == unreachable)
        return 0;
    return sim_target_in_weapon_range(unit, target, weapon);
}

void sim_store_ballistic_aim(
    const KingdomsBallisticBehavior& arc,
    const KingdomsUnit& unit,
    KingdomsWeaponSlot& slot,
    const map::CellPoint& delta,
    const ShotEnv& env
) {
    const auto pitch = pitch_for(
        arc,
        {static_cast<float>(delta.x), static_cast<float>(delta.y), static_cast<float>(delta.z)},
        weapon_at(env, slot.weapon),
        *require(env.game, "game")
    );
    slot.aim_b = pitch == unreachable ? 0 : pitch;
    slot.aim_a = static_cast<uint16_t>(math::direction(delta.x, delta.z) - unit.heading);
}

void sim_store_aim_angles(
    const KingdomsUnit& unit, KingdomsWeaponSlot& slot, const map::CellPoint& delta
) noexcept {
    slot.aim_a = static_cast<uint16_t>(math::direction(delta.x, delta.z) - unit.heading);
    const auto length = math::distance(delta.x, delta.z, math::SumOfSquares{});
    slot.aim_b = math::direction(-(delta.y >> 16), static_cast<int16_t>(length >> 16));
}

void sim_stamp_shot(KingdomsShot& shot, const ShotEnv& env) {
    shot.smoke_due = static_cast<int32_t>(require(env.game, "game")->sim_tick);
}

void sim_launch_melee_shot(
    KingdomsShot& shot, KingdomsUnit& unit, const KingdomsWeaponSlot& slot, Announcements& env
) {
    const auto& shots = *require(env.units.shots, "shots");
    sim_stamp_shot(shot, shots);
    map::CellPoint point{};
    if (const auto* other = sim_weapon_target(shots, unit, slot.flags & slot_mask))
        point = {other->pos_x, other->pos_y, other->pos_z};
    else if (!sim_weapon_point(env, unit, point, slot.flags & slot_mask))
        point = {unit.pos_x, unit.pos_y, unit.pos_z};
    place_shot(shot, point);
}

void sim_init_ballistic_velocity(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env
) {
    const auto& weapon = weapon_at(env, slot.weapon);
    launch_position(shot, unit, slot, site, env);
    set_velocity(shot, unit, slot, static_cast<int32_t>(weapon.velocity_step), false);
    appearance(shot, unit, weapon, site, env, true);
}

void sim_init_interpolated_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env
) {
    launch_position(shot, unit, slot, site, env);
    const double height = difference(shot.pos_b, shot.live_y) / fixed_unit;
    const double magnitude = std::abs(height);
    const double gravity = env.game->gravity / fixed_unit;
    auto ticks = math::truncate_low32(math::square_root((magnitude + magnitude) / gravity));
    if (ticks == 0)
        ticks = 1;
    shot.step_y = 0;
    shot.spray_heading = downward;
    shot.spray_base = 0;
    shot.roll = 0;
    shot.step_component_a = difference(shot.pos_a, shot.live_x) / ticks;
    shot.step_component_b = difference(shot.pos_c, shot.live_z) / ticks;
    appearance(shot, unit, weapon_at(env, slot.weapon), site, env, true);
}

void sim_init_timed_shot(
    KingdomsShot& shot,
    const KingdomsUnit& unit,
    const KingdomsWeaponSlot& slot,
    const LaunchSite& site,
    ShotEnv& env,
    const FlightHooks& hooks
) {
    launch_position(shot, unit, slot, site, env);
    const auto& weapon = weapon_at(env, slot.weapon);
    const auto speed = static_cast<int32_t>(weapon.velocity_step);
    const auto horizontal = set_velocity(shot, unit, slot, speed, true);
    const auto& side = appearance(shot, unit, weapon, site, env, false);
    shot.ready_tick = env.game->sim_tick + 1;
    if ((weapon.flags & OA_KINGDOMS_WEAPON_NIMBUS) && side.nimbus) {
        shot.ready_tick += static_cast<uint32_t>(weapon_at(env, shot.weapon).nimbus_time);
        require(hooks.start_nimbus, "start_nimbus")(
            hooks.context, unit.script_machine, side.nimbus, 0
        );
    }
    const auto divisor = horizontal == 0 ? speed : horizontal;
    const uint32_t distance = weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor);
    if (!distance || !divisor)
        not_implemented("zero shot speed");
    const auto product =
        static_cast<int32_t>(static_cast<uint32_t>(weapon.range) * static_cast<uint32_t>(speed));
    const auto reach = static_cast<uint32_t>(static_cast<int64_t>(product) / divisor);
    shot.next_tick = shot.ready_tick + ((reach << 16) + distance) / distance;
}

void sim_step_ballistic_shot(
    const KingdomsBallisticBehavior& arc, KingdomsShot& shot, ShotEnv& env
) {
    const auto count = static_cast<uint32_t>(weapon_at(env, shot.weapon).velocity_divisor);
    const double gravity = require(env.game, "game")->gravity / fixed_unit * arc.gravity_adjustment;
    const auto fall =
        math::truncate_low32(gravity / static_cast<int32_t>(count * count) * fixed_unit);
    for (uint32_t i = 0; i < static_cast<uint32_t>(weapon_at(env, shot.weapon).velocity_divisor);
         ++i) {
        shot.step_y = difference(shot.step_y, fall);
        move_shot(shot);
        const auto& weapon = weapon_at(env, shot.weapon);
        if (weapon.spin_pitch || weapon.spin_heading || weapon.spin_roll)
            turn(shot, weapon);
        else
            shot.spray_heading = slope(flight_direction(shot_velocity(shot)));
        const int32_t result = sim_probe_shot_cell(shot, env);
        if (result == off_map) {
            release(env, shot);
            break;
        }
        if (result == contact) {
            strike(shot, env, true);
            break;
        }
    }
    pictures(shot, env, false);
    sim_pulse_weapon_effect(shot, env);
}

void sim_step_turned_shot(KingdomsShot& shot, ShotEnv& env, const FlightHooks& hooks) {
    const auto& game = *require(env.game, "game");
    if (game.sim_tick <= shot.ready_tick) {
        const auto* owner = unit_from(env.units, shot.owner);
        if (!owner || !(owner->flags & OA_KINGDOMS_UNIT_ALIVE) || (owner->flags & disabled)) {
            release(env, shot);
            return;
        }
        if (game.sim_tick == shot.ready_tick) {
            pictures(shot, env, true);
            shot.stopped = 0;
            shot.spray_base = static_cast<int16_t>(shot.spray_base + owner->heading);
        }
        return;
    }
    pictures(shot, env, false);
    sim_pulse_weapon_effect(shot, env);
    if (!shot.stopped && game.sim_tick < shot.next_tick) {
        if (shot.effect)
            require(hooks.step_grid, "step_grid")(hooks.context, shot.effect, 1);
        for (uint32_t i = 0;
             i < static_cast<uint32_t>(weapon_at(env, shot.weapon).velocity_divisor);
             ++i) {
            turn(shot, weapon_at(env, shot.weapon));
            move_shot(shot);
            if (sim_probe_shot_cell(shot, env) == contact) {
                strike(shot, env, false);
                shot.stopped = 1;
                return;
            }
        }
    }
    if (!shot.stopped && game.sim_tick < shot.next_tick)
        return;
    if (shot.effect && require(hooks.step_grid, "step_grid")(hooks.context, shot.effect, 0))
        return;
    release(env, shot);
}

void sim_step_guided_shot(
    const KingdomsGuidedBehavior& guide,
    KingdomsShot& shot,
    ShotEnv& env,
    const Announcements& calls,
    const FlightHooks& hooks
) {
    const auto* target = unit_from(env.units, shot.target);
    if (target && (target->flags & OA_KINGDOMS_UNIT_ALIVE) && !(target->flags & disabled)) {
        const auto pieces =
            require(calls.calls.pieces, "target pieces")(calls.calls.context, *target);
        const auto point = script::calls::sim_query_sweet_spot(*target, pieces, calls.scripts);
        steer(shot, env, point, guide.guided_turn);
    }
    if (shot.model) {
        const auto direction = flight_direction(shot_velocity(shot));
        shot.spray_base =
            std::isnan(direction.x)
                ? 0
                : static_cast<int16_t>(angle_word(math::arctangent(direction.x, direction.z)));
        shot.spray_heading = slope(direction);
        shot.roll = 0;
    }
    sim_step_turned_shot(shot, env, hooks);
}

} // namespace oa::kingdoms::sim::combat
