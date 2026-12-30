// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each order shape a brain can ask for is queued. A build stores the type the
// match's own build orders store, and how many times a factory repeats it.
#include "oa/kingdoms/app/brain_order.hpp"

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <memory>

namespace {

struct Fixture {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    std::unique_ptr<oa::kingdoms::KingdomsUnitDef[]> defs{
        std::make_unique<oa::kingdoms::KingdomsUnitDef[]>(4)
    };
    oa::kingdoms::KingdomsUnit units[2]{};
    oa::kingdoms::sim::orders::KingdomsOrder orders[4]{};
    uint8_t in_use[4]{};
    oa::kingdoms::sim::orders::OrderStore store{};
    oa::kingdoms::sim::orders::OrderQueueEnv env{};
    oa::kingdoms::sim::orders::OrderPieceEnv pieces{};
    oa::kingdoms::sim::orders::ScriptKind script{};
    /// OTHER's build menu: ARABUILD and WALL, by id.
    uint16_t products[2]{5, 9};
};

void name_def(oa::kingdoms::KingdomsUnitDef& def, const char* text, uint16_t id) {
    std::memset(def.unitname, 0, sizeof def.unitname);
    const std::size_t length = std::strlen(text);
    const std::size_t bytes = length < sizeof def.unitname ? length : sizeof def.unitname - 1;
    std::memcpy(def.unitname, text, bytes);
    def.id = id;
}

uint8_t kind_for_name(void*, const char* name) {
    if (name == nullptr)
        return 0;
    if (std::strcmp(name, "MOVE") == 0)
        return 1;
    if (std::strcmp(name, "ATTACK") == 0)
        return 2;
    if (std::strcmp(name, "CLOAK_ON") == 0)
        return 3;
    if (std::strcmp(name, "STANDING_MOVEORDER") == 0)
        return 4;
    if (std::strcmp(name, "SPELL") == 0)
        return 5;
    if (std::strcmp(name, "MobileBuild") == 0)
        return 6;
    if (std::strcmp(name, "BuildingBuild") == 0)
        return 7;
    if (std::strcmp(name, "VTOL_MobileBuild") == 0)
        return 8;
    if (std::strcmp(name, "AttackSpecial") == 0)
        return 9;
    return 0;
}

const oa::kingdoms::sim::orders::ScriptKind* script_at(void* context, uint8_t) {
    return &static_cast<Fixture*>(context)->script;
}

oa::kingdoms::KingdomsPlayer* player_from_ref(void* context, oa::kingdoms::oa_ref32 seat) {
    auto* fixture = static_cast<Fixture*>(context);
    if (seat == 0 || seat > OA_KINGDOMS_PLAYER_COUNT)
        return nullptr;
    return &fixture->game->players[seat - 1];
}

void prepare(Fixture& fixture) {
    fixture.game->unit_array_begin = 0x138;
    fixture.game->sim_tick = 1;
    fixture.game->players[0].occupied = 1;
    fixture.game->players[0].status = 1;
    // Slot 0 is empty. ARABUILD's id is not its slot: a named build stores the id.
    fixture.defs[0].id = 0;
    name_def(fixture.defs[1], "OTHER", 1);
    name_def(fixture.defs[2], "ARABUILD", 5);
    name_def(fixture.defs[3], "WALL", 9);
    fixture.units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[0].seat = 1;
    fixture.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    fixture.units[1].seat = 2;
    fixture.script.marks = 0x40;
    fixture.store.orders = fixture.orders;
    fixture.store.in_use = fixture.in_use;
    fixture.store.capacity = 4;
    fixture.env.game = fixture.game.get();
    fixture.env.units = fixture.units;
    fixture.env.unit_count = 2;
    fixture.env.orders = &fixture.store;
    fixture.env.hooks.context = &fixture;
    fixture.env.hooks.kind_for_name = kind_for_name;
    fixture.env.hooks.script_at = script_at;
    fixture.env.hooks.player_from_ref = player_from_ref;
    fixture.defs[1].build_list_b = 1;
    fixture.defs[1].build_list_a = 2;
    fixture.pieces.queue = &fixture.env;
    fixture.pieces.hooks.context = &fixture;
    fixture.pieces.hooks.script_by_kind = script_at;
}

/// The ordered unit is an OTHER: its menu, the match's pieces.
void ordered_by_other(Fixture& fixture, oa::kingdoms::app::BrainOrderRequest& request) {
    request.builder = &fixture.defs[1];
    request.products = fixture.products;
    request.pieces = &fixture.pieces;
}

const oa::kingdoms::sim::orders::KingdomsOrder* queued(const Fixture& fixture) {
    return oa::kingdoms::sim::orders::order_from_slot(fixture.env, fixture.units[0].node_list);
}

void give(
    const char* command,
    bool point,
    bool target,
    int32_t value,
    const char* detail,
    int32_t type,
    uint8_t kind,
    int32_t count,
    int32_t extra
) {
    Fixture fixture;
    prepare(fixture);
    oa::kingdoms::app::BrainOrderRequest request;
    request.command = command;
    request.detail = detail;
    request.unit_slot = 0;
    request.target_slot = target ? 1 : -1;
    request.x = 4;
    request.y = 5;
    request.z = 6;
    request.value = value;
    request.type = type;
    request.defs = fixture.defs.get();
    request.def_count = 4;
    request.has_point = point;
    request.has_target = target;
    ordered_by_other(fixture, request);
    OA_CHECK(oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
    const auto* order = queued(fixture);
    OA_CHECK(order != nullptr);
    if (order == nullptr)
        return;
    OA_CHECK(order->kind == kind);
    OA_CHECK(order->count == count);
    OA_CHECK(order->extra == extra);
}

void refuse(const char* command, const char* detail, int32_t type) {
    Fixture fixture;
    prepare(fixture);
    oa::kingdoms::app::BrainOrderRequest request;
    request.command = command;
    request.detail = detail;
    request.unit_slot = 0;
    request.type = type;
    request.value = 3;
    request.defs = fixture.defs.get();
    request.def_count = 4;
    request.has_point = true;
    ordered_by_other(fixture, request);
    OA_CHECK(!oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
    OA_CHECK(fixture.units[0].node_list == 0);
}

} // namespace

int main() {
    give("MOVE", true, false, 0, nullptr, -1, 1, 0, 0);
    give("ATTACK", false, true, 7, nullptr, -1, 2, 7, 0);
    give("CLOAK_ON", false, false, 1, nullptr, -1, 3, 1, 0);
    give("STANDING_MOVEORDER", false, false, 2, nullptr, -1, 4, 2, 0);
    give("SPELL", true, false, 1, nullptr, -1, 5, 1, 0);
    // Facing stays in value. The queued count is ARABUILD's id, and one unit is built.
    give("MobileBuild", true, false, 3, "arabuild", -1, 6, 5, 1);
    give("MobileBuild", true, false, 3, nullptr, 2, 6, 5, 1);
    give("BuildingBuild", false, false, 4, "ARABUILD", -1, 7, 5, 4);
    give("VTOL_MobileBuild", true, false, 2, "Wall", -1, 8, 9, 1);

    refuse("NOPE", nullptr, -1);
    refuse("MobileBuild", "NOPE", -1);
    // A type outside the table is not a name, even when the name would resolve.
    refuse("MobileBuild", "ARABUILD", 9);
    // A type the unit's build menu does not hold is not built.
    refuse("MobileBuild", "OTHER", -1);
    refuse("BuildingBuild", "OTHER", -1);

    {
        // A factory's count change adds to the build it already holds, and a
        // negative change takes from it, as the build menu's buttons do.
        Fixture fixture;
        prepare(fixture);
        oa::kingdoms::app::BrainOrderRequest request;
        request.command = "BuildingBuild";
        request.detail = "ARABUILD";
        request.unit_slot = 0;
        request.value = 4;
        request.defs = fixture.defs.get();
        request.def_count = 4;
        ordered_by_other(fixture, request);
        OA_CHECK(oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
        request.value = -1;
        OA_CHECK(oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
        const auto* order = queued(fixture);
        OA_CHECK(order != nullptr && order->kind == 7 && order->count == 5 && order->extra == 3);
        OA_CHECK(order != nullptr && order->next == 0);
        // A unit still being built takes no count change.
        fixture.units[0].build_remaining = 0.5f;
        OA_CHECK(!oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
    }

    {
        // A flying builder's build is the flying build.
        Fixture fixture;
        prepare(fixture);
        fixture.defs[1].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        oa::kingdoms::app::BrainOrderRequest request;
        request.command = "MobileBuild";
        request.detail = "ARABUILD";
        request.unit_slot = 0;
        request.value = 2;
        request.has_point = true;
        request.defs = fixture.defs.get();
        request.def_count = 4;
        ordered_by_other(fixture, request);
        OA_CHECK(oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
        const auto* order = queued(fixture);
        OA_CHECK(order != nullptr && order->kind == 8 && order->count == 5 && order->extra == 1);
    }

    {
        // A special attack fires the unit's third weapon, or the one it has
        // selected. A unit without that weapon is refused the order.
        Fixture fixture;
        prepare(fixture);
        auto& unit = fixture.units[0];
        unit.flags |= OA_KINGDOMS_UNIT_WEAPON_SELECT;
        unit.weapons[0].weapon = 1;
        oa::kingdoms::app::BrainOrderRequest request;
        request.command = "AttackSpecial";
        request.unit_slot = 0;
        request.target_slot = 1;
        request.has_target = true;
        const auto given = [&] {
            return oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request);
        };
        OA_CHECK(!given());
        ordered_by_other(fixture, request);
        OA_CHECK(!given());
        OA_CHECK(unit.node_list == 0);
        // With weapons to select from, the first weapon is the selected one.
        fixture.defs[1].trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
        OA_CHECK(!given());
        unit.flags &= ~OA_KINGDOMS_UNIT_WEAPON_SELECT;
        OA_CHECK(given());
        fixture.defs[1].trait_flags = 0;
        OA_CHECK(!given());
        unit.weapons[2].weapon = 2;
        OA_CHECK(given());
        const auto* order = queued(fixture);
        OA_CHECK(order != nullptr && order->kind == 9);
    }

    {
        // An id of zero keeps the index the order already named.
        Fixture fixture;
        prepare(fixture);
        fixture.defs[1].id = 0;
        oa::kingdoms::app::BrainOrderRequest request;
        request.command = "MobileBuild";
        request.unit_slot = 0;
        request.type = 1;
        request.value = 4;
        request.has_point = true;
        request.defs = fixture.defs.get();
        request.def_count = 4;
        ordered_by_other(fixture, request);
        const uint16_t menu[1]{1};
        request.products = menu;
        fixture.defs[1].build_list_a = 1;
        OA_CHECK(oa::kingdoms::app::issue_brain_order(fixture.env, fixture.units, 2, 0, request));
        const auto* order = queued(fixture);
        OA_CHECK(order != nullptr && order->kind == 6 && order->count == 1 && order->extra == 1);
    }

    OA_CHECK(oa::kingdoms::app::BrainOrderRequest{}.target_slot == -1);
    Fixture missing;
    prepare(missing);
    oa::kingdoms::app::BrainOrderRequest nowhere;
    nowhere.command = "MOVE";
    nowhere.unit_slot = 0;
    nowhere.has_point = true;
    OA_CHECK(!oa::kingdoms::app::issue_brain_order(missing.env, nullptr, 2, 0, nowhere));
    return oa::test::check_exit_status();
}
