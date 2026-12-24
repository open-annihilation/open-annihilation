// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit orders: their goals, links and completion, formations, the handler
// that picks an order's routine, and the goals the queue binds.

#include "match_setup.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/effects/match_emitters.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/movement/vtol_goal.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace oa::kingdoms::app {

namespace {

/// The three words of an order's point.
sim::map::CellPoint order_cell_point(const int32_t* point) {
    sim::map::CellPoint where{};
    std::memcpy(static_cast<void*>(&where), point, sizeof where);
    return where;
}

/// Clears a feature: the unit turns to it, works it down and takes it off the map.
int32_t
reclaim_order(Setup& state, KingdomsUnit& unit, sim::orders::KingdomsOrder& order, uint32_t flags) {
    namespace orders = sim::orders;
    const auto& objects = state.feature_objects;
    orders::ReclaimEnv env{};
    env.random_state = state.env.draw_state;
    env.queue = &state.order_queue;
    env.features = objects.definitions.data();
    env.feature_count = static_cast<uint32_t>(objects.definitions.size());
    env.feature_anims = objects.animations.data();
    env.feature_anim_count = static_cast<uint32_t>(objects.animations.size());
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.feature_at = [](void* owner, const int32_t* point, uint32_t* cell, uint32_t* footprint) {
        const auto& active = match(owner).feature_objects;
        return sim::features::sim_feature_at_point(
            active.game, active.plots, active.definitions, order_cell_point(point), cell, footprint
        );
    };
    hooks.plot_at = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_plot_cell_at_world(active.game, active.plots, order_cell_point(point));
    };
    hooks.feature_ready = [](void* owner, const sim::map::MapPlot* plot) {
        const auto& active = match(owner).feature_objects;
        return static_cast<uint8_t>(orders::feature_low_byte_mark(
            plot, active.game, active.definitions.data(), active.animations.data()
        ));
    };
    hooks.ground_height = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_ground_height(active.game, active.plots, order_cell_point(point));
    };
    hooks.start_script =
        [](void* owner, uint32_t script, const char* name, int32_t callback, int32_t immediate) {
            auto& calls = match(owner).activity;
            calls.start_script(calls.context, script, name, callback, immediate);
        };
    hooks.unit_chatter = unit_chatter;
    hooks.gate_order = [](void*, KingdomsUnit& actor, orders::KingdomsOrder& piece, uint32_t bits) {
        return orders::sim_mark_unless_script_bit(actor, piece, bits);
    };
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    hooks.motion_word = [](void* owner, uint32_t ref) {
        return match(owner).motions.at(ref - 1).flags;
    };
    hooks.emit_burst = [](void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
        emit_build_effect(owner, machine, direction, sequence);
    };
    hooks.store_decompose_time = [](void*, sim::features::FeatureAnimation& anim, uint32_t time) {
        anim.decompose_time = time;
    };
    hooks.send_feature = [](void* owner, KingdomsUnit& actor, const int32_t* point) {
        (void)sim::features::net_send_map_tile_followup(
            match(owner).feature_events, actor, order_cell_point(point)
        );
    };
    return orders::sim_order_resurrect(
        env, state.game, unit, *unit_definition(&state, unit), order, flags
    );
}

/// The map addresses a unit by slot, the queue by its packed reference.
int32_t sample_flight_goal(Setup& state, oa_ref32 token, sim::map::CellPoint& point) {
    auto goal = state.read_goal<sim::movement::VtolGoal>(token);
    const auto ref = goal.unit;
    const auto followed = goal.target;
    if (followed)
        goal.target = state.pieces.hooks.unit_for_ref(&state, followed)->slot_index;
    goal.unit = state.pieces.hooks.unit_for_ref(&state, ref)->slot_index;
    const auto result =
        sim::map::map_resolve_aim_position(goal, point, state.env.map, state.env.footprint);
    goal.unit = ref;
    goal.target = followed;
    std::memcpy(state.goal_slot(token), &goal, sizeof goal);
    return result;
}

} // namespace

namespace match_calls {

void sleep_order(void* owner, sim::orders::KingdomsOrder& order, int32_t ticks) {
    sim::orders::sim_sleep_piece(order, static_cast<uint32_t>(ticks), match(owner).game);
}

void clear_order_goal(void* owner, sim::orders::KingdomsOrder& order, int32_t value) {
    sim::orders::sim_replace_bound_object(
        order, static_cast<uint32_t>(value), match(owner).order_queue
    );
}

void bind_build_completion(Setup& state, sim::orders::ConstructionHooks& calls) {
    namespace orders = sim::orders;
    calls.context = &state;
    calls.definition_of = unit_definition;
    calls.seat_of = unit_owner;
    calls.set_activity = [](void* owner, KingdomsUnit& builder, uint32_t mask, uint32_t value) {
        orders::net_send_unit_activity(builder, mask, value, match(owner).activity);
    };
    calls.build_ids = build_ids;
    calls.carry_link = [](void* owner,
                          KingdomsUnit& child,
                          KingdomsUnit* parent,
                          int32_t piece,
                          int32_t mode,
                          int32_t play) {
        auto& ground = match(owner).walk.world.ground;
        ground.send_carry_link(ground.carry, child, parent, piece, mode, play);
    };
    calls.send_complete = state.env.calls.send_build_complete;
}

const KingdomsWeapon& order_spell(void* owner, oa_ref32 ref) {
    const auto* spell = sim::combat::weapon_from(match(owner).shot_env.weapons, ref);
    if (!spell)
        records::not_implemented("order spell");
    return *spell;
}

void bind_slot_changes(sim::orders::GroundOrderHooks& hooks) {
    hooks.reach_slot = [](void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) {
        return sim::combat::sim_slot_target_range(match(context).announcements, unit, other, slot);
    };
    hooks.reach_other =
        [](void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) -> int32_t {
        return sim::combat::sim_slot_inside_minimum_range(
            match(context).shot_env.weapons, unit, other, slot
        );
    };
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    hooks.set_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_set_weapon_busy(actor, slot, {owner, clear_target});
    };
}

void refresh_structure(void* owner, KingdomsUnit& actor) {
    auto& active = match(owner);
    sim::orders::OrderEnv env{};
    env.random_state = active.env.draw_state;
    auto& hooks = env.hooks;
    hooks.context = owner;
    bind_slot_changes(hooks);
    hooks.current_target = active.announcements.calls.weapon_target;
    sim::orders::sim_refresh_building_weapons(env, actor, *unit_definition(owner, actor));
}

void submit_local_hit(
    void* owner,
    KingdomsUnit& builder,
    KingdomsUnit& subject,
    int32_t amount,
    int32_t kind,
    int32_t heading
) {
    match(owner).shot_env.calls.submit_hit(owner, &builder, subject, amount, kind, heading);
}

void complete_product(void* owner, KingdomsUnit* builder, KingdomsUnit* subject, int32_t mode) {
    sim::orders::ConstructionEnv completion{};
    bind_build_completion(match(owner), completion.hooks);
    sim::orders::sim_finish_construction(builder, subject, mode, completion);
}

int32_t advance_construction(void* owner, KingdomsUnit& worker, KingdomsUnit& target, float work) {
    auto& state = match(owner);
    auto& pool = state.pools.at(unit_owner(owner, worker)->float_object - 1);
    sim::orders::BuildTransitions transitions{};
    transitions.context = owner;
    transitions.finish =
        [](void* context, KingdomsUnit& builder, KingdomsUnit& subject, int32_t mode) {
            complete_product(context, &builder, &subject, mode);
        };
    transitions.damage = submit_local_hit;
    const auto remaining = target.build_remaining;
    const auto& type = *unit_definition(owner, target);
    const auto changed =
        sim::orders::sim_advance_build_remaining(worker, target, work, type, pool, transitions);
    if (state.presenting && remaining == 1.0f && target.build_remaining < remaining) {
        *state.report << "Construction slot " << target.slot_index << " " << type.unitname
                      << " XYZ " << target.pos_x << ',' << target.pos_y << ',' << target.pos_z
                      << " by slot " << worker.slot_index << " remaining " << target.build_remaining
                      << " at tick " << state.game.sim_tick << '\n';
    }
    return changed;
}

sim::movement::GoalHooks point_links() {
    namespace orders = sim::orders;
    namespace movement = sim::movement;
    movement::GoalHooks links{};
    links.link_make =
        [](void*, movement::AirborneLink* link, KingdomsUnit* target, uint32_t extra) {
            if (target)
                records::not_implemented("flying target list");
            orders::make_unit_link(*link, 0, nullptr, 0, extra);
        };
    return links;
}

void unit_chatter(void* owner, KingdomsUnit& actor, const char* key) {
    auto& active = match(owner);
    sim::orders::sim_send_local_unit_chat(
        active.game, actor, key, active.options.chat_level, active.pieces.hooks
    );
}

int32_t check_landing_cells(
    void* owner,
    const KingdomsUnitDef& def,
    int32_t allowed,
    uint32_t cells,
    int32_t mode,
    int32_t moving
) {
    auto& active = match(owner);
    const auto& yard = active.types.units.at(def.id).assets.yard;
    int32_t height{};
    return sim::map::map_test_move_cells(
        def,
        yard.data(),
        static_cast<uint16_t>(allowed),
        cells,
        mode,
        moving,
        height,
        active.env.map,
        active.env.footprint
    );
}

void emit_build_effect(void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
    auto& active = match(owner);
    effects::EffectRecords<effects::EnergyEmitter> emitters{};
    emitters.context = owner;
    emitters.resolve = [](void* context, oa_ref32 ref) -> effects::EnergyEmitter& {
        return match(context).build_slots.at(ref - 1).emitter;
    };
    effects::EffectRecords<const KingdomsUnitDef> definitions{};
    definitions.context = owner;
    definitions.resolve = active.alerts.definition;
    effects::EffectRecords<const KingdomsSide> sides{};
    sides.context = owner;
    sides.resolve = active.alerts.side;
    const auto& model = active.models.at(machine - 1).state->object;
    if (model.build_emitter && !active.energy.free_head) {
        const auto& emitter = emitters.at(model.build_emitter);
        if (emitter.live < emitter.capacity) {
            effects::ParticleStore<effects::EnergyParticle, effects::EnergyNode> pool{
                active.sparks, 0, static_cast<uint32_t>(active.sparks.size())
            };
            reserve_particle_node(pool, active.sparks, Setup::model_count);
            active.energy.free_head = pool.free_head;
        }
    }
    effects::render_emit_side_particle_burst(
        model,
        emitters,
        active.energy,
        definitions,
        sides,
        static_cast<uint8_t>(direction),
        static_cast<oa_ref32>(sequence)
    );
}

sim::movement::UnitLinks flight_links(void* owner, KingdomsUnit& actor) {
    sim::movement::UnitLinks links{};
    links.definition = unit_definition(owner, actor);
    links.seat = unit_owner(owner, actor);
    links.motion = &match(owner).motions.at(actor.motion - 1);
    return links;
}

void flight_altitude(void* owner, sim::orders::OrderTarget& goal, int32_t height) {
    auto& active = match(owner);
    sim::orders::air_goal_set_altitude(
        goal, static_cast<int16_t>(height), active.game, active.plots
    );
}

void begin_order_flight(
    void* owner, KingdomsUnit& actor, sim::orders::KingdomsOrder&, int32_t third, int32_t fourth
) {
    auto& active = match(owner);
    auto& world = active.walk.world;
    auto& motion = active.motions.at(actor.motion - 1);
    const auto links = flight_links(owner, actor);
    sim::movement::sim_begin_flight(
        actor, 0, third, fourth, &motion, active.game, links, world.motion, world.ground
    );
}

uint32_t flight_heading(void*, const sim::map::CellPoint& from, const sim::map::CellPoint& to) {
    return static_cast<uint32_t>(sim::movement::sim_heading_between_points(from, to));
}

sim::orders::KingdomsOrder* take_match_order(void* owner, uint32_t bytes) {
    if (bytes != sizeof(sim::orders::KingdomsOrder))
        records::not_implemented("match order size");
    return &sim::orders::order_store_take(match(owner).order_queue);
}

sim::orders::FormationView formation_view(Setup& state, const KingdomsUnit& unit) {
    const auto* seat = unit_owner(&state, unit);
    return {
        seat,
        formation_slots(state, *seat),
        unit_definition(&state, unit),
        state.formations.order(unit.node_list)
    };
}

void construct_match_order(
    void* owner, sim::orders::KingdomsOrder& piece, const sim::orders::OrderSpec& spec
) {
    std::array<int32_t, 3> point{};
    if (spec.position)
        std::memcpy(point.data(), spec.position, sizeof point);
    sim::orders::order_construct(
        piece,
        spec.kind,
        spec.target,
        spec.position ? point.data() : nullptr,
        spec.count,
        spec.extra,
        spec.limit,
        spec.span_a,
        spec.span_b,
        spec.span_c,
        spec.span_d,
        spec.span_e,
        spec.span_f,
        match(owner).order_queue
    );
}

uint8_t choose_match_script(
    void* owner,
    uint32_t code,
    KingdomsUnit& actor,
    KingdomsUnit* other,
    const sim::orders::OrderPoint* point,
    uint32_t last
) {
    auto& active = match(owner);
    auto& pieces = active.pieces;
    return sim::orders::sim_choose_order_script(
        pieces.choice, active.game, pieces.view, pieces.assist_mode, code, actor, other, point, last
    );
}

void* flight_point(
    void*, void* bytes, sim::orders::KingdomsOrder& order, const sim::map::CellPoint& point
) {
    auto* goal = ::new (bytes) sim::orders::OrderTarget{};
    sim::orders::init_flying_point(*goal, order, point, point_links());
    return goal;
}

void* flight_seek(
    void*,
    void* bytes,
    sim::orders::KingdomsOrder& order,
    const sim::map::CellPoint& point,
    const sim::map::CellPoint& step
) {
    auto* goal = ::new (bytes) sim::orders::SeekGoal{};
    return &sim::orders::air_goal_seek(*goal, order, point, step);
}

void attach_flight_goal(void* owner, sim::orders::KingdomsOrder& piece, void* goal) {
    auto& active = match(owner);
    const auto token = goal ? active.goal_store.cursor + 1u : 0u;
    if (goal && goal != active.goal_slot(token))
        records::not_implemented("flight goal slot");
    sim::orders::sim_replace_bound_object(piece, token, active.order_queue);
}

void send_order_activity(void* owner, KingdomsUnit& unit, uint8_t mask, uint32_t mode) {
    sim::orders::net_send_unit_activity(unit, mask, mode, match(owner).activity);
}

void leave_formation(void* owner, KingdomsUnit& unit) {
    namespace orders = sim::orders;
    auto& active = match(owner);
    const auto* seat = unit_owner(owner, unit);
    auto& membership = active.squads.at(seat->index);
    auto& slots = active.formations.movement.at(seat->index);
    // The squad may have gained or lost members since the formation scan.
    slots = std::bit_cast<orders::FormationSlots>(membership);
    orders::sim_withdraw_listed_unit(
        &unit, unit_definition(owner, unit), seat, slots.data(), withdrawal
    );
    membership = std::bit_cast<squads::SquadTable>(slots);
}

std::span<const oa_ref32> patrol_targets(
    Setup& active,
    KingdomsPlayer& seat,
    KingdomsUnit& actor,
    const sim::map::CellPoint& center,
    int32_t radius
) {
    const auto& squad = active.builders.at(seat.index).squad;
    constexpr oa_ref32 begin = 1;
    active.repairs = {0, begin, begin, begin + static_cast<oa_ref32>(sizeof(active.repair_units))};

    struct Scan {
        const sim::orders::BuilderSquadHooks& squad;
        sim::orders::RepairCollector collector;
    } scan{squad, {0, actor.seat, 1, match_unit_ref(active, actor)}};

    sim::map::sim_visit_area(
        center,
        radius,
        active.env.map,
        [](void* data, KingdomsUnit& candidate) {
            auto& walk = *static_cast<Scan*>(data);
            sim::orders::sim_collect_repair_target(
                walk.collector, match_unit_ref(match(walk.squad.context), candidate), walk.squad
            );
        },
        &scan
    );
    const auto count = (active.repairs.end - begin) / sizeof(oa_ref32);
    return std::span(active.repair_units).first(count);
}

int32_t order_handler(
    void* owner,
    uint32_t handler,
    KingdomsUnit* unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags
) {
    auto& state = match(owner);
    const auto handles = [&](const char* name) {
        const auto* script = state.labels.script_at(state.labels.find(name));
        return script && script->handler == handler;
    };
    if (!unit)
        records::not_implemented("missing order unit");
    const auto ground = [&](GroundAction action) {
        return ground_order(state, *unit, order, flags, action);
    };
    if (handles("Standing_MoveOrder"))
        return ground(GroundAction::standing_move);
    if (handles("Standing_FireOrder"))
        return ground(GroundAction::standing_fire);
    if (handles("Standing_UnitOrder"))
        return ground(GroundAction::stance);
    if (handles("Stop"))
        return ground(GroundAction::stop);
    if (handles("Paralyze"))
        return ground(GroundAction::paralyze);
    if (handles("SelfDestruct"))
        return ground(GroundAction::self_destruct);
    if (handles("VTOL_StepOut") || handles("VTOL_StepOutStandby") ||
        handles("VTOL_StepOutNoFormation"))
        return ground(GroundAction::air_step_out);
    if (handles("Move_Seek_Pickup"))
        return ground(GroundAction::seek_pickup);
    if (handles("VTOL_Pickup"))
        return ground(GroundAction::air_pickup);
    if (handles("VTOL_Unload"))
        return ground(GroundAction::air_unload);
    if (handles("VTOL_Follow"))
        return ground(GroundAction::air_follow);
    if (handles("AirToGround"))
        return ground(GroundAction::strafe);
    if (handles("VTOL_Evade"))
        return ground(GroundAction::evade);
    if (handles("VTOL_SeekAttack"))
        return ground(GroundAction::seek_attack);
    if (handles("AirToAir"))
        return ground(GroundAction::air_strike);
    if (handles("AirToGroundHover"))
        return ground(GroundAction::hover);
    if (handles("VTOL_Patrol"))
        return ground(GroundAction::air_patrol);
    if (handles("VTOL_LandIfCan"))
        return ground(GroundAction::air_land);
    if (handles("VTOL_Standby"))
        return ground(GroundAction::air_standby);
    if (handles("VTOL_Move_Formation"))
        return ground(GroundAction::air_formation);
    if (handles("VTOL_Move"))
        return ground(GroundAction::fly);
    if (handles("Move_Ground"))
        return ground(GroundAction::move);
    if (handles("Follow_Ground"))
        return ground(GroundAction::follow);
    if (handles("Guard_NoMove"))
        return ground(GroundAction::guard);
    if (handles("Ground_Pickup"))
        return ground(GroundAction::pickup);
    if (handles("Ground_Unload"))
        return ground(GroundAction::unload);
    if (handles("BeCarried"))
        return ground(GroundAction::carried);
    if (handles("GetBuilt"))
        return ground(GroundAction::construction);
    if (handles("Park"))
        return ground(GroundAction::park);
    if (handles("Patrol"))
        return ground(GroundAction::patrol);
    if (handles("Move_Ground_Formation"))
        return ground(GroundAction::formation);
    if (handles("Standby_Wander"))
        return ground(GroundAction::wander);
    if (handles("Standby"))
        return ground(GroundAction::standby);
    if (handles("MakeSelectable"))
        return ground(GroundAction::selectable);
    if (handles("Wait"))
        return ground(GroundAction::wait);
    if (handles("WaitForAttack"))
        return ground(GroundAction::watch);
    if (handles("Attack_NoMove"))
        return ground(GroundAction::stationary_attack);
    if (handles("Attack_Melee"))
        return ground(GroundAction::melee);
    if (handles("Suppress"))
        return ground(GroundAction::suppress);
    if (handles("Attack_Chase"))
        return ground(GroundAction::chase);
    if (handles("AttackUType"))
        return ground(GroundAction::attack_type);
    if (handles("FacingNoFormation")) {
        sim::orders::SeatEnv turn{};
        turn.hooks.context = &state;
        turn.hooks.definition_of = state.sight.definition;
        turn.hooks.motion_from = [](void* context, uint32_t ref) {
            return &match(context).motions.at(ref - 1);
        };
        turn.hooks.set_heading = [](void* context, uint32_t ref, uint16_t heading) {
            auto& active = match(context);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::set_rest_heading(
                motion, active.env.motion.local_navigator(motion.navigator), heading
            );
        };
        turn.hooks.clear_heading = [](void* context, uint32_t ref) {
            auto& active = match(context);
            auto& motion = active.motions.at(ref - 1);
            sim::movement::clear_rest_heading(
                motion, active.env.motion.local_navigator(motion.navigator)
            );
        };
        return sim::orders::sim_order_turn(*unit, order, flags, state.game, turn);
    }
    const bool activate = handles("Activate");
    if (activate || handles("Deactivate")) {
        namespace orders = sim::orders;
        orders::OrderEnv activity{};
        activity.hooks.context = &state;
        activity.hooks.send_activity = send_order_activity;
        // The order table names the on and off actions in this order.
        const auto step = activate ? orders::sim_order_attack_no_move : orders::sim_order_activate;
        return step(activity, *unit, *unit_definition(&state, *unit), order, flags);
    }
    const bool cloak = handles("Cloak_On");
    if (cloak || handles("Cloak_Off")) {
        namespace orders = sim::orders;
        orders::OrderEnv activity{};
        activity.hooks.context = &state;
        activity.hooks.start_script = [](void* owner, uint32_t ref, const char* name) {
            auto& calls = match(owner).activity;
            calls.start_script(calls.context, ref, name, 0, 0);
        };
        const auto step = cloak ? orders::sim_order_deactivate : orders::sim_order_cloak_on;
        return step(activity, *unit, *unit_definition(&state, *unit), order, flags);
    }
    if (handles("VTOL_HelpBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::flying_help);
    if (handles("VTOL_MobileBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::flying);
    if (handles("VTOL_RepairUnit"))
        return construction_order(state, *unit, order, flags, ConstructionKind::flying_repair);
    if (handles("MobileBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::mobile);
    if (handles("HelpBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::help);
    if (handles("RepairUnit"))
        return construction_order(state, *unit, order, flags, ConstructionKind::repair);
    // A factory keeps its rally orders for units completing production.
    if (handles("QMove") || handles("QPatrol"))
        return sim::combat::sim_order_weapon_wait(*unit, order, flags, state.shot_env);
    if (handles("BuildingBuild"))
        return construction_order(state, *unit, order, flags, ConstructionKind::building);
    if (handles("Reclaim"))
        return reclaim_order(state, *unit, order, flags);
    // The unit gives this order up and goes on with its next.
    constexpr int32_t order_dropped = 8;
    if (!state.unwritten_orders.test(order.kind)) {
        state.unwritten_orders.set(order.kind);
        if (state.report)
            *state.report << "Order " << state.labels.labels.at(order.kind).name
                          << " is not implemented. Units given it do nothing.\n";
    }
    return order_dropped;
}

void bind_order_goals(Setup& setup) {
    namespace orders = sim::orders;
    namespace movement = sim::movement;
    setup.order_queue.goals = &setup.goal_store;
    auto& queue = setup.order_queue.hooks;
    queue.navigator_of = [](void* owner, oa_ref32 motion) {
        return match(owner).motions.at(motion - 1).navigator;
    };
    queue.bind_goal = [](void* owner, oa_ref32 navigator, uint32_t goal) {
        auto& state = match(owner);
        if (auto* flight = state.env.motion.local_flyer(navigator)) {
            movement::path_set_local_vtol_goal(*flight, goal, state.env.navigator_hooks);
            return;
        }
        if (auto* flight = state.remote_flight(navigator)) {
            if (flight->prefix.goal && flight->prefix.goal != goal)
                state.drop_flight_goal(flight->prefix.goal);
            flight->prefix.goal = goal;
            return;
        }
        if (navigator > state.paths.size()) {
            movement::path_set_goal(
                state.remote_paths.at(navigator - state.paths.size() - 1),
                goal,
                state.env.navigator_hooks
            );
            return;
        }
        auto& path = ground_path(&state.paths.at(navigator - 1));
        movement::path_bind_goal(
            path,
            goal,
            {state.env.units, state.env.map.units_end},
            state.game,
            state.env.navigator_hooks
        );
    };
    queue.replace_goal = [](void* owner, orders::KingdomsOrder& order, uint32_t goal) {
        orders::sim_replace_bound_object(order, goal, match(owner).order_queue);
    };
    queue.make_rect = [](void* owner,
                         uint32_t token,
                         orders::KingdomsOrder& order,
                         uint32_t origin,
                         uint32_t extent) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::RectGoal goal{};
        (void)movement::path_init_rect_goal(goal, unit, origin, extent);
        return state.store_goal(token, Setup::rectangle_goal, order, goal);
    };
    queue.make_circle = [](void* owner,
                           uint32_t token,
                           orders::KingdomsOrder& order,
                           int32_t x,
                           int32_t z,
                           uint32_t radius) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::CircleGoal goal{};
        (void)movement::path_init_circle_goal(goal, unit, x, z, static_cast<int32_t>(radius));
        return state.store_goal(token, Setup::circle_goal, order, goal);
    };
    queue.make_ring = [](void* owner,
                         uint32_t token,
                         orders::KingdomsOrder& order,
                         int32_t x,
                         int32_t z,
                         uint32_t outer,
                         uint32_t inner) {
        auto& state = match(owner);
        const auto* unit = state.pieces.hooks.unit_for_ref(owner, order.bound);
        movement::RingGoal goal{};
        (void)movement::path_init_ring_goal(
            goal, unit, x, z, static_cast<int32_t>(outer), static_cast<int32_t>(inner)
        );
        return state.store_goal(token, Setup::ring_goal, order, goal);
    };
    queue.release_goal = [](void* owner, uint32_t goal, int32_t flag) {
        auto& state = match(owner);
        const auto kind = state.goal_owner(goal).kind;
        if (flag != 1 || (kind != orders::flying_target_kind && kind != orders::seek_kind &&
                          !Setup::fixed_goal(kind)))
            records::not_implemented("movement goal release");
        if (kind == orders::flying_target_kind)
            orders::unlink_flying_goal(state.order_queue, goal);
        std::memset(state.goal_slot(goal), 0, orders::goal_slot_bytes);
    };
    auto& nav = setup.env.navigator_hooks;
    nav.mark_goal = [](void* owner, oa_ref32 goal, uint32_t bits) {
        auto& state = match(owner);
        orders::sim_or_child_flag(state.formations.order(state.goal_owner(goal).order), bits);
    };
    nav.sample_goal = [](void* owner, oa_ref32 goal, movement::NavigatorSample* sample) {
        auto& state = match(owner);
        const auto* order = state.formations.order(state.goal_owner(goal).order);
        const auto* unit = order ? state.pieces.hooks.unit_for_ref(owner, order->bound) : nullptr;
        switch (state.goal_owner(goal).kind) {
        case orders::seek_kind: {
            auto seek = state.read_goal<orders::SeekGoal>(goal);
            const auto advanced = orders::air_goal_step(seek, *sample, sliding_links(state));
            std::memcpy(state.goal_slot(goal), &seek, sizeof seek);
            return advanced;
        }
        case orders::flying_target_kind:
            return sample_flight_goal(state, goal, *sample);
        case Setup::ring_goal:
            return movement::path_ring_world_point(
                state.read_goal<movement::RingGoal>(goal), unit, *sample
            );
        case Setup::circle_goal:
            return movement::path_circle_world_point(
                state.read_goal<movement::CircleGoal>(goal), unit, *sample
            );
        case Setup::rectangle_goal:
            return movement::path_rect_world_point(
                state.read_goal<movement::RectGoal>(goal), unit, *sample
            );
        default:
            records::not_implemented("movement goal point");
        }
    };
    nav.order_marks = [](void* owner, const KingdomsUnit* unit) {
        return match(owner).formations.order(unit->node_list)->marks;
    };
    setup.goals.context = &setup;
    setup.goals.goal_accepts = [](void* owner, oa_ref32 goal, const KingdomsUnit* unit) {
        if (!unit)
            records::not_implemented("movement goal unit");
        auto& state = match(owner);
        const auto note_arrival = [&](int32_t accepted) {
            if (accepted && unit == state.ordered_unit && !state.arrived)
                state.arrived = state.game.sim_tick;
            return accepted;
        };
        switch (state.goal_owner(goal).kind) {
        case orders::seek_kind:
            return orders::air_goal_near(state.read_goal<orders::SeekGoal>(goal), *unit);
        case orders::flying_target_kind: {
            struct Query {
                Setup& active;
                oa_ref32 token;
            } query{state, goal};
            movement::VtolGoalHooks hooks{};
            hooks.context = &query;
            hooks.goal_point =
                [](void* context, const movement::VtolGoal&, movement::WorldPoint& out) {
                    auto& q = *static_cast<Query*>(context);
                    sample_flight_goal(q.active, q.token, out);
                };
            const auto flight = state.read_goal<movement::VtolGoal>(goal);
            const auto* target =
                flight.target ? state.pieces.hooks.unit_for_ref(owner, flight.target) : nullptr;
            const auto accepted = movement::sim_unit_reaches_goal(flight, *unit, target, hooks);
            // A flying move first approaches within a wide radius, then aims at the point.
            return (flight.flags & movement::goal_own_radius) ? accepted : note_arrival(accepted);
        }
        case Setup::ring_goal:
            return movement::path_unit_in_ring(state.read_goal<movement::RingGoal>(goal), *unit);
        case Setup::circle_goal:
            return note_arrival(
                movement::path_unit_in_circle(state.read_goal<movement::CircleGoal>(goal), *unit)
            );
        case Setup::rectangle_goal:
            return movement::path_unit_on_rect(state.read_goal<movement::RectGoal>(goal), *unit);
        default:
            records::not_implemented("movement goal arrival");
        }
    };
    setup.goals.goal_finished = [](void* owner, oa_ref32 goal) {
        const auto kind = match(owner).goal_owner(goal).kind;
        if (kind == orders::seek_kind)
            return orders::keep_sliding_goal;
        if (kind == orders::flying_target_kind)
            return movement::path_keep_vtol_goal(match(owner).read_goal<movement::VtolGoal>(goal));
        if (!Setup::fixed_goal(kind))
            records::not_implemented("movement goal retention");
        return movement::path_keep_fixed_goal();
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
