// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Deaths, hits and the shot created on the firing machine.
#include "oa/kingdoms/sim/combat.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/unit_events.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <limits>

namespace oa::kingdoms::sim::combat {
namespace {

namespace events = oa::sim::unit_events;

constexpr std::string_view k_not_implemented[] = {"weapon_damage"};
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
bool carries_monarch(const core::units::UnitEnv& world, const UnitWindow& window, oa_ref32 chain) {
    for (auto* unit = unit_from(window, chain); unit && (unit->flags & OA_KINGDOMS_UNIT_ALIVE);
         unit = unit_from(window, unit->chain_next)) {
        if ((definition(world, *unit).capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
            return true;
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

} // namespace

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
    const bool carried = carries_monarch(world, window, unit.chain);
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
    const float cost = need(calls.shot_cost, "shot_cost")(calls.context, weapon(shots, slot), unit);
    float current = unit.mana_current;
    need(env.mana.spend_if_covered, "spend_if_covered")(env.mana.context, current, cost);
    unit.mana_current = current;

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
    return k_not_implemented;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::combat
