// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/mission_units.hpp"
#include "oa/sim/match_runtime/command.hpp"
#include "oa/data/mission_types.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <string_view>

namespace {
using namespace oa;
using namespace oa::sim::mission_units;

struct Order {
    uint8_t kind{};
    Unit* target{};
    int32_t x{};
    int32_t z{};
    int32_t a{};
    int32_t b{};
    bool operator==(const Order&) const = default;
};

struct Orders {
    std::array<Order, 16> list{};
    size_t count{};
    bool operator==(const Orders&) const = default;
};

/// Checks that mixed-case commands with decimal points, signs and whitespace
/// queue the same orders as their whole-number spellings.
void script_orders() {
    Unit actor{}, friend_unit{};
    data::campaign::MissionUnit row{};
    row.ident = "Home";
    row.unit_name = "Yard";
    Unit* placed[] = {&friend_unit};
    const CreatedUnits created{&row, placed, 1};
    Hooks hooks{};
    hooks.type_id = [](void*, const char* name) -> uint16_t {
        return std::string_view(name) == "Yard" ? 12 : 0;
    };
    hooks.order_for = [](void*, OrderCategory category, Unit&, Unit*, const FixedVec3*) {
        return static_cast<uint8_t>(category);
    };
    hooks.order_named = [](void*, const char* name) {
        return data::mission_types::index_for_name(name);
    };
    hooks.queue_order = [](void* context,
                           uint8_t kind,
                           uint32_t flags,
                           Unit&,
                           Unit* target,
                           const FixedVec3* point,
                           int32_t a,
                           int32_t b) {
        auto& orders = *static_cast<Orders*>(context);
        OA_CHECK(flags == 1 && orders.count < orders.list.size());
        if (orders.count < orders.list.size())
            orders.list[orders.count++] = {
                kind, target, point ? point->x : 0, point ? point->z : 0, a, b
            };
    };
    const auto run = [&](const char* line) {
        Orders orders;
        hooks.context = &orders;
        ScriptPoint point{};
        actor.flags = 32;
        run_unit_script(actor, line, created, point, hooks);
        return orders;
    };
    const auto plain = run("m 12 3,u 12 3,a Yard,g HOME,b Yard 2,bw 3,w 2 -7,wa yard");
    OA_CHECK(plain.count == 9 && actor.flags == 0);
    OA_CHECK(plain.list[0].kind == 2 && plain.list[0].x == 786432 && plain.list[0].z == 196608);
    OA_CHECK(plain.list[1].kind == 5 && plain.list[2].kind == 10 && plain.list[2].a == 12);
    OA_CHECK(plain.list[3].target == &friend_unit && plain.list[3].kind == 7);
    OA_CHECK(plain.list[4].kind == 12 && plain.list[4].a == 12 && plain.list[4].b == 2);
    OA_CHECK(plain.list[5].kind == 13 && plain.list[5].b == 3);
    OA_CHECK(plain.list[6].kind == 66 && plain.list[6].a == 60 && plain.list[6].b == -7);
    OA_CHECK(plain.list[7].kind == 67 && plain.list[7].target == &friend_unit);
    OA_CHECK(plain.list[8].kind == 24);
    OA_CHECK(run("M +1.2e1 3.,U,A Yard,G home,B Yard +2,BW 003,W .2E+1 -7,WA YARD") == plain);
    const auto incomplete = run("m 2 3,m 1e- 5");
    OA_CHECK(incomplete.count == 3 && incomplete.list[1].kind == 2);
    OA_CHECK(incomplete.list[1].x == 65536 && incomplete.list[1].z == 327680);
    const auto rounded = run("m 16777219 3");
    OA_CHECK(rounded.count == 2 && rounded.list[0].kind == 2);
    OA_CHECK(rounded.list[0].x == 131072);
    OA_CHECK(run("Bw").count == 1 && actor.flags == 32);
    OA_CHECK(run("o 1 2").count == 0 && actor.flags == 0x240020);
    OA_CHECK(run("O 2 1").count == 0 && actor.flags == 0x180020);
    const auto explicit_orders = run("a 1 2, p 1 2, d, s");
    OA_CHECK(explicit_orders.count == 4 && actor.flags == 0);
    OA_CHECK(
        explicit_orders.list[2].kind == 39 && explicit_orders.list[2].a == 1 &&
        explicit_orders.list[2].b == 0
    );
    OA_CHECK(run("A 1 2, P 1 2, D, S").count == 4 && actor.flags == 0);
    OA_CHECK(run("g nowhere, a nowhere, b nowhere").count == 0 && actor.flags == 32);
    OA_CHECK(run("wa nowhere").list[0].target == &actor);
}

/// Checks that adjacent capability bits do not grant repair or pickup permission.
void capabilities() {
    using namespace oa::sim::match_runtime;
    CommandSource builder{};
    builder.can_move = true;
    builder.object_present = true;
    builder.abilities_byte1 = 2;
    CommandTarget ally{};
    ally.allied = true;
    ally.unit_flags = 0x10000000;
    ally.health = 50;
    ally.max_health = 100;
    OA_CHECK(resolve_combat_command(2, builder, ally, 0) == "RepairUnit");
    builder.flags_byte1 = 8;
    OA_CHECK(resolve_combat_command(2, builder, ally, 0) == "VTOL_RepairUnit");

    RepairEligibility repair{2, 0, 2, 50, 100, 1, 3, 5, 10};
    OA_CHECK(can_repair_target(repair));
    repair.source_abilities_byte1 = 1;
    OA_CHECK(!can_repair_target(repair));
    repair.source_abilities_byte1 = 2;
    repair.source_type_flags = 0x800;
    OA_CHECK(!can_repair_target(repair));
    repair.source_type_flags = 0x200800;
    OA_CHECK(can_repair_target(repair));
    repair.target_occupancy = 2;
    OA_CHECK(!can_repair_target(repair));
    LoadEligibility load{1, 8, 1, 3, 0, 1, true, 3, 1, 0, 1, 327680, 0, 5};
    OA_CHECK(can_load_target(load));
    load.source_flags_byte1 = 1;
    OA_CHECK(!can_load_target(load));
    load.source_flags_byte1 = 8;
    load.target_abilities_byte2 = 8;
    OA_CHECK(!can_load_target(load));
    load.target_abilities_byte2 = 0;
    load.target_occupancy = 2;
    OA_CHECK(!can_load_target(load));
    load.target_occupancy = 0;
    load.source_abilities_byte1 = 2;
    OA_CHECK(!can_load_target(load));
}
} // namespace

int main() {
    script_orders();
    capabilities();
    return oa::test::check_exit_status();
}
