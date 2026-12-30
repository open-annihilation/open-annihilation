// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission string selection, starting units and condition storage.
#include "oa/kingdoms/sim/scenario/mission_units.hpp"

#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::scenario;
using namespace oa::kingdoms::sim::scenario::mission_units;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/mission_units_test.txt"
};

enum MissionTextBuffer : int8_t { mission_text_schema };

struct MissionTextCase {
    oa::test::Ref self{};
    int32_t slot{};
    uint32_t schema_first{};
    uint32_t schema_profile{};
    uint32_t schema_last{};
    oa::test::Ref result{};
};

inline const auto& mission_text_cases = reference_file.cases<MissionTextCase, 6>("mission_text");

enum MissionSpawnBuffer : int8_t {
    mission_spawn_game,
    mission_spawn_mission,
    mission_spawn_rows,
    mission_spawn_kind,
    mission_spawn_live,
    mission_spawn_one,
    mission_spawn_two,
    mission_spawn_scratch
};

struct MissionSpawnCase {
    const char* name{};
    oa::test::Ref game_mission{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint32_t game_last_occupied{};
    uint8_t game_last_status{};
    uint8_t game_last_index{};
    uint32_t game_spare_occupied{};
    uint8_t game_spare_status{};
    oa::test::Ref mission_rows{};
    int32_t mission_count{};
    uint32_t rows_type{};
    uint32_t rows_orders{};
    int32_t rows_point[3]{};
    uint16_t rows_heading{};
    int16_t rows_health{};
    int16_t rows_mana{};
    uint16_t rows_kills{};
    uint8_t rows_seat{};
    uint8_t rows_flags{};
    uint32_t rows_second_type{};
    uint32_t rows_second_orders{};
    uint8_t rows_second_seat{};
    uint16_t kind_id{};
    uint32_t live_damage{};
    uint32_t live_build_count{};
    oa::test::Ref one_def{};
    /// Bit pattern.
    uint32_t one_max{};
    uint32_t one_flags{};
    oa::test::Ref two_def{};
    /// Bit pattern.
    uint32_t two_max{};
    uint32_t two_flags{};
    oa::test::Ref match{};
    /// Index into mission_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MissionSpawnCalled : uint8_t {
    mission_spawn_calls_reserve,
    mission_spawn_calls_lookup,
    mission_spawn_calls_snap,
    mission_spawn_calls_place,
    mission_spawn_calls_orders,
    mission_spawn_calls_release
};

using MissionSpawnCall = oa::test::Call<MissionSpawnCalled, 10>;

inline const auto& mission_spawn_cases =
    reference_file.cases<MissionSpawnCase, 19>("mission_spawn");
inline const auto& mission_spawn_changes = reference_file.changes<191>("mission_spawn");
inline const auto& mission_spawn_calls =
    reference_file.calls<MissionSpawnCalled, 10, 112>("mission_spawn");

void test_paths() {
    for (const auto& c : mission_text_cases) {
        mission_state::Mission mission{};
        std::memcpy(mission.strings[0], &c.schema_first, 4);
        std::memcpy(mission.strings[6], &c.schema_profile, 4);
        std::memcpy(mission.strings[8], &c.schema_last, 4);
        const auto* result = sim_mission_string(mission, c.slot);
        const auto* base = reinterpret_cast<const char*>(&mission);
        OA_CHECK(
            result == (c.result.buffer == mission_text_schema ? base + c.result.offset : nullptr)
        );
    }
}

// One seat per placement call, including calls that return no unit.
struct SeatTrace {
    std::string_view name;
    std::array<uint8_t, 2> seats{};
    size_t count{};

    constexpr SeatTrace(std::string_view label, std::initializer_list<uint8_t> values) {
        name = label;
        for (uint8_t value : values)
            seats[count++] = value;
    }
};

constexpr SeatTrace placement_seats[] = {
    {"empty", {}},
    {"both orders", {0, 9}},
    {"no first order", {0, 9}},
    {"no second order", {0, 9}},
    {"unknown then valid", {9}},
    {"failed placement", {0, 9}},
    {"seat zero", {}},
    {"seat eleven", {}},
    {"unoccupied", {}},
    {"absent", {}},
    {"ordinary index", {0}},
    {"inactive", {}},
    {"watching", {}},
    {"unit with no orders", {0}},
    {"empty build list", {0}},
    {"one build option", {0}},
    {"fractional mana", {0}},
    {"both orders reversed", {9, 0}},
    {"zero maximum", {0, 9}},
};
static_assert(std::size(placement_seats) == oa::test::row_count<decltype(mission_spawn_cases)>);

struct Start {
    KingdomsGame game{};
    mission_state::Mission mission{};
    std::array<orders::MissionPlacement, 2> rows{};
    KingdomsUnit first{};
    KingdomsUnit second{};
    KingdomsUnitDef type{};
    KingdomsUnitDef defs[2]{};
    core::units::UnitEnv env{};
    map::CellHeightHooks heights{};
    orders::OrderChoiceHooks choice{};
    orders::OrderChoiceView view{};
    orders::OrderTextHooks orders{choice, game, view};
    const char* names[5]{nullptr, "oak", "ash", "guard ash", "move 10 20"};
    int16_t ids[3]{15, 24, 99};
    std::span<const int16_t> builds[2]{{}, ids};
    KingdomsUnit* scratch[3]{&second, &first, &first};
    KingdomsUnit* expected[3]{&second, &first, &first};
    map_script::MapScriptHooks hooks{};
    std::span<const uint8_t> seats{};
    std::span<const MissionSpawnCall> calls{};
    size_t current{};
    size_t next{};

    const MissionSpawnCall& take(MissionSpawnCalled which) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            std::abort();
        const auto& call = calls.front();
        OA_CHECK(call.called == which);
        calls = calls.subspan(1);
        return call;
    }

    static const KingdomsUnitDef* lookup(void* context, const char* name) {
        auto& t = *static_cast<Start*>(context);
        const auto& call = t.take(mission_spawn_calls_lookup);
        OA_CHECK(name == t.names[call.arguments[0].offset]);
        t.current = t.next++;
        t.expected[t.current] = nullptr;
        return call.result.buffer == mission_spawn_kind ? &t.type : nullptr;
    }

    void prepare(size_t index) {
        const auto& c = mission_spawn_cases[index];
        const auto& trace = placement_seats[index];
        OA_CHECK(trace.name == c.name);
        seats = std::span{trace.seats}.first(trace.count);
        calls = std::span{mission_spawn_calls}.subspan(c.first_call, c.call_count);
        game.players[0].occupied = c.game_occupied;
        game.players[0].status = c.game_status;
        game.players[0].index = c.game_index;
        game.players[9].occupied = c.game_last_occupied;
        game.players[9].status = c.game_last_status;
        game.players[9].index = c.game_last_index;
        game.players[10].occupied = c.game_spare_occupied;
        game.players[10].status = c.game_spare_status;
        mission.unit_count = static_cast<uint32_t>(c.mission_count);
        rows[0].unit_name = c.rows_type;
        rows[1].unit_name = c.rows_second_type;
        auto& a = rows[0];
        a.initial_mission = c.rows_orders;
        a.position = {c.rows_point[0], c.rows_point[1], c.rows_point[2]};
        a.angle = static_cast<int16_t>(c.rows_heading);
        a.health_percent = c.rows_health;
        a.mana_percent = c.rows_mana;
        a.kills = static_cast<int16_t>(c.rows_kills);
        a.player = c.rows_seat;
        a.flags = c.rows_flags;
        auto& b = rows[1];
        b.initial_mission = c.rows_second_orders;
        b.player = c.rows_second_seat;
        type.id = c.kind_id;
        defs[1].id = 1;
        defs[1].max_damage = c.live_damage;
        defs[1].build_list_a = c.live_build_count;
        if (c.live_build_count == 1)
            builds[1] = std::span{ids}.first(1);
        first.def = 1;
        first.mana_max = std::bit_cast<float>(c.one_max);
        first.flags = c.one_flags;
        second.def = 1;
        second.mana_max = std::bit_cast<float>(c.two_max);
        second.flags = c.two_flags;
        env.game = &game;
        env.defs = defs;
        env.def_count = 2;
        hooks.context = this;
        hooks.find_def = lookup;
        hooks.units = &env;
        hooks.heights = &heights;
        hooks.order_text = &orders;
        hooks.mission_scale = 7;
        if (c.live_build_count)
            hooks.build_lists = builds;
    }

    void run() {
        sim_spawn_mission_units(mission, rows, names, std::span{scratch}.first(2), hooks);
    }
};

Start* active{};

void test_start() {
    for (size_t i = 0; i < std::size(mission_spawn_cases); ++i) {
        const auto& c = mission_spawn_cases[i];
        auto match = std::make_unique<Start>();
        auto& t = *match;
        t.prepare(i);
        active = &t;
        auto rows = t.rows;
        auto first = t.first;
        auto second = t.second;
        for (const auto& change :
             std::span{mission_spawn_changes}.subspan(c.first_change, c.change_count)) {
            void* target = nullptr;
            switch (change.buffer) {
            case mission_spawn_rows:
                target = rows.data();
                break;
            case mission_spawn_one:
                target = &first;
                break;
            case mission_spawn_two:
                target = &second;
                break;
            default:
                OA_CHECK(false);
                std::abort();
            }
            static_cast<uint8_t*>(target)[change.offset] = change.value;
        }
        const auto& reserve = t.take(mission_spawn_calls_reserve);
        OA_CHECK(reserve.arguments[0].offset == 4 * c.mission_count);
        t.run();
        const auto& release = t.take(mission_spawn_calls_release);
        OA_CHECK(release.arguments[0].buffer == reserve.result.buffer);
        OA_CHECK(t.calls.empty());
        OA_CHECK(t.seats.empty());
        OA_CHECK(std::memcmp(&rows, &t.rows, sizeof rows) == 0);
        OA_CHECK(std::memcmp(&first, &t.first, sizeof first) == 0);
        OA_CHECK(std::memcmp(&second, &t.second, sizeof second) == 0);
        OA_CHECK(std::equal(std::begin(t.scratch), std::end(t.scratch), t.expected));
        active = nullptr;
    }
}

void test_unbound_orders() {
    auto match = std::make_unique<Start>();
    auto& t = *match;
    t.prepare(2);
    active = &t;
    t.take(mission_spawn_calls_reserve);
    t.hooks.order_text = nullptr;
    std::string_view stop;
    sim_spawn_mission_units(
        t.mission, t.rows, t.names, std::span{t.scratch}.first(2), t.hooks, &stop
    );
    OA_CHECK(stop == "sim_parse_order_text");
    OA_CHECK(std::equal(std::begin(t.scratch), std::end(t.scratch), t.expected));
    t.take(mission_spawn_calls_orders);
    t.take(mission_spawn_calls_release);
    OA_CHECK(t.calls.empty());
    OA_CHECK(t.seats.empty());
    active = nullptr;
}

void test_limits() {
    auto match = std::make_unique<Start>();
    auto& t = *match;
    // Only the last row has orders. Its text is the last name in the table.
    t.prepare(2);
    active = &t;
    t.take(mission_spawn_calls_reserve);
    oa::test::expect_not_implemented("mission unit list", [&] {
        sim_spawn_mission_units(t.mission, t.rows, t.names, std::span{t.scratch}.first(1), t.hooks);
    });
    oa::test::expect_not_implemented("mission unit list", [&] {
        sim_spawn_mission_units(t.mission, std::span{t.rows}.first(1), t.names, t.scratch, t.hooks);
    });
    oa::test::expect_not_implemented("mission unit strings", [&] {
        sim_spawn_mission_units(t.mission, t.rows, std::span{t.names}.first(4), t.scratch, t.hooks);
    });
    oa::test::expect_not_implemented("find unit definition", [&] {
        t.hooks.find_def = nullptr;
        t.run();
    });
    oa::test::expect_not_implemented("mission unit definition", [&] {
        t.env.def_count = 1;
        t.run();
    });
    oa::test::expect_not_implemented("mission build list", [&] {
        t.hooks.build_lists = std::span{t.builds}.first(1);
        t.run();
    });
    oa::test::expect_not_implemented("mission build list", [&] {
        t.builds[1] = std::span{t.ids}.first(1);
        t.run();
    });
    active = nullptr;
}
} // namespace

namespace oa::kingdoms::sim::map {
void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def, int32_t& x, int32_t& y, int32_t& z, const CellHeightHooks& heights
) {
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_snap);
    OA_CHECK(&def == &t.type && &heights == &t.heights);
    OA_CHECK(call.arguments[0].buffer == mission_spawn_kind);
    OA_CHECK(call.arguments[1].buffer == mission_spawn_rows);
    OA_CHECK(call.arguments[1].offset == 12 + 40 * static_cast<int64_t>(t.current));
    const auto& data = t.rows[t.current];
    OA_CHECK(x == data.position.x && y == data.position.y && z == data.position.z);
    x = 0x180000;
    y = 0x30000;
    z = 0x380000;
}
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::core::units {
KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t seat,
    uint32_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t selector,
    uint32_t merge,
    uint32_t slot,
    int32_t count_gate,
    int32_t pool
) {
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_place);
    OA_CHECK(&env == &t.env);
    OA_CHECK(!t.seats.empty());
    if (t.seats.empty())
        std::abort();
    OA_CHECK(seat == t.seats.front());
    t.seats = t.seats.subspan(1);
    OA_CHECK(type == static_cast<uint16_t>(call.arguments[1].offset));
    const int64_t args[]{x, y, z, selector, merge, slot, count_gate, pool};
    for (size_t i = 0; i < 8; ++i)
        OA_CHECK(args[i] == call.arguments[i + 2].offset);
    const auto& data = t.rows[t.current];
    OA_CHECK(data.position.x == x && data.position.y == y && data.position.z == z);
    if (call.result.buffer == -1)
        return nullptr;
    auto* unit = call.result.buffer == mission_spawn_one ? &t.first : &t.second;
    t.expected[t.current] = unit;
    return unit;
}
} // namespace oa::kingdoms::sim::core::units

namespace oa::kingdoms::sim::orders {
void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const int16_t> build_ids,
    const char* text,
    const PlacedUnits& placed,
    int32_t scale
) noexcept {
    auto& t = *active;
    const auto& call = t.take(mission_spawn_calls_orders);
    OA_CHECK(&hooks == &t.orders && &def == &t.defs[1]);
    OA_CHECK(scale == 7);
    OA_CHECK(build_ids.size() == def.build_list_a);
    if (!build_ids.empty())
        OA_CHECK(build_ids.data() == t.ids);
    OA_CHECK(&unit == (call.arguments[0].buffer == mission_spawn_one ? &t.first : &t.second));
    OA_CHECK(text == t.names[call.arguments[1].offset]);
    OA_CHECK(call.arguments[2].buffer == -2);
    OA_CHECK(placed.count == static_cast<int32_t>(t.mission.unit_count));
    OA_CHECK(placed.rows.data() == t.rows.data() && placed.rows.size() == t.mission.unit_count);
    OA_CHECK(placed.names.data() == t.names && placed.names.size() == 5);
    OA_CHECK(placed.units.size() == t.mission.unit_count);
    OA_CHECK(std::equal(placed.units.begin(), placed.units.end(), t.expected));
}
} // namespace oa::kingdoms::sim::orders

namespace oa::kingdoms::sim::scenario {
/// Isolates the placement calls from the rest of the map script.
[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::abort();
}
} // namespace oa::kingdoms::sim::scenario

int main() {
    test_paths();
    test_start();
    test_unbound_orders();
    test_limits();
    return oa::test::check_exit_status();
}
