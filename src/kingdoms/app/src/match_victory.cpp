// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Winning and losing: the victory rules and objectives, taking over a unit, the
// result and the players' status.

#include "match_setup.hpp"

#include "skirmish.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/status.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace oa::kingdoms::app {

namespace {

/// Resolves both inclusive seat windows anew after the pool has been allocated.
goals::Hooks objective_hooks(Setup& state) {
    goals::Hooks hooks{};
    hooks.context = &state;
    const auto units = [&](size_t seat) -> std::span<const KingdomsUnit> {
        const auto range = seat_units(&state, state.game.players[seat]);
        return {range.begin, range.end + 1};
    };
    hooks.local = units(0);
    hooks.enemy = units(1);
    const auto& script = state.load.script_hooks.owner;
    hooks.unit_def = script.unit_def;
    hooks.type_id = mission_type;
    hooks.carrier = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).end_hooks.carrier(owner, unit.carrier);
    };
    hooks.play_named_sound = script.play_named_sound;
    hooks.visit_area = [](void* owner,
                          const sim::map::CellPoint& point,
                          int32_t radius,
                          goals::RadiusVisitor visitor) {
        sim::map::sim_visit_area(
            point,
            radius,
            match(owner).env.map,
            [](void* data, KingdomsUnit& unit) {
                (*static_cast<goals::RadiusVisitor*>(data))(unit);
            },
            &visitor
        );
    };
    return hooks;
}

/// Dispatches the destruction event to the condition that owns the count or latch.
void objective_destroyed(void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
    auto& state = match(owner);
    auto& goal = objective_at(state, ref);
    auto& script = state.load.script_hooks.owner;
    using enum goals::Kind;
    switch (goal.kind) {
    case kill_enemy_commander:
    case commander_killed: {
        outcome::Condition check{outcome::Kind::commander, goal.satisfied, goal.celebrated};
        if (goal.kind == kill_enemy_commander)
            outcome::sim_note_enemy_commander(check, unit, script);
        else
            outcome::sim_note_commander_dead(check, unit, script);
        goal.satisfied = check.satisfied;
        goal.celebrated = check.celebrated;
        break;
    }
    case kill_all_mobile_units:
        goals::sim_test_kill_all_mobile_units(goal, unit, objective_hooks(state));
        break;
    case kill_all_of_type:
        goals::sim_test_kill_all_of_type(goal, unit, objective_hooks(state));
        break;
    case kill_unit_type:
        goals::sim_count_kill_unit_type(goal, unit, objective_hooks(state));
        break;
    case all_units_killed_of_type: {
        outcome::TypeSearch check{};
        check.check.state = {outcome::Kind::wiped, goal.satisfied, goal.celebrated};
        std::copy_n(goal.type_name, sizeof goal.type_name, check.type_name);
        check.type_index = goal.type_index;
        check.found = goal.units_counted;
        outcome::sim_note_type_wiped(check, unit, script);
        goal.satisfied = check.check.state.satisfied;
        goal.type_index = check.type_index;
        goal.units_counted = check.found;
        break;
    }
    case unit_type_killed: {
        outcome::Quota check{};
        std::copy_n(goal.type_name, sizeof goal.type_name, check.type_name);
        check.kills_left = goal.kills_left;
        check.satisfied = goal.satisfied;
        outcome::sim_note_type_killed(check, unit, script);
        goal.satisfied = check.satisfied;
        goal.kills_left = check.kills_left;
        break;
    }
    default:
        break;
    }
}

/// Returns the full condition word, scanning the map only for spatial rules.
uint32_t query_objective(void* owner, oa_ref32 ref) {
    auto& state = match(owner);
    auto& goal = objective_at(state, ref);
    if (state.chapter)
        ++state.chapter->queries.at(ref - 1);
    using enum goals::Kind;
    switch (goal.kind) {
    case move_unit_to_radius:
        return static_cast<uint32_t>(goals::sim_scan_move_to_radius(goal, objective_hooks(state)));
    case unit_type_passes_x:
    case unit_type_passes_z:
        return static_cast<uint32_t>(goals::sim_walk_unit_type_pass(goal, objective_hooks(state)));
    case build_unit_type:
        return static_cast<uint32_t>(goals::sim_walk_build_unit_type(goal, objective_hooks(state)));
    case all_units_killed: {
        outcome::UnitCheck check{{outcome::Kind::all_killed, goal.satisfied, goal.celebrated}};
        const auto result = outcome::sim_test_seat_cleared(check, state.env, state.end_hooks);
        goal.satisfied = check.state.satisfied;
        return result;
    }
    case any_unit_passes_x:
    case any_unit_passes_z: {
        outcome::Line check{};
        check.check.state = {
            goal.kind == any_unit_passes_x ? outcome::Kind::pass_x : outcome::Kind::pass_z,
            goal.satisfied,
            goal.celebrated
        };
        check.line = goal.line;
        const auto result = outcome::sim_scan_second_seat(check, state.env);
        goal.satisfied = check.check.state.satisfied;
        return result;
    }
    case destroy_all_units:
        return goals::sim_test_destroy_all_units(goal, state.game, objective_hooks(state));
    case victory_timer:
    case death_timer:
        return goals::sim_test_mission_timer(goal, state.game);
    default:
        return goal.result();
    }
}

/// Reports the result. A live battle also names what its picture shows in that frame.
void report_result(Setup& state, const char* result) {
    if (!state.counted_run)
        state.snapshot_tick = state.sampled;
    *state.report << result << " at tick " << state.game.sim_tick << ".\n";
}

} // namespace

namespace match_calls {

goals::Controller& current_victory(Setup& active) {
    auto& victory = active.objectives;
    const auto& lists = active.end.lists;
    victory.enabled = lists.enabled;
    victory.scripted = lists.scripted;
    victory.won = lists.win;
    return victory;
}

sim::core::session::SeatInfoHooks victory_seats(Setup& active) {
    return {&active, [](void* context, const KingdomsPlayer& seat) {
                return player_info(context, seat.player_info);
            }};
}

goals::Condition& objective_at(Setup& state, oa_ref32 ref) {
    auto& list = state.objectives;
    const auto index = ref - 1;
    if (index < static_cast<uint32_t>(list.victory_count))
        return list.victory[index];
    const auto loss = index - outcome::group_capacity;
    if (loss < static_cast<uint32_t>(list.defeat_count))
        return list.defeat[loss];
    records::not_implemented("mission objective reference");
}

namespace {

/// Gives a unit to a seat, with the values another machine sent about it when it was theirs.
uint32_t convert(
    void* owner,
    KingdomsUnit& unit,
    const KingdomsPlayer& target,
    const records::wire::ConvertMessage* incoming
) {
    auto& state = match(owner);
    records::ConvertHooks hooks{};
    hooks.context = owner;
    hooks.mission_convert = [](void* context, oa_ref32 ref, KingdomsUnit& original) {
        auto& active = match(context);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        outcome::sim_fanout_end_slot2(active.end.lists, original, active.end_hooks);
    };
    return records::net_send_unit_convert(
        state.delivery, state.announcements, hooks, unit, target, incoming
    );
}

} // namespace

uint32_t convert_unit(void* owner, KingdomsUnit& unit, KingdomsPlayer& target, int32_t) {
    auto& state = match(owner);
    const uint8_t from = unit.seat_byte;
    const uint32_t placed = convert(owner, unit, target, nullptr);
    if (state.watched && placed != 0)
        state.taken_units.insert_or_assign(static_cast<uint16_t>(placed), from);
    return placed;
}

void receive_unit(
    void* owner, KingdomsUnit& unit, KingdomsPlayer& target, std::span<const uint8_t> bytes
) {
    records::wire::ConvertMessage incoming{};
    if (bytes.size() != sizeof incoming)
        records::not_implemented("unit conversion length");
    std::memcpy(&incoming, bytes.data(), sizeof incoming);
    (void)convert(owner, unit, target, &incoming);
}

void bind_player_status(Setup& setup) {
    auto& status = setup.status;
    auto& services = status.hooks;
    services.context = &setup;
    services.mission_kind = setup.hooks.session_kind;
    if (setup.room)
        services.send_status =
            [](void* owner, KingdomsPlayer& seat, uint32_t destination, uint8_t request) {
                match(owner).room->send_status(seat, destination, request);
            };
    else if (setup.recorded)
        services.send_status = [](void*, KingdomsPlayer&, uint32_t, uint8_t) {};
    // Only a room can hold an online battle, whose scores have a clock.
    services.step_countdown = [](void* owner) {
        if (auto* room = match(owner).room)
            room->step_score_clock();
    };
    setup.hooks.step_countdown = services.step_countdown;
    services.info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        return *player_info(owner, ref);
    };
    services.pool = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerPool& {
        return match(owner).pools.at(ref - 1);
    };
    auto& sharing = setup.commands.state.sharing;
    sharing.context = &setup;
    sharing.net_send_shared_resource = [](void* owner,
                                          uint8_t from,
                                          uint8_t to,
                                          float amount,
                                          uint8_t hops) {
        auto& active = match(owner);
        // Any return from the recipient is itself in the recording.
        if (active.recorded)
            return;
        records::StatusSession sender{
            active.delivery,
            std::span(active.info).first<OA_KINGDOMS_PLAYER_COUNT>(),
            {&active.delivery,
             [](void* context, uint32_t source, uint32_t target, std::span<const uint8_t> bytes) {
                 return records::net_send_directed_guaranteed(
                     *static_cast<records::RecordSession*>(context), source, target, bytes
                 );
             }}
        };
        records::net_send_shared_resource(sender, from, to, amount, hops);
    };
    setup.session.hooks.share = sharing.net_send_shared_resource;
    services.give = [](void* owner, KingdomsPlayer& from, KingdomsPlayer& to, float amount) {
        auto& active = match(owner);
        sim::economy::pool::sim_transfer_seat_resource(
            from, to, amount, active.pools, active.commands.state.sharing
        );
    };
    services.squads = [](void* owner, oa_ref32 ref) -> netgame::match_status::SquadStep {
        auto& active = match(owner);
        const auto index = ref - 1;
        shadow_turn_begins(active, static_cast<uint8_t>(index));
        return {
            active.order_tables.at(index),
            active.knowledge.at(index).value().owned,
            active.clock.generator,
            active.ai_hooks.at(index)
        };
    };
    status.nearby.context = &setup;
    status.nearby.refresh_counts = [](void* owner, sim::orders::SeatPicture& picture) {
        auto& active = match(owner);
        for (auto& data : active.knowledge) {
            if (data && data->picture == &picture) {
                data->script_priorities = (brain_duties(active, data->player.index) &
                                           static_cast<uint8_t>(BrainDuty::priorities)) != 0;
                shadow_section(active, "picture");
                sim::ai::knowledge::sim_refresh_ai_counts(
                    *data, active.game, active.clock.generator
                );
                shadow_turn_ends(active, data->player.index);
                return;
            }
        }
        records::not_implemented("seat picture");
    };
    status.finish.context = &setup;
    status.finish.display = &setup.display;
    status.finish.clock.seconds = elapsed;
    status.finish.victory = [](void* owner, int32_t) { report_result(match(owner), "Victory"); };
    status.finish.defeat = [](void* owner, int32_t) { report_result(match(owner), "Defeat"); };
    status.finish.store_defeat = [](void*, KingdomsPlayer& player, uint8_t defeated) {
        player.defeated = defeated;
    };
    status.finish.sweep_enabled = [](void* owner) -> uint8_t {
        return skirmish_map_sweep(match(owner).script);
    };
    setup.end_hooks.context = &setup;
    setup.end_hooks.carrier = [](void* owner, oa_ref32 ref) -> const KingdomsUnit* {
        return match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    setup.end_hooks.save = [](void* owner, oa_ref32 ref, oa::data::save_bank::Bank& bank) {
        goals::save_victory_condition(objective_at(match(owner), ref), &bank);
    };
    setup.end_hooks.load = [](void* owner, oa_ref32 ref, oa::data::save_bank::Bank& bank) {
        goals::load_victory_condition(objective_at(match(owner), ref), &bank);
    };
    setup.end_hooks.query = query_objective;
    setup.end_hooks.destroyed = objective_destroyed;
    setup.end_hooks.second = [](void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
        auto& state = match(owner);
        auto& goal = objective_at(state, ref);
        if (goal.kind == goals::Kind::capture_unit_type)
            goals::sim_test_capture_unit_type(goal, unit, objective_hooks(state));
    };
    // All eighteen mission conditions inherit the empty placement event.
    setup.end_hooks.third = [](void* owner, oa_ref32 ref, const KingdomsUnit& unit) {
        objective_at(match(owner), ref).placed(unit);
    };

    setup.end_hooks.timed = [](void* owner) -> uint8_t { return match(owner).timed_defeat; };
    services.lost = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        // The first seat of a watched battle is nobody's to lose.
        if (active.watched)
            return 0;
        if (active.chapter)
            ++active.chapter->defeat_checks;
        return static_cast<int32_t>(
            outcome::sim_poll_mission_end(active.end, active.env, active.end_hooks)
        );
    };
    services.won = [](void* owner, oa_ref32 ref) -> int32_t {
        auto& active = match(owner);
        if (ref != active.game.mission_end)
            records::not_implemented("mission end reference");
        // A watcher has no side in the battle. The recording, or who started a
        // watched one, decides when it ends.
        if (active.recorded || active.watched)
            return 0;
        if (active.chapter)
            ++active.chapter->victory_checks;
        auto& victory = current_victory(active);
        const auto info = victory_seats(active);
        goals::Hooks hooks{};
        hooks.context = owner;
        hooks.campaign_victory = [](void* context, goals::Controller&) {
            const auto& state = match(context);
            return outcome::sim_end_list_all_pass(state.end.lists, state.game, state.end_hooks) !=
                   0;
        };
        return goals::sim_handle_game_end_check(
            victory, active.selected.header, active.game, info, hooks
        );
    };
    services.radar = [](void* owner) -> oa_ref32 {
        auto& active = match(owner);
        return active.hooks.effect_slot(owner) ? 1u : 0u;
    };
    services.mark_units = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (ref != 1 || !active.battle_map)
            records::not_implemented("battle map");
        netgame::match_status::RadarSightHooks sight{};
        sight.context = owner;
        sight.area = [](void* context,
                        const sim::map::CellPoint& point,
                        int32_t radius,
                        void (*visit)(void*, KingdomsUnit&),
                        void* data) {
            sim::map::sim_visit_area(point, radius, match(context).env.map, visit, data);
        };
        sight.nearby =
            [](void* context, int32_t seat, const sim::map::CellPoint& point, int32_t radius) {
                return sim::orders::any_unit_inside_radius(
                    seat, point, radius, match(context).status.pictures
                );
            };
        const auto& seat = active.game.players[active.game.periodic_seat];
        netgame::match_status::net_mark_units_to_draw(
            active.env.map,
            *player_info(owner, seat.player_info),
            active.rules,
            active.sight.buffers,
            sight
        );
    };
    services.refresh_map = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (ref != 1 || !active.battle_map)
            records::not_implemented("battle map");
        active.sight.arm_object(owner, active.battle_map->blink);
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
