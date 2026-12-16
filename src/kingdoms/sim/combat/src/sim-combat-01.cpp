// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Deaths, hits and the shot created on the firing machine.
#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/sim/unit_events.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>

namespace oa::kingdoms::sim::combat {
namespace {

namespace events = oa::sim::unit_events;

constexpr uint8_t local_player = 1;
constexpr uint8_t local_computer = 2;
constexpr int32_t player_loss = 10;
constexpr int32_t leave_wreck = 9;
constexpr int32_t minimum_severity = 5;
constexpr int32_t no_script_kinds[] = {14, 15, 6, 7, 11, player_loss, 0, 8};
constexpr int32_t self_destruct = 1;
constexpr int32_t mission_with_survivors = 1;
constexpr uint8_t death_record = 9;
constexpr int32_t already_local = 1;
constexpr uint32_t wreck_mask = 0xf;
constexpr int kind_shift = 4;
constexpr uint8_t shot_record = 11;
constexpr uint32_t slot_mask = 3;
constexpr int slot_shift = 2;
constexpr uint16_t aim_complete = 8;
constexpr uint16_t aim_retries = 0xe0;
constexpr uint16_t firing_bits = 0xf0;
constexpr int coordinate_shift = 16;
constexpr int aim_shift = 8;
constexpr int32_t rock_arguments = 2;
constexpr events::HitPolicy hit_policy{
    hit_record_type,
    hit_healing_kind,
    hit_kept_kind,
    2,     // activity bit for the type's damage modifier
    30000, // first unscaled amount
    3,     // remote seat
    OA_KINGDOMS_UNIT_ALIVE,
    0x1000 // held for removal
};

/// Requires the match to supply the call or record reached on this path.
template <class T>
T* need(T* value, const char* name) {
    if (value == nullptr)
        not_implemented(name);
    return value;
}

/// Resolves the unit's owner independently of the seat byte in an announcement.
const KingdomsPlayer& owner(const KingdomsGame& game, const KingdomsUnit& unit) {
    if (unit.seat == 0 || unit.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit seat");
    return game.players[unit.seat - 1];
}

/// Tests whether this machine announces the deaths on the seat.
bool local(const KingdomsPlayer& seat) {
    return seat.occupied != 0 && (seat.status == local_player || seat.status == local_computer);
}

/// Resolves a live unit's definition in the match table.
const KingdomsUnitDef& definition(const core::units::UnitEnv& world, const KingdomsUnit& unit) {
    if (unit.def >= static_cast<uint32_t>(world.def_count))
        not_implemented("unit definition");
    return need(world.defs, "unit definitions")[unit.def];
}

/// Returns zero for a missing unit or one whose slot has been released.
uint16_t live_slot(const KingdomsUnit* unit) {
    return unit && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 ? unit->slot_index : 0;
}

/// Checks carried units up to the first empty or dead link.
bool carries_monarch(const core::units::UnitEnv& world, oa_ref32 chain) {
    while (chain) {
        const auto slot = map::carried_unit_slot(world.game->unit_array_begin, chain);
        if (!slot || slot >= static_cast<uint32_t>(world.unit_count))
            not_implemented("chain");
        const auto& passenger = world.units[slot];
        if ((passenger.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            break;
        if ((definition(world, passenger).capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
            return true;
        chain = passenger.chain_next;
    }
    return false;
}

/// Collects the three values the Killed query can change.
struct DeathValues {
    int32_t percent{};
    int32_t wreck{};
    int32_t kind{};
};

/// Chooses the script arguments, with a separate rule for each special death.
DeathValues killed(
    const KingdomsUnit& unit,
    uint32_t maximum,
    int32_t kind,
    const script::calls::ScriptCallHooks& scripts
) {
    if (kind == leave_wreck)
        return {0, 1, kind};
    if (kind == minimum_severity)
        return {1, 0, kind};
    if (std::ranges::find(no_script_kinds, kind) != std::end(no_script_kinds) || unit.health > 0)
        return {0, 0, kind};

    // The numerator fits in 22 bits. Larger unsigned divisors must still give
    // zero when the shared percentage calculation reads a signed maximum.
    struct Reading {
        int16_t health{};
        uint32_t maximum_health{};
        uint8_t previous_percent{};
    };

    constexpr uint32_t signed_max = std::numeric_limits<int32_t>::max();
    const Reading reading{unit.health, std::min(maximum, signed_max), unit.place_mark_b};
    int32_t args[] = {events::killed_percent(reading, false), 0, kind};
    events::run_killed(args, std::size(args), [&](int32_t* values, std::size_t) {
        need(scripts.query_script, "query_script")(
            scripts.context, unit.script, "Killed", &values[0], &values[1], &values[2], nullptr
        );
    });
    return {args[0], args[1], args[2]};
}

/// An unscaled hit can reach its handler without a unit definition. Resolve
/// each field only when the shared hit path applies the scale or heals a live slot.
struct HitType {
    struct Scale {
        const core::units::UnitEnv& world;
        const KingdomsUnit& victim;

        operator int32_t() const { return definition(world, victim).damage_modifier; }
    } damage_scale_16_16;

    struct Maximum {
        const core::units::UnitEnv& world;
        const KingdomsUnit& victim;

        operator uint32_t() const { return definition(world, victim).max_damage; }
    } maximum_health;
};

/// Reads and writes health by value, including when the unit is unaligned.
struct Health {
    KingdomsUnit* unit{};

    operator int16_t() const { return unit->health; }

    void operator=(int16_t value) const { unit->health = value; }
};

/// Supplies the names used by the shared hit path. Only the victim receives health.
struct HitUnit {
    uint16_t identity{};
    uint8_t state_flags{};
    const HitType* type{};
    Health health;
};

/// Applies non-healing records and reads the routes after local effects.
struct HitHost {
    Announcements& env;
    const KingdomsUnit* attacker{};
    const KingdomsUnit& victim;

    bool target_is_live(const HitUnit& target) const {
        return target.identity != 0 && target.identity < env.units.unit_count;
    }

    void apply_health_event(const HitUnit&, const HitUnit*, const HitRecord& record) const {
        need(env.calls.apply_hit, "net_handle_weapon_hit")(env.calls.context, record);
    }

    bool target_owner_present(const HitUnit&) const {
        return owner(*env.units.game, victim).occupied != 0;
    }

    uint8_t target_owner_status(const HitUnit&) const {
        return owner(*env.units.game, victim).status;
    }

    uint32_t source_owner_route(const HitUnit&) const {
        return owner(*env.units.game, *attacker).directplay_id;
    }

    uint32_t fallback_route() const {
        return need(env.calls.local_route, "local_route")(env.calls.context);
    }

    void share_health_event(uint32_t route, const HitRecord& record) const {
        need(env.calls.send_hit, "send_hit")(env.calls.context, route, record);
    }
};

/// Resolves the slot again after a behavior or a network call.
const KingdomsWeapon& weapon(const ShotEnv& shots, const KingdomsWeaponSlot& slot) {
    if (slot.weapon == 0 || slot.weapon >= static_cast<uint32_t>(shots.weapons.count))
        not_implemented("slot weapon");
    return need(shots.weapons.items, "weapons")[slot.weapon];
}

/// Resolves the one-based movement reference in the live pool.
movement::Motion& target_motion(core::units::UnitEnv& world, const KingdomsUnit& unit) {
    const auto& store = world.motion;
    if (!unit.motion || static_cast<int64_t>(unit.motion) > store.capacity)
        not_implemented("unit motion");
    return need(store.blocks, "unit motion")[unit.motion - 1];
}

/// Resolves the navigator attached to this movement record.
movement::LocalNavigator aim_path(core::units::UnitEnv& world, const movement::Motion& motion) {
    if (auto* flyer = world.motion.local_flyer(motion.navigator))
        return *flyer;
    const auto paths = world.motion.paths;
    if (!motion.navigator || motion.navigator > paths.size())
        not_implemented("aim navigator");
    return paths[motion.navigator - 1];
}

/// Subtracts two world coordinates before widening the difference.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Scales a velocity or flight time by a 16.16 multiplier.
int32_t scaled(int32_t value, int32_t factor) {
    return static_cast<int32_t>((static_cast<int64_t>(value) * factor) >> coordinate_shift);
}

/// Leads the target by just under four fifths of the expected flight time.
void lead_point(
    const KingdomsUnit& unit, const movement::Motion& motion, int32_t speed, map::CellPoint& point
) {
    namespace math = oa::base::game_math;
    constexpr int32_t lead_fraction = 0xcccc;
    constexpr double fixed_unit = 65536.0;
    const double dx = difference(unit.pos_x, point.x);
    const double dy = difference(unit.pos_y, point.y);
    const double dz = difference(unit.pos_z, point.z);
    const auto distance = math::truncate_low32(math::square_root(dz * dz + dy * dy + dx * dx));
    const auto ticks = math::truncate_low32(static_cast<double>(distance) / speed * fixed_unit);
    const auto lead = scaled(ticks, lead_fraction);
    const auto advance = [lead](int32_t pos, int32_t velocity) {
        return static_cast<int32_t>(
            static_cast<uint32_t>(pos) + static_cast<uint32_t>(scaled(velocity, lead))
        );
    };
    point.x = advance(point.x, motion.along);
    point.y = advance(point.y, motion.cross);
    point.z = advance(point.z, motion.lateral);
}

/// Checks whether the caster must finish turning before the spell can fire.
bool turns_to_aim(const core::units::UnitEnv& world, const KingdomsUnit& unit) {
    const auto& def = definition(world, unit);
    if (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY)
        return (def.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0;
    return unit.motion && def.turn_in_place_rate;
}

/// Measures the shorter turn, including the half-turn distance.
int32_t angle_error(uint16_t current, uint16_t previous) {
    return std::abs(static_cast<int32_t>(static_cast<int16_t>(current - previous)));
}

} // namespace

int32_t sim_weapon_accepts_point(
    const Announcements& env, const KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
) {
    const auto index = static_cast<uint8_t>(slot);
    if (index >= std::size(unit.weapons))
        not_implemented("weapon slot");
    const auto& equipped = unit.weapons[index];
    if (!equipped.weapon)
        return 0;
    const auto& spell = weapon(*need(env.units.shots, "shots"), equipped);
    const auto& calls = env.calls;
    return need(calls.point_range, "point_range")(
        calls.context, spell.behavior, unit, point, spell
    );
}

void sim_aim_ground(
    const ShotEnv& env, KingdomsUnit& unit, const map::CellPoint& point, uint32_t slot
) {
    constexpr uint32_t retained_dirty_bits = 0xfe08ffffu;
    if (slot >= std::size(unit.weapons))
        not_implemented("weapon slot");
    if (!selected_slot(env, unit, slot))
        return;
    auto& equipped = unit.weapons[slot];
    auto target = read_target(equipped);
    target.unit_or_x = visibility::world_short(point.x);
    target.marker_or_z = static_cast<uint16_t>(visibility::world_short(point.z));
    if (target.marker_or_z == unit_target)
        ++target.marker_or_z;
    std::memcpy(equipped.block_after_weapon, &target, sizeof target);
    unit.dirty_bits &= retained_dirty_bits;
}

bool sim_weapon_point(
    Announcements& env, KingdomsUnit& unit, map::CellPoint& point, uint32_t slot
) {
    if (slot >= std::size(unit.weapons))
        not_implemented("weapon slot");
    const auto& shots = *need(env.units.shots, "shots");
    const auto& equipped = unit.weapons[slot];
    const auto target = read_target(equipped);
    if (target.marker_or_z != unit_target) {
        if (!selected_slot(shots, unit, slot))
            return false;
        const auto& game = *need(shots.game, "game");
        point.x = static_cast<int32_t>(static_cast<uint32_t>(target.unit_or_x) << coordinate_shift);
        point.z =
            static_cast<int32_t>(static_cast<uint32_t>(target.marker_or_z) << coordinate_shift);
        point.y = map::sampled_height(game, shots.plots, point, game.sea_level) << coordinate_shift;
        return true;
    }
    auto* other = sim_weapon_target(shots, unit, slot);
    if (!other)
        return false;
    const auto pieces = need(env.calls.pieces, "target pieces")(env.calls.context, *other);
    point = script::calls::sim_query_sweet_spot(*other, pieces, env.scripts);
    if (equipped.weapon && other->motion) {
        const auto& spell = weapon(shots, equipped);
        const auto speed = static_cast<int32_t>(
            spell.velocity_step * static_cast<uint32_t>(spell.velocity_divisor)
        );
        if (!(spell.flags & OA_KINGDOMS_WEAPON_DONT_LEAD) && speed)
            lead_point(unit, target_motion(env.units, *other), speed, point);
    }
    return true;
}

void sim_refresh_weapon_aim(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
) {
    auto& calls = env.calls;
    const auto pieces = need(calls.pieces, "weapon pieces")(calls.context, unit);
    const auto origin =
        script::calls::query_weapon_world(unit, pieces, slot.flags & slot_mask, -1, env.scripts);
    KingdomsUnit* target = nullptr;
    if (static_cast<uint8_t>(need(calls.direct_aim, "direct_aim")(calls.context, behavior)))
        target = sim_weapon_target(*need(env.units.shots, "shots"), unit, slot.flags & slot_mask);
    auto point = read_target(slot).position;
    if (target)
        point = {target->pos_x, target->pos_y, target->pos_z};
    else
        (void)sim_weapon_point(env, unit, point, slot.flags & slot_mask);
    auto resolved = read_target(slot);
    resolved.position = point;
    std::memcpy(slot.block_after_weapon, &resolved, sizeof resolved);
    const map::CellPoint delta{
        difference(point.x, origin.x), difference(point.y, origin.y), difference(point.z, origin.z)
    };
    need(calls.solve_aim, "solve_aim")(calls.context, behavior, unit, slot, delta);
}

bool sim_weapon_ready(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
) {
    constexpr uint16_t retry_step = 0x20;
    constexpr int32_t facing_minimum = 512;
    const auto& shots = *need(env.units.shots, "shots");
    const double price = mana_per_shot(weapon(shots, slot), &unit, *need(shots.walk, "unit walk"));
    if (price > unit.mana_current || slot.switch_reload)
        return false;
    const auto old_a = slot.aim_a;
    const auto old_b = slot.aim_b;
    sim_refresh_weapon_aim(env, behavior, unit, slot);
    const auto next_a = slot.aim_a;
    const auto next_b = slot.aim_b;
    slot.aim_a = old_a;
    slot.aim_b = old_b;
    const int32_t tolerance = weapon(shots, slot).aim_tolerance;
    if (angle_error(next_a, old_a) > tolerance || angle_error(next_b, old_b) > tolerance / 2) {
        if (slot.flags & aim_retries)
            slot.flags = static_cast<uint16_t>(slot.flags - retry_step);
        return false;
    }
    if (!(slot.flags & aim_complete))
        return false;
    if (turns_to_aim(env.units, unit)) {
        const auto rest = static_cast<uint16_t>(target_motion(env.units, unit).rest_heading);
        if (angle_error(unit.heading, rest) > std::max(facing_minimum, tolerance))
            return false;
    }
    slot.aim_a = next_a;
    slot.aim_b = next_b;
    return true;
}

double mana_per_shot(
    const KingdomsWeapon& spell, const KingdomsUnit* unit, const core::walk::WalkHooks& walk
) {
    if (!unit)
        return 0.0;
    return static_cast<double>(spell.mana_per_shot) / core::walk::unit_strength_scale(*unit, walk);
}

void sim_enable_meteors(uint32_t& cleanup_pending) noexcept {
    cleanup_pending = 1;
}

void net_send_unit_death(Announcements& env, KingdomsUnit& unit, int32_t kind) {
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    auto& world = env.units;
    const auto& def = definition(world, unit);
    const UnitWindow window{world.units, world.units + (world.unit_count - 1)};
    const bool monarch = (def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    const bool carried = carries_monarch(world, unit.chain);
    const DeathValues values = killed(unit, def.max_damage, kind, env.scripts);
    // Both signs of zero and an unordered fraction keep the chosen wreck.
    const bool unfinished = unit.build_remaining < 0.0f || unit.build_remaining > 0.0f;
    const auto wreck = static_cast<uint32_t>(events::wreck_left(values.wreck, unfinished));
    core::pool::KillRecord record{};
    record.kind = death_record;
    record.slot = unit.slot_index;
    record.severity = static_cast<int8_t>(values.percent);
    record.wreck = static_cast<uint8_t>(
        (static_cast<uint32_t>(values.kind) << kind_shift) | (wreck & wreck_mask)
    );
    record.credit_word =
        need(env.calls.credit_id, "credit_id")(env.calls.context, unit.credit_seat);
    record.killer_slot = live_slot(unit_from(window, unit.credit_unit));
    const auto& seat = owner(*world.game, unit);
    if (local(seat))
        need(env.calls.send_death, "send_death")(env.calls.context, seat.directplay_id, record);
    core::pool::net_handle_unit_death(world, record, already_local, env.death);
    if ((monarch || carried) &&
        need(world.settings, "settings")->monarch_death == OA_KINGDOMS_MONARCH_DEATH_ON &&
        local(owner(*world.game, unit)) &&
        need(world.mission, "mission")->kind != mission_with_survivors)
        sim_destroy_player_units(env, unit.seat_byte);
}

void sim_destroy_player_units(Announcements& env, uint32_t seat) {
    auto& world = env.units;
    const auto index = static_cast<uint8_t>(seat);
    if (index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("player index");
    const auto& player = world.game->players[index];
    if (player.unit_limit == 0 || player.units_begin == 0)
        return;
    const uint32_t last = player.units_end;
    for (uint32_t i = player.units_begin; i <= last; ++i) {
        if (i >= static_cast<uint32_t>(world.unit_count))
            not_implemented("unit window");
        KingdomsUnit& unit = world.units[i];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
            continue;
        if ((unit.flags & OA_KINGDOMS_UNIT_DYING) == 0) {
            if (!local(owner(*world.game, unit)))
                need(env.calls.explode, "explode")(env.calls.context, unit, self_destruct);
            net_send_unit_death(env, unit, player_loss);
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
                continue;
        }
        core::units::sim_remove_unit(world, unit);
    }
}

void net_send_weapon_hit(
    Announcements& env,
    const KingdomsUnit* attacker,
    KingdomsUnit& victim,
    int32_t amount,
    uint32_t kind,
    uint32_t heading
) {
    const HitType type{{env.units, victim}, {env.units, victim}};
    HitUnit target{victim.slot_index, victim.activity, &type, {&victim}};
    const HitUnit source{attacker ? attacker->slot_index : uint16_t{}, 0, nullptr, {}};
    HitHost host{env, attacker, victim};
    (void)events::submit_hit<HitUnit, HitRecord>(
        attacker ? &source : nullptr,
        target,
        amount,
        kind,
        host,
        heading,
        hit_policy,
        nullptr,
        victim.flags,
        attacker && (attacker->flags & OA_KINGDOMS_UNIT_ALIVE) != 0
    );
}

bool inside_minimum_range(
    const KingdomsUnit& unit, const map::CellPoint& point, const KingdomsWeapon& spell
) noexcept {
    const auto minimum = static_cast<uint32_t>(spell.min_range);
    if (!minimum)
        return false;
    const auto square = [](int32_t d) {
        return static_cast<uint32_t>(oa::base::game_math::squared_magnitude_high(d, 0, 0));
    };
    const auto distance =
        square(difference(point.x, unit.pos_x)) + square(difference(point.z, unit.pos_z));
    return static_cast<int32_t>(distance) < static_cast<int32_t>(minimum * minimum);
}

bool sim_aim_weapon(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
) {
    constexpr uint32_t rejected = 0x100000;
    constexpr int32_t aim_arguments = 3;
    auto& calls = env.calls;
    auto& shots = *need(env.units.shots, "shots");
    map::CellPoint point{};
    if (auto* target = sim_weapon_target(shots, unit, slot.flags & slot_mask)) {
        point = {target->pos_x, target->pos_y, target->pos_z};
        const auto& spell = weapon(shots, slot);
        if (inside_minimum_range(unit, point, spell) ||
            !need(calls.unit_range, "unit_range")(calls.context, behavior, unit, *target, spell)) {
            unit.dirty_bits |= rejected;
            return false;
        }
        if (static_cast<uint8_t>(need(calls.direct_aim, "direct_aim")(calls.context, behavior)))
            point = {target->pos_x, target->pos_y, target->pos_z};
        else
            (void)sim_weapon_point(env, unit, point, slot.flags & slot_mask);
    } else {
        if (!sim_weapon_point(env, unit, point, slot.flags & slot_mask)) {
            if (unit.motion) {
                auto& motion = target_motion(env.units, unit);
                // Only a change of heading calls the navigator. Motion can exist
                // before the unit has a path.
                if (motion.flags & movement::motion_stop_and_face)
                    movement::clear_rest_heading(motion, aim_path(env.units, motion));
            }
            return false;
        }
        const auto& spell = weapon(shots, slot);
        if (inside_minimum_range(unit, point, spell) ||
            !need(calls.point_range, "point_range")(calls.context, behavior, unit, point, spell)) {
            unit.dirty_bits |= rejected;
            return false;
        }
    }
    if (turns_to_aim(env.units, unit)) {
        const auto heading =
            movement::sim_heading_between_points({unit.pos_x, unit.pos_y, unit.pos_z}, point);
        auto& motion = target_motion(env.units, unit);
        movement::set_rest_heading(
            motion, aim_path(env.units, motion), static_cast<uint16_t>(heading)
        );
    }
    if (!(slot.flags & aim_retries)) {
        sim_refresh_weapon_aim(env, behavior, unit, slot);
        slot.flags = static_cast<uint16_t>((slot.flags & ~aim_complete) | aim_retries);
        need(shots.calls.run_script, "run_script")(
            shots.calls.context,
            unit.script,
            "AimWeapon",
            0,
            0,
            aim_arguments,
            slot.aim_a,
            slot.aim_b,
            static_cast<int32_t>(slot.flags & slot_mask),
            0
        );
        need(calls.send_aim, "send_aim")(
            calls.context,
            unit,
            slot.aim_a,
            slot.aim_b,
            static_cast<uint8_t>(slot.flags & slot_mask)
        );
    }
    return true;
}

void sim_step_weapon_slots(Announcements& env, KingdomsUnit& unit) {
    constexpr uint32_t selection_shift = 30;
    constexpr uint16_t release = 0x10;
    constexpr uint32_t cloak_delay = 600;
    const auto selectable = [&] {
        return (definition(env.units, unit).trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
    };
    if (!selectable())
        return;
    auto& calls = env.calls;
    for (uint32_t i = 0; i < std::size(unit.weapons); ++i) {
        auto& slot = unit.weapons[i];
        const uint32_t choice = unit.flags >> selection_shift;
        if (!slot.weapon || (selectable() && choice != slot_mask && choice != i))
            continue;
        if (slot.switch_reload)
            --slot.switch_reload;
        auto& shots = *need(env.units.shots, "shots");
        const auto behavior = weapon(shots, slot).behavior;
        if (!need(calls.aim, "aim")(calls.context, behavior, unit, slot))
            continue;
        if (need(calls.ready, "ready")(calls.context, behavior, unit, slot))
            sim_start_fire_weapon(unit, slot, shots);
        if (!(slot.flags & release))
            continue;
        const uint32_t retry = need(shots.game, "game")->sim_tick + cloak_delay;
        if (retry > unit.callback_cleared)
            unit.callback_cleared = retry;
        net_send_projectile(env, behavior, unit, slot);
        uint32_t next = i;
        const auto& walk = *need(shots.walk, "unit walk");
        while (unit.mana_current < mana_per_shot(weapon(shots, unit.weapons[next]), &unit, walk) &&
               next > 0)
            --next;
        if (next != i)
            sim_switch_weapon(unit, next, shots);
    }
}

void net_send_projectile(
    Announcements& env, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot
) {
    ShotEnv& shots = *need(env.units.shots, "shots");
    KingdomsShot* shot = sim_claim_shot(*need(shots.pool, "shot pool"));
    if (!shot)
        return;
    shot->weapon = slot.weapon;
    const auto& game = *need(shots.game, "game");
    shot->owner = ref_of(shots.units, &unit);
    shot->tick = game.sim_tick;
    shot->owner_byte = unit.seat_byte;
    shot->burst_left = weapon(shots, slot).burst;
    const uint32_t index = slot.flags & slot_mask;
    shot->flags = (shot->flags & ~(slot_mask << slot_shift)) | (index << slot_shift);
    auto& calls = env.calls;
    auto* target = need(calls.weapon_target, "weapon_target")(calls.context, unit, index);
    shot->target = ref_of(shots.units, target);
    const auto position = need(calls.slot_position, "slot_position")(calls.context, slot);
    shot->pos_a = position.x;
    shot->pos_b = position.y;
    shot->pos_c = position.z;
    need(shots.calls.on_spawn, "on_spawn")(shots.calls.context, behavior, *shot, unit, slot);
    slot.flags &= static_cast<uint16_t>(~firing_bits);
    const float cost = static_cast<float>(
        mana_per_shot(weapon(shots, slot), &unit, *need(shots.walk, "unit walk"))
    );
    (void)core::commands::util_spend_if_covered(unit, cost);

    if ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) != 0 &&
        static_cast<uint8_t>(need(calls.keep_shot, "keep_shot")(calls.context, behavior)) == 0) {
        const ProjectileNotice notice{
            shot_record,
            static_cast<int16_t>(shot->pos_a >> coordinate_shift),
            static_cast<int16_t>(shot->pos_b >> coordinate_shift),
            static_cast<int16_t>(shot->pos_c >> coordinate_shift),
            static_cast<uint8_t>(slot.aim_a >> aim_shift),
            static_cast<uint8_t>(slot.aim_b >> aim_shift),
            live_slot(&unit),
            live_slot(unit_from(shots.units, shot->target)),
            static_cast<uint8_t>(slot.flags & slot_mask)
        };
        need(calls.send_projectile, "send_projectile")(
            calls.context, owner(game, unit).directplay_id, notice
        );
    }
    const uint16_t rock = weapon(shots, slot).rock_unit;
    if (rock != 0) {
        const auto angle = static_cast<uint16_t>(slot.aim_a - unit.heading);
        const auto side = -oa::base::game_math::sine_scaled(angle, rock);
        const auto forward = -oa::base::game_math::cosine_scaled(angle, rock);
        need(shots.calls.run_script, "run_script")(
            shots.calls.context, unit.script, "RockUnit", 0, 0, rock_arguments, forward, side, 0, 0
        );
    }
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::combat
