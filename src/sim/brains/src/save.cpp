// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Asks a seat's brain for the plain data it wants kept, and counts what the
// seat did, for a match's seat and for a tool's alike. The bytes are accepted
// only after `save` returns.

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/data/script_host/plain_data.hpp"

#include "lua.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::brains {
namespace {

struct ProbeBox {
    Seat* seat{};
    int present{};
};

void probe_save(void* context, lua_State* state) {
    auto* box = static_cast<ProbeBox*>(context);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    lua_getfield(state, -1, "save");
    box->present = lua_type(state, -1) == LUA_TFUNCTION ? 1 : 0;
    lua_pop(state, 2);
}

struct SaveBox {
    Seat* seat{};
    script_host::PlainData* encoded{};
    script_host::PlainDataProblem* problem{};
    int status{1};
};

int push_save(void* context, lua_State* state) {
    auto* box = static_cast<SaveBox*>(context);
    lua_rawgeti(state, LUA_REGISTRYINDEX, box->seat->hooks_ref);
    lua_getfield(state, -1, "save");
    lua_remove(state, -2);
    return 0;
}

void read_save(void* context, lua_State* state, int results) {
    auto* box = static_cast<SaveBox*>(context);
    if (results < 1 || box->encoded == nullptr || box->problem == nullptr)
        return;
    const int index = lua_gettop(state) - results + 1;
    if (!script_host::encode_plain_data(state, index, *box->encoded, *box->problem))
        return;
    box->status = 0;
}

} // namespace

SaveOutcome save_seat(Seat& seat, const SaveHooks& hooks, script_host::ScriptError& error) {
    ProbeBox probe;
    probe.seat = &seat;
    if (!seat.sandbox->run_host("save", &probe, probe_save, error))
        return SaveOutcome::failed;
    if (probe.present == 0) {
        seat.hooks.prints(seat);
        return SaveOutcome::absent;
    }
    // These live outside the frame a raise inside save can skip.
    script_host::PlainData encoded;
    script_host::PlainDataProblem problem;
    SaveBox box;
    box.seat = &seat;
    box.encoded = &encoded;
    box.problem = &problem;
    script_host::CallHooks call_hooks;
    call_hooks.context = &box;
    call_hooks.push = push_save;
    call_hooks.read = read_save;
    if (!seat.sandbox->call("save", call_hooks, error))
        return SaveOutcome::failed;
    seat.hooks.prints(seat);
    if (box.status != 0)
        return SaveOutcome::omitted;
    const std::span<const uint8_t> bytes = encoded.bytes();
    if (!bytes.empty() && hooks.accept != nullptr)
        hooks.accept(hooks.context, bytes);
    return SaveOutcome::stored;
}

SeatOrders orders_of(const Seat& seat) noexcept {
    const OrderTally& tally = seat.match_orders;
    SeatOrders orders;
    orders.given = tally.given;
    orders.not_own = tally.not_own;
    orders.dead = tally.dead;
    orders.not_seen = tally.not_seen;
    orders.not_buildable = tally.not_buildable;
    orders.over_limit = tally.over_limit;
    orders.by_engine = tally.by_engine;
    orders.replay = tally.replay;
    return orders;
}

SeatDebt debt_of(const Seat& seat) noexcept {
    SeatDebt debt;
    if (!seat.sandbox.has_value())
        return debt;
    debt.instructions = seat.sandbox->bank_debt();
    debt.time = seat.sandbox->bank_time_debt();
    debt.resting = seat.sandbox->bank_resting();
    debt.cut_turns = seat.cut_turns;
    debt.rested_turns = seat.rested_turns;
    return debt;
}

} // namespace oa::sim::brains
