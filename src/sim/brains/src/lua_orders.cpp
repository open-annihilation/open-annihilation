// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One function gives every order. A refusal is counted and returned; it is
// never raised. The match call is the same one a click or the built-in
// player uses, and it runs in the next tick's unit sweep.
#include "oa/sim/brains/detail/orders.hpp"

#include "oa/sim/brains/detail/definitions.hpp"
#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstring>
#include <span>

namespace oa::sim::brains {
namespace {

constexpr uint64_t order_charge = 64;

/// Why `give_order` stopped before the match, or that the actor may be ordered.
enum class ActorGate : uint8_t { ok, dead, not_own };

struct Give {
    UnitRef actor{};
    const UnitRef* target{};
    bool check_type{};
    bool activation{};
    PlayedOrder order{};
};

void count(Seat& seat, uint32_t OrderTally::* field) noexcept {
    ++(seat.turn_orders.*field);
    ++(seat.match_orders.*field);
}

ActorGate actor_gate(const Seat& seat, UnitRef actor) noexcept {
    if (!unit_current_for_seat(seat, actor))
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
    if (!unit_current_for_seat(seat, ref))
        return false;
    if (seat.hooks.named_orders && seat.hooks.checks_targets)
        return true;
    if (seat_owns(seat, ref))
        return true;
    if (seat.full_awareness)
        return true;
    return seat_may_see != nullptr && seat_may_see(seat, ref);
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
    if (give.activation &&
        seat.hooks.activation_already(seat.hooks.context, give.actor.slot, give.order.flag))
        return true;
    if (seat.orders_this_turn >= max_orders_per_turn) {
        count(seat, &OrderTally::over_limit);
        return false;
    }
    if (give.target != nullptr && !target_readable(seat, *give.target)) {
        count(seat, &OrderTally::not_seen);
        return false;
    }

    if (give.check_type && !seat.hooks.named_orders &&
        !seat.hooks.can_build(
            seat.hooks.context, give.actor.slot, static_cast<uint16_t>(give.order.type)
        )) {
        count(seat, &OrderTally::not_buildable);
        return false;
    }
    ++seat.orders_this_turn;
    seat.hooks.order(seat, give.order);
    bool accepted = false;
    try {
        accepted = seat.hooks.play_order(seat.hooks.context, &give.order);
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

PlayedOrder played_named(const char* name, uint16_t slot) {
    PlayedOrder order{};
    order.name = name;
    order.slot = slot;
    return order;
}

PlayedOrder played_point(const char* name, uint16_t slot, const oa::FixedVec3& point) {
    PlayedOrder order = played_named(name, slot);
    order.x = point.x;
    order.y = point.y;
    order.z = point.z;
    order.has_point = true;
    return order;
}

PlayedOrder played_target(const char* name, uint16_t slot, uint16_t target) {
    PlayedOrder order = played_named(name, slot);
    order.target = static_cast<int32_t>(target);
    return order;
}

int give_point(lua_State* state, const char* method) {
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
    Give give;
    give.actor = actor;
    give.order = played_point(method, actor.slot, at);
    give.order.queued = queued;
    return finish(state, give_order(*seat, give));
}

int give_target(lua_State* state, const char* method) {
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
    Give give;
    give.actor = actor;
    give.target = &target;
    give.order = played_target(method, actor.slot, target.slot);
    give.order.queued = queued;
    return finish(state, give_order(*seat, give));
}

extern "C" {

int method_move(lua_State* state) {
    return give_point(state, "move");
}

int method_patrol(lua_State* state) {
    return give_point(state, "patrol");
}

int method_attack(lua_State* state) {
    return give_target(state, "attack");
}

int method_attack_ground(lua_State* state) {
    return give_point(state, "attack_ground");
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
    give.order = played_point("attack_point", actor.slot, at);
    return finish(state, give_order(*seat, give));
}

int method_dgun(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "dgun", &actor) != 0)
        return 0;
    const int kind = lua_type(state, 2);
    UnitRef target{};
    oa::FixedVec3 at{};
    PlayedOrder ask = played_named("dgun", actor.slot);
    if (kind == LUA_TTABLE) {
        if (!read_position(state, 2, "dgun", &at))
            return 0;
        ask.x = at.x;
        ask.y = at.y;
        ask.z = at.z;
        ask.has_point = true;
    } else if (kind == LUA_TUSERDATA) {
        if (check_unit(state, 2, "dgun", &target) != 0)
            return 0;

        ask.target = target.slot;
    } else {
        return luaL_error(state, "dgun expects a position or a unit");
    }
    if (!read_flag(state, 3, "dgun", &ask.queued))
        return 0;
    Seat* seat = charged_seat(state, "dgun");
    Give give;
    give.actor = actor;
    if (ask.target >= 0)
        give.target = &target;
    give.order = ask;
    return finish(state, give_order(*seat, give));
}

int method_guard(lua_State* state) {
    return give_target(state, "guard");
}

int method_repair(lua_State* state) {
    return give_target(state, "repair");
}

int method_help(lua_State* state) {
    return give_target(state, "help");
}

int method_capture(lua_State* state) {
    return give_target(state, "capture");
}

int method_load(lua_State* state) {
    return give_target(state, "load");
}

int method_unload(lua_State* state) {
    return give_point(state, "unload");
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
        Give give;
        give.actor = actor;
        give.order = played_point("reclaim", actor.slot, at);
        give.order.queued = queued;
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
    Give give;
    give.actor = actor;
    give.target = &target;
    give.order = played_target("reclaim", actor.slot, target.slot);
    give.order.queued = queued;
    return finish(state, give_order(*seat, give));
}

int method_build(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "build", &actor) != 0)
        return 0;
    // A name is a Kingdoms build. Charging here would charge a Total
    // Annihilation build twice when the second argument is text.
    Seat* named = seat_of(state);
    if (lua_type(state, 2) == LUA_TSTRING && named != nullptr && named->hooks.named_orders) {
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
        Give give;
        give.actor = actor;
        give.order = played_point("build", actor.slot, at);
        give.order.queued = queued;
        give.order.number = facing;
        give.order.detail = type_name;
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
    Give give;
    give.actor = actor;
    give.check_type = true;

    give.order = played_point("build", actor.slot, at);
    give.order.queued = queued;
    give.order.number = facing;
    give.order.type = type;
    return finish(state, give_order(*seat, give));
}

int method_queue(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "queue", &actor) != 0)
        return 0;
    // A name is a Kingdoms queue, checked by the game that plays it.
    Seat* named = seat_of(state);
    const bool by_name =
        lua_type(state, 2) == LUA_TSTRING && named != nullptr && named->hooks.named_orders;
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
        Give give;
        give.actor = actor;
        give.order = played_named("queue", actor.slot);
        give.order.detail = lua_tostring(state, 2);
        give.order.number = static_cast<int32_t>(count);
        return finish(state, give_order(*named, give));
    }
    Seat* seat = charged_seat(state, "queue");
    Give give;
    give.actor = actor;
    give.check_type = true;

    give.order = played_named("queue", actor.slot);
    give.order.type = type;
    give.order.number = static_cast<int32_t>(count);
    return finish(state, give_order(*seat, give));
}

int method_requeue(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "requeue", &actor) != 0)
        return 0;
    // A name is a Kingdoms count change, checked by the game that plays it.
    Seat* named = seat_of(state);
    const bool by_name =
        lua_type(state, 2) == LUA_TSTRING && named != nullptr && named->hooks.named_orders;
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
        Give give;
        give.actor = actor;
        give.order = played_named("requeue", actor.slot);
        give.order.detail = lua_tostring(state, 2);
        give.order.number = static_cast<int32_t>(delta);
        return finish(state, give_order(*named, give));
    }
    Seat* seat = charged_seat(state, "requeue");
    Give give;
    give.actor = actor;
    give.check_type = true;

    give.order = played_named("requeue", actor.slot);
    give.order.type = type;
    give.order.number = static_cast<int32_t>(delta);
    return finish(state, give_order(*seat, give));
}

int method_stop(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "stop", &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, "stop");
    Give give;
    give.actor = actor;
    give.order = played_named("stop", actor.slot);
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
    give.activation = true;
    give.order = played_named("activate", actor.slot);
    give.order.flag = want;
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
    give.order = played_named("cloak", actor.slot);
    give.order.flag = on;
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
    Give give;
    give.actor = actor;
    give.order = played_named("stockpile", actor.slot);
    give.order.weapon_slot = static_cast<int32_t>(weapon - 1);
    give.order.number = static_cast<int32_t>(count);
    return finish(state, give_order(*seat, give));
}

int method_self_destruct(lua_State* state) {
    UnitRef actor{};
    if (check_unit(state, 1, "self_destruct", &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, "self_destruct");
    Give give;
    give.actor = actor;
    give.order = played_named("self_destruct", actor.slot);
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
        seat->shadow || seat->hooks.classic_stance(seat->hooks.context, seat->classic);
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

        if (!seat->hooks.write_stance(seat->hooks.context, actor.slot, move, fire)) {
            count(*seat, &OrderTally::by_engine);
            return finish(state, false);
        }
        return finish(state, true);
    }
    if (seat->hooks.records_refusals(seat->hooks.context) && (has_move || has_fire)) {
        if (refuse_actor(*seat, actor))
            return finish(state, false);
        if (seat->orders_this_turn >= max_orders_per_turn) {
            count(*seat, &OrderTally::over_limit);
            return finish(state, false);
        }
        ++seat->orders_this_turn;
        seat->hooks.record_refusal(seat->hooks.context, "stance", actor.slot);
        count(*seat, &OrderTally::given);
        return finish(state, true);
    }
    bool given = true;
    if (has_move) {
        Give give;
        give.actor = actor;
        give.order = played_named("move_order", actor.slot);
        give.order.number = move_value;
        given = give_order(*seat, give);
    }
    if (given && has_fire) {
        Give give;
        give.actor = actor;
        give.order = played_named("fire_order", actor.slot);
        give.order.number = fire_value;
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
    Give give;
    give.actor = actor;
    give.order = played_named(order_name, actor.slot);
    give.order.number = static_cast<int32_t>(lua_tointeger(state, 2));
    return finish(state, give_order(*seat, give));
}

int give_plain(lua_State* state, const char* method, const char* order_name) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    Seat* seat = charged_seat(state, method);
    PlayedOrder ask = played_named(order_name, actor.slot);
    Give give;
    give.actor = actor;
    give.order = ask;
    return finish(state, give_order(*seat, give));
}

int give_either(lua_State* state, const char* method, const char* order_name, int32_t number) {
    UnitRef actor{};
    if (check_unit(state, 1, method, &actor) != 0)
        return 0;
    const int kind = lua_type(state, 2);
    PlayedOrder ask = played_named(order_name, actor.slot);
    ask.number = number;
    UnitRef target{};
    if (kind == LUA_TTABLE) {
        oa::FixedVec3 at{};
        if (!read_position(state, 2, method, &at))
            return 0;
        ask.x = at.x;
        ask.y = at.y;
        ask.z = at.z;
        ask.has_point = true;
    } else if (kind == LUA_TUSERDATA) {
        if (check_unit(state, 2, method, &target) != 0)
            return 0;

        ask.target = target.slot;
    } else if (kind != LUA_TNONE && kind != LUA_TNIL) {
        return luaL_error(state, "%s expects a unit or a position", method);
    }
    Seat* seat = charged_seat(state, method);
    Give give;
    give.actor = actor;
    if (ask.target >= 0)
        give.target = &target;
    give.order = ask;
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
    if (seat.hooks.named_orders)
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
