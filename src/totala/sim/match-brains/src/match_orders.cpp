// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders a Total Annihilation brain gives through its computer player or match.
#include "oa/sim/match_brains/detail/match_seat_hooks.hpp"
#include "oa/sim/brains/detail/profile_lines.hpp"
#include "oa/sim/match_brains/detail/match_internal.hpp"
#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/brains/classic.hpp"

#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/mission_types.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/sim/ground_orders/goals.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/attack_orders.hpp"

#include <algorithm>
#include <span>
#include <string_view>

namespace oa::sim::brains {
namespace {

bool lists_type(const uint16_t* runs, uint32_t length, uint16_t builder, uint16_t want) noexcept {
    if (!runs)
        return false;
    const auto entries = build_run({runs, length}, builder);
    return std::find(entries.begin(), entries.end(), want) != entries.end();
}

bool can_build(void* context, uint16_t slot, uint16_t type) {
    auto& seat = *static_cast<Seat*>(context);
    const auto* world = seat_world(seat);
    const auto* unit = world ? oa::world_unit_at(world, slot) : nullptr;
    if (!unit || !unit->type_index || !type)
        return false;
    const uint16_t builder = unit->type_index;
    if (!seat.match) {
        return world->unit_defs && builder < world->unit_def_count &&
               type < world->unit_def_count &&
               (world->unit_defs[builder].flags & OA_UNIT_DEF_FLAG_BUILDER) != 0 &&
               lists_type(
                   seat.binding->calls.build_runs,
                   seat.binding->calls.build_run_length,
                   builder,
                   type
               );
    }
    const auto* players = sim::ai::match_computer_players(*seat.match);
    if (!players || !players->types || builder >= players->type_count ||
        type >= players->type_count ||
        (players->types[builder].flags & OA_UNIT_DEF_FLAG_BUILDER) == 0)
        return false;
    return lists_type(players->build_list_runs, players->build_list_run_length, builder, type) ||
           lists_type(players->build_menu_runs, players->build_menu_run_length, builder, type);
}

/// Records an order the shadow does not play and reports it given.
bool note_refused(Seat& seat, const char* name, uint16_t slot) noexcept {
    if (seat.binding->calls.refuse == nullptr)
        return false;
    seat.binding->calls.refuse(&seat.binding->calls.host, name, slot);
    return true;
}

void log_point_order(
    Seat& seat, const char* name, uint16_t slot, const sim::ground_orders::Point& point, bool queued
) noexcept {
    const int64_t numbers[] = {
        static_cast<int64_t>(slot),
        static_cast<int64_t>(point[0]),
        static_cast<int64_t>(point[1]),
        static_cast<int64_t>(point[2]),
        queued ? int64_t{1} : int64_t{0},
    };
    log_order(seat, name, numbers, 5);
}

void log_target_order(
    Seat& seat, const char* name, uint16_t slot, uint16_t target, bool queued
) noexcept {
    const int64_t numbers[] = {
        static_cast<int64_t>(slot),
        static_cast<int64_t>(target),
        queued ? int64_t{1} : int64_t{0},
    };
    log_order(seat, name, numbers, 3);
}

void log_slot_order(Seat& seat, const char* name, uint16_t slot) noexcept {
    const int64_t number = static_cast<int64_t>(slot);
    log_order(seat, name, &number, 1);
}

bool play_order(void* context, const PlayedOrder* request) {
    auto& seat = *static_cast<Seat*>(context);
    auto& calls = seat.binding->calls;
    auto& host = calls.host;
    const std::string_view name = request->name;
    const auto slot = request->slot;
    const auto target = static_cast<uint16_t>(request->target);
    const auto type = static_cast<uint16_t>(request->type);
    const auto value = request->number;
    const bool queued = request->queued;
    const oa::FixedVec3 at{request->x, request->y, request->z};
    sim::ground_orders::Point point{at.x, at.y, at.z};
    if (name == "move" && host.order_move)
        return host.order_move(host.context, slot, &at, queued);
    if (name == "patrol" && host.order_patrol)
        return host.order_patrol(host.context, slot, &at, queued);
    if (name == "attack") {
        if (!queued && host.order_attack)
            return host.order_attack(host.context, slot, target);
        if (queued && calls.attack_queued)
            return calls.attack_queued(&host, slot, target);
    }
    if (name == "attack_point" && host.order_attack_point)
        return host.order_attack_point(host.context, slot, &at);
    if (name == "build") {
        if (!value && !queued && host.order_build)
            return host.order_build(host.context, slot, type, &at);
        if ((value || queued) && calls.build_shaped)
            return calls.build_shaped(&host, slot, type, &at, queued, value);
    }
    if (name == "queue" && host.order_factory)
        return host.order_factory(host.context, slot, type, value);
    if (name == "activate" && host.set_active) {
        host.set_active(host.context, slot, request->flag);
        return true;
    }
    if (!seat.match)
        return false;
    auto& match = *seat.match;
    if (name == "move")
        return !match.order_refused(match.issue_ground_move(slot, point, queued));
    if (name == "patrol")
        return !match.order_refused(match.issue_patrol(slot, point, queued));
    if (name == "attack")
        return match.issue_attack_command(slot, target, queued, nullptr);
    if (name == "attack_point") {
        const oa::World& world = match.state();
        const oa::Unit* actor = oa::world_unit_at(&world, slot);
        if (actor == nullptr)
            return false;
        const auto order = sim::gameplay_input::unit_order(
            world, sim::gameplay_input::OrderCommand::attack, *actor, nullptr, &at, {}
        );
        const uint8_t kind =
            data::mission_types::index_for_name(sim::gameplay_input::unit_order_name(order));
        if (kind == data::mission_types::unknown_mission)
            return false;
        return !match.order_refused(
            match.issue_order(slot, kind, false, 0, &point, 0, 0, "attack_ground")
        );
    }

    if (name == "build")
        return !match.order_refused(
            match.issue_mobile_build(slot, type, point, queued, static_cast<uint8_t>(value))
        );
    if (name == "queue") {
        match.queue_factory_build(slot, type, value);
        return true;
    }
    if (name == "activate") {
        match.toggle_activation(slot, OA_UNIT_STATE_ACTIVE);
        return true;
    }
    if (name == "move_order" || name == "fire_order") {
        const bool fire = name == "fire_order";
        log_standing_order(seat, slot, fire, value);
        const auto kind = fire ? match_runtime::standing_fire_order_kind
                               : match_runtime::standing_move_order_kind;
        return !match.order_refused(match.issue_state_order(slot, kind, value));
    }
    if (note_refused(seat, request->name, slot))
        return true;
    if (request->has_point)
        log_point_order(seat, request->name, slot, point, queued);
    else if (request->target >= 0)
        log_target_order(seat, request->name, slot, target, queued);
    else if (name == "requeue" || name == "stockpile") {
        const int64_t numbers[]{
            slot, name == "requeue" ? request->type : request->weapon_slot, value
        };
        log_order(seat, request->name, numbers, 3);
    } else if (name == "cloak") {
        const int64_t numbers[]{slot, request->flag};
        log_order(seat, "cloak", numbers, 2);
    } else
        log_slot_order(seat, request->name, slot);
    if (name == "attack_ground")
        return match.issue_attack_ground(slot, point, queued) != nullptr;
    if (name == "dgun") {
        uint16_t aimed_slot = 0;
        if (request->target >= 0) {
            aimed_slot = target;
            const auto* aimed = oa::world_unit_at(&match.state(), target);
            if (!aimed)
                return false;
            point = {aimed->position.x, aimed->position.y, aimed->position.z};
        }
        return !match.order_refused(match.issue_attack_special(slot, point, queued, aimed_slot));
    }
    if (name == "guard")
        return !match.order_refused(match.issue_guard(slot, target, queued));
    if (name == "repair")
        return !match.order_refused(match.issue_repair(slot, target, queued));
    if (name == "help")
        return !match.order_refused(match.issue_help_build(slot, target, queued));
    if (name == "capture")
        return !match.order_refused(match.issue_capture(slot, target, queued));
    if (name == "load")
        return !match.order_refused(match.issue_load(slot, target, queued));
    if (name == "unload")
        return !match.order_refused(match.issue_unload(slot, point, queued));
    if (name == "reclaim" && !request->has_point)
        return !match.order_refused(match.issue_reclaim(slot, target, queued));

    if (name == "reclaim")
        return !match.order_refused(match.issue_feature_reclaim(slot, point, queued));
    if (name == "requeue") {
        const auto kind = data::mission_types::index_for_name("BuildingBuild");
        if (kind == data::mission_types::unknown_mission)
            return false;
        match.change_queued_count(slot, kind, type, value);
        return true;
    }
    if (name == "stop")
        return !match.order_refused(match.issue_stop(slot));
    if (name == "cloak")
        return !match.order_refused(match.issue_cloak(slot, request->flag));
    if (name == "stockpile")
        return !match.order_refused(match.issue_build_weapon(slot, request->weapon_slot, value));
    if (name == "self_destruct") {
        match.toggle_self_destruct(std::span<const uint16_t>(&slot, 1));
        return true;
    }
    return false;
}

bool activation_already(void* context, uint16_t slot, bool want) {
    auto& seat = *static_cast<Seat*>(context);
    const oa::World* world =
        seat.match != nullptr ? &seat.match->state() : seat.binding->calls.host.world;
    if (world == nullptr)
        return false;
    const oa::Unit* unit = oa::world_unit_at(world, slot);
    if (unit == nullptr)
        return false;
    // A metal maker that rests until its player's store has room is switched on.
    const bool active = (unit->state_flags & OA_UNIT_STATE_ACTIVE) != 0 ||
                        (seat.match != nullptr && seat.match->metal_maker_resting(slot));
    if (active == want && seat.binding->calls.host.set_active != nullptr) {
        try {
            seat.binding->calls.host.set_active(seat.binding->calls.host.context, slot, want);
        } catch (...) {
        }
    }
    return active == want;
}

bool write_stance(void* context, uint16_t slot, int32_t move, int32_t fire) {
    auto& seat = *static_cast<Seat*>(context);
    if (seat.binding->calls.write_stance) {
        seat.binding->calls.write_stance(&seat.binding->calls.host, slot, move, fire);
        return true;
    }
    auto* actor = oa::world_unit_at(seat_world(seat), slot);
    if (!actor)
        return false;
    if (move >= 0) {
        actor->flags = (actor->flags & ~OA_UNIT_FLAG_MOVE_ORDER_MASK) |
                       (static_cast<uint32_t>(move) << OA_UNIT_FLAG_MOVE_ORDER_SHIFT);
    }
    if (fire >= 0) {
        actor->flags = (actor->flags & ~OA_UNIT_FLAG_FIRE_ORDER_MASK) |
                       (static_cast<uint32_t>(fire) << OA_UNIT_FLAG_FIRE_ORDER_SHIFT);
    }

    return true;
}
} // namespace

void bind_match_orders(SeatHooks& hooks) noexcept {
    hooks.can_build = can_build;
    hooks.play_order = play_order;
    hooks.activation_already = activation_already;
    hooks.write_stance = write_stance;
    hooks.classic_stance = [](void* context, bool granted) {
        const auto& seat = *static_cast<Seat*>(context);
        return seat.match ? seat_is_classic(*seat.match, seat.player) : granted;
    };
    hooks.records_refusals = [](void* context) {
        return static_cast<Seat*>(context)->binding->calls.refuse != nullptr;
    };
    hooks.record_refusal = [](void* context, const char* name, uint16_t slot) {
        auto& calls = static_cast<Seat*>(context)->binding->calls;
        calls.refuse(&calls.host, name, slot);
    };
}
} // namespace oa::sim::brains
