// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_walk.hpp"

#include "match_keys.hpp"

#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/script/wind.hpp"

namespace oa::kingdoms::app {
namespace {
namespace walk = sim::core::walk;
namespace vm = oa::sim::script_vm;
using sim::core::not_implemented;

MatchWalk& owner(void* context) {
    return *static_cast<MatchWalk*>(context);
}

KingdomsUnitDef& definition_for(const MatchWalk& state, oa_ref32 ref) {
    if (!ref || ref >= state.scripts.definitions.size())
        not_implemented("walk unit definition");
    return state.scripts.definitions[ref];
}

void* resolve(void* context, walk::RecordKind kind, oa_ref32 ref) {
    using enum walk::RecordKind;
    auto& state = owner(context);
    auto& env = state.env;
    auto& game = *env.game;
    if (!ref)
        return nullptr;
    switch (kind) {
    case unit_position:
    case carrier:
        return &sim::orders::seat_selection::unit_at(
            game, {env.units, static_cast<uint32_t>(env.unit_count)}, ref
        );
    case seat_index:
        if (env.unit_count > 0 && ref < static_cast<uint32_t>(env.unit_count))
            return &env.units[ref];
        break;
    case definition:
        return &definition_for(state, ref);
    case definitions:
        if (ref == game.unit_defs)
            return state.scripts.definitions.data();
        break;
    case features:
        if (ref == game.feature_defs)
            return state.features.definitions.data();
        break;
    case player:
        if (ref <= std::size(game.players))
            return &game.players[ref - 1];
        break;
    case player_info:
        if (ref <= state.info.size())
            return &state.info[ref - 1];
        break;
    case pool:
        if (env.pool_count > 0 && ref <= static_cast<uint32_t>(env.pool_count))
            return &env.pools[ref - 1];
        break;
    case script:
        return state.unit_script(ref).vm;
    case model:
        return &sim::script::model_object(state.scripts, ref);
    case motion:
        if (env.motion.capacity > 0 && ref <= static_cast<uint32_t>(env.motion.capacity))
            return &env.motion.blocks[ref - 1];
        break;
    case navigator: {
        auto index = static_cast<std::size_t>(ref - 1);
        if (index < env.motion.paths.size())
            return &env.motion.paths[index];
        index -= env.motion.paths.size();
        if (index < env.motion.remote_paths.size())
            return &env.motion.remote_paths[index];
        index -= env.motion.remote_paths.size();
        if (index < env.motion.local_flyers.size())
            return &env.motion.local_flyers[index];
        index -= env.motion.local_flyers.size();
        if (index < env.motion.remote_flyers.size())
            return &env.motion.remote_flyers[index];
        break;
    }
    }
    not_implemented("unit walk reference");
}
} // namespace

oa::sim::unit_script::UnitScript<vm::Vm> MatchWalk::unit_script(oa_ref32 ref) {
    if (!ref)
        return {};
    if (ref > scripts.slots.size() || !scripts.slots[ref - 1].owner)
        not_implemented("unit script machine");
    return {&scripts.slots[ref - 1].owner->machine};
}

sim::script::machine::Allowance& MatchWalk::script_allowance() const {
    auto& allowance = scripts.allowance;
    if (allowance.tick != env.game->sim_tick)
        allowance = {env.game->sim_tick, 0};
    return allowance;
}

void MatchWalk::step_script(vm::Vm& machine, uint32_t elapsed) const {
    sim::script::machine::step_scripts(machine, elapsed, script_allowance());
}

std::span<const char* const> MatchWalk::names(const KingdomsUnit& unit) {
    const auto image = definition_for(*this, unit.def).script;
    if (!image)
        return {};
    if (image > scripts.images.size())
        not_implemented("unit script image");
    return sim::script::script_names(scripts.images[image - 1], scripts.names);
}

data::defs_units::BehaviorKind MatchWalk::spell_kind(oa_ref32 behavior) const {
    if (!behavior || behavior > types.weapons.size())
        not_implemented("spell behavior");
    const auto kind = types.weapons[behavior - 1].assets.kind;
    if (kind == data::defs_units::BehaviorKind::unset)
        not_implemented("unknown spell type");
    return kind;
}

uint8_t MatchWalk::melee_spell(oa_ref32 behavior) const {
    return spell_kind(behavior) == data::defs_units::BehaviorKind::melee;
}

/// Sends the healing hits of a repair step through the match's announcements.
static sim::orders::BuildTransitions healing_hits(sim::combat::Announcements* announcements) {
    if (!announcements)
        not_implemented("repair announcements");
    sim::orders::BuildTransitions calls{announcements};
    calls.damage = [](void* owner,
                      KingdomsUnit& builder,
                      KingdomsUnit& unit,
                      int32_t value,
                      int32_t kind,
                      int32_t heading) {
        sim::combat::net_send_weapon_hit(
            *static_cast<sim::combat::Announcements*>(owner),
            &builder,
            unit,
            value,
            static_cast<uint32_t>(kind),
            static_cast<uint32_t>(heading)
        );
    };
    return calls;
}

int32_t MatchWalk::repair(KingdomsUnit& source, KingdomsUnit& target, float amount, uint8_t paid) {
    KingdomsPlayerPool* pool = nullptr;
    if (paid) {
        auto* seat =
            static_cast<KingdomsPlayer*>(resolve(this, walk::RecordKind::player, source.seat));
        if (!seat)
            not_implemented("repair seat");
        pool = static_cast<KingdomsPlayerPool*>(
            resolve(this, walk::RecordKind::pool, seat->float_object)
        );
    }
    return sim::orders::sim_apply_scaled_repair(
        source,
        target,
        amount,
        paid,
        definition_for(*this, target.def),
        pool,
        healing_hits(announcements),
        rules.repair
    );
}

int32_t MatchWalk::level(const KingdomsUnit& unit) const {
    return sim::health::veteran_level(
        unit, definition_for(*this, unit.def), veteran_limit, rules.veterancy.model
    );
}

void MatchWalk::present_unit(KingdomsUnit& unit) const {
    namespace scenario = sim::scenario;
    if (map_script.kind == scenario::MapScriptKind::plain ||
        map_script.kind == scenario::MapScriptKind::scenario)
        return;
    if (map_script.kind != scenario::MapScriptKind::cob || !events)
        not_implemented("scripted map unit event");
    scenario::mission_state::sim_forward_unit_created(map_script.holder, unit, *events);
}

/// Apply a unit's area effect in map order. Healing shares the total among
/// the targets counted on the first visit.
static void visit_adjustment(void* context, const int32_t*, int32_t reach, walk::AreaQuery* query) {
    namespace orders = sim::orders;
    auto& state = owner(context);
    auto& env = state.env;
    auto& source = *query->unit;
    const auto& adjust = *query->adjust;
    const sim::map::CellPoint centre{source.pos_x, source.pos_y, source.pos_z};
    if (query->kind == walk::AreaKind::joy) {
        const orders::AreaRepair rules{
            adjust.method,
            adjust.adjustment,
            adjust.radius,
            adjust.edge_effectiveness,
            adjust.affects_enemy,
            adjust.kind
        };

        struct Healing {
            orders::OrderCommandWorld world{};
            orders::RepairVisit visit{};
            orders::RepairVisitHooks calls{};
        } healing;

        healing.world.tables.units = env.units;
        healing.world.tables.unit_count = static_cast<uint32_t>(env.unit_count);
        healing.world.players = env.game->players;
        healing.world.player_count = OA_KINGDOMS_PLAYER_RECORD_COUNT;
        healing.world.first_player_ref = 1;
        healing.visit.actor = source.slot_index;
        healing.visit.apply = static_cast<uint32_t>(query->mode);
        healing.visit.count = static_cast<uint32_t>(query->found);
        healing.calls.context = context;
        healing.calls.rules = {&rules, 1};
        healing.calls.repair =
            [](
                void* data, KingdomsUnit& actor, KingdomsUnit& target, float amount, uint8_t charge
            ) { return owner(data).repair(actor, target, amount, charge); };
        sim::map::sim_visit_area(
            centre,
            reach,
            env.map,
            [](void* data, KingdomsUnit& target) {
                auto& area = *static_cast<Healing*>(data);
                orders::sim_visit_repair_target(area.visit, target, area.world, area.calls);
            },
            &healing
        );
        query->found = static_cast<int32_t>(healing.visit.count);
        return;
    }

    struct Strength {
        const KingdomsGame& game;
        const walk::AreaQuery& area;
    } strength{*env.game, *query};

    sim::map::sim_visit_area(
        centre,
        reach,
        env.map,
        [](void* data, KingdomsUnit& target) {
            auto& [game, area] = *static_cast<Strength*>(data);
            const auto scale = area.kind == walk::AreaKind::armor
                                   ? sim::map::sim_scale_armor_work_by_distance
                                   : sim::map::sim_scale_attack_work_by_distance;
            const auto& actor = *area.unit;
            if (!actor.seat || actor.seat > std::size(game.players) || !target.seat ||
                target.seat > std::size(game.players))
                not_implemented("area effect seat");
            scale(
                actor,
                target,
                *area.adjust,
                game.players[actor.seat - 1],
                game.players[target.seat - 1]
            );
        },
        &strength
    );
}

void MatchWalk::bind(walk::WalkHooks& hooks) {
    hooks.context = this;
    hooks.record_at = resolve;
    hooks.visit_area = visit_adjustment;
    hooks.rules = &rules;
    if (keyboard)
        hooks.key_held = [](void* context, int32_t code) -> int32_t {
            const auto& own = owner(context);
            constexpr int32_t shift = 0x198;
            if (own.keys != nullptr && code == shift)
                return own.keys->role_held("order.queue-modifier", *own.keyboard);
            return own.keyboard->held(code);
        };
    hooks.world.activity = {};
    if (env.activity) {
        hooks.world.activity.context = env.activity;
        hooks.world.activity.send =
            [](void* context, KingdomsUnit& unit, uint8_t bit, int32_t mode) noexcept {
                sim::orders::net_send_unit_activity(
                    unit,
                    bit,
                    static_cast<uint32_t>(mode),
                    *static_cast<sim::orders::IssueOrderHooks*>(context)
                );
            };
    }
    hooks.world.units = &env;
    hooks.world.plots = env.plots;
    hooks.world.map_world = env.map;
    flyers = env.map.flyer_world(env.plots.size());
    hooks.world.flyers = flyers.plots.empty() ? nullptr : &flyers;
    hooks.world.footprint = env.footprint;
    hooks.world.settle = env.settle;
    hooks.veteran_level = [](void* context, const KingdomsUnit& unit) {
        return owner(context).level(unit);
    };
    hooks.phase_mark = [](void* context, KingdomsPhaseTimer& timer, int32_t slot) {
        sim::core::phases::sim_accumulate_phase_cycles(timer, slot, owner(context).env.phase);
    };
    hooks.start_wind_change = [](void* context, KingdomsUnit& unit) {
        if (!unit.script)
            return;
        auto& state = owner(context);
        auto script = state.unit_script(unit.script);
        sim::script::wind::cob_start_wind_change(
            script, *state.env.game, unit, definition_for(state, unit.def), state.names(unit)
        );
    };
    if (announcements) {
        hooks.apply_damage = [](void* context,
                                KingdomsUnit& target,
                                KingdomsUnit& source,
                                float amount,
                                int32_t charge) {
            (void)owner(context).repair(source, target, amount, static_cast<uint8_t>(charge));
        };
        hooks.restore_health = [](void* context, KingdomsUnit& unit, int32_t points) {
            sim::orders::sim_restore_health(
                unit, points, healing_hits(owner(context).announcements)
            );
        };
        hooks.water_hit = [](void* context,
                             int32_t,
                             KingdomsUnit& unit,
                             uint32_t amount,
                             int32_t kind,
                             int32_t heading) {
            sim::combat::net_send_weapon_hit(
                *owner(context).announcements,
                nullptr,
                unit,
                static_cast<int32_t>(amount),
                static_cast<uint32_t>(kind),
                static_cast<uint32_t>(heading)
            );
        };
        hooks.step_weapons = [](void* context, KingdomsUnit& unit) {
            sim::combat::sim_step_weapon_slots(*owner(context).announcements, unit);
        };
        hooks.announce_death = [](void* context, KingdomsUnit& unit, uint8_t kind) {
            sim::combat::net_send_unit_death(*owner(context).announcements, unit, kind);
        };
    }
    hooks.step_script = [](void* context, void* script, int32_t elapsed) {
        owner(context).step_script(*static_cast<vm::Vm*>(script), static_cast<uint32_t>(elapsed));
    };
    hooks.step_sequence = [](void* context, KingdomsFeatureCursor& cursor) {
        auto* frames = owner(context).animations.sequence(cursor.sequence);
        if (!frames)
            not_implemented("unit sequence");
        (void)present::core::render_step_frame(cursor, frames);
    };
    hooks.show_range = [](void* context, const KingdomsUnitDef& def) -> const KingdomsAdjust* {
        const auto& types = owner(context).types.units;
        if (def.id >= types.size())
            not_implemented("unit range");
        switch (types[def.id].assets.show_range) {
        case data::defs_units::ShowRange::joy:
            return &def.adjust_joy;
        case data::defs_units::ShowRange::armor:
            return &def.adjust_armor;
        case data::defs_units::ShowRange::attack:
            return &def.adjust_attack;
        default:
            return nullptr;
        }
    };
    hooks.present_unit = [](void* context, KingdomsUnit& unit) {
        owner(context).present_unit(unit);
    };
    hooks.step_pool = [](void*, KingdomsPlayerPool& pool) {
        sim::economy::pool::sim_roll_resource_sample(pool);
    };
    hooks.mission_water = [](void* context, const KingdomsGame&) {
        const auto& current = owner(context).mission;
        return walk::MissionWater{
            static_cast<uint32_t>(current.water_does_damage),
            static_cast<uint32_t>(current.water_damage)
        };
    };
    hooks.god_willing = [](void* context, uint8_t seat) -> uint32_t {
        auto& state = owner(context);
        return sim::core::pool::sim_once_at_marked_tick(*state.env.game, state.gods, seat);
    };
    hooks.side_byte = [](void*, const KingdomsPlayerInfo& player) { return player.side; };
    hooks.side_unit = [](void* context, const KingdomsGame& game, uint8_t side) -> uint32_t {
        if (side >= std::size(game.sides))
            not_implemented("god side");
        const auto* type =
            data::defs_units::find_by_unitname(&owner(context).types, game.sides[side].god);
        return type ? type->def.id : 0;
    };
    hooks.god_cell = [](void* context, const KingdomsUnitDef& def, int16_t x, int16_t z) {
        const auto& state = owner(context);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        const uint32_t cell =
            static_cast<uint16_t>(x) | static_cast<uint32_t>(static_cast<uint16_t>(z)) << 16;
        int32_t height{};
        const auto placed = sim::map::map_find_passable_cell(
            def,
            yard.empty() ? nullptr : yard.data(),
            cell,
            height,
            state.env.map,
            state.env.footprint
        );
        return walk::CellPair{static_cast<int16_t>(placed), static_cast<int16_t>(placed >> 16)};
    };
}

} // namespace oa::kingdoms::app
