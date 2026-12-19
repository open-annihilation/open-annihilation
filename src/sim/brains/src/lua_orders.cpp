// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One function gives every order. A refusal is counted and returned; it is
// never raised. The match call is the same one a click or the built-in
// player uses, and it runs in the next tick's unit sweep.
#include "orders.hpp"

#include "definitions.hpp"
#include "handles_internal.hpp"

#include "oa/sim/brains/classic.hpp"

#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/mission_types.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/sim/ground_orders/goals.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/attack_orders.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

namespace oa::sim::brains {
namespace {

constexpr uint64_t order_charge = 64;

/// Why `give_order` stopped before the match, or that the actor may be ordered.
enum class ActorGate : uint8_t { ok, dead, not_own };

struct PointAsk {
    sim::ground_orders::Point point{};
    bool queued{};
};

struct TargetAsk {
    uint16_t target{};
    bool queued{};
};

struct BuildAsk {
    uint16_t type{};
    sim::ground_orders::Point point{};
    bool queued{};
    uint8_t facing{};
};

/// A build named by text, for a game that plays the order itself.
struct NamedBuild {
    const char* name{};
    sim::ground_orders::Point point{};
    bool queued{};
    uint8_t facing{};
};

struct CountAsk {
    uint16_t type{};
    int32_t count{};
};

/// A count change a game that plays orders resolves by the type's name.
struct NamedCount {
    const char* order{};
    const char* name{};
    int32_t count{};
};

struct StockpileAsk {
    int32_t weapon_slot{};
    int32_t count{};
};

struct SpecialAsk {
    sim::ground_orders::Point point{};
    uint16_t target{};
    bool queued{};
    bool aimed{};
};

using Engine = bool (*)(Seat& seat, uint16_t slot, void* context);

/// What one order needs. `skip`, when it returns true, is not an order.
struct Give {
    UnitRef actor{};
    const UnitRef* target{};
    bool check_type{};
    uint16_t type{};
    bool (*skip)(Seat& seat, uint16_t slot, void* context){};
    Engine engine{};
    void* context{};
};

void count(Seat& seat, uint32_t OrderTally::* field) noexcept {
    ++(seat.turn_orders.*field);
    ++(seat.match_orders.*field);
}

ActorGate actor_gate(const Seat& seat, UnitRef actor) noexcept {
    if (seat.match == nullptr) {
        if (!unit_current_for_seat(seat, actor))
            return ActorGate::dead;
        if (!seat_owns(seat, actor))
            return ActorGate::not_own;
        return ActorGate::ok;
    }
    if (!unit_current(*seat.match, actor))
        return ActorGate::dead;
    if (!seat_owns(seat, actor))
        return ActorGate::not_own;
    return ActorGate::ok;
}

bool refuse_actor(Seat& seat, UnitRef actor) noexcept {
    const ActorGate gate = actor_gate(seat, actor);
    if (gate == ActorGate::ok)
        return false;
    count(seat, gate == ActorGate::dead ? &OrderTally::dead : &OrderTally::not_own);
    return true;
}

/// A target the seat may name: its own live unit, a live unit under full
/// awareness, or one `seat_may_see` allows.
bool target_readable(const Seat& seat, UnitRef ref) noexcept {
    if (seat.match == nullptr) {
        if (seat.calls.host.world == nullptr && seat.calls.read_unit != nullptr &&
            seat.calls.play_order != nullptr) {
            ListedUnit listed{};
            bool read = false;
            try {
                read = seat.calls.read_unit(
                    const_cast<oa::sim::ai::ComputerHost*>(&seat.calls.host), ref.slot, &listed
                );
            } catch (...) {
                read = false;
            }
            return read && listed.alive;
        }
        if (!unit_current_for_seat(seat, ref))
            return false;
        if (seat_owns(seat, ref))
            return true;
        if (seat.full_awareness)
            return true;
        return seat_may_see != nullptr && seat_may_see(seat, ref);
    }
    if (!unit_current(*seat.match, ref))
        return false;
    if (seat_owns(seat, ref))
        return true;
    if (seat.full_awareness)
        return true;
    return seat_may_see != nullptr && seat_may_see(seat, ref);
}

/// The builder's computer-player list, walked the way `game.build_list` walks it.
bool type_on_build_list(match_runtime::Match& match, uint16_t builder, uint16_t want) noexcept {
    sim::ai::ComputerPlayers* players = sim::ai::match_computer_players(match);
    if (players == nullptr || players->types == nullptr || players->build_list_runs == nullptr)
        return false;
    if (builder == 0 || builder >= players->type_count || want == 0 || want >= players->type_count)
        return false;
    if ((players->types[builder].flags & OA_UNIT_DEF_FLAG_BUILDER) == 0)
        return false;
    const uint16_t* run = players->build_list_runs;
    const uint16_t* const end = run + players->build_list_run_length;
    for (uint32_t type_index = 0; type_index < players->type_count && run < end; ++type_index) {
        const uint32_t listed = *run++;
        const auto present = static_cast<uint32_t>(end - run);
        const uint32_t length = listed < present ? listed : present;
        if (type_index == builder) {
            for (uint32_t entry = 0; entry < length; ++entry) {
                if (run[entry] == want)
                    return true;
            }
            return false;
        }
        run += length;
    }
    return false;
}

/// The builder's players' menu, walked the way `game.build_menu` walks it.
bool type_on_build_menu(match_runtime::Match& match, uint16_t builder, uint16_t want) noexcept {
    sim::ai::ComputerPlayers* players = sim::ai::match_computer_players(match);
    if (players == nullptr || players->types == nullptr || players->build_menu_runs == nullptr)
        return false;
    if (builder == 0 || builder >= players->type_count || want == 0 || want >= players->type_count)
        return false;
    if ((players->types[builder].flags & OA_UNIT_DEF_FLAG_BUILDER) == 0)
        return false;
    const uint16_t* run = players->build_menu_runs;
    const uint16_t* const end = run + players->build_menu_run_length;
    for (uint32_t type_index = 0; type_index < players->type_count && run < end; ++type_index) {
        const uint32_t listed = *run++;
        const auto present = static_cast<uint32_t>(end - run);
        const uint32_t length = listed < present ? listed : present;
        if (type_index == builder) {
            for (uint32_t entry = 0; entry < length; ++entry) {
                if (run[entry] == want)
                    return true;
            }
            return false;
        }
        run += length;
    }
    return false;
}

/// A builder's list on a seat that has no match, walked the way `collect_run_ids` walks it.
bool type_on_host_list(const Seat& seat, uint16_t slot, uint16_t want) noexcept {
    const oa::World* world = seat.calls.host.world;
    const uint16_t* runs = seat.calls.build_runs;
    if (world == nullptr || world->unit_defs == nullptr || runs == nullptr)
        return false;
    const oa::Unit* unit = oa::world_unit_at(world, slot);
    if (unit == nullptr)
        return false;
    const uint16_t builder = unit->type_index;
    if (builder == 0 || builder >= world->unit_def_count || want == 0 ||
        want >= world->unit_def_count)
        return false;
    if ((world->unit_defs[builder].flags & OA_UNIT_DEF_FLAG_BUILDER) == 0)
        return false;
    const uint16_t* run = runs;
    const uint16_t* const end = run + seat.calls.build_run_length;
    for (uint32_t type_index = 0; type_index < world->unit_def_count && run < end; ++type_index) {
        const uint32_t listed = *run++;
        const auto present = static_cast<uint32_t>(end - run);
        const uint32_t length = listed < present ? listed : present;
        if (type_index == builder) {
            for (uint32_t entry = 0; entry < length; ++entry) {
                if (run[entry] == want)
                    return true;
            }
            return false;
        }
        run += length;
    }
    return false;
}

/// Gives one order. A replay seat is refused before any check,
/// as `replay`. Otherwise the first failing check wins: dead, not owned, the
/// turn's limit, the target, the type, then the match. A match refusal, a
/// null, a false or an exception is `by_engine`. This does not charge.
bool give_order(Seat& seat, const Give& give) {
    if (seat.replay_seat) {
        count(seat, &OrderTally::replay);
        return false;
    }
    if (refuse_actor(seat, give.actor))
        return false;
    if (give.skip != nullptr && give.skip(seat, give.actor.slot, give.context))
        return true;
    if (seat.orders_this_turn >= max_orders_per_turn) {
        count(seat, &OrderTally::over_limit);
        return false;
    }
    if (give.target != nullptr && !target_readable(seat, *give.target)) {
        count(seat, &OrderTally::not_seen);
        return false;
    }
    // A game that plays the order decides whether the type can be built.
    if (give.check_type && seat.calls.play_order == nullptr) {
        bool listed = false;
        if (seat.match != nullptr) {
            const oa::Unit* unit = oa::world_unit_at(&seat.match->state(), give.actor.slot);
            const uint16_t builder = unit != nullptr ? unit->type_index : static_cast<uint16_t>(0);
            listed = type_on_build_list(*seat.match, builder, give.type) ||
                     type_on_build_menu(*seat.match, builder, give.type);
        } else {
            listed = type_on_host_list(seat, give.actor.slot, give.type);
        }
        if (!listed) {
            count(seat, &OrderTally::not_buildable);
            return false;
        }
    }
    ++seat.orders_this_turn;
    bool accepted = false;
    try {
        accepted = give.engine != nullptr && give.engine(seat, give.actor.slot, give.context);
    } catch (...) {
        accepted = false;
    }
    count(seat, accepted ? &OrderTally::given : &OrderTally::by_engine);
    return accepted;
}

int finish(lua_State* state, bool given) {
    lua_pushboolean(state, given ? 1 : 0);
    return 1;
}

bool read_flag(lua_State* state, int index, const char* method, bool* queued) {
    if (lua_isnoneornil(state, index)) {
        *queued = false;
        return true;
    }
    if (lua_type(state, index) != LUA_TBOOLEAN) {
        luaL_error(state, "%s expects true or false", method);
        return false;
    }
    *queued = lua_toboolean(state, index) != 0;
    return true;
}

bool read_facing(lua_State* state, int index, const char* method, uint8_t* facing) {
    if (lua_isnoneornil(state, index)) {
        *facing = 0;
        return true;
    }
    if (lua_isinteger(state, index) == 0) {
        luaL_error(state, "%s expects a facing from 0 to 3", method);
        return false;
    }
    const lua_Integer value = lua_tointeger(state, index);
    if (value < 0 || value > 3) {
        luaL_error(state, "%s expects a facing from 0 to 3", method);
        return false;
    }
    *facing = static_cast<uint8_t>(value);
    return true;
}

bool read_required_bool(lua_State* state, int index, const char* method, bool* out) {
    if (lua_type(state, index) != LUA_TBOOLEAN) {
        luaL_error(state, "%s expects true or false", method);
        return false;
    }
    *out = lua_toboolean(state, index) != 0;
    return true;
}

Seat* charged_seat(lua_State* state, const char* method) {
    script_host::charge_work(state, order_charge);
    Seat* seat = seat_of(state);
    if (seat == nullptr)
        luaL_error(state, "%s has no seat", method);
    return seat;
}

sim::ground_orders::Point point_from(const oa::FixedVec3& at) noexcept {
    return {at.x, at.y, at.z};
}

oa::FixedVec3 fixed_at(const sim::ground_orders::Point& point) noexcept {
    return {point[0], point[1], point[2]};
}

/// Hands the order to the game when the game plays orders itself.
///
/// Null when this seat still uses the match. A thrown callback is a refusal.
std::optional<bool> played_by_game(Seat& seat, const PlayedOrder& order) {
    if (seat.calls.play_order == nullptr)
        return std::nullopt;
    try {
        return seat.calls.play_order(&seat.calls.host, &order);
    } catch (...) {
        return false;
    }
}

PlayedOrder played_named(const char* name, uint16_t slot) {
    PlayedOrder order{};
    order.name = name;
    order.slot = slot;
    return order;
}

PlayedOrder played_point(const char* name, uint16_t slot, const sim::ground_orders::Point& point) {
    PlayedOrder order = played_named(name, slot);
    order.x = point[0];
    order.y = point[1];
    order.z = point[2];
    order.has_point = true;
    return order;
}

PlayedOrder played_target(const char* name, uint16_t slot, uint16_t target) {
    PlayedOrder order = played_named(name, slot);
    order.target = static_cast<int32_t>(target);
    return order;
}

/// Records an order the shadow does not play and reports it given.
bool note_refused(Seat& seat, const char* name, uint16_t slot) noexcept {
    if (seat.calls.refuse == nullptr)
        return false;
    seat.calls.refuse(&seat.calls.host, name, slot);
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

bool engine_move(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const PointAsk*>(context);
    if (const auto played = played_by_game(seat, played_point("move", slot, ask->point)))
        return *played;
    if (seat.calls.host.order_move != nullptr) {
        const oa::FixedVec3 at = fixed_at(ask->point);
        return seat.calls.host.order_move(seat.calls.host.context, slot, &at, ask->queued);
    }
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_ground_move(slot, ask->point, ask->queued));
}

bool engine_patrol(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const PointAsk*>(context);
    if (const auto played = played_by_game(seat, played_point("patrol", slot, ask->point)))
        return *played;
    if (seat.calls.host.order_patrol != nullptr) {
        const oa::FixedVec3 at = fixed_at(ask->point);
        return seat.calls.host.order_patrol(seat.calls.host.context, slot, &at, ask->queued);
    }
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_patrol(slot, ask->point, ask->queued));
}

bool engine_attack(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("attack", slot, ask->target)))
        return *played;
    if (!ask->queued && seat.calls.host.order_attack != nullptr)
        return seat.calls.host.order_attack(seat.calls.host.context, slot, ask->target);
    if (ask->queued && seat.calls.attack_queued != nullptr)
        return seat.calls.attack_queued(&seat.calls.host, slot, ask->target);
    match_runtime::Match& match = *seat.match;
    return match.issue_attack_command(slot, ask->target, ask->queued, nullptr);
}

bool engine_attack_ground(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const PointAsk*>(context);
    if (const auto played = played_by_game(seat, played_point("attack_ground", slot, asked->point)))
        return *played;
    if (note_refused(seat, "attack_ground", slot))
        return true;
    const auto* ask = static_cast<const PointAsk*>(context);
    log_point_order(seat, "attack_ground", slot, ask->point, ask->queued);
    match_runtime::Match& match = *seat.match;
    return match.issue_attack_ground(slot, ask->point, ask->queued) != nullptr;
}

/// The built-in player's attack on a point: the Attack command over open
/// ground, unqueued. False when no order kind resolves.
bool engine_attack_point(Seat& seat, uint16_t slot, void* context) {
    const auto* at = static_cast<const oa::FixedVec3*>(context);
    PlayedOrder asked = played_named("attack_point", slot);
    asked.x = at->x;
    asked.y = at->y;
    asked.z = at->z;
    asked.has_point = true;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (seat.calls.host.order_attack_point != nullptr)
        return seat.calls.host.order_attack_point(seat.calls.host.context, slot, at);
    match_runtime::Match& match = *seat.match;
    const oa::World& world = match.state();
    const oa::Unit* actor = oa::world_unit_at(&world, slot);
    if (actor == nullptr)
        return false;
    const auto order = sim::gameplay_input::unit_order(
        world, sim::gameplay_input::OrderCommand::attack, *actor, nullptr, at, {}
    );
    const uint8_t kind =
        data::mission_types::index_for_name(sim::gameplay_input::unit_order_name(order));
    if (kind == data::mission_types::unknown_mission)
        return false;
    const sim::ground_orders::Point point = point_from(*at);
    return !match.order_refused(
        match.issue_order(slot, kind, false, 0, &point, 0, 0, "attack_ground")
    );
}

bool engine_dgun(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const SpecialAsk*>(context);
    PlayedOrder asked = ask->aimed ? played_target("dgun", slot, ask->target)
                                   : played_point("dgun", slot, ask->point);
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (note_refused(seat, "dgun", slot))
        return true;
    if (ask->aimed)
        log_target_order(seat, "dgun", slot, ask->target, ask->queued);
    else
        log_point_order(seat, "dgun", slot, ask->point, ask->queued);
    match_runtime::Match& match = *seat.match;
    sim::ground_orders::Point point = ask->point;
    uint16_t target = 0;
    if (ask->aimed) {
        target = ask->target;
        const oa::Unit* aimed = oa::world_unit_at(&match.state(), target);
        if (aimed == nullptr)
            return false;
        point = point_from(aimed->position);
    }
    return !match.order_refused(match.issue_attack_special(slot, point, ask->queued, target));
}

bool engine_guard(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("guard", slot, asked->target)))
        return *played;
    if (note_refused(seat, "guard", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "guard", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_guard(slot, ask->target, ask->queued));
}

bool engine_repair(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("repair", slot, asked->target)))
        return *played;
    if (note_refused(seat, "repair", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "repair", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_repair(slot, ask->target, ask->queued));
}

bool engine_help(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("help", slot, asked->target)))
        return *played;
    if (note_refused(seat, "help", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "help", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_help_build(slot, ask->target, ask->queued));
}

bool engine_capture(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("capture", slot, asked->target)))
        return *played;
    if (note_refused(seat, "capture", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "capture", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_capture(slot, ask->target, ask->queued));
}

bool engine_load(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("load", slot, asked->target)))
        return *played;
    if (note_refused(seat, "load", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "load", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_load(slot, ask->target, ask->queued));
}

bool engine_unload(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const PointAsk*>(context);
    if (const auto played = played_by_game(seat, played_point("unload", slot, asked->point)))
        return *played;
    if (note_refused(seat, "unload", slot))
        return true;
    const auto* ask = static_cast<const PointAsk*>(context);
    log_point_order(seat, "unload", slot, ask->point, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_unload(slot, ask->point, ask->queued));
}

bool engine_reclaim_unit(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const TargetAsk*>(context);
    if (const auto played = played_by_game(seat, played_target("reclaim", slot, asked->target)))
        return *played;
    if (note_refused(seat, "reclaim", slot))
        return true;
    const auto* ask = static_cast<const TargetAsk*>(context);
    log_target_order(seat, "reclaim", slot, ask->target, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_reclaim(slot, ask->target, ask->queued));
}

bool engine_reclaim_point(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const PointAsk*>(context);
    if (const auto played = played_by_game(seat, played_point("reclaim", slot, asked->point)))
        return *played;
    if (note_refused(seat, "reclaim", slot))
        return true;
    const auto* ask = static_cast<const PointAsk*>(context);
    log_point_order(seat, "reclaim", slot, ask->point, ask->queued);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_feature_reclaim(slot, ask->point, ask->queued));
}

bool engine_named_build(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const NamedBuild*>(context);
    PlayedOrder asked = played_point("build", slot, ask->point);
    asked.detail = ask->name;
    asked.number = static_cast<int32_t>(ask->facing);
    if (const auto played = played_by_game(seat, asked))
        return *played;
    return false;
}

bool engine_build(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const BuildAsk*>(context);
    PlayedOrder asked = played_point("build", slot, ask->point);
    asked.type = static_cast<int32_t>(ask->type);
    asked.number = static_cast<int32_t>(ask->facing);
    if (const auto played = played_by_game(seat, asked))
        return *played;
    const oa::FixedVec3 at = fixed_at(ask->point);
    if (ask->facing == 0 && !ask->queued && seat.calls.host.order_build != nullptr)
        return seat.calls.host.order_build(seat.calls.host.context, slot, ask->type, &at);
    if ((ask->facing != 0 || ask->queued) && seat.calls.build_shaped != nullptr) {
        return seat.calls.build_shaped(
            &seat.calls.host, slot, ask->type, &at, ask->queued, static_cast<int32_t>(ask->facing)
        );
    }
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(
        match.issue_mobile_build(slot, ask->type, ask->point, ask->queued, ask->facing)
    );
}

bool engine_queue(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const CountAsk*>(context);
    PlayedOrder asked = played_named("queue", slot);
    asked.type = static_cast<int32_t>(ask->type);
    asked.number = ask->count;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (seat.calls.host.order_factory != nullptr) {
        return seat.calls.host.order_factory(seat.calls.host.context, slot, ask->type, ask->count);
    }
    match_runtime::Match& match = *seat.match;
    match.queue_factory_build(slot, ask->type, ask->count);
    return true;
}

bool engine_named_count(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const NamedCount*>(context);
    PlayedOrder asked = played_named(ask->order, slot);
    asked.detail = ask->name;
    asked.number = ask->count;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    return false;
}

bool engine_requeue(Seat& seat, uint16_t slot, void* context) {
    const auto* asked = static_cast<const CountAsk*>(context);
    PlayedOrder order = played_named("requeue", slot);
    order.type = static_cast<int32_t>(asked->type);
    order.number = asked->count;
    if (const auto played = played_by_game(seat, order))
        return *played;
    if (note_refused(seat, "requeue", slot))
        return true;
    const auto* ask = static_cast<const CountAsk*>(context);
    const int64_t numbers[] = {
        static_cast<int64_t>(slot),
        static_cast<int64_t>(ask->type),
        static_cast<int64_t>(ask->count),
    };
    log_order(seat, "requeue", numbers, 3);
    match_runtime::Match& match = *seat.match;
    const uint8_t kind = data::mission_types::index_for_name("BuildingBuild");
    if (kind == data::mission_types::unknown_mission)
        return false;
    match.change_queued_count(slot, kind, ask->type, ask->count);
    return true;
}

bool engine_stop(Seat& seat, uint16_t slot, void*) {
    if (const auto played = played_by_game(seat, played_named("stop", slot)))
        return *played;
    if (note_refused(seat, "stop", slot))
        return true;
    log_slot_order(seat, "stop", slot);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_stop(slot));
}

bool engine_on(Seat& seat, uint16_t slot, void* context) {
    const auto* want = static_cast<const bool*>(context);
    PlayedOrder asked = played_named("activate", slot);
    asked.flag = *want;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (seat.calls.host.set_active != nullptr) {
        seat.calls.host.set_active(seat.calls.host.context, slot, *want);
        return true;
    }
    match_runtime::Match& match = *seat.match;
    match.toggle_activation(slot, OA_UNIT_STATE_ACTIVE);
    return true;
}

bool engine_cloak(Seat& seat, uint16_t slot, void* context) {
    const auto* want = static_cast<const bool*>(context);
    PlayedOrder asked = played_named("cloak", slot);
    asked.flag = *want;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (note_refused(seat, "cloak", slot))
        return true;
    const auto* on = static_cast<const bool*>(context);
    const int64_t numbers[] = {static_cast<int64_t>(slot), *on ? int64_t{1} : int64_t{0}};
    log_order(seat, "cloak", numbers, 2);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_cloak(slot, *on));
}

bool engine_stockpile(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const StockpileAsk*>(context);
    PlayedOrder asked = played_named("stockpile", slot);
    asked.number = ask->count;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (note_refused(seat, "stockpile", slot))
        return true;
    const int64_t numbers[] = {
        static_cast<int64_t>(slot),
        static_cast<int64_t>(ask->weapon_slot),
        static_cast<int64_t>(ask->count),
    };
    log_order(seat, "stockpile", numbers, 3);
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(match.issue_build_weapon(slot, ask->weapon_slot, ask->count));
}

bool engine_destruct(Seat& seat, uint16_t slot, void*) {
    if (const auto played = played_by_game(seat, played_named("self_destruct", slot)))
        return *played;
    if (note_refused(seat, "self_destruct", slot))
        return true;
    log_slot_order(seat, "self_destruct", slot);
    match_runtime::Match& match = *seat.match;
    const uint16_t unit = slot;
    match.toggle_self_destruct(std::span<const uint16_t>(&unit, 1));
    return true;
}

bool engine_state(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const CountAsk*>(context);
    const char* name = "stance";
    if (ask->type == sim::match_runtime::standing_move_order_kind)
        name = "move_order";
    else if (ask->type == sim::match_runtime::standing_fire_order_kind)
        name = "fire_order";
    PlayedOrder asked = played_named(name, slot);
    asked.number = ask->count;
    if (const auto played = played_by_game(seat, asked))
        return *played;
    if (ask->type == sim::match_runtime::standing_move_order_kind)
        log_standing_order(seat, slot, false, ask->count);
    else if (ask->type == sim::match_runtime::standing_fire_order_kind)
        log_standing_order(seat, slot, true, ask->count);
    else {
        const int64_t numbers[] = {
            static_cast<int64_t>(slot),
            static_cast<int64_t>(ask->type),
            static_cast<int64_t>(ask->count),
        };
        log_order(seat, "state", numbers, 3);
    }
    match_runtime::Match& match = *seat.match;
    return !match.order_refused(
        match.issue_state_order(slot, static_cast<uint8_t>(ask->type), ask->count)
    );
}

/// True when the active bit is already the value `on` asks for, so `on` is not an order.
///
/// The host is still told. An absolute host leaves the bit as it is, so the
/// call is not a second order and does not flip the unit.
bool activation_already(Seat& seat, uint16_t slot, void* context) {
    const auto* want = static_cast<const bool*>(context);
    const oa::World* world = seat.match != nullptr ? &seat.match->state() : seat.calls.host.world;
    if (world == nullptr)
        return false;
    const oa::Unit* unit = oa::world_unit_at(world, slot);
    if (unit == nullptr)
        return false;
    const bool active = (unit->state_flags & OA_UNIT_STATE_ACTIVE) != 0;
    if (active == *want && seat.calls.host.set_active != nullptr) {
        try {
            seat.calls.host.set_active(seat.calls.host.context, slot, *want);
        } catch (...) {
        }
    }
    return active == *want;
}

int give_point(lua_State* state, const char* method, Engine engine) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    oa::FixedVec3 at{};
    if (!read_position(state, 2, method, &at))
        return 0;
    bool queued = false;
    if (!read_flag(state, 3, method, &queued))
        return 0;
    Seat* seat = charged_seat(state, method);
    PointAsk ask{point_from(at), queued};
    Give give;
    give.actor = actor;
    give.engine = engine;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int give_target(lua_State* state, const char* method, Engine engine) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    UnitRef target{};
    if (check_unit(state, 2, method, &target) != 0)
        return 0;
    bool queued = false;
    if (!read_flag(state, 3, method, &queued))
        return 0;
    Seat* seat = charged_seat(state, method);
    TargetAsk ask{target.slot, queued};
    Give give;
    give.actor = actor;
    give.target = &target;
    give.engine = engine;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

struct NumberAsk {
    const char* name{};
    int32_t number{};
};

struct EitherAsk {
    const char* name{};
    sim::ground_orders::Point point{};
    uint16_t target{};
    bool aimed{};
    bool has_point{};
    int32_t number{};
};

bool engine_number(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const NumberAsk*>(context);
    PlayedOrder order = played_named(ask->name, slot);
    order.number = ask->number;
    if (const auto played = played_by_game(seat, order))
        return *played;
    return false;
}

bool engine_either(Seat& seat, uint16_t slot, void* context) {
    const auto* ask = static_cast<const EitherAsk*>(context);
    PlayedOrder order = played_named(ask->name, slot);
    if (ask->aimed)
        order.target = static_cast<int32_t>(ask->target);
    if (ask->has_point) {
        order.x = ask->point[0];
        order.y = ask->point[1];
        order.z = ask->point[2];
        order.has_point = true;
    }
    order.number = ask->number;
    if (const auto played = played_by_game(seat, order))
        return *played;
    return false;
}

extern "C" {

int method_move(lua_State* state) {
    return give_point(state, "move", engine_move);
}

int method_patrol(lua_State* state) {
    return give_point(state, "patrol", engine_patrol);
}

int method_attack(lua_State* state) {
    return give_target(state, "attack", engine_attack);
}

int method_attack_ground(lua_State* state) {
    return give_point(state, "attack_ground", engine_attack_ground);
}

int method_attack_point(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "attack_point", &actor) != 0)
        return 0;
    oa::FixedVec3 at{};
    if (!read_position(state, 2, "attack_point", &at))
        return 0;
    Seat* seat = charged_seat(state, "attack_point");
    Give give;
    give.actor = actor;
    give.engine = engine_attack_point;
    give.context = &at;
    return finish(state, give_order(*seat, give));
}

int method_dgun(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "dgun", &actor) != 0)
        return 0;
    const int kind = lua_type(state, 2);
    UnitRef target{};
    oa::FixedVec3 at{};
    SpecialAsk ask{};
    if (kind == LUA_TTABLE) {
        if (!read_position(state, 2, "dgun", &at))
            return 0;
        ask.point = point_from(at);
    } else if (kind == LUA_TUSERDATA) {
        if (check_unit(state, 2, "dgun", &target) != 0)
            return 0;
        ask.aimed = true;
        ask.target = target.slot;
    } else {
        return luaL_error(state, "dgun expects a position or a unit");
    }
    if (!read_flag(state, 3, "dgun", &ask.queued))
        return 0;
    Seat* seat = charged_seat(state, "dgun");
    Give give;
    give.actor = actor;
    if (ask.aimed)
        give.target = &target;
    give.engine = engine_dgun;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_guard(lua_State* state) {
    return give_target(state, "guard", engine_guard);
}

int method_repair(lua_State* state) {
    return give_target(state, "repair", engine_repair);
}

int method_help(lua_State* state) {
    return give_target(state, "help", engine_help);
}

int method_capture(lua_State* state) {
    return give_target(state, "capture", engine_capture);
}

int method_load(lua_State* state) {
    return give_target(state, "load", engine_load);
}

int method_unload(lua_State* state) {
    return give_point(state, "unload", engine_unload);
}

int method_reclaim(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "reclaim", &actor) != 0)
        return 0;
    const int kind = lua_type(state, 2);
    if (kind == LUA_TTABLE) {
        oa::FixedVec3 at{};
        if (!read_position(state, 2, "reclaim", &at))
            return 0;
        bool queued = false;
        if (!read_flag(state, 3, "reclaim", &queued))
            return 0;
        Seat* seat = charged_seat(state, "reclaim");
        PointAsk ask{point_from(at), queued};
        Give give;
        give.actor = actor;
        give.engine = engine_reclaim_point;
        give.context = &ask;
        return finish(state, give_order(*seat, give));
    }
    if (kind != LUA_TUSERDATA)
        return luaL_error(state, "reclaim expects a unit or a position");
    UnitRef target{};
    if (check_unit(state, 2, "reclaim", &target) != 0)
        return 0;
    bool queued = false;
    if (!read_flag(state, 3, "reclaim", &queued))
        return 0;
    Seat* seat = charged_seat(state, "reclaim");
    TargetAsk ask{target.slot, queued};
    Give give;
    give.actor = actor;
    give.target = &target;
    give.engine = engine_reclaim_unit;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_build(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "build", &actor) != 0)
        return 0;
    // A name is a Kingdoms build. Charging here would charge a Total
    // Annihilation build twice when the second argument is text.
    Seat* named = seat_of(state);
    if (lua_type(state, 2) == LUA_TSTRING && named != nullptr &&
        named->calls.play_order != nullptr) {
        charged_seat(state, "build");
        const char* type_name = lua_tostring(state, 2);
        oa::FixedVec3 at{};
        if (!read_position(state, 3, "build", &at))
            return 0;
        uint8_t facing = 0;
        if (!read_facing(state, 4, "build", &facing))
            return 0;
        bool queued = false;
        if (!read_flag(state, 5, "build", &queued))
            return 0;
        NamedBuild ask{type_name, point_from(at), queued, facing};
        Give give;
        give.actor = actor;
        give.engine = engine_named_build;
        give.context = &ask;
        return finish(state, give_order(*named, give));
    }
    uint16_t type = 0;
    if (!resolve_unit_type(state, 2, "build", &type))
        return 0;
    oa::FixedVec3 at{};
    if (!read_position(state, 3, "build", &at))
        return 0;
    uint8_t facing = 0;
    if (!read_facing(state, 4, "build", &facing))
        return 0;
    bool queued = false;
    if (!read_flag(state, 5, "build", &queued))
        return 0;
    Seat* seat = charged_seat(state, "build");
    BuildAsk ask{type, point_from(at), queued, facing};
    Give give;
    give.actor = actor;
    give.check_type = true;
    give.type = type;
    give.engine = engine_build;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_queue(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "queue", &actor) != 0)
        return 0;
    // A name is a Kingdoms queue, checked by the game that plays it.
    Seat* named = seat_of(state);
    const bool by_name =
        lua_type(state, 2) == LUA_TSTRING && named != nullptr && named->calls.play_order != nullptr;
    uint16_t type = 0;
    if (!by_name && !resolve_unit_type(state, 2, "queue", &type))
        return 0;
    lua_Integer count = 1;
    if (!lua_isnoneornil(state, 3)) {
        if (lua_isinteger(state, 3) == 0)
            return luaL_error(state, "queue expects a count from 1 to 1000");
        count = lua_tointeger(state, 3);
        if (count < 1 || count > 1000)
            return luaL_error(state, "queue expects a count from 1 to 1000");
    }
    if (by_name) {
        charged_seat(state, "queue");
        NamedCount ask{"queue", lua_tostring(state, 2), static_cast<int32_t>(count)};
        Give give;
        give.actor = actor;
        give.engine = engine_named_count;
        give.context = &ask;
        return finish(state, give_order(*named, give));
    }
    Seat* seat = charged_seat(state, "queue");
    CountAsk ask{type, static_cast<int32_t>(count)};
    Give give;
    give.actor = actor;
    give.check_type = true;
    give.type = type;
    give.engine = engine_queue;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_requeue(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "requeue", &actor) != 0)
        return 0;
    // A name is a Kingdoms count change, checked by the game that plays it.
    Seat* named = seat_of(state);
    const bool by_name =
        lua_type(state, 2) == LUA_TSTRING && named != nullptr && named->calls.play_order != nullptr;
    uint16_t type = 0;
    if (!by_name && !resolve_unit_type(state, 2, "requeue", &type))
        return 0;
    if (lua_isinteger(state, 3) == 0)
        return luaL_error(state, "requeue expects a non-zero delta from -1000 to 1000");
    const lua_Integer delta = lua_tointeger(state, 3);
    if (delta == 0 || delta < -1000 || delta > 1000)
        return luaL_error(state, "requeue expects a non-zero delta from -1000 to 1000");
    if (by_name) {
        charged_seat(state, "requeue");
        NamedCount ask{"requeue", lua_tostring(state, 2), static_cast<int32_t>(delta)};
        Give give;
        give.actor = actor;
        give.engine = engine_named_count;
        give.context = &ask;
        return finish(state, give_order(*named, give));
    }
    Seat* seat = charged_seat(state, "requeue");
    CountAsk ask{type, static_cast<int32_t>(delta)};
    Give give;
    give.actor = actor;
    give.check_type = true;
    give.type = type;
    give.engine = engine_requeue;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_stop(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "stop", &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, "stop");
    Give give;
    give.actor = actor;
    give.engine = engine_stop;
    return finish(state, give_order(*seat, give));
}

int method_on(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "on", &actor) != 0)
        return 0;
    bool want = false;
    if (!read_required_bool(state, 2, "on", &want))
        return 0;
    Seat* seat = charged_seat(state, "on");
    Give give;
    give.actor = actor;
    give.skip = activation_already;
    give.engine = engine_on;
    give.context = &want;
    return finish(state, give_order(*seat, give));
}

int method_cloak(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "cloak", &actor) != 0)
        return 0;
    bool on = false;
    if (!read_required_bool(state, 2, "cloak", &on))
        return 0;
    Seat* seat = charged_seat(state, "cloak");
    Give give;
    give.actor = actor;
    give.engine = engine_cloak;
    give.context = &on;
    return finish(state, give_order(*seat, give));
}

int method_stockpile(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "stockpile", &actor) != 0)
        return 0;
    lua_Integer count = 1;
    if (!lua_isnoneornil(state, 2)) {
        if (lua_isinteger(state, 2) == 0)
            return luaL_error(state, "stockpile expects a count from 1 to 1000");
        count = lua_tointeger(state, 2);
        if (count < 1 || count > 1000)
            return luaL_error(state, "stockpile expects a count from 1 to 1000");
    }
    lua_Integer weapon = 1;
    if (!lua_isnoneornil(state, 3)) {
        if (lua_isinteger(state, 3) == 0)
            return luaL_error(state, "stockpile expects a weapon from 1 to 3");
        weapon = lua_tointeger(state, 3);
        if (weapon < 1 || weapon > 3)
            return luaL_error(state, "stockpile expects a weapon from 1 to 3");
    }
    Seat* seat = charged_seat(state, "stockpile");
    StockpileAsk ask{static_cast<int32_t>(weapon - 1), static_cast<int32_t>(count)};
    Give give;
    give.actor = actor;
    give.engine = engine_stockpile;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_self_destruct(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "self_destruct", &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, "self_destruct");
    Give give;
    give.actor = actor;
    give.engine = engine_destruct;
    return finish(state, give_order(*seat, give));
}

const char* stance_move_name(lua_State* state, int table, int* value) {
    lua_getfield(state, table, "move");
    if (lua_isnoneornil(state, -1)) {
        lua_pop(state, 1);
        return nullptr;
    }
    if (lua_type(state, -1) != LUA_TSTRING) {
        luaL_error(state, "stance expects \"hold\", \"manoeuvre\" or \"roam\"");
        return nullptr;
    }
    const char* word = lua_tostring(state, -1);
    if (word != nullptr && std::strcmp(word, "hold") == 0)
        *value = 0;
    else if (word != nullptr && std::strcmp(word, "manoeuvre") == 0)
        *value = 1;
    else if (word != nullptr && std::strcmp(word, "roam") == 0)
        *value = 2;
    else
        luaL_error(state, "stance expects \"hold\", \"manoeuvre\" or \"roam\"");
    lua_pop(state, 1);
    return word;
}

const char* stance_fire_name(lua_State* state, int table, int* value) {
    lua_getfield(state, table, "fire");
    if (lua_isnoneornil(state, -1)) {
        lua_pop(state, 1);
        return nullptr;
    }
    if (lua_type(state, -1) != LUA_TSTRING) {
        luaL_error(state, "stance expects \"hold\", \"return\" or \"at_will\"");
        return nullptr;
    }
    const char* word = lua_tostring(state, -1);
    if (word != nullptr && std::strcmp(word, "hold") == 0)
        *value = 0;
    else if (word != nullptr && std::strcmp(word, "return") == 0)
        *value = 1;
    else if (word != nullptr && std::strcmp(word, "at_will") == 0)
        *value = 2;
    else
        luaL_error(state, "stance expects \"hold\", \"return\" or \"at_will\"");
    lua_pop(state, 1);
    return word;
}

void write_standing(oa::Unit& unit, bool has_move, int move_value, bool has_fire, int fire_value) {
    if (has_move) {
        unit.flags = (unit.flags & ~OA_UNIT_FLAG_MOVE_ORDER_MASK) |
                     (static_cast<uint32_t>(move_value) << OA_UNIT_FLAG_MOVE_ORDER_SHIFT);
    }
    if (has_fire) {
        unit.flags = (unit.flags & ~OA_UNIT_FLAG_FIRE_ORDER_MASK) |
                     (static_cast<uint32_t>(fire_value) << OA_UNIT_FLAG_FIRE_ORDER_SHIFT);
    }
}

int method_stance(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "stance", &actor) != 0)
        return 0;
    if (lua_type(state, 2) != LUA_TTABLE)
        return luaL_error(state, "stance expects a table");
    const int table = lua_absindex(state, 2);
    int move_value = 0;
    int fire_value = 0;
    const bool has_move = stance_move_name(state, table, &move_value) != nullptr;
    const bool has_fire = stance_fire_name(state, table, &fire_value) != nullptr;
    lua_getfield(state, table, "direct");
    bool direct = false;
    if (!lua_isnoneornil(state, -1)) {
        if (lua_type(state, -1) != LUA_TBOOLEAN)
            return luaL_error(state, "stance expects true or false");
        direct = lua_toboolean(state, -1) != 0;
    }
    lua_pop(state, 1);
    Seat* seat = seat_of(state);
    if (seat == nullptr)
        return luaL_error(state, "stance has no seat");
    // The privilege is checked before the unit, so a seat that is not
    // Classic is refused even when the unit would have been too. A shadow
    // holds the same write, and the call records it. A seat with no match
    // uses the same classic bit.
    const bool privileged =
        seat->shadow ||
        (seat->match != nullptr ? seat_is_classic(*seat->match, seat->player) : seat->classic);
    if (direct && !privileged)
        return luaL_error(state, "stance: direct writes are for the Classic brain only");
    // A replay seat writes nothing, Classic's files or not.
    if (seat->replay_seat) {
        script_host::charge_work(state, order_charge);
        count(*seat, &OrderTally::replay);
        return finish(state, false);
    }
    if (direct)
        note_classic_call(*seat, ClassicCall::direct_stance);
    script_host::charge_work(state, order_charge);
    if (direct) {
        if (refuse_actor(*seat, actor))
            return finish(state, false);
        const int32_t move = has_move ? static_cast<int32_t>(move_value) : int32_t{-1};
        const int32_t fire = has_fire ? static_cast<int32_t>(fire_value) : int32_t{-1};
        if (seat->calls.write_stance != nullptr) {
            seat->calls.write_stance(&seat->calls.host, actor.slot, move, fire);
            return finish(state, true);
        }
        oa::Unit* unit = nullptr;
        if (seat->match != nullptr)
            unit = oa::world_unit_at(&seat->match->state(), actor.slot);
        else if (seat->calls.host.world != nullptr)
            unit = oa::world_unit_at(seat->calls.host.world, actor.slot);
        if (unit == nullptr) {
            count(*seat, &OrderTally::by_engine);
            return finish(state, false);
        }
        write_standing(*unit, has_move, move_value, has_fire, fire_value);
        return finish(state, true);
    }
    if (seat->calls.refuse != nullptr && (has_move || has_fire)) {
        if (refuse_actor(*seat, actor))
            return finish(state, false);
        if (seat->orders_this_turn >= max_orders_per_turn) {
            count(*seat, &OrderTally::over_limit);
            return finish(state, false);
        }
        ++seat->orders_this_turn;
        seat->calls.refuse(&seat->calls.host, "stance", actor.slot);
        count(*seat, &OrderTally::given);
        return finish(state, true);
    }
    bool given = true;
    if (has_move) {
        CountAsk ask{
            static_cast<uint16_t>(sim::match_runtime::standing_move_order_kind), move_value
        };
        Give give;
        give.actor = actor;
        give.engine = engine_state;
        give.context = &ask;
        given = give_order(*seat, give);
    }
    if (given && has_fire) {
        CountAsk ask{
            static_cast<uint16_t>(sim::match_runtime::standing_fire_order_kind), fire_value
        };
        Give give;
        give.actor = actor;
        give.engine = engine_state;
        give.context = &ask;
        given = give_order(*seat, give);
    }
    return finish(state, given);
}

void push_tally(lua_State* state, const OrderTally& tally) {
    lua_createtable(state, 0, 8);
    const auto put = [state](const char* key, uint32_t value) {
        lua_pushinteger(state, static_cast<lua_Integer>(value));
        lua_setfield(state, -2, key);
    };
    put("given", tally.given);
    put("not_own", tally.not_own);
    put("dead", tally.dead);
    put("not_seen", tally.not_seen);
    put("not_buildable", tally.not_buildable);
    put("over_limit", tally.over_limit);
    put("by_engine", tally.by_engine);
    put("replay", tally.replay);
}

int give_number(lua_State* state, const char* method, const char* order_name) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    if (lua_isinteger(state, 2) == 0)
        return luaL_error(state, "%s expects an integer", method);
    Seat* seat = charged_seat(state, method);
    NumberAsk ask{order_name, static_cast<int32_t>(lua_tointeger(state, 2))};
    Give give;
    give.actor = actor;
    give.engine = engine_number;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int give_plain(lua_State* state, const char* method, const char* order_name) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, method);
    EitherAsk ask{};
    ask.name = order_name;
    Give give;
    give.actor = actor;
    give.engine = engine_either;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int give_either(lua_State* state, const char* method, const char* order_name, int32_t number) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    const int kind = lua_type(state, 2);
    EitherAsk ask{};
    ask.name = order_name;
    ask.number = number;
    UnitRef target{};
    if (kind == LUA_TTABLE) {
        oa::FixedVec3 at{};
        if (!read_position(state, 2, method, &at))
            return 0;
        ask.point = point_from(at);
        ask.has_point = true;
    } else if (kind == LUA_TUSERDATA) {
        if (check_unit(state, 2, method, &target) != 0)
            return 0;
        ask.aimed = true;
        ask.target = target.slot;
    } else if (kind != LUA_TNONE && kind != LUA_TNIL) {
        return luaL_error(state, "%s expects a unit or a position", method);
    }
    Seat* seat = charged_seat(state, method);
    Give give;
    give.actor = actor;
    if (ask.aimed)
        give.target = &target;
    give.engine = engine_either;
    give.context = &ask;
    return finish(state, give_order(*seat, give));
}

int method_heal(lua_State* state) {
    return give_either(state, "heal", "heal", 0);
}

int method_clear(lua_State* state) {
    return give_plain(state, "clear", "clear");
}

int method_blast(lua_State* state) {
    return give_either(state, "blast", "blast", 0);
}

int method_spell(lua_State* state) {
    int32_t value = 2;
    if (!lua_isnoneornil(state, 3)) {
        if (lua_isinteger(state, 3) == 0)
            return luaL_error(state, "spell expects an integer");
        value = static_cast<int32_t>(lua_tointeger(state, 3));
    }
    return give_either(state, "spell", "spell", value);
}

int method_weapon(lua_State* state) {
    return give_number(state, "weapon", "weapon");
}

int brain_order_counts(lua_State* state) {
    bool totals = false;
    if (!lua_isnoneornil(state, 1)) {
        const char* which = lua_type(state, 1) == LUA_TSTRING ? lua_tostring(state, 1) : nullptr;
        if (which == nullptr || std::strcmp(which, "match") != 0)
            return luaL_error(state, "order_counts expects \"match\"");
        totals = true;
    }
    const Seat* seat = seat_of(state);
    if (seat == nullptr)
        return luaL_error(state, "order_counts has no seat");
    push_tally(state, totals ? seat->match_orders : seat->turn_orders);
    return 1;
}

} // extern "C"

// The own-class thunk returns nil before the method runs, so a dead or
// foreign unit would not be counted and would not pay the order charge.
// These methods take Access::always and do that check themselves.
void add_order_methods(lua_State* state) {
    add_unit_method(state, "move", Access::always, method_move);
    add_unit_method(state, "patrol", Access::always, method_patrol);
    add_unit_method(state, "attack", Access::always, method_attack);
    add_unit_method(state, "attack_ground", Access::always, method_attack_ground);
    add_unit_method(state, "attack_point", Access::always, method_attack_point);
    add_unit_method(state, "dgun", Access::always, method_dgun);
    add_unit_method(state, "guard", Access::always, method_guard);
    add_unit_method(state, "repair", Access::always, method_repair);
    add_unit_method(state, "help", Access::always, method_help);
    add_unit_method(state, "reclaim", Access::always, method_reclaim);
    add_unit_method(state, "capture", Access::always, method_capture);
    add_unit_method(state, "build", Access::always, method_build);
    add_unit_method(state, "queue", Access::always, method_queue);
    add_unit_method(state, "requeue", Access::always, method_requeue);
    add_unit_method(state, "load", Access::always, method_load);
    add_unit_method(state, "unload", Access::always, method_unload);
    add_unit_method(state, "stop", Access::always, method_stop);
    add_unit_method(state, "on", Access::always, method_on);
    add_unit_method(state, "cloak", Access::always, method_cloak);
    add_unit_method(state, "stockpile", Access::always, method_stockpile);
    add_unit_method(state, "self_destruct", Access::always, method_self_destruct);
    add_unit_method(state, "stance", Access::always, method_stance);
}

/// Orders this engine does not give. Installed only when the game plays them.
void add_game_order_methods(lua_State* state) {
    add_unit_method(state, "heal", Access::always, method_heal);
    add_unit_method(state, "clear", Access::always, method_clear);
    add_unit_method(state, "spell", Access::always, method_spell);
    add_unit_method(state, "blast", Access::always, method_blast);
    add_unit_method(state, "weapon", Access::always, method_weapon);
}

} // namespace

void begin_order_turn(Seat& seat) noexcept {
    seat.turn_orders = {};
    seat.orders_this_turn = 0;
}

void install_orders(lua_State* state, Seat& seat) {
    store_seat(state, seat);
    add_order_methods(state);
    if (seat.calls.play_order != nullptr)
        add_game_order_methods(state);
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, brain_order_counts);
    lua_setfield(state, -2, "order_counts");
    lua_setglobal(state, "brain");
    install_site_functions(state, seat);
}

} // namespace oa::sim::brains
