// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finding a way over the map: footprints, ground and flying paths, the motion
// gates, each seat's path search, formation slots and waypoints.

#include "match_setup.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/core/unit/motion.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/path_heap.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/kingdoms/sim/movement/vtol_goal.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/site_kickout.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace oa::kingdoms::app {

namespace {

/// Names the piece a passenger hangs from. A link from another machine can name one that this
/// carrier's model lacks: the passenger then rides at the carrier's own place, as for -1.
int32_t held_piece(int32_t index, std::size_t count) {
    return index >= 0 && static_cast<std::size_t>(index) < count ? index : -1;
}

sim::movement::FlyerPrefix* flight_pose(void* object) {
    uint32_t kind{};
    std::memcpy(&kind, object, sizeof kind);
    if (kind == sim::movement::navigator_kind_local_vtol)
        return &static_cast<sim::movement::LocalFlyer*>(object)->prefix;
    if (kind == sim::movement::navigator_kind_remote_vtol)
        return &static_cast<sim::movement::RemoteFlyer*>(object)->prefix;
    return nullptr;
}

/// The two packed navigator records start with the same kind word.
sim::movement::RemotePath* remote_path(void* object) {
    namespace movement = sim::movement;
    static_assert(offsetof(movement::RemotePath, kind) == 0);
    static_assert(offsetof(movement::Navigator, kind) == 0);
    uint32_t kind{};
    if (object)
        std::memcpy(&kind, object, sizeof kind);
    return kind == movement::navigator_kind_remote_path ? static_cast<movement::RemotePath*>(object)
                                                        : nullptr;
}

/// The footprint grader expects a class index, while live definitions carry a name.
sim::movement::RouteOccupants
grade_route(void* owner, const KingdomsUnit& unit, int32_t cell, int32_t mode) {
    auto& state = match(owner);
    auto definition = *unit_definition(owner, unit);
    if (definition.movement_class) {
        const auto* move = movement_class(state, definition.movement_class);
        if (!move)
            records::not_implemented("probe movement class");
        definition.movement_class = static_cast<oa_ref32>(move - state.movement.classes) + 1;
    }
    sim::orders::FootprintGrade result{};
    result.occupants = {state.ordinary.data(), 0, static_cast<int32_t>(state.ordinary.size())};
    result.gate_occupants = {state.gates.data(), 0, static_cast<int32_t>(state.gates.size())};
    const auto grade = sim::orders::map_grade_footprint_occupants(
        definition,
        unit.slot_index,
        cell,
        mode,
        result,
        state.game,
        state.env.plots,
        state.features.definitions,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.definitions,
        state.movement.classes
    );
    return {
        grade,
        {result.occupants.slots, static_cast<size_t>(result.occupants.count)},
        {result.gate_occupants.slots, static_cast<size_t>(result.gate_occupants.count)}
    };
}

uint8_t open_motion_gate(void* context, oa_ref32 group) {
    auto& active = match(context);
    const auto& orders = active.order_tables.at(group - 1);
    const sim::orders::ActivateReadiness ready{
        active.extra_settings.corpse_allowed_frozen_bluefire_reloadtime,
        active.console_settings.after_no_shake[0]
    };
    return sim::orders::sim_activate_gate(
        orders, ready, active.ai_hooks.at(group - 1).orders.sites.links
    );
}

void check_motion_route(void* owner, sim::movement::Motion& motion, KingdomsUnit& unit) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    movement::GroundProbe probe{
        owner,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.motions,
        &state.walk.world.ground,
        grade_route,
        open_motion_gate
    };
    const movement::RouteSurvey survey{
        &probe,
        state.console_settings.after_no_shake[1],
        state.sight_words,
        [](void* context,
           KingdomsUnit& mover,
           const KingdomsPlayer& player,
           const movement::WorldPoint& point) {
            return movement::movement_probe_occupied_cell(
                mover, player, point, *static_cast<movement::GroundProbe*>(context)
            );
        }
    };
    auto check = [&](auto* path) {
        movement::movement_step_around_cells(
            motion,
            unit,
            *unit_definition(owner, unit),
            *unit_owner(owner, unit),
            state.game,
            path,
            survey
        );
    };
    if (state.env.motion.local_flyer(motion.navigator) || state.remote_flight(motion.navigator))
        check(static_cast<movement::Navigator*>(nullptr));
    else if (motion.navigator > state.paths.size())
        check(&state.remote_paths.at(motion.navigator - state.paths.size() - 1));
    else
        check(&ground_path(&state.paths.at(motion.navigator - 1)));
}

int32_t search_occupied_cell(
    void* owner, const sim::orders::SearchProbe&, int32_t x, int32_t y, int32_t z
) {
    auto& state = match(owner);
    if (!state.env.units || state.env.unit_count <= 0 || state.search.unit_slot == 0 ||
        state.search.unit_slot >= static_cast<uint32_t>(state.env.unit_count))
        records::not_implemented("search unit");
    auto& unit = state.env.units[state.search.unit_slot];
    const auto* seat = unit_owner(owner, unit);
    if (!seat)
        records::not_implemented("search seat");
    const sim::movement::GroundProbe probe{
        owner,
        {state.env.units, static_cast<size_t>(state.env.unit_count)},
        state.motions,
        &state.walk.world.ground,
        grade_route,
        open_motion_gate
    };
    return sim::movement::movement_probe_occupied_cell(unit, *seat, {x, y, z}, probe);
}

int32_t
search_terrain_class(void* owner, sim::map::PathSearch& search, int32_t x, int32_t y, int32_t) {
    auto& state = match(owner);
    if (!state.env.units || state.env.unit_count <= 0 || search.unit_slot == 0 ||
        search.unit_slot >= static_cast<uint32_t>(state.env.unit_count))
        records::not_implemented("search unit");
    auto& unit = state.env.units[search.unit_slot];
    if (unit.motion == 0 || unit.motion > state.motions.size())
        records::not_implemented("search motion");
    const auto* move = movement_class(state, state.motions[unit.motion - 1].movement_class);
    if (!move)
        records::not_implemented("search movement class");
    const auto index = static_cast<size_t>(move - state.movement.classes);
    sim::orders::SearchGrid grid{};
    grid.span_x = move->footprint_x;
    grid.span_z = move->footprint_z;
    static_assert(
        sizeof(move->kept) == sizeof(grid.width) + sizeof(grid.height) + sizeof(grid.classes)
    );
    std::memcpy(&grid.width, move->kept, sizeof(move->kept));
    sim::orders::SearchProbe body{};
    body.cell_x = unit.footprint_x;
    body.cell_z = unit.footprint_z;
    sim::orders::CellSearch cells{};
    cells.origin_x = search.start_x;
    cells.origin_z = search.start_y;
    cells.probe = search.unit_slot == 0 ? 0 : 1;
    cells.grid = search.footprint == 0 ? 0 : 1;
    cells.seat = search.seat_cursor;
    cells.depth = search.retry;
    if (search.seat_cursor >= state.order_tables.size())
        records::not_implemented("search seat");
    const sim::orders::SearchViews views{
        state.passability.grids[index].cells, state.plots, state.sight_words
    };
    sim::orders::NearbyHooks hooks{};
    hooks.context = owner;
    hooks.unit_definition = unit_definition;
    hooks.occupied_cell = search_occupied_cell;
    const sim::orders::ActivateGate squad{
        &state.game.players[search.seat_cursor],
        state.order_tables[search.seat_cursor].gate_fallback
    };
    const sim::orders::ActivateReadiness ready{
        state.extra_settings.corpse_allowed_frozen_bluefire_reloadtime,
        state.console_settings.after_no_shake[0]
    };
    return sim::orders::classify_search_cell(
        cells,
        grid,
        body,
        views,
        x,
        y,
        0,
        state.game,
        squad,
        ready,
        state.env.units,
        state.env.units + state.env.unit_count - 1,
        hooks
    );
}

uint32_t search_goal_distance(void* owner, void* held, uint32_t first, uint32_t second) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    auto& path = ground_path(held);
    const auto x = static_cast<int32_t>(first);
    const auto z = static_cast<int32_t>(second);
    int32_t distance = 0;
    switch (state.goal_owner(path.goal).kind) {
    case Setup::rectangle_goal:
        distance =
            movement::path_rect_distance(state.read_goal<movement::RectGoal>(path.goal), x, z);
        break;
    case Setup::circle_goal:
        distance =
            movement::path_circle_distance(state.read_goal<movement::CircleGoal>(path.goal), x, z);
        break;
    case Setup::ring_goal:
        distance =
            movement::path_ring_distance(state.read_goal<movement::RingGoal>(path.goal), x, z);
        break;
    default:
        records::not_implemented("search distance");
    }
    return static_cast<uint32_t>(distance);
}

void fill_search_probes(
    Setup& state, const KingdomsUnit& unit, oa_ref32 token, sim::movement::SearchCaller& prepared
) {
    namespace movement = sim::movement;
    movement::GoalCellList cells{};
    const auto kind = state.goal_owner(token).kind;
    if (kind == Setup::rectangle_goal) {
        const auto goal = state.read_goal<movement::RectGoal>(token);
        int64_t columns = 0;
        if (goal.right >= goal.left)
            columns = static_cast<int64_t>(goal.right) - goal.left + 1;
        int64_t inner = 0;
        if (static_cast<int64_t>(goal.top) > static_cast<int64_t>(goal.bottom) + 1)
            inner = static_cast<int64_t>(goal.top) - goal.bottom - 1;
        const auto need = (columns + inner) * 2;
        if (need < 0)
            records::not_implemented("search probes");
        state.search_probes.resize(static_cast<size_t>(need));
        cells.storage = state.search_probes;
        movement::path_push_rect_edges(goal, cells);
        prepared.start_blocked = movement::path_cell_on_rect(goal, unit.cell[0], unit.cell[1]);
    } else if (kind == Setup::circle_goal) {
        const auto goal = state.read_goal<movement::CircleGoal>(token);
        state.search_probes.resize(1);
        cells.storage = state.search_probes;
        movement::path_push_circle_cell(goal, cells);
        prepared.start_blocked = movement::path_cell_in_circle(goal, unit.cell[0], unit.cell[1]);
    } else if (kind == Setup::ring_goal) {
        const auto goal = state.read_goal<movement::RingGoal>(token);
        // Four axis samples, then one sample for each stored heading.
        state.search_probes.resize(4 + 12);
        cells.storage = state.search_probes;
        movement::path_push_ring_samples(goal, &unit, cells);
        prepared.start_blocked = movement::path_cell_in_ring(goal, unit.cell[0], unit.cell[1]);
    } else {
        records::not_implemented("search probes");
    }
    if (cells.count < 0)
        records::not_implemented("search probes");
    prepared.probes = std::span<const movement::PathWaypoint>(
        state.search_probes.data(), static_cast<size_t>(cells.count)
    );
}

void prepare_seat_search(
    void* owner,
    KingdomsUnit& unit,
    const sim::movement::SeatChoice& choice,
    bool restamp,
    sim::movement::SearchCaller& prepared
) {
    auto& state = match(owner);
    if (!choice.footprint_class || !choice.class_grid || !choice.motion || !prepared.units.begin ||
        prepared.units.end < prepared.units.begin)
        records::not_implemented("search class window");
    // Every search slides the class windows. The last retry also samples every moving unit.
    const auto count = static_cast<size_t>(prepared.units.end - prepared.units.begin) + 1;
    state.search_motions.assign(count, nullptr);
    const std::span<KingdomsUnit> units{prepared.units.begin, count};
    for (size_t index = 0; index < count; ++index) {
        const auto named = units[index].motion;
        if (named == 0 || named > state.motions.size())
            continue;
        state.search_motions[index] = &state.motions[named - 1];
    }
    // Loading can move the feature definitions after the last footprint was stamped.
    state.passability.world = state.env.map;
    sim::movement::sim_advance_class_windows(
        *choice.footprint_class,
        *choice.class_grid,
        unit,
        *choice.motion,
        units,
        state.search_motions,
        state.game,
        restamp ? 1 : 0,
        prepared.units,
        state.passability
    );
    fill_search_probes(state, unit, choice.navigator, prepared);
}

sim::movement::SeatChoice resolve_search_unit(void* owner, KingdomsUnit& unit) {
    namespace movement = sim::movement;
    auto& state = match(owner);
    movement::SeatChoice choice{};
    if (unit.motion == 0 || unit.motion > state.motions.size())
        records::not_implemented("search motion");
    choice.motion = &state.motions[unit.motion - 1];
    const auto& motion = *choice.motion;
    if (motion.movement_class == 0)
        return choice;
    if (state.env.motion.local_flyer(motion.navigator) || state.remote_flight(motion.navigator))
        return choice;
    if (motion.navigator == 0 || motion.navigator > state.paths.size())
        return choice;
    auto& path = state.paths[motion.navigator - 1];
    if (path.kind != movement::navigator_kind_waypoint_path || path.goal == 0)
        return choice;
    if (!Setup::fixed_goal(state.goal_owner(path.goal).kind))
        return choice;
    auto* move = movement_class(state, motion.movement_class);
    if (!move)
        return choice;
    const auto* definition = unit_definition(owner, unit);
    const auto* seat = unit_owner(owner, unit);
    if (!definition || !seat)
        records::not_implemented("search unit");
    choice.definition = definition;
    choice.seat = seat;
    choice.footprint_class = move;
    choice.class_grid =
        &state.passability.grids[static_cast<size_t>(move - state.movement.classes)];
    // The search word names the path. The following word names its goal.
    choice.goal = motion.navigator;
    choice.navigator = path.goal;
    choice.path = &path;
    return choice;
}

} // namespace

namespace match_calls {

sim::map::GridCell* linked_cell(Setup& setup, oa_ref32 ref) {
    if (!ref)
        return nullptr;
    if (ref == static_cast<uint32_t>(setup.game.altitude_limit))
        return &setup.terrain.outside;
    const auto offset = ref - setup.game.unit_grid;
    if (offset % sizeof(sim::map::GridCell))
        records::not_implemented("unaligned grid cell");
    return &setup.terrain.buckets.at(offset / sizeof(sim::map::GridCell));
}

void bind_footprint(Setup& setup) {
    auto& footprint = setup.env.footprint;
    footprint.context = &setup;
    footprint.yard_bytes = [](void* owner, const KingdomsUnit& unit) -> const uint8_t* {
        return match(owner).types.units.at(unit.def).assets.yard.data();
    };
    // A flyer that follows a unit aims at a piece of it, or at the unit itself.
    footprint.aim_piece_point =
        [](void* owner, sim::map::CellPoint& out, KingdomsUnit& unit, int16_t piece) {
            (void)match(owner).walk.world.motion.piece_world_position(owner, &out, unit, piece);
        };
    footprint.grow_footprint = [](void* owner, uint32_t origin, uint32_t extent) {
        sim::map::map_refresh_plot_heights(origin, extent, match(owner).env.map);
    };
    footprint.refresh_window = [](void* owner, uint32_t origin, uint32_t extent) {
        auto& state = match(owner);
        state.passability.world = state.env.map;
        sim::movement::sim_stamp_class_grids(
            state.movement.classes, origin, extent, state.passability
        );
    };
    footprint.stamp_class_grids = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        state.passability.world = state.env.map;
        sim::movement::sim_stamp_unit_on_class_grids(
            state.movement.classes,
            unit,
            unit.motion ? &state.motions.at(unit.motion - 1) : nullptr,
            state.game,
            {state.env.units, state.env.map.units_end},
            state.passability
        );
    };
    footprint.note_motion_tick = [](void* owner, oa_ref32 motion, uint32_t tick) {
        match(owner).motions.at(motion - 1).stamp = tick;
    };
    footprint.unit_grid_cell = [](void* owner, KingdomsUnit& unit) {
        return linked_cell(match(owner), unit.grid_cell);
    };
    footprint.retarget_grid_link = [](void* owner, KingdomsUnit& unit, uint32_t offset) {
        auto& active = match(owner);
        auto* linked = linked_cell(active, unit.grid_cell);
        const auto ref = offset == static_cast<uint32_t>(active.game.altitude_limit)
                             ? offset
                             : active.game.unit_grid + offset;
        sim::movement::sim_retarget_grid_link(
            unit, linked_cell(active, ref), linked, {active.env.map.units, active.env.map.units_end}
        );
        unit.grid_cell = ref;
    };
    footprint.unlink_grid_unit = [](void* owner, KingdomsUnit& unit) {
        auto& active = match(owner);
        auto* cell = linked_cell(active, unit.grid_cell);
        if (!cell)
            records::not_implemented("grid cell");
        sim::movement::sim_unlink_grid_unit(
            *cell, unit, {active.env.map.units, active.env.map.units_end}
        );
    };
    footprint.cell_height = [](void* owner, int16_t x, int16_t z) {
        const auto& state = match(owner);
        return static_cast<uint8_t>(
            sim::map::map_cell_height_byte(state.game, state.env.plots, {x, z})
        );
    };
    // A god comes on the nearest open ground to the unit that attracts it.
    footprint.test_move_cells = [](void* owner,
                                   const KingdomsUnitDef& def,
                                   const uint8_t* yard,
                                   uint16_t allowed_slot,
                                   uint32_t cell,
                                   int32_t mode,
                                   int32_t allow_moving,
                                   int32_t& height,
                                   const sim::map::MapWorld& world) {
        return sim::map::map_test_move_cells(
            def,
            yard,
            allowed_slot,
            cell,
            mode,
            allow_moving,
            height,
            world,
            match(owner).env.footprint
        );
    };

    auto& build = setup.named_build;
    build.yard_test = [](void* owner,
                         const KingdomsUnitDef& def,
                         uint32_t cell,
                         int32_t allowed_slot,
                         KingdomsPlayer& seat,
                         int32_t allow_moving) {
        auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        // The player may place a building over their own units, which its builder sends away.
        const auto& kickout = state.mod_rules.orders.build_site_kickout;
        if (kickout.enabled && kickout.place_over_own_units &&
            seat.index == state.game.local_seat &&
            sim::orders::only_own_movers(seat.index, def, cell, state.env.map))
            allow_moving = 1;
        return static_cast<uint32_t>(sim::map::map_test_yard_cells(
            def,
            yard.data(),
            cell,
            static_cast<uint16_t>(allowed_slot),
            &seat,
            state.los.at(seat.index).data(),
            state.rules.los_on != 0,
            allow_moving,
            state.build_height,
            state.env.map,
            state.env.footprint
        ));
    };
    build.place_byte = [](void* owner) { return static_cast<uint8_t>(match(owner).build_height); };
    build.footprint_height = [](void* owner, const KingdomsUnitDef& def, uint32_t cell) {
        const auto& state = match(owner);
        const auto& yard = state.types.units.at(def.id).assets.yard;
        return sim::map::map_footprint_base_height(def, yard.data(), cell, state.env.map);
    };
    build.seat_units = seat_units;
    build.build_list_has = [](void* owner, KingdomsUnit& builder, uint16_t product) {
        const auto& def = *unit_definition(owner, builder);
        return sim::orders::build_list_has_type(def, build_ids(owner, def), product);
    };
    build.issue_mobile = [](void* owner, const sim::orders::IssueCall& call) {
        const int32_t point[] = {call.position->x, call.position->y, call.position->z};
        return static_cast<uint8_t>(sim::orders::sim_issue_pickup(
            call.index,
            call.select_wide,
            call.select_bit,
            *call.unit,
            nullptr,
            point,
            static_cast<int32_t>(call.order_def),
            call.priority,
            call.argument,
            call.one,
            match(owner).order_queue
        ));
    };
}

sim::movement::Navigator& ground_path(void* object) {
    auto* path = static_cast<sim::movement::Navigator*>(object);
    if (!path || path->kind != sim::movement::navigator_kind_waypoint_path)
        records::not_implemented("ground path method");
    return *path;
}

void bind_seat_search(Setup& active) {
    if (!active.env.units || active.env.unit_count <= 0)
        records::not_implemented("search units");
    active.search_nodes.resize(sim::map::PathNodes::limit);
    active.search_heap.resize(sim::map::PathNodes::limit);
    active.searches.nodes = active.search_nodes;
    active.searches.heap = active.search_heap;
    for (int32_t seat = 0; seat < sim::movement::path_search_seats; ++seat) {
        const auto& player = active.game.players[seat];
        active.seat_walks[static_cast<size_t>(seat)] = {player.units_begin, player.units_end, {}};
    }
    auto& caller = active.status.caller;
    caller.units = {active.env.units, active.env.units + active.env.unit_count - 1};
    caller.context = &active;
    caller.resolve = resolve_search_unit;
    caller.prepare = prepare_seat_search;
    caller.path_hooks = active.goals;
    caller.navigator_hooks = active.env.navigator_hooks;
    caller.game = &active.game;
    // A seat's shared budget grows once it holds twenty active paths.
    caller.path_count_limit = 20;
    caller.visit_modulus = active.rules.unit_modulus;
    active.search.share_numerator = active.search_budget;
    caller.walks = active.seat_walks;
    caller.held_hooks.context = &active;
    caller.held_hooks.held_call = search_goal_distance;
    active.status.terrain.context = &active;
    active.status.terrain.terrain_class = search_terrain_class;
}

sim::orders::SquadSlot* formation_slots(Setup& state, const KingdomsPlayer& seat) {
    return seat.squads ? state.formations.movement.at(seat.index).data() : nullptr;
}

sim::orders::FlyingGoalHooks sliding_links(Setup& active) {
    sim::orders::FlyingGoalHooks links{};
    links.context = &active;
    links.unit = [](void* owner, oa_ref32 ref) -> KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    links.definition = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef& {
        return match(owner).definitions.at(ref);
    };
    links.motion = [](void* owner, oa_ref32 ref) -> const sim::movement::Motion& {
        return match(owner).motions.at(ref - 1);
    };
    return links;
}

void bind_waypoints(Setup& setup) {
    namespace movement = sim::movement;
    auto& world = setup.walk.world;
    world.motion.orders_when_due = check_motion_route;
    world.motion.piece_world_position =
        [](void* owner, sim::map::CellPoint* out, const KingdomsUnit& carrier, int32_t index) {
            const auto pieces = match(owner).announcements.calls.pieces(owner, carrier);
            const auto count = match_model(owner, carrier.script_machine).state->pieces.size();
            *out =
                sim::script::calls::piece_world_position(carrier, pieces, held_piece(index, count));
            return out;
        };
    world.motion.piece_orientation =
        [](void* owner, sim::movement::PiecePose* out, const KingdomsUnit& carrier, int32_t index) {
            const auto& model = *match_model(owner, carrier.script_machine).state;
            sim::script::calls::PackedPieceAngles angles{};
            (void)sim::script::calls::pack_piece_angles(
                angles, carrier, model.object, model.pieces, held_piece(index, model.pieces.size())
            );
            *out = std::bit_cast<sim::movement::PiecePose>(angles);
            return out;
        };
    world.motion.navigator_step = [](void* owner, void* object) {
        auto& state = match(owner);
        if (auto* route = remote_path(object)) {
            movement::path_step_remote(*route, state.slots.at(route->unit));
            return;
        }
        if (auto* flight = flight_pose(object)) {
            const auto& actor = state.slots.at(flight->unit);
            const auto* cell = linked_cell(state, actor.grid_cell);
            if (!cell)
                records::not_implemented("flight grid cell");
            struct Sample {
                Setup& state;
                movement::FlyerPrefix& flight;
                oa_ref32 goal;
            } sample{state, *flight, flight->goal};
            sim::map::TrackHooks track{};
            track.context = &sample;
            track.write_point = [](void* context, sim::map::CellPoint& point) {
                auto& entry = *static_cast<Sample*>(context);
                auto& nav = entry.state.env.navigator_hooks;
                nav.sample_goal(nav.context, entry.goal, &point);
            };
            track.cruise_kind = [](void* context) {
                auto& entry = *static_cast<Sample*>(context);
                return static_cast<int32_t>(entry.state.goal_owner(entry.goal).kind);
            };
            track.hold_heading = [](void* context, uint16_t* heading) {
                auto& entry = *static_cast<Sample*>(context);
                auto& active = entry.state;
                if (active.goal_owner(entry.goal).kind == sim::orders::seek_kind) {
                    const auto seek = active.read_goal<sim::orders::SeekGoal>(entry.goal);
                    uint16_t bearing{};
                    const auto held =
                        sim::orders::air_goal_heading(seek, bearing, sliding_links(active));
                    std::memcpy(heading, &bearing, sizeof bearing);
                    return held;
                }
                if (active.goal_owner(entry.goal).kind != sim::orders::flying_target_kind)
                    records::not_implemented("flight goal heading");
                const auto goal = active.read_goal<movement::VtolGoal>(entry.goal);
                const auto* actor = active.pieces.hooks.unit_for_ref(&active, goal.unit);
                const auto* target =
                    goal.target ? active.pieces.hooks.unit_for_ref(&active, goal.target) : nullptr;
                uint16_t angle{};
                std::memcpy(&angle, heading, sizeof angle);
                movement::VtolGoalHooks steering{};
                steering.context = &active;
                steering.sweet_spot = [](void* owner,
                                         const KingdomsUnit& subject,
                                         movement::WorldPoint& out) {
                    auto& calls = match(owner).announcements;
                    const auto pieces = calls.calls.pieces(calls.calls.context, subject);
                    out = sim::script::calls::sim_query_sweet_spot(subject, pieces, calls.scripts);
                };
                const auto result =
                    movement::sim_pick_goal_heading(goal, actor, target, angle, steering);
                std::memcpy(heading, &angle, sizeof angle);
                return result;
            };
            track.notice = [](void* context, const KingdomsUnit& unit) {
                auto& entry = *static_cast<Sample*>(context);
                auto& goals = entry.state.goals;
                return goals.goal_accepts(goals.context, entry.goal, &unit);
            };
            track.emit_notice = [](void* context, int32_t code) {
                auto& entry = *static_cast<Sample*>(context);
                auto& nav = entry.state.env.navigator_hooks;
                nav.mark_goal(nav.context, entry.goal, static_cast<uint32_t>(code));
            };
            track.notice_done = [](void* context) {
                auto& entry = *static_cast<Sample*>(context);
                auto& goals = entry.state.goals;
                return goals.goal_finished(goals.context, entry.goal);
            };
            track.release = [](void* context, int32_t ref) {
                auto& entry = *static_cast<Sample*>(context);
                const auto& mover = entry.state.slots.at(entry.flight.unit);
                const auto nav = entry.state.motions.at(mover.motion - 1).navigator;
                entry.state.order_queue.hooks.bind_goal(
                    &entry.state, nav, static_cast<oa_ref32>(ref)
                );
            };
            const auto& motion = state.motions.at(actor.motion - 1);
            const auto& def = state.definitions.at(actor.def);
            if (auto* local = state.env.motion.local_flyer(motion.navigator))
                movement::path_step_local_vtol(
                    *local, motion, state.game, actor, def, cell->area_high_height, track
                );
            else
                movement::path_refresh_vtol(
                    *flight, state.game, actor, def, cell->area_high_height, track
                );
            return;
        }
        auto& path = ground_path(object);
        const auto& unit = state.slots.at(path.unit);
        movement::path_poll_path_goal(
            path,
            state.game,
            state.clock.generator,
            state.active_paths,
            state.motions.at(unit.motion - 1),
            state.definitions.at(unit.def),
            state.game.players[unit.seat_byte],
            {state.env.units, state.env.map.units_end},
            state.goals,
            state.env.navigator_hooks
        );
    };
    world.motion.navigator_query = [](void*, void* object) {
        if (auto* route = remote_path(object))
            return movement::path_remote_ready(*route);
        if (const auto* flight = flight_pose(object))
            return movement::path_flyer_has_goal(*flight);
        return movement::path_has_waypoints(ground_path(object));
    };
    world.motion.navigator_aim = [](void*,
                                    void* object,
                                    sim::map::CellPoint* goal,
                                    sim::map::CellPoint* desired,
                                    uint16_t* heading) {
        const auto* flight = flight_pose(object);
        if (!flight)
            records::not_implemented("flying navigator pose");
        int32_t position[3]{}, delta[3]{};
        movement::path_copy_vtol_pose(
            std::bit_cast<movement::VtolNavigator>(*flight), position, delta, *heading
        );
        *goal = {position[0], position[1], position[2]};
        *desired = {delta[0], delta[1], delta[2]};
    };
    auto& steering = world.ground;
    steering.context = &setup;
    steering.clear_weapon_busy = [](void* owner, KingdomsUnit* actor, int32_t slot) {
        sim::combat::sim_clear_weapon_busy(
            *actor, static_cast<uint8_t>(slot), {owner, clear_target}
        );
    };
    steering.play_and_post =
        [](void* owner, oa_ref32 ref, const char* name, int32_t arg, int32_t immediate) {
            match(owner).activity.start_script(owner, ref, name, arg, immediate);
        };
    steering.post_script_event = [](void* owner, KingdomsUnit* actor, const char* name) {
        auto& active = match(owner);
        sim::script::machine::post_script_event(
            match_unit_ref(active, *actor),
            active.walk_state.names(*actor),
            name,
            active.order_queue.hooks
        );
    };
    steering.scaled_speed_limit = [](void* owner, KingdomsUnit* unit, int32_t* out) {
        const auto flags = match(owner).motions.at(unit->motion - 1).flags;
        *out = sim::orders::sim_vtol_piece_extent(*unit, *unit_definition(owner, *unit), flags);
        return out;
    };
    steering.goal_present = [](void*, const movement::LiveNavigator& navigator) {
        if (auto* route = remote_path(navigator.object))
            return static_cast<int32_t>(movement::path_remote_ready(*route));
        return static_cast<int32_t>(movement::path_has_waypoints(ground_path(navigator.object)));
    };
    steering.terrain_enabled = [](void*, const movement::LiveNavigator& navigator) {
        if (auto* route = remote_path(navigator.object))
            return movement::path_remote_extra(*route);
        return movement::path_is_held(ground_path(navigator.object));
    };
    steering.terrain_present = steering_slot<sim::orders::sim_slot_occupied>;
    steering.terrain_ground = steering_slot<sim::orders::sim_ground_top_speed>;
    steering.terrain_water = steering_slot<sim::orders::sim_floater_top_speed>;
    steering.terrain_factor = [](void*, const movement::LiveNavigator& navigator, int32_t* out) {
        if (auto* route = remote_path(navigator.object))
            movement::path_copy_remote_dword(*route, *out);
        else
            movement::path_clear_dword(*out);
        return out;
    };
    steering.read_route = [](void*,
                             const movement::LiveNavigator& navigator,
                             movement::RouteSpan* out,
                             int32_t count) {
        // The second query asks for three points into an area overlapping
        // the first pair. Both queries aim from the first to the second, and
        // the three-point query also keeps the point after that aim.
        std::array<int32_t, 9> points{};
        if (count < 2 || count > 3)
            records::not_implemented("steering span");
        if (auto* route = remote_path(navigator.object))
            movement::path_expand_remote_points(*route, points.data(), count);
        else
            movement::path_expand_waypoints(ground_path(navigator.object), points.data(), count);
        out->from = {points[0], points[1], points[2]};
        out->to = {points[3], points[4], points[5]};
        out->after = count == 3 ? movement::WorldPoint{points[6], points[7], points[8]} : out->to;
    };
    steering.toggle_activity = [](void* owner, KingdomsUnit* unit, int32_t kind, int32_t mode) {
        sim::orders::net_send_unit_activity(
            *unit, static_cast<uint32_t>(kind), static_cast<uint32_t>(mode), match(owner).activity
        );
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
