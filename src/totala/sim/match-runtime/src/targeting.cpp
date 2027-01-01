// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_runtime.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "match_state.hpp"
#include "enhanced_state.hpp"
#include "target_query.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/sim/weapon_execution/interceptor.hpp"
#include "oa/sim/unit_health/paralysis.hpp"
#include "oa/sim/weapon_execution/retaliation.hpp"
#include "oa/sim/weapon_execution/weapon_keys.hpp"
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include "oa/sim/ballistics.hpp"
#include "oa/sim/ground_orders/orders.hpp"
#include "oa/sim/match_runtime/command.hpp"
#include <cmath>
#include <memory>
#include <span>
#include <utility>

namespace oa::sim::match_runtime {
namespace {
using oa::base::game_math::high_word;

constexpr uint32_t fire_at_will = 2u << OA_UNIT_FLAG_FIRE_ORDER_SHIFT;
/// Target loss, mission abort and cancellation prevent continuing an AI attack.
constexpr uint32_t interrupted_attack_events = 0x1080a;
constexpr uint8_t ground_occupancy = 1;
constexpr uint8_t last_attack_chase_phase = 3;
/// A unit is filed in the bucket of the position where it last changed cell,
/// and moves on inside that cell until it changes cell again: less than one
/// cell, 16 world units, on either axis.
constexpr int32_t filed_position_slack = 16;

/// Finds the slot whose view is a unit: the slot at the unit's id, or, when
/// that slot views another unit, the slot found by walking the pool. Each
/// slot views a unit of its own, so at most one slot matches.
///
/// @param slots The pool's slots.
/// @param unit Unit to find.
/// @return Its slot, or null when no slot views it.
sim::unit_spawn::Slot*
slot_viewing(std::span<sim::unit_spawn::Slot> slots, const sim::simulation_state::Unit& unit) {
    const auto id = unit.record.id;
    if (id < slots.size() && slots[id].unit == &unit)
        return &slots[id];
    for (auto& candidate : slots)
        if (candidate.unit == &unit)
            return &candidate;
    return nullptr;
}

/// Finds the canonical slot viewing a unit without changing the pool.
///
/// @param slots The pool's slots.
/// @param unit Unit to find.
/// @return Its slot, or null when no slot views it.
const sim::unit_spawn::Slot* slot_viewing(
    std::span<const sim::unit_spawn::Slot> slots, const sim::simulation_state::Unit& unit
) {
    const auto id = unit.record.id;
    if (id < slots.size() && slots[id].unit == &unit)
        return &slots[id];
    for (const auto& candidate : slots)
        if (candidate.unit == &unit)
            return &candidate;
    return nullptr;
}
} // namespace

class TargetHost final : public sim::combat_state::IntelligenceHost,
                         public sim::combat_state::TargetSearchHost,
                         public sim::combat_state::AttackHost {
    Match& match;
    bool gathering_sightings_{};

    // An identity outside the pool is noted and names the reserved slot 0,
    // which holds no unit.
    sim::unit_spawn::Slot& slot(sim::combat_state::UnitIdentity id) {
        if (id == 0 || id >= match.slots_.size()) {
            match.fault_.note("target identity outside pool");
            return match.slots_[0];
        }
        return match.slots_[id];
    }

    /// Lists live targets that have no bucket once per tick or carry change.
    void refresh_target_query_extras() noexcept {
        auto& enhanced = *match.enhanced_;
        if (enhanced.target_query_extras_valid &&
            enhanced.target_query_extras_tick == match.simulation_.tick)
            return;
        enhanced.target_query_extra_count = 0;
        for (size_t id = 1; id < match.slots_.size(); ++id) {
            const auto& unit = match.slots_[id].record;
            if (unit_is_live_target(unit.flags) &&
                (unit.attach_parent != 0 || !match.spatial_units_[id].bucket_linked))
                enhanced.target_query_extras[enhanced.target_query_extra_count++] =
                    static_cast<uint16_t>(id);
        }
        enhanced.target_query_extras_tick = match.simulation_.tick;
        enhanced.target_query_extras_valid = true;
    }

  public:

    explicit TargetHost(Match& world) : match(world) {}

    bool unit_active(sim::combat_state::UnitIdentity id) override {
        return unit_is_live_target(slot(id).unit->flags);
    }

    /// Tells whether two players count as allies for the target search:
    /// each one's alliance row names the other (Match::allied).
    ///
    /// @param owner player index of the searching unit's owner; its row must
    ///        be configured
    /// @param other player index of the candidate's owner
    /// @return true for mutual allies; false, with a fault noted, when the
    ///         owner's row is missing
    bool allied(uint8_t owner, uint8_t other) {
        if (owner >= 10 || other >= 10 || !match.player_alliances_[owner]) {
            match.fault_.note("target search requires resolved player alliances");
            return false;
        }
        return match.allied(owner, other);
    }

    const sim::combat_state::TargetUnit* resolve(sim::combat_state::UnitIdentity id) override {
        if (gathering_sightings_ && match.enhanced_)
            ++match.enhanced_->counters.target_candidates;
        auto& s = slot(id);
        auto& unit = *s.unit;
        if (!unit.type || !unit.owner)
            return nullptr;
        sim::simulation_state::Player* owner_view = unit.owner;
        auto& result = match.target_projection_[id];
        result = {
            id,
            reinterpret_cast<uintptr_t>(owner_view),
            unit.position,
            unit.flags,
            s.record.state_flags,
            unit.record.type_index,
            static_cast<uint8_t>(unit.type->flags >> 8)
        };
        return &result;
    }

    uint32_t random_bounded(uint32_t range) override { return match.random_.bounded(range); }

    void strategic_refresh(uint8_t player) {
        if (!match.strategic_environment_) {
            match.fault_.note(
                "strategic refresh requires resolved map and current wind environment"
            );
            return;
        }
        const auto environment = *match.strategic_environment_;
        auto& state = match.strategic_states_.at(player);
        state.owned_counts.assign(match.input_.types.size(), 0);
        if (!list_strategic_types())
            return;
        const std::span<const sim::combat_state::StrategicType> types{
            match.strategic_types_.get(), match.input_.types.size()
        };
        // The knowledge walk clears and recounts own completed live units before
        // the refresh draw. No unit-mutating callbacks intervene between that
        // scan and this callback.
        for (std::size_t id = 1; id < match.slots_.size(); ++id) {
            const auto& s = match.slots_[id];
            const auto& u = *s.unit;
            if (!u.owner || u.owner->record.index != player)
                continue;
            // Without the player's alliance row the refresh stops at its
            // first unit, before the strategic draw.
            if (player >= 10 || !match.player_alliances_[player]) {
                match.fault_.note("target search requires resolved player alliances");
                return;
            }
            if (!allied(player, player) || !unit_active(id))
                continue;
            const auto unfinished = s.record.build_remaining;
            if (unfinished != 0 && !std::isnan(unfinished))
                continue;
            auto& count = state.owned_counts.at(u.record.type_index);
            count =
                std::bit_cast<int16_t>(static_cast<uint16_t>(static_cast<uint16_t>(count) + 1u));
        }
        sim::combat_state::strategic_refresh(
            state,
            types,
            {match.world_.per_player_limit,
             match.world_.players[player].current_count,
             environment.maximum_wind,
             5000,
             environment.normalized_wind,
             environment.tidal_strength}
        );
    }

    int32_t search_radius(
        const sim::combat_state::TargetSource& source,
        const sim::combat_state::TargetSearchRequest& request
    ) override {
        if (request.explicit_radius) {
            const auto* weapon = match.weapons_[slot(source.identity).unit_index].definitions.at(
                request.weapon_slot
            );
            if (!weapon) {
                match.fault_.note("explicit target range requires initialized weapon definition");
                return 0;
            }
            return weapon->range_world_units;
        }
        return match.fields(slot(source.identity)).definition->sight_distance;
    }

    std::span<sim::combat_state::TargetUnit>
    gather_nearby(uint8_t owner, const std::array<uint32_t, 3>& center, int32_t radius) override {
        if (owner >= match.sightings_.size()) {
            match.fault_.note("target partition outside player sightings");
            return {};
        }
        const auto& sightings = match.sightings_[owner];
        std::span<const uint16_t> seen{sightings.seen, sightings.seen_count};
        std::span<const uint16_t> radar{sightings.radar, sightings.radar_count};
        if (match.enhanced_ && !indexes_searches(match.enhanced_features_)) {
            ++match.enhanced_->counters.target_queries;
            ++match.enhanced_->counters.target_full_scans;
        } else if (match.enhanced_) {
            auto& enhanced = *match.enhanced_;
            ++enhanced.counters.target_queries;
            if (!seen.empty() || (sightings.radar_fallback != 0 && !radar.empty()))
                refresh_target_query_extras();
            const std::span<const uint8_t> membership =
                enhanced.target_sighting_membership_valid[owner]
                    ? std::span<const uint8_t>{
                          enhanced.target_sighting_membership.get() +
                              size_t(owner) * match.slots_.size(),
                          match.slots_.size()
                      }
                    : std::span<const uint8_t>{};
            // The search reaches a cell beyond a unit's filed bucket, so it
            // finds a unit that has moved out of it within its cell.
            const auto nearby = nearby_target_sightings(
                match.state(),
                match.spatial_,
                {enhanced.target_query_extras.get(), enhanced.target_query_extra_count},
                seen,
                radar,
                center,
                radius,
                {enhanced.target_query_slots.get(), 2 * match.slots_.size()},
                membership,
                sightings.radar_fallback != 0,
                filed_position_slack
            );
            if (nearby.complete) {
                seen = nearby.seen;
                radar = nearby.radar;
            } else {
                ++enhanced.counters.target_full_scans;
            }
        }
        match.sighting_query_.clear();
        gathering_sightings_ = true;
        sim::combat_state::gather_sightings(
            seen, radar, sightings.radar_fallback != 0, center, radius, *this, match.sighting_query_
        );
        gathering_sightings_ = false;
        return match.sighting_query_;
    }

    bool global_target_override() const noexcept override {
        return (match.state().game.console_flags & OA_CONSOLE_FLAG_SHOOT_ALL) != 0;
    }

    uint8_t resolve_order(
        uint8_t requested,
        const sim::combat_state::AttackSource& source,
        const sim::combat_state::TargetUnit* target,
        const std::array<uint32_t, 3>*
    ) override {
        // No order is given on a dead unit, whose slot has no type left to read.
        if (target && !(slot(target->identity).unit->flags & OA_UNIT_FLAG_LIVE))
            return 0;
        auto& from = slot(source.identity);
        const auto& definition = *match.fields(from).definition;
        const auto& weapons = match.weapons_[from.unit_index];
        CommandSource projected;
        projected.can_move = definition.can_move;
        projected.can_attack = definition.can_attack;
        // Unit.movement: only units with a movement runtime have the movement
        // object.
        projected.object_present = match.ground_runtime(from.unit_index) != nullptr;
        projected.unit_flags = from.unit->flags;
        projected.type_flags = from.unit->type->flags;
        projected.primary_weapon_flags = weapons.definitions[0]->flags;
        projected.secondary_weapon_flags = weapons.definitions[1]->flags;
        projected.type_primary_weapon_flags = weapons.definitions[0]->flags;
        projected.secondary_slot_flags = from.record.weapons[1].flags;
        projected.primary_surface_fire =
            match.rules_view()
                .weapon(oa::oa_weapon_def_id(&match.weapon_record(*weapons.definitions[0])))
                .surface_fire;
        const auto source_cap = pack_command_capabilities(
            definition.can_attack,
            definition.can_guard,
            definition.can_patrol,
            definition.can_move,
            definition.can_load,
            definition.can_reclamate,
            definition.can_resurrect,
            definition.can_capture,
            definition.can_fly,
            definition.is_airbase,
            definition.cant_be_transported
        );
        projected.abilities_byte0 = source_cap.abilities_byte0;
        projected.abilities_byte1 = source_cap.abilities_byte1;
        projected.flags_byte1 = source_cap.flags_byte1;
        projected.waterline = definition.waterline;
        projected.capacity = static_cast<uint8_t>(definition.transport_capacity);
        projected.size = static_cast<uint8_t>(definition.transport_size);
        projected.loaded_count = match.loaded_child_count(from.unit_index);
        std::optional<CommandTarget> other;
        if (target) {
            auto& to = slot(target->identity);
            const auto& to_def = *match.fields(to).definition;
            const auto& to_meta = *match.fields(to).runtime_metadata;
            const auto to_cap = pack_command_capabilities(
                to_def.can_attack,
                to_def.can_guard,
                to_def.can_patrol,
                to_def.can_move,
                to_def.can_load,
                to_def.can_reclamate,
                to_def.can_resurrect,
                to_def.can_capture,
                to_def.can_fly,
                to_def.is_airbase,
                to_def.cant_be_transported
            );
            CommandTarget cmd;
            cmd.allied = allied(from.unit->owner->record.index, to.unit->owner->record.index);
            cmd.unit_flags = to.unit->flags;
            cmd.type_flags = to.unit->type->flags;
            cmd.height = high_word(to.unit->position[1]);
            const auto to_top =
                static_cast<uint32_t>(match_unit_def(match, to.record).model_height);
            cmd.model_height = high_word(to_top);
            cmd.object_present = match.ground_runtime(to.unit_index) != nullptr;
            cmd.health = to.unit->health;
            cmd.max_health = to_def.max_damage;
            cmd.occupancy = static_cast<uint8_t>(to.unit->flags & 3u);
            cmd.flags_byte1 = to_cap.flags_byte1;
            cmd.abilities_byte2 = to_cap.abilities_byte2;
            cmd.footprint = to_meta.footprint_x;
            cmd.waterline = to_meta.min_water_depth;
            cmd.y = to.unit->position[1];
            cmd.y_offset = to_top;
            cmd.progress = to.record.build_remaining;
            other = cmd;
        }
        const auto name =
            resolve_combat_command(requested, projected, other, match.simulation_.sea_level);
        if (name.empty())
            return 0;
        const auto kind = combat_order_kind(name);
        if (kind == 0)
            match.fault_.note("resolved mission handler not integrated", name);
        return kind;
    }

    bool commit_orders(
        const sim::combat_state::AttackSource& source,
        std::span<const sim::combat_state::AttackOrderRequest> requests
    ) override {
        return match.commit_attack_orders(source, requests);
    }

    bool weapon_can_reach(
        const sim::combat_state::TargetSource& source,
        const sim::combat_state::TargetUnit& target,
        uint8_t weapon_slot
    ) override {
        auto& from = slot(source.identity);
        auto& to = slot(target.identity);
        const auto* weapon = match.weapons_[from.unit_index].definitions.at(weapon_slot);
        if (!weapon) {
            match.fault_.note("target range requires initialized weapon definition");
            return false;
        }
        const auto rules = match.rules_view();
        const auto& record = match.weapon_record(*weapon);
        const sim::ballistics::WeaponReachParameters reach{
            weapon->flags,
            weapon->range_world_units,
            sim::weapon_execution::ballistic_parameters(
                weapon->projectile_velocity,
                weapon->minimum_barrel_angle_radians,
                match.state().game.gravity,
                rules.rules()
            ),
            sim::weapon_execution::reach_keys(rules.weapon(oa::oa_weapon_def_id(&record)))
        };
        return sim::ballistics::weapon_can_reach(
            reach, reach_geometry(from), reach_geometry(to), match.simulation_.sea_level
        );
    }

  private:

    /// Lists what the strategic refresh reads of every unit type, by type
    /// index, the first time a refresh asks; the types and their weapons stay
    /// as the match loaded them, so later refreshes read the same list.
    ///
    /// @return False, with the fault noted, while a type has no resolved
    ///     definition; the list is then made again at the next refresh.
    bool list_strategic_types() {
        if (match.strategic_types_)
            return true;
        const auto count = match.input_.types.size();
        auto types = std::make_unique<sim::combat_state::StrategicType[]>(count);
        for (std::size_t id = 1; id < count; ++id) {
            const auto& fields = match.input_.fields[id];
            if (!fields.definition || !fields.runtime_metadata) {
                match.fault_.note("strategic type requires resolved definition metadata");
                return false;
            }
            const auto& definition = *fields.definition;
            auto& type = types[id];
            type.flags = match.input_.types[id].simulation.flags;
            type.abilities = (definition.can_attack ? sim::combat_state::ability_can_attack : 0u) |
                             (definition.can_load ? sim::combat_state::ability_can_load : 0u);
            type.makes_metal = static_cast<uint8_t>(definition.makes_metal);
            type.min_water_depth = fields.runtime_metadata->min_water_depth;
            type.radar_distance = definition.radar_distance;
            type.sonar_distance = definition.sonar_distance;
            type.build_cost_energy = static_cast<float>(definition.build_cost_energy);
            type.build_cost_metal = static_cast<float>(definition.build_cost_metal);
            type.energy_make = definition.energy_make;
            type.energy_use = definition.energy_use;
            type.extracts_metal = definition.extracts_metal;
            type.wind_generator = definition.wind_generator;
            type.tidal_generator = definition.tidal_generator;
            const auto binding = sim::combat_state::bind_unit_weapons(
                match.input_.weapons, {definition.weapon1, definition.weapon2, definition.weapon3}
            );
            for (std::size_t i = 0; i < 3; ++i) {
                const auto& weapon = *binding.weapons.definitions[i];
                type.weapons[i] = {
                    weapon.registry_index, weapon.default_damage, weapon.range_world_units
                };
            }
        }
        match.strategic_types_ = std::move(types);
        return true;
    }

    /// Returns what the reach test reads of a unit: its position, the whole
    /// world units of its type's model top, its flags and its type's flags.
    ///
    /// @param unit unit slot
    /// @return the unit's reach geometry
    sim::ballistics::ReachUnitGeometry reach_geometry(const sim::unit_spawn::Slot& unit) {
        const auto height = match_unit_def(match, unit.record).model_height;
        return {
            unit.unit->position,
            high_word(static_cast<uint32_t>(height)),
            unit.unit->flags,
            unit.unit->type->flags
        };
    }
};

sim::simulation_state::Unit* Match::find_automatic_target(sim::simulation_state::Unit& unit) {
    if ((unit.record.flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) != fire_at_will)
        return nullptr;
    return search_automatic_target(unit, {0, false});
}

sim::simulation_state::Unit* Match::search_automatic_target(
    sim::simulation_state::Unit& unit, const sim::combat_state::TargetSearchRequest& request
) {
    auto* slot = slot_viewing(slots_, unit);
    if (!slot) {
        fault_.note("target source outside pool");
        return nullptr;
    }
    const auto* masks = fields(*slot).target_masks;
    if (!masks) {
        fault_.note("automatic targeting requires resolved category masks");
        return nullptr;
    }
    TargetHost host(*this);
    const auto* resolved = host.resolve(slot->unit_index);
    if (!resolved) {
        fault_.note("target source has no type or owner");
        return nullptr;
    }
    sim::combat_state::TargetSource source;
    static_cast<sim::combat_state::TargetUnit&>(source) = *resolved;
    source.owner_spatial_index = slot->record.owner_index;
    source.owner_present = unit.owner && unit.owner->present;
    source.owner_status = unit.owner && unit.owner->present ? unit.owner->status : 0;
    source.type_flags = unit.type->flags;
    source.preferred_category_masks = {
        masks->primary_bad.words, masks->secondary_bad.words, masks->special_bad.words
    };
    source.implicit_excluded_category_mask = masks->no_chase.words;
    for (std::size_t i = 0; i < source.weapon_flags.size(); ++i) {
        const auto* definition = weapons_[slot->unit_index].definitions[i];
        if (!definition) {
            fault_.note("target source weapon not initialized");
            return nullptr;
        }
        source.weapon_flags[i] = static_cast<uint8_t>(definition->flags);
    }
    const auto result = sim::combat_state::select_automatic_target(source, request, host);
    return result ? slots_.at(result).unit : nullptr;
}

bool Match::weapon_can_reach(uint16_t source, uint16_t target, uint8_t weapon) {
    TargetHost host(*this);
    const auto* resolved_source = host.resolve(source);
    const auto* resolved_target = host.resolve(target);
    if (!resolved_source || !resolved_target)
        return false;
    sim::combat_state::TargetSource from;
    static_cast<sim::combat_state::TargetUnit&>(from) = *resolved_source;
    return host.weapon_can_reach(from, *resolved_target, weapon);
}

const oa::WeaponDef* Match::type_weapon_record(uint16_t type, uint8_t weapon) const {
    if (type == 0 || static_cast<std::size_t>(type) >= input_.fields.size() ||
        static_cast<std::size_t>(weapon) >= sim::combat_state::weapon_slot_count)
        return nullptr;
    const auto* definition = input_.fields[type].definition;
    if (definition == nullptr)
        return nullptr;
    const std::array<std::string_view, sim::combat_state::weapon_slot_count> names{
        definition->weapon1, definition->weapon2, definition->weapon3
    };
    if (names[weapon].empty())
        return nullptr;
    const auto binding = sim::combat_state::bind_unit_weapons(input_.weapons, names);
    const auto* bound = binding.weapons.definitions[weapon];
    if (bound == nullptr)
        return nullptr;
    return oa::world_weapon_def(&state(), oa::oa_ref_from_index(bound->registry_index));
}

bool Match::type_reaches(
    const oa::UnitDef& def,
    const oa::WeaponDef& weapon,
    const std::array<uint32_t, 3>& from,
    const std::array<uint32_t, 3>& to
) const {
    const auto& game = state().game;
    const auto reach = sim::weapon_execution::reach_parameters(weapon, game.gravity, rules_view());
    const sim::ballistics::ReachUnitGeometry shooter{
        from, high_word(static_cast<uint32_t>(def.model_height)), 0U, def.flags
    };
    return sim::ballistics::fire_can_reach(reach, shooter, to, game.sea_level);
}

int32_t Match::type_reach(
    const oa::UnitDef& def,
    const oa::WeaponDef& weapon,
    int32_t from_height,
    int32_t to_height,
    uint32_t& tests
) const {
    const auto& game = state().game;
    const auto reach = sim::weapon_execution::reach_parameters(weapon, game.gravity, rules_view());
    return sim::ballistics::farthest_fire_reach(
        reach,
        high_word(static_cast<uint32_t>(def.model_height)),
        from_height,
        to_height,
        game.sea_level,
        &tests
    );
}

bool Match::issue_automatic_attack(
    sim::simulation_state::Unit& source, sim::simulation_state::Unit& target
) {
    const auto* from = slot_viewing(slots_, source);
    const auto* to = slot_viewing(slots_, target);
    if (!from || !to) {
        fault_.note("attack identities outside match pool");
        return false;
    }
    return issue_attack(from->unit_index, to->unit_index, false);
}

bool Match::issue_attack(uint16_t source_index, uint16_t target_index, bool forced) {
    auto& from = slots_.at(source_index);
    auto& source = *from.unit;
    TargetHost host(*this);
    const auto* target = host.resolve(target_index);
    if (!target)
        return false;
    sim::combat_state::AttackSource request{
        source_index,
        source.flags,
        source.position,
        static_cast<uint16_t>(fields(from).definition->maneuver_leash_length)
    };
    return sim::combat_state::issue_attack_order(request, *target, forced, host);
}

uint16_t Match::owned_attack_target(uint8_t player, uint16_t source_index) const noexcept {
    if (player >= OA_PLAYER_COUNT || source_index == 0 || source_index >= slots_.size() ||
        source_index >= units_.size() || source_index >= movement_.size())
        return 0;
    const auto& from = slots_[source_index];
    const auto& world = state();
    if (from.unit != &units_[source_index] || &from.unit->record != &from.record ||
        &from.record != oa::world_unit_at(&world, source_index) || from.record.type_index == 0 ||
        from.record.owner_index != player ||
        oa::world_unit_owner(&world, &from.record) != &world.game.players[player] ||
        !oa::unit_is_live_target(from.record.flags) || from.record.health <= 0 ||
        from.record.build_remaining != 0 || from.record.attach_parent != 0 ||
        !sim::simulation_state::locally_simulated(world, from.record) ||
        from.unit->type == nullptr || (from.unit->type->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0 ||
        (from.record.flags & OA_UNIT_FLAG_OCCUPANCY_MASK) != ground_occupancy)
        return 0;
    const auto* current = runtime_order(from.unit->primary);
    const auto* movement = movement_[source_index].get();
    constexpr uint32_t interrupted_goal_events = sim::ground_orders::arrived_event |
                                                 sim::ground_orders::path_failed_event |
                                                 sim::ground_orders::goal_replaced_event;
    if (current == nullptr || current->unit != from.unit || current->order.next != nullptr ||
        current->order.kind != attack_chase_kind ||
        current->order.phase > last_attack_chase_phase || current->attack.leash != 0 ||
        (current->extra.command_flags & command_has_target) == 0 ||
        (current->extra.command_flags & (command_has_point | command_overlay)) != 0 ||
        (current->order.raised_events & (interrupted_attack_events | interrupted_goal_events)) !=
            0 ||
        current->attack.target == nullptr ||
        current->attack.target != current->construction.target || movement == nullptr ||
        movement->mirrored_driver)
        return 0;
    const auto* aimed = current->attack.target;
    const auto* target = slot_viewing(std::span<const sim::unit_spawn::Slot>(slots_), *aimed);
    if (target == nullptr)
        return 0;
    const auto target_index = static_cast<std::size_t>(target - slots_.data());
    if (target_index == 0 || target_index >= units_.size() || &units_[target_index] != aimed ||
        &target->record != &aimed->record || target->record.type_index == 0 ||
        aimed->type == nullptr || !oa::unit_is_live_target(target->record.flags) ||
        target->record.health <= 0 || target->record.owner_index >= OA_PLAYER_COUNT ||
        oa::world_unit_owner(&world, &target->record) !=
            &world.game.players[target->record.owner_index] ||
        target->record.owner_index == player || allied(player, target->record.owner_index))
        return 0;
    const auto* goal = current->extra.goal.get();
    const auto& search = search_.controller.active();
    const bool same_goal =
        movement->navigation.goal == goal && (goal == nullptr || goal->order == &current->order);
    const bool same_search =
        search.unit == nullptr ||
        (search.unit != from.unit && search.navigation != &movement->navigation) ||
        (goal != nullptr && search.unit == from.unit &&
         search.navigation == &movement->navigation && search.goal == goal &&
         search.movement_map != nullptr);
    return same_goal && same_search ? static_cast<uint16_t>(target_index) : 0;
}

bool Match::issue_attack_command(
    uint16_t source_index, uint16_t target_index, bool queue, const sim::ground_orders::Point* point
) {
    if (source_index == target_index)
        return false;
    auto& from = slots_.at(source_index);
    TargetHost host(*this);
    const auto* aimed = host.resolve(target_index);
    if (aimed == nullptr)
        return false;
    // The command itself carries no leash: that belongs to the attacks a
    // unit starts on its own.
    const sim::combat_state::AttackSource request{
        source_index, from.unit->flags, from.unit->position, 0
    };
    const auto kind =
        host.resolve_order(sim::combat_state::attack_order_kind, request, aimed, nullptr);
    if (kind == 0)
        return false;
    if (enhanced_features_.has(data::enhanced_mode::Feature::ai_attack_retention) &&
        enhanced_ != nullptr && enhanced_->ai_retarget.builtin_dispatch && !queue &&
        point == nullptr && kind == attack_chase_kind && from.unit->owner != nullptr &&
        from.unit->owner->record.index == enhanced_->ai_retarget.builtin_player &&
        sim::simulation_state::locally_simulated(*from.unit) && from.record.attach_parent == 0 &&
        from.unit->type != nullptr && (from.unit->type->flags & OA_UNIT_DEF_FLAG_CAN_FLY) == 0 &&
        (from.record.flags & OA_UNIT_FLAG_OCCUPANCY_MASK) == ground_occupancy &&
        oa::unit_is_live_target(from.record.flags) && from.record.health > 0 &&
        (from.record.flags & OA_UNIT_FLAG_DEATH_PENDING) == 0) {
        auto* current = runtime_order(from.unit->primary);
        auto* movement = ground_runtime(source_index);
        auto& target = slots_.at(target_index);
        constexpr uint32_t interrupted_goal_events = sim::ground_orders::arrived_event |
                                                     sim::ground_orders::path_failed_event |
                                                     sim::ground_orders::goal_replaced_event;
        if (current != nullptr && current->unit == from.unit && current->order.next == nullptr &&
            current->order.kind == kind && current->order.phase <= last_attack_chase_phase &&
            current->attack.leash == 0 && current->attack.target == target.unit &&
            current->construction.target == target.unit &&
            (current->extra.command_flags & command_has_target) != 0 &&
            (current->extra.command_flags & command_has_point) == 0 &&
            (current->order.raised_events &
             (interrupted_attack_events | interrupted_goal_events)) == 0 &&
            oa::unit_is_live_target(target.record.flags) && target.record.health > 0 &&
            (target.record.flags & OA_UNIT_FLAG_DEATH_PENDING) == 0 && movement != nullptr &&
            !movement->mirrored_driver) {
            const auto* goal = current->extra.goal.get();
            const auto& search = search_.controller.active();
            const bool same_goal = movement->navigation.goal == goal &&
                                   (goal == nullptr || goal->order == &current->order);
            const bool same_search =
                search.unit == nullptr ||
                (search.unit != from.unit && search.navigation != &movement->navigation) ||
                (goal != nullptr && search.unit == from.unit &&
                 search.navigation == &movement->navigation && search.goal == goal &&
                 search.movement_map != nullptr);
            if (same_goal && same_search) {
                // A periodic AI refresh keeps a live chase's approach, weapons
                // and native route work rather than tearing them down to restart.
                enhanced_->remember_ai_attack(*this, source_index, target_index);
                return true;
            }
        }
    }
    // The order keeps the target only when its kind takes one: a Suppress
    // order on an allied unit fires at the point alone.
    const bool issued =
        !order_refused(issue_order(source_index, kind, queue, target_index, point, 0, 0));
    if (issued && !queue && enhanced_ != nullptr &&
        enhanced_features_.has(data::enhanced_mode::Feature::ai_strike_retarget))
        enhanced_->remember_ai_attack(*this, source_index, target_index);
    return issued;
}

sim::simulation_state::Order* Match::issue_attack_ground(
    uint16_t source_index, const sim::ground_orders::Point& destination, bool queue
) {
    auto& from = slots_.at(source_index);
    TargetHost host(*this);
    const sim::combat_state::AttackSource request{
        source_index, from.unit->flags, from.unit->position, 0
    };
    const auto kind =
        host.resolve_order(sim::combat_state::attack_order_kind, request, nullptr, nullptr);
    if (kind == 0)
        return nullptr;
    auto& order = issue_order(source_index, kind, queue, 0, &destination, 0, 0, "attack_ground");
    return order_refused(order) ? nullptr : &order;
}

void Match::retarget_weapon_slot(sim::unit_spawn::Slot& unit, uint8_t slot) {
    auto& world = state();
    const auto* weapon = oa::world_weapon_def(&world, unit.record.weapons[slot].def);
    if (weapon != nullptr && (weapon->flags & OA_WEAPON_FLAG_INTERCEPTOR) != 0) {
        const auto ref = sim::weapon_execution::find_interceptor_target(
            world, unit.record, slot, rules().weapons.circular_interceptor_coverage.enabled
        );
        if (const auto* shot = oa::world_projectile(&world, ref)) {
            sim::weapon_execution::aim_slot_at_point(unit.record, shot->position, slot);
            return;
        }
    } else {
        if ((unit.record.flags & OA_UNIT_FLAG_FIRE_ORDER_MASK) != fire_at_will)
            return;
        if (const auto* target = search_automatic_target(*unit.unit, {slot, true})) {
            sim::weapon_execution::aim_slot_at_unit(unit.record, target->record, slot);
            return;
        }
    }
    stop_weapon(unit, slot);
}

void Match::sweep_weapon_targets(uint8_t player, bool computer) {
    auto& world = state();
    const auto* owner_record = oa::world_player(&world, player);
    if (owner_record == nullptr)
        return;
    const auto& owner = *owner_record;
    uint32_t count = 0;
    const auto* first = oa::world_player_units(&world, &owner, &count);
    if (first == nullptr)
        return;
    const auto first_slot = static_cast<uint16_t>(oa::world_unit_slot(&world, first));
    const auto last_slot = static_cast<uint16_t>(first_slot + count - 1u);
    auto& cursor = weapon_sweep_cursor_[player];
    // weapons.retarget-out-of-range: a slot's unit target out of its reach is
    // dropped, and the pass also takes units whose fire order is 3.
    const bool drop_out_of_range = rules().weapons.retarget_out_of_range.enabled;
    for (uint32_t step = 0; step <= world.game.units_per_player / 30u; ++step) {
        cursor =
            cursor == 0 || cursor == last_slot ? first_slot : static_cast<uint16_t>(cursor + 1u);
        if (cursor >= slots_.size())
            continue;
        auto& unit = slots_[cursor];
        const auto& record = unit.record;
        const auto fire_order = record.flags & OA_UNIT_FLAG_FIRE_ORDER_MASK;
        if (record.type_index == 0 || record.build_remaining != 0.0F ||
            (record.flags & OA_UNIT_FLAG_HAS_WEAPONS) == 0 ||
            (drop_out_of_range ? (fire_order & fire_at_will) == 0 : fire_order != fire_at_will))
            continue;
        const auto& aims = record.weapons;
        for (uint8_t slot = 0; slot < std::size(aims); ++slot) {
            const auto* weapon = oa::world_weapon_def(&world, record.weapons[slot].def);
            if ((aims[slot].flags & OA_UNIT_WEAPON_ENABLED) == 0 ||
                (aims[slot].flags & OA_UNIT_WEAPON_RETALIATE) == 0 || weapon == nullptr ||
                (weapon->flags & OA_WEAPON_FLAG_DROPPED) != 0 ||
                (!computer && (weapon->flags & OA_WEAPON_FLAG_COMMAND_FIRE) != 0))
                continue;
            // The slot's unit target stays while it is an enemy outside
            // the slot's bad-target category that a paralyzer has not already
            // stunned. A dead target stays too; the weapon tick drops it.
            if (aims[slot].target_b == OA_UNIT_TARGET_IS_UNIT && aims[slot].target_a > 0 &&
                static_cast<std::size_t>(aims[slot].target_a) < slots_.size()) {
                const auto target_index = static_cast<uint16_t>(aims[slot].target_a);
                // An out-of-reach target loses only the slot's target index:
                // the slot is left without a target and no TargetCleared
                // runs. The tests below still judge the old target, which
                // keeps the slot empty until the pass comes round again.
                if (drop_out_of_range && weapons_[cursor].definitions[slot] != nullptr &&
                    !weapon_can_reach(cursor, target_index, slot))
                    unit.record.weapons[slot].target_a = 0;
                const auto& target = slots_[target_index].record;
                const auto* target_owner = oa::world_unit_owner(&world, &target);
                const auto* masks = fields(unit).target_masks;
                const auto type = static_cast<uint16_t>(target.type_index);
                const bool bad_target =
                    masks != nullptr && (slot == 0   ? masks->primary_bad.contains(type)
                                         : slot == 1 ? masks->secondary_bad.contains(type)
                                                     : masks->special_bad.contains(type));
                const bool stunned =
                    (weapon->flags & OA_WEAPON_FLAG_PARALYZER) != 0 &&
                    (target.state_flags & sim::unit_health::paralyzed_state_flag) != 0;
                if ((target_owner == nullptr || !allied(player, target_owner->index)) &&
                    !bad_target && !stunned)
                    continue;
            }
            retarget_weapon_slot(unit, slot);
        }
    }
}

void Match::refresh_strategic_state(uint8_t player) {
    TargetHost host(*this);
    host.strategic_refresh(player);
}

} // namespace oa::sim::match_runtime
