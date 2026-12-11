// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One move, one attack and one build from a seated brain, and one move from
// a built-in seat, as the order log writes them. The made-up brain is order-log.

#include "internal.hpp"
#include "match_fixture.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/core/player.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/match_runtime/order_hooks.hpp"
#include "oa/sim/state_hash.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <span>
#include <string>
#include <vector>

namespace {

namespace brains = oa::sim::brains;
namespace host = oa::data::script_host;
namespace runtime = oa::sim::match_runtime;

const char* script = R"(local hooks = {}
function hooks.onTick(tick)
end
return hooks
)";

struct Cast {
    uint16_t vehicle{};
    uint16_t enemy{};
};

struct Chunk {
    const char* source{};
};

struct PushCast {
    brains::Seat* seat{};
    Cast cast{};
};

int32_t whole_fixed(int32_t world_units) {
    return static_cast<int32_t>(static_cast<int64_t>(world_units) * int64_t{65536});
}

void copy_name(char* out, const char* text) {
    std::size_t written = 0;
    while (text[written] != '\0' && written + 1 < 32) {
        out[written] = text[written];
        ++written;
    }
    out[written] = '\0';
}

void arm_type(Fixture& fixture, Type type) {
    fixture.defs[type].can_attack = true;
    fixture.defs[type].weapon1 = "NUKE";
    oa::UnitDef& def = fixture.match->state().unit_defs[type];
    def.abilities |= OA_UNIT_DEF_ABILITY_CAN_ATTACK;
}

void ready(Fixture& fixture) {
    CHECK(sim::ai::configure_match_computer_players(*fixture.match, profile, build_lists, false));
    sim::ai::prepare_match_computer_players(*fixture.match);
}

brains::Seat* seat_for(Fixture& fixture) {
    const auto& held = fixture.match->seat_state();
    CHECK(static_cast<bool>(held));
    auto* seated = static_cast<brains::Brains*>(held.get());
    CHECK(seated != nullptr && seated->seats[computer] != nullptr);
    return seated->seats[computer].get();
}

void seat_log_brain(Fixture& fixture) {
    const auto bytes =
        std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(script), std::strlen(script)};
    const brains::PackageFile file{"brain.lua", bytes};
    const std::span<const brains::PackageFile> files(&file, 1);
    brains::SeatSpec spec;
    spec.player = computer;
    spec.id = "order-log";
    spec.name = "Order Log";
    spec.version = "1";
    spec.entry = "brain.lua";
    spec.level = "hard";
    spec.difficulty = OA_DIFFICULTY_HARD;
    spec.full_awareness = true;
    spec.files = files;
    const brains::SeatOutcome outcome = brains::seat_brain(*fixture.match, spec);
    if (outcome.result != brains::SeatResult::seated)
        throw std::runtime_error(std::string("seat refused: ") + outcome.reason.data());
}

int push_chunk(void* context, lua_State* state) {
    const auto* chunk = static_cast<const Chunk*>(context);
    if (chunk == nullptr || chunk->source == nullptr)
        return luaL_error(state, "missing probe");
    if (luaL_loadstring(state, chunk->source) != 0) {
        const char* message = lua_tostring(state, -1);
        if (message == nullptr)
            message = "probe failed to load";
        return luaL_error(state, "%s", message);
    }
    return 0;
}

void run_chunk(host::Sandbox& sandbox, const char* source) {
    Chunk chunk{source};
    host::CallHooks hooks;
    hooks.context = &chunk;
    hooks.push = push_chunk;
    host::ScriptError error;
    if (!sandbox.call("probe", hooks, error))
        throw std::runtime_error(error.message.empty() ? "probe failed" : error.message);
}

void push_cast(void* context, lua_State* state) {
    auto* held = static_cast<PushCast*>(context);
    if (held == nullptr || held->seat == nullptr || held->seat->match == nullptr)
        return;
    const auto put = [&](const char* name, uint16_t slot) {
        brains::push_unit(state, *held->seat, brains::unit_ref(*held->seat->match, slot));
        lua_setglobal(state, name);
    };
    put("unit", held->cast.vehicle);
    put("other", held->cast.enemy);
}

void publish(host::Sandbox& sandbox, brains::Seat& seat, const Cast& cast) {
    PushCast held{&seat, cast};
    host::ScriptError error;
    if (!sandbox.run_host("push-cast", &held, push_cast, error))
        throw std::runtime_error(error.message.empty() ? "push cast failed" : error.message);
}

bool flag_of(host::Sandbox& sandbox, const char* name) {
    struct Flag {
        const char* name{};
        bool present{};
        bool value{};
    } flag{name, false, false};

    host::ScriptError error;
    CHECK(sandbox.run_host(
        "read-flag",
        &flag,
        [](void* context, lua_State* state) {
            auto* held = static_cast<Flag*>(context);
            lua_getglobal(state, held->name);
            held->present = lua_isnil(state, -1) == 0;
            held->value = lua_toboolean(state, -1) != 0;
            lua_pop(state, 1);
        },
        error
    ));
    CHECK(flag.present);
    return flag.value;
}

void mark_builtin(Fixture& fixture) {
    oa::Player& player = fixture.match->state().game.players[0];
    player.in_use = 1;
    player.status = OA_PLAYER_STATUS_COMPUTER;
}

struct Caught {
    std::vector<runtime::IssuedOrder> orders;
};

void keep_order(void* context, const runtime::IssuedOrder& order) {
    static_cast<Caught*>(context)->orders.push_back(order);
}

uint64_t hash_of(Fixture& fixture) {
    const oa::base::game_loop::Timing timing{};
    return oa::sim::trace::match_state_hash(*fixture.match, timing, 0, 0, nullptr);
}

void give_orders(Fixture& fixture, const Cast& cast, uint16_t builtin_unit) {
    host::Sandbox* sandbox = brains::seat_sandbox(*fixture.match, computer);
    CHECK(sandbox != nullptr);
    publish(*sandbox, *seat_for(fixture), cast);
    run_chunk(
        *sandbox,
        "gave_move = unit:move({x = 400, z = 360})\n"
        "gave_attack = unit:attack(other)\n"
        "gave_build = unit:build(\"ARMSOLAR\", {x = 480, z = 480})\n"
    );
    CHECK(flag_of(*sandbox, "gave_move"));
    CHECK(flag_of(*sandbox, "gave_attack"));
    CHECK(flag_of(*sandbox, "gave_build"));
    const sim::ground_orders::Point there{whole_fixed(100), 0, whole_fixed(120)};
    CHECK(
        !fixture.match->order_refused(fixture.match->issue_ground_move(builtin_unit, there, false))
    );
}

void expect_line(const runtime::IssuedOrder& order, const char* text) {
    const std::string line = runtime::order_log_line(order);
    if (line != text)
        throw std::runtime_error(std::string("line was ") + line + " wanted " + text);
}

void pinned_shape() {
    runtime::IssuedOrder made{};
    made.tick = 3;
    made.seat = 1;
    made.unit = 4;
    copy_name(made.type, "ARMCOM");
    copy_name(made.order, "attack");
    made.x = -1;
    made.z = 2;
    made.has_target = true;
    made.target = 8;
    made.queued = true;
    expect_line(
        made,
        "{\"kind\":\"order\",\"tick\":3,\"seat\":1,\"unit\":4,\"type\":\"ARMCOM\",\"order\":"
        "\"attack\",\"x\":-1,\"z\":2,\"target\":8,\"build\":null,\"queued\":true}\n"
    );
    runtime::IssuedOrder built{};
    built.tick = 9;
    built.seat = 2;
    built.unit = 5;
    copy_name(built.type, "ARMCV");
    copy_name(built.order, "build");
    built.x = whole_fixed(480);
    built.z = whole_fixed(480);
    built.has_build = true;
    copy_name(built.build, "ARMSOLAR");
    expect_line(
        built,
        "{\"kind\":\"order\",\"tick\":9,\"seat\":2,\"unit\":5,\"type\":\"ARMCV\",\"order\":"
        "\"build\",\"x\":31457280,\"z\":31457280,\"target\":null,\"build\":\"ARMSOLAR\","
        "\"queued\":false}\n"
    );
}

void the_log_names_both_seats() {
    Fixture logged(0, true, {}, 1);
    Fixture plain(0, true, {}, 1);
    arm_type(logged, vehicle);
    arm_type(plain, vehicle);
    ready(logged);
    ready(plain);
    mark_builtin(logged);
    mark_builtin(plain);
    auto& mover = logged.spawn(computer, vehicle, 20, 20);
    auto& foe = logged.spawn(0, vehicle, 30, 30);
    mover.record.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    foe.record.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    auto& other_mover = plain.spawn(computer, vehicle, 20, 20);
    auto& other_foe = plain.spawn(0, vehicle, 30, 30);
    other_mover.record.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    other_foe.record.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    auto& builtin = logged.spawn(0, vehicle, 8, 8);
    auto& other_builtin = plain.spawn(0, vehicle, 8, 8);
    seat_log_brain(logged);
    seat_log_brain(plain);
    Caught caught;
    logged.match->order_hooks.context = &caught;
    logged.match->order_hooks.order_given = keep_order;
    const uint32_t tick = logged.match->state().game.tick;
    const Cast cast{mover.unit_index, foe.unit_index};
    const Cast other_cast{other_mover.unit_index, other_foe.unit_index};
    give_orders(logged, cast, builtin.unit_index);
    give_orders(plain, other_cast, other_builtin.unit_index);
    CHECK(caught.orders.size() == 4);
    logged.match->order_hooks = {};
    CHECK(hash_of(logged) == hash_of(plain));
    ++logged.match->state().game.tick;
    logged.match->tick();
    ++plain.match->state().game.tick;
    plain.match->tick();
    CHECK(logged.match->random_state() == plain.match->random_state());
    CHECK(hash_of(logged) == hash_of(plain));

    const runtime::IssuedOrder& moved = caught.orders[0];
    const runtime::IssuedOrder& attack = caught.orders[1];
    const runtime::IssuedOrder& built = caught.orders[2];
    const runtime::IssuedOrder& builtin_move = caught.orders[3];
    CHECK(moved.tick == tick && moved.seat == 2 && moved.unit == mover.record.id);
    CHECK(std::strcmp(moved.type, "ARMCV") == 0 && std::strcmp(moved.order, "move") == 0);
    CHECK(moved.x == whole_fixed(400) && moved.z == whole_fixed(360));
    CHECK(!moved.has_target && !moved.has_build && !moved.queued);
    CHECK(attack.seat == 2 && attack.unit == mover.record.id);
    CHECK(std::strcmp(attack.type, "ARMCV") == 0 && std::strcmp(attack.order, "attack") == 0);
    CHECK(attack.has_target && attack.target == foe.record.id && !attack.has_build);
    CHECK(attack.x == whole_fixed(488) && attack.z == whole_fixed(488) && !attack.queued);
    CHECK(built.seat == 2 && built.unit == mover.record.id);
    CHECK(std::strcmp(built.order, "build") == 0 && built.has_build);
    CHECK(std::strcmp(built.build, "ARMSOLAR") == 0 && !built.has_target && !built.queued);
    CHECK(built.x == whole_fixed(480) && built.z == whole_fixed(480));
    CHECK(builtin_move.seat == 1 && builtin_move.unit == builtin.record.id);
    CHECK(
        std::strcmp(builtin_move.order, "move") == 0 && std::strcmp(builtin_move.type, "ARMCV") == 0
    );
    CHECK(builtin_move.x == whole_fixed(100) && builtin_move.z == whole_fixed(120));
    CHECK(!builtin_move.has_target && !builtin_move.has_build && !builtin_move.queued);

    const std::string move_line = runtime::order_log_line(moved);
    const std::string wanted =
        std::string("{\"kind\":\"order\",\"tick\":") + std::to_string(tick) +
        ",\"seat\":2,\"unit\":" + std::to_string(mover.record.id) +
        ",\"type\":\"ARMCV\",\"order\":\"move\",\"x\":26214400,\"z\":23592960,\"target\":null,"
        "\"build\":null,\"queued\":false}\n";
    if (move_line != wanted)
        throw std::runtime_error(std::string("move line was ") + move_line);
}

} // namespace

int main() {
    try {
        pinned_shape();
        the_log_names_both_seats();
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "sim-brains-order-log: %s\n", ex.what());
        return 1;
    }
    return 0;
}
