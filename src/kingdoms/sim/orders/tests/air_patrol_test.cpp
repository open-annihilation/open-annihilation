// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL patrol and air-to-air orders.
//
// Every case below states what the two routines did for one set of inputs: the result, the
// bytes of the order they changed, the generator state they left, and each call they made to a
// routine outside them, with its arguments and what it answered. The test builds the same
// inputs, answers each call as the case says, and checks all of it. The calls to the order
// queue (a new order, its queueing, its release, the nearby builder, the chosen order) are made
// to the queue's own routines; they show as the orders those routines leave in the store and the
// unit's queue. The nearby builder is asked for too: every case here has the unit's fire order set
// so that the question is answered without a search, and finds nobody.

#include "oa/kingdoms/sim/orders/air_patrol.hpp"

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace orders = oa::kingdoms::sim::orders;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::CellPoint;
using orders::KingdomsOrder;
using orders::OrderQueueEnv;

namespace {

/// A position a recorded call was given, with the call's row in its block and the argument it was.
struct PointRow {
    uint32_t call{};
    uint8_t argument{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/air_patrol_test.txt"};

enum VtolPatrolBuffer : int8_t { vtol_patrol_unit, vtol_patrol_definition, vtol_patrol_weapon, vtol_patrol_motion, vtol_patrol_order, vtol_patrol_target, vtol_patrol_target_definition, vtol_patrol_linked, vtol_patrol_other, vtol_patrol_first_block, vtol_patrol_second_block, vtol_patrol_goal, vtol_patrol_game };

struct VtolPatrolCase {
    const char* name{};
    oa::test::Ref unit_ref{};
    oa::test::Ref order_ref{};
    uint32_t events{};
    uint32_t esi{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_foot{};
    uint16_t unit_heading{};
    int32_t unit_alt{};
    uint8_t unit_stage{};
    uint32_t unit_flags{};
    uint16_t definition_run{};
    int16_t definition_cruise{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    uint8_t weapon_flags{};
    int16_t motion_pace{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint8_t target_activity{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    uint32_t target_definition_traits{};
    uint32_t linked_marks{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    int32_t game_gravity{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    oa::test::Ref game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into vtol_patrol_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_patrol_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VtolPatrolCalled : uint8_t { vtol_patrol_calls_selected, vtol_patrol_calls_busy, vtol_patrol_calls_clear_busy, vtol_patrol_calls_aim_unit, vtol_patrol_calls_aim_point, vtol_patrol_calls_clear_target, vtol_patrol_calls_heading, vtol_patrol_calls_alloc, vtol_patrol_calls_free, vtol_patrol_calls_name, vtol_patrol_calls_construct, vtol_patrol_calls_destroy, vtol_patrol_calls_queue_head, vtol_patrol_calls_queue_front, vtol_patrol_calls_span, vtol_patrol_calls_rewrite, vtol_patrol_calls_begin_flight, vtol_patrol_calls_goal_point, vtol_patrol_calls_goal_target, vtol_patrol_calls_hold, vtol_patrol_calls_replace, vtol_patrol_calls_pick, vtol_patrol_calls_chosen };

inline const auto& vtol_patrol_cases = reference_file.cases<VtolPatrolCase, 31>("vtol_patrol");
inline const auto& vtol_patrol_changes = reference_file.changes<129>("vtol_patrol");
inline const auto& vtol_patrol_calls = reference_file.calls<VtolPatrolCalled, 13, 149>("vtol_patrol");

// clang-format on

// clang-format off
enum AirToAirBuffer : int8_t { air_to_air_unit, air_to_air_definition, air_to_air_weapon, air_to_air_motion, air_to_air_order, air_to_air_target, air_to_air_target_definition, air_to_air_linked, air_to_air_other, air_to_air_first_block, air_to_air_second_block, air_to_air_goal, air_to_air_game };

struct AirToAirCase {
    const char* name{};
    oa::test::Ref unit_ref{};
    oa::test::Ref order_ref{};
    uint32_t events{};
    uint32_t esi{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    int16_t unit_foot{};
    uint16_t unit_heading{};
    int32_t unit_alt{};
    uint8_t unit_stage{};
    uint32_t unit_flags{};
    uint16_t definition_run{};
    int16_t definition_cruise{};
    uint32_t definition_traits{};
    int32_t weapon_range{};
    uint8_t weapon_flags{};
    int16_t motion_pace{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    oa::test::Ref order_target{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int16_t order_mark_x{};
    int16_t order_mark_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    oa::test::Ref order_next{};
    uint8_t target_activity{};
    int32_t target_x{};
    int32_t target_y{};
    int32_t target_z{};
    uint32_t target_flags{};
    uint32_t target_definition_traits{};
    uint32_t linked_marks{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    int32_t game_gravity{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    oa::test::Ref game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into air_to_air_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_to_air_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirToAirCalled : uint8_t { air_to_air_calls_selected, air_to_air_calls_busy, air_to_air_calls_clear_busy, air_to_air_calls_aim_unit, air_to_air_calls_aim_point, air_to_air_calls_clear_target, air_to_air_calls_heading, air_to_air_calls_alloc, air_to_air_calls_free, air_to_air_calls_name, air_to_air_calls_construct, air_to_air_calls_destroy, air_to_air_calls_queue_head, air_to_air_calls_queue_front, air_to_air_calls_span, air_to_air_calls_rewrite, air_to_air_calls_begin_flight, air_to_air_calls_goal_point, air_to_air_calls_goal_target, air_to_air_calls_hold, air_to_air_calls_replace, air_to_air_calls_pick, air_to_air_calls_chosen };

inline const auto& air_to_air_cases = reference_file.cases<AirToAirCase, 29>("air_to_air");
inline const auto& air_to_air_changes = reference_file.changes<208>("air_to_air");
inline const auto& air_to_air_calls = reference_file.calls<AirToAirCalled, 13, 162>("air_to_air");

// clang-format on

// clang-format off
/// Every position the recorded calls of vtol patrol were given, by call row and argument.
inline constexpr PointRow vtol_patrol_points[] = {
    {2u, 0, 16777216, 0, 33554432},
    {2u, 1, 285224837, 0, 33577603},
    {4u, 2, 11829024, 0, -100571071},
    {10u, 2, 50331648, 0, 67108864},
    {16u, 2, 50331648, 0, 67108864},
    {29u, 0, 16777216, 0, 33554432},
    {29u, 1, 48234495, 0, 33554432},
    {31u, 2, 16777216, 0, -113246208},
    {36u, 0, 16777216, 0, 33554432},
    {36u, 1, 285224837, 0, 33577603},
    {38u, 2, 13483883, 0, -100636610},
    {46u, 1, 50331648, 0, 67108864},
    {47u, 0, 16777216, 0, 33554432},
    {47u, 1, 50331648, 0, 67108864},
    {49u, 2, -46333952, 0, 33554432},
    {57u, 2, -77594624, 0, 33554432},
    {66u, 3, 50331648, 0, 67108864},
    {90u, 0, 42309417, 27882253, -889499541},
    {90u, 1, 42557757, 76151609, 204474259},
    {92u, 2, -353842116, 27882253, -1266688149},
    {114u, 3, 588071273, 1934494130, 58640687},
    {128u, 2, 26781594, 53543460, 34830396},
    {134u, 3, 302707120, 1936744791, 669681052},
};
// clang-format on

// clang-format off
/// Every position the recorded calls of air to air were given, by call row and argument.
inline constexpr PointRow air_to_air_points[] = {
    {4u, 2, 15969216, 0, -31973568},
    {11u, 2, 16777216, 0, -31981568},
    {17u, 0, 1048576, 0, 536870912},
    {17u, 1, 12582912, 0, 20971520},
    {19u, 2, -51380224, 0, 536870912},
    {33u, 2, 50331648, 0, 67108864},
    {40u, 2, -179830784, 0, 33554432},
    {49u, 2, -147820184, 17005896, 529987813},
    {62u, 2, -1193696557, 66193148, 11713396},
    {76u, 2, 804991264, 1729557701, 9133922},
    {82u, 3, 202908775, 781976996, 50802544},
    {88u, 0, 2062231884, 1848061006, 1839448042},
    {88u, 1, 2062231884, 1848061006, -12582912},
    {90u, 2, 2092420684, 1848061006, 1882315242},
    {97u, 2, 42886051, 897267069, 481345273},
    {132u, 3, 504143736, 46124251, -786351276},
    {155u, 1, 21281676, 40188552, 568529953},
};
// clang-format on

// ---- the two blocks agree on their buffers and their calls --------------------------------

template <typename Enumeration>
constexpr int id(Enumeration value) {
    return static_cast<int>(value);
}

enum Buffer : int {
    b_unit,
    b_definition,
    b_weapon,
    b_motion,
    b_order,
    b_target,
    b_target_definition,
    b_linked,
    b_other,
    b_first_block,
    b_second_block,
    b_goal,
    b_game,
};

enum Called : int {
    c_selected,
    c_busy,
    c_clear_busy,
    c_aim_unit,
    c_aim_point,
    c_clear_target,
    c_heading,
    c_alloc,
    c_free,
    c_name,
    c_construct,
    c_destroy,
    c_queue_head,
    c_queue_front,
    c_span,
    c_rewrite,
    c_begin_flight,
    c_goal_point,
    c_goal_target,
    c_hold,
    c_replace,
    c_pick,
    c_chosen,
};

static_assert(id(vtol_patrol_unit) == id(b_unit) && id(vtol_patrol_order) == id(b_order));
static_assert(id(vtol_patrol_target) == id(b_target) && id(vtol_patrol_linked) == id(b_linked));
static_assert(
    id(vtol_patrol_other) == id(b_other) && id(vtol_patrol_first_block) == id(b_first_block)
);
static_assert(
    id(vtol_patrol_second_block) == id(b_second_block) && id(vtol_patrol_goal) == id(b_goal)
);
static_assert(id(vtol_patrol_motion) == id(b_motion) && id(vtol_patrol_game) == id(b_game));
static_assert(id(air_to_air_unit) == id(b_unit) && id(air_to_air_order) == id(b_order));
static_assert(id(air_to_air_target) == id(b_target) && id(air_to_air_linked) == id(b_linked));
static_assert(
    id(air_to_air_other) == id(b_other) && id(air_to_air_first_block) == id(b_first_block)
);
static_assert(
    id(air_to_air_second_block) == id(b_second_block) && id(air_to_air_goal) == id(b_goal)
);
static_assert(id(air_to_air_motion) == id(b_motion) && id(air_to_air_game) == id(b_game));
static_assert(
    id(vtol_patrol_calls_selected) == id(c_selected) && id(vtol_patrol_calls_chosen) == id(c_chosen)
);
static_assert(
    id(vtol_patrol_calls_construct) == id(c_construct) && id(vtol_patrol_calls_alloc) == id(c_alloc)
);
static_assert(
    id(vtol_patrol_calls_goal_point) == id(c_goal_point) && id(vtol_patrol_calls_pick) == id(c_pick)
);
static_assert(
    id(air_to_air_calls_selected) == id(c_selected) && id(air_to_air_calls_chosen) == id(c_chosen)
);
static_assert(
    id(air_to_air_calls_construct) == id(c_construct) && id(air_to_air_calls_alloc) == id(c_alloc)
);
static_assert(
    id(air_to_air_calls_goal_point) == id(c_goal_point) && id(air_to_air_calls_pick) == id(c_pick)
);

// The offsets the cases name are the fields of the records the routines read.
static_assert(offsetof(KingdomsUnit, motion) == 0x08 && offsetof(KingdomsUnit, pos_x) == 0x68);
static_assert(offsetof(KingdomsUnit, pos_y) == 0x6c && offsetof(KingdomsUnit, pos_z) == 0x70);
static_assert(
    offsetof(KingdomsUnit, footprint_x) == 0x78 && offsetof(KingdomsUnit, heading) == 0x7e
);
static_assert(offsetof(KingdomsUnit, stage) == 0x12a && offsetof(KingdomsUnit, flags) == 0x130);
static_assert(offsetof(KingdomsUnit, activity) == 0x114 && offsetof(KingdomsUnit, def) == 0xb4);
static_assert(offsetof(KingdomsUnitDef, attack_run_length) == 0x234);
static_assert(offsetof(KingdomsUnitDef, cruise_alt) == 0x23a);
static_assert(offsetof(KingdomsUnitDef, trait_flags) == 0x260);
static_assert(offsetof(KingdomsWeapon, range) == 0x90 && offsetof(KingdomsWeapon, flags) == 0xc8);
static_assert(offsetof(KingdomsGame, screen_div_x) == 0x19e90);
static_assert(offsetof(KingdomsGame, screen_div_y) == 0x19e94);
static_assert(offsetof(KingdomsGame, gravity) == 0x19ecc);
static_assert(offsetof(KingdomsGame, altitude_limit) == 0x19f30);
static_assert(offsetof(KingdomsGame, sim_tick) == 0x19f44);

// ---- the world one case runs in --------------------------------------------------------------

constexpr uint32_t first_unit_token = 0x1000;
constexpr uint32_t unit_stride = 0x138;
constexpr uint32_t slot_order = 1;
constexpr uint32_t slot_linked = 2;
constexpr uint32_t slot_queued = 3;
constexpr uint32_t first_free_slot = 4;
constexpr uint32_t order_capacity = 8;
constexpr uint32_t goal_slots = 4;
constexpr int max_rows = 64;

uint32_t token_of(int index) {
    return first_unit_token + static_cast<uint32_t>(index) * unit_stride;
}

/// One reference of a recorded case, as the case states it: a buffer of the case and an offset
/// into it. Buffer -1 is a plain number, -2 a place not compared, -3 a constant of the game.
struct Val {
    int buffer{};
    int64_t offset{};
};

/// One call of a case to a routine outside the two.
struct Row {
    int routine{};
    int argument_count{};
    Val argument[13]{};
    Val result{};
    uint32_t index{};
};

struct World {
    KingdomsGame game{};
    KingdomsUnit units[3]{};
    KingdomsUnitDef defs[2]{};
    KingdomsWeapon weapon{};
    KingdomsOrder orders[order_capacity]{};
    orders::OrderStore store{};
    uint8_t order_in_use[order_capacity + 1]{};
    uint8_t goal_bytes[goal_slots * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[goal_slots]{};
    orders::GoalStore goals{};
    orders::ScriptKind script{};
    KingdomsPlayer player{};
    OrderQueueEnv env{};
    orders::AirPatrolGoal dummy_goal{};
    orders::AirPatrolHooks hooks{};
    uint32_t random_state = 1;
    int16_t pace = 0;
    int32_t held = 0;
    Row rows[max_rows]{};
    int row_count = 0;
    int cursor = 0;
    bool bad = false;
    const char* name = "";
    int deferred[max_rows]{};
    int deferred_count = 0;
};

World* g = nullptr;
const PointRow* g_points = nullptr;
std::size_t g_point_count = 0;

bool is_deferred(int routine) {
    return routine == c_alloc || routine == c_free || routine == c_construct ||
           routine == c_destroy || routine == c_queue_head || routine == c_queue_front ||
           routine == c_pick;
}

void fail(const char* what) {
    if (!g->bad)
        std::fprintf(stderr, "case \"%s\": %s\n", g->name, what);
    g->bad = true;
    OA_CHECK(false && "a case disagrees with the recorded calls");
}

void drain_deferred() {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
}

const Row* take(int routine) {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
    if (g->cursor >= g->row_count || g->rows[g->cursor].routine != routine) {
        fail("a call the program did not make, or made out of order");
        return nullptr;
    }
    return &g->rows[g->cursor++];
}

/// Where a goal slot of the store sits among the program's allocations: first or second.
Val val_of_goal_slot(const void* pointer) {
    const auto* at = static_cast<const uint8_t*>(pointer);
    const std::ptrdiff_t offset = at - g->goal_bytes;
    const int goal_index = static_cast<int>(offset / orders::goal_slot_bytes);
    const int order_count = static_cast<int>(g->store.cursor - slot_queued);
    // The orders and the goals of one call are taken in the order the call needs them. Each order the
    // call made before this goal counts, and so does each goal before it.
    const int ordinal = goal_index + (order_count > 0 ? order_count : 0);
    return {ordinal == 0 ? b_first_block : b_second_block, 0};
}

Val val_of(const void* pointer) {
    if (pointer == nullptr)
        return {-1, 0};
    if (pointer == &g->units[0])
        return {b_unit, 0};
    if (pointer == &g->units[1])
        return {b_target, 0};
    if (pointer == &g->units[2])
        return {b_other, 0};
    if (pointer == &g->orders[slot_order])
        return {b_order, 0};
    if (pointer == &g->dummy_goal)
        return {b_goal, 0};
    if (pointer >= g->goal_bytes && pointer < g->goal_bytes + sizeof g->goal_bytes)
        return val_of_goal_slot(pointer);
    return {-9, 0};
}

/// A plain number as the cases state it: the 32-bit word the program passed.
Val number(int32_t value) {
    return {-1, static_cast<int64_t>(static_cast<uint32_t>(value))};
}

Val number(uint32_t value) {
    return {-1, static_cast<int64_t>(value)};
}

bool same(const Val& expected, const Val& actual) {
    if (expected.buffer == -2 || expected.buffer == -3)
        return true;
    return expected.buffer == actual.buffer && expected.offset == actual.offset;
}

void check_argument(const Row& row, int index, const Val& actual) {
    if (index >= row.argument_count || !same(row.argument[index], actual))
        fail("an argument differs from the recorded call");
}

void check_point(const Row& row, int index, const CellPoint& point) {
    for (std::size_t at = 0; at < g_point_count; ++at) {
        if (g_points[at].call == row.index && g_points[at].argument == index) {
            if (g_points[at].x != point.x || g_points[at].y != point.y || g_points[at].z != point.z)
                fail("a position differs from the recorded call");
            return;
        }
    }
    fail("a recorded call has no position to compare with");
}

// ---- the calls the routines make to units not declared yet ------------------------------------

uint32_t selected_weapon(void*, KingdomsUnit& unit) {
    const Row* row = take(c_selected);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    return static_cast<uint32_t>(row->result.offset);
}

const KingdomsWeapon* definition_weapon(void*, const KingdomsUnitDef&, int32_t) {
    return &g->weapon;
}

const KingdomsWeapon* carried_weapon(void*, const KingdomsUnit&, int32_t) {
    return &g->weapon;
}

/// What the order piece's sleep does to an order: sets bit 0 of the pieces word and stores the tick
/// plus the delay as the wake tick.
void sleep_order(void*, KingdomsOrder& order, int32_t delay) {
    order.pieces |= 1u;
    order.wake_tick = g->game.sim_tick + static_cast<uint32_t>(delay);
}

int32_t within_span(void*, KingdomsUnit& unit, int32_t mode, int32_t span) {
    const Row* row = take(c_span);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(mode));
    check_argument(*row, 2, number(span));
    return static_cast<int32_t>(row->result.offset);
}

void rewrite_squad(void*, KingdomsUnit& unit) {
    const Row* row = take(c_rewrite);
    if (row != nullptr)
        check_argument(*row, 0, val_of(&unit));
}

void begin_flight(void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth) {
    const Row* row = take(c_begin_flight);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, number(third));
    check_argument(*row, 3, number(fourth));
}

void set_weapon_busy(void*, KingdomsUnit& unit, uint32_t which) {
    const Row* row = take(c_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_busy(void*, KingdomsUnit& unit, uint32_t which) {
    const Row* row = take(c_clear_busy);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(which));
}

void clear_weapon_target(void*, KingdomsUnit& unit, uint8_t slot) {
    const Row* row = take(c_clear_target);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(slot));
}

void aim_unit(void*, KingdomsUnit& unit, KingdomsUnit* target, uint32_t slot) {
    const Row* row = take(c_aim_unit);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(target));
    check_argument(*row, 2, number(slot));
}

void aim_point(void*, KingdomsUnit& unit, const CellPoint& point, uint32_t slot) {
    const Row* row = take(c_aim_point);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_point(*row, 1, point);
    check_argument(*row, 2, number(slot));
}

uint32_t heading_between(void*, const CellPoint& from, const CellPoint& to) {
    const Row* row = take(c_heading);
    if (row == nullptr)
        return 0;
    check_point(*row, 0, from);
    check_point(*row, 1, to);
    return static_cast<uint32_t>(row->result.offset);
}

orders::AirPatrolGoal*
goal_at_point(void*, orders::AirPatrolGoal& slot, KingdomsOrder& order, const CellPoint& point) {
    const Row* row = take(c_goal_point);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_point(*row, 2, point);
    return &g->dummy_goal;
}

orders::AirPatrolGoal*
goal_at_target(void*, orders::AirPatrolGoal& slot, KingdomsOrder& order, KingdomsUnit& target) {
    const Row* row = take(c_goal_target);
    if (row == nullptr)
        return &g->dummy_goal;
    check_argument(*row, 0, val_of(&slot));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, val_of(&target));
    return &g->dummy_goal;
}

void hold_goal(void*, orders::AirPatrolGoal& goal, int32_t hold) {
    const Row* row = take(c_hold);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&goal));
    check_argument(*row, 1, number(hold));
}

void replace_bound(void*, KingdomsOrder& order, orders::AirPatrolGoal* goal) {
    const Row* row = take(c_replace);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&order));
    check_argument(*row, 1, val_of(goal));
}

int16_t motion_pace(void*, const KingdomsUnit&) {
    return g->pace;
}

int32_t held_altitude(void*, const KingdomsUnit&) {
    return g->held;
}

// ---- the calls the order queue makes ------------------------------------------------------------

KingdomsPlayer* on_player(void*, oa::kingdoms::oa_ref32) {
    return &g->player;
}

const orders::ScriptKind* on_script(void*, uint8_t) {
    return &g->script;
}

const KingdomsUnitDef* on_definition(void*, oa::kingdoms::oa_ref32 ref) {
    return ref < 2 ? &g->defs[ref] : nullptr;
}

/// The name asked for, as the program asked for it: the script of a seek, of the formation move, or of
/// the step-out, told apart by the order built straight after.
const char* name_for(const Row& construct) {
    const bool positioned = construct.argument[3].buffer != -1 || construct.argument[3].offset != 0;
    if (positioned)
        return "VTOL_SEEKATTACK";
    if (static_cast<uint32_t>(construct.argument[6].offset) == 0xfffffffcu)
        return "VTOL_Move_Formation";
    return "VTOL_StepOut";
}

uint8_t on_kind_name(void*, const char* name) {
    const Row* row = take(c_name);
    if (row == nullptr)
        return 0;
    for (int at = g->cursor; at < g->row_count; ++at) {
        if (g->rows[at].routine == c_construct) {
            if (std::strcmp(name, name_for(g->rows[at])) != 0)
                fail("a script was asked for by another name");
            return static_cast<uint8_t>(g->rows[at].argument[1].offset);
        }
    }
    fail("a script name was asked for and no order was built");
    return 0;
}

uint32_t on_weapon(void*, KingdomsUnit&) {
    return 0;
}

void install(World& world) {
    world.hooks.selected_weapon = selected_weapon;
    world.hooks.definition_weapon = definition_weapon;
    world.hooks.carried_weapon = carried_weapon;
    world.hooks.sleep_order = sleep_order;
    world.hooks.within_span = within_span;
    world.hooks.rewrite_squad = rewrite_squad;
    world.hooks.begin_flight = begin_flight;
    world.hooks.set_weapon_busy = set_weapon_busy;
    world.hooks.clear_weapon_busy = clear_weapon_busy;
    world.hooks.clear_weapon_target = clear_weapon_target;
    world.hooks.aim_unit = aim_unit;
    world.hooks.aim_point = aim_point;
    world.hooks.heading_between = heading_between;
    world.hooks.goal_at_point = goal_at_point;
    world.hooks.goal_at_target = goal_at_target;
    world.hooks.hold_goal = hold_goal;
    world.hooks.replace_bound = replace_bound;
    world.hooks.motion_pace = motion_pace;
    world.hooks.held_altitude = held_altitude;
}

/// A world with nothing from any case in it: three units, two definitions, a queue holding one order.
void reset(World& world) {
    world.game = KingdomsGame{};
    world.game.unit_array_begin = first_unit_token;
    world.game.unit_array_end = token_of(3);
    for (KingdomsUnit& unit : world.units)
        unit = KingdomsUnit{};
    for (KingdomsUnitDef& def : world.defs)
        def = KingdomsUnitDef{};
    world.weapon = KingdomsWeapon{};
    for (KingdomsOrder& order : world.orders)
        order = KingdomsOrder{};
    std::memset(world.goal_bytes, 0, sizeof world.goal_bytes);
    std::memset(world.order_in_use, 0, sizeof world.order_in_use);
    std::memset(world.goal_in_use, 0, sizeof world.goal_in_use);
    for (uint32_t slot = slot_order; slot < first_free_slot; ++slot)
        world.order_in_use[slot] = 1;
    world.store.orders = world.orders;
    world.store.in_use = world.order_in_use;
    world.store.capacity = order_capacity;
    world.store.cursor = slot_queued;
    world.goals.bytes = world.goal_bytes;
    world.goals.in_use = world.goal_in_use;
    world.goals.slot_count = goal_slots;
    world.goals.cursor = goal_slots - 1;
    world.script = orders::ScriptKind{};
    world.script.marks = 0x600;
    world.player = KingdomsPlayer{};
    world.player.occupied = 1;
    world.player.status = 1;
    world.dummy_goal = orders::AirPatrolGoal{};
    for (int index = 0; index < 3; ++index) {
        world.units[index].slot_index = static_cast<uint16_t>(index);
        world.units[index].seat = 1;
    }
    world.units[2].flags = OA_KINGDOMS_UNIT_ALIVE | 3u;
    world.units[1].def = 1;
    world.orders[slot_queued].kind = 1;
    world.units[0].node_list = slot_queued;
    world.env = OrderQueueEnv{};
    world.env.game = &world.game;
    world.env.units = world.units;
    world.env.unit_count = 3;
    world.env.unit_defs = world.defs;
    world.env.orders = &world.store;
    world.env.goals = &world.goals;
    world.env.hooks.context = &world;
    world.env.hooks.player_from_ref = on_player;
    world.env.hooks.script_at = on_script;
    world.env.hooks.unit_definition = on_definition;
    world.env.hooks.kind_for_name = on_kind_name;
    world.env.hooks.weapon_slot = on_weapon;
    world.random_state = 1;
    world.pace = 0;
    world.held = 0;
    world.row_count = 0;
    world.cursor = 0;
    world.deferred_count = 0;
    world.bad = false;
}

template <typename Ref>
Val val_from(const Ref& ref) {
    return {ref.buffer, ref.offset};
}

template <typename Call>
void load_rows(const Call* calls, uint32_t first, uint32_t count) {
    g->row_count = static_cast<int>(count);
    for (uint32_t at = 0; at < count; ++at) {
        const Call& call = calls[first + at];
        Row& row = g->rows[at];
        row.routine = static_cast<int>(call.called);
        row.argument_count = call.argument_count;
        for (int index = 0; index < call.argument_count; ++index)
            row.argument[index] = val_from(call.arguments[index]);
        row.result = val_from(call.result);
        row.index = first + at;
    }
}

template <typename Case>
void place_inputs(const Case& c) {
    World& w = *g;
    KingdomsUnit& unit = w.units[0];
    unit.motion = c.unit_motion.buffer == b_motion ? 0x77u : 0u;
    unit.pos_x = c.unit_x;
    unit.pos_y = c.unit_y;
    unit.pos_z = c.unit_z;
    unit.footprint_x = c.unit_foot;
    unit.heading = c.unit_heading;
    unit.stage = static_cast<int8_t>(c.unit_stage);
    unit.flags = c.unit_flags;
    unit.def = 0;
    w.held = c.unit_alt;
    w.defs[0].attack_run_length = c.definition_run;
    w.defs[0].cruise_alt = c.definition_cruise;
    w.defs[0].trait_flags = c.definition_traits;
    w.weapon.range = c.weapon_range;
    w.weapon.flags = c.weapon_flags;
    w.pace = c.motion_pace;
    KingdomsOrder& order = w.orders[slot_order];
    order.state = c.order_state;
    order.pieces = c.order_pieces;
    order.target = c.order_target.buffer == b_target ? token_of(1) : 0u;
    order.pos_x = c.order_x;
    order.pos_y = c.order_y;
    order.pos_z = c.order_z;
    order.mark_x = c.order_mark_x;
    order.mark_z = c.order_mark_z;
    order.count = c.order_count;
    order.extra = c.order_extra;
    order.limit = c.order_limit;
    order.marks = c.order_marks;
    order.next = c.order_next.buffer == b_linked ? slot_linked : 0u;
    KingdomsUnit& target = w.units[1];
    target.flags = c.target_flags;
    target.activity = c.target_activity;
    target.pos_x = c.target_x;
    target.pos_y = c.target_y;
    target.pos_z = c.target_z;
    w.defs[1].trait_flags = c.target_definition_traits;
    w.orders[slot_linked].marks = c.linked_marks;
    w.game.screen_div_x = c.game_screen_div_x;
    w.game.screen_div_y = c.game_screen_div_y;
    w.game.gravity = c.game_gravity;
    w.game.altitude_limit = c.game_altitude_limit;
    w.game.sim_tick = c.game_sim_tick;
    w.random_state = c.esi;
}

/// The orders a case's allocations, constructions and queueings left in the store and the unit's
/// queue, checked against the recorded calls that made them.
void check_made_orders() {
    World& w = *g;
    uint32_t made = 0;
    uint32_t goals = 0;
    uint32_t slot = first_free_slot;
    uint32_t constructed = 0;
    for (int at = 0; at < w.deferred_count; ++at) {
        const Row& row = w.rows[w.deferred[at]];
        if (row.routine == c_alloc) {
            if (row.argument[0].offset == 0x72) {
                ++made;
            } else if (row.argument[0].offset == 0x36) {
                ++goals;
            } else {
                fail("an allocation of another size");
            }
        } else if (row.routine == c_construct) {
            slot = first_free_slot + constructed++;
            if (slot > w.store.cursor) {
                fail("an order was built that the store does not hold");
                continue;
            }
            const KingdomsOrder& order = w.orders[slot];
            if (order.kind != static_cast<uint8_t>(row.argument[1].offset))
                fail("an order was built of another kind");
            // An order of no kind is released straight after, which unlinks it from the unit it was
            // built for.
            const bool released =
                at + 1 < w.deferred_count && w.rows[w.deferred[at + 1]].routine == c_destroy;
            const uint32_t subject =
                row.argument[2].buffer == b_target && !released ? token_of(1) : 0u;
            if (order.target != subject)
                fail("an order was built for another unit");
            if (released && w.units[1].callback_list != 0)
                fail("an order of no kind was left linked to its unit");
            if (order.count != static_cast<int32_t>(row.argument[4].offset) ||
                order.extra != static_cast<int32_t>(row.argument[5].offset) ||
                order.limit != static_cast<int32_t>(row.argument[6].offset))
                fail("an order was built with other numbers");
            if (row.argument[3].buffer != -1 || row.argument[3].offset != 0) {
                bool found = false;
                for (std::size_t point = 0; point < g_point_count; ++point) {
                    if (g_points[point].call == row.index && g_points[point].argument == 3) {
                        found = true;
                        if (order.pos_x != g_points[point].x || order.pos_y != g_points[point].y ||
                            order.pos_z != g_points[point].z)
                            fail("an order was built at another position");
                    }
                }
                if (!found)
                    fail("an order was built at a position the case does not state");
            } else if (order.pos_x != 0 || order.pos_y != 0 || order.pos_z != 0) {
                fail("an order was built at a position the case does not state");
            }
            if (order.span_a != 0 || order.span_b != 0 || order.span_c != 0 || order.span_d != 0 ||
                order.span_e != 0 || order.span_f != 0)
                fail("an order was built with spans");
        } else if (row.routine == c_pick) {
            if (row.result.buffer != -1 || row.result.offset != 0)
                fail("the nearby builder found a unit, which this test does not build");
        } else if (row.routine == c_queue_head) {
            if (w.units[0].node_list != slot || w.orders[slot].next != slot_queued ||
                w.order_in_use[slot] == 0)
                fail("an order was not queued at the head");
        } else if (row.routine == c_queue_front) {
            if (w.units[0].node_list != slot_queued || w.orders[slot_queued].next != slot ||
                w.order_in_use[slot] == 0)
                fail("an order was not queued at the end");
        } else if (row.routine == c_destroy) {
            if (w.orders[slot].kind != 0 || w.units[0].node_list != slot_queued ||
                w.orders[slot_queued].next != 0 || w.order_in_use[slot] != 0)
                fail("an order of no kind was queued or kept");
        }
    }
    const uint32_t expected_cursor = slot_queued + made;
    if (w.store.cursor != expected_cursor)
        fail("the store handed out another number of orders than the program built");
    uint32_t goals_held = 0;
    for (const uint8_t held : w.goal_in_use)
        goals_held += held != 0 ? 1u : 0u;
    if (goals_held != goals)
        fail("the goal store holds another number of goals than the program built");
}

template <typename Case, typename Change, typename Call, typename Entry>
void run_block(
    const Case* cases,
    std::size_t case_count,
    const Change* changes,
    const Call* calls,
    const PointRow* points,
    std::size_t point_count,
    Entry entry
) {
    g_points = points;
    g_point_count = point_count;
    for (std::size_t index = 0; index < case_count; ++index) {
        const Case& c = cases[index];
        World& w = *g;
        reset(w);
        w.name = c.name;
        place_inputs(c);
        load_rows(calls, c.first_call, c.call_count);
        KingdomsOrder& order = w.orders[slot_order];
        uint8_t expected[sizeof(KingdomsOrder)];
        std::memcpy(expected, &order, sizeof expected);
        for (uint32_t at = 0; at < c.change_count; ++at) {
            const Change& change = changes[c.first_change + at];
            if (change.buffer == b_order && change.offset < sizeof expected)
                expected[change.offset] = change.value;
            else
                fail("a change outside the order");
        }
        const int32_t result =
            entry(w.units[0], w.defs[0], order, c.events, w.random_state, w.env, w.hooks);
        drain_deferred();
        if (w.cursor < w.row_count)
            fail("the program made calls this routine did not");
        if (result != c.result)
            fail("the result differs");
        uint8_t actual[sizeof(KingdomsOrder)];
        std::memcpy(actual, &order, sizeof actual);
        if (std::memcmp(actual, expected, sizeof actual) != 0)
            fail("the order differs");
        const uint32_t state_after = c.random_state_written ? c.random_state_after : c.esi;
        if (w.random_state != state_after)
            fail("the generator state differs");
        for (int at = 0; at < w.row_count; ++at) {
            if (w.rows[at].routine == c_chosen)
                fail("the chosen order was asked for, which this test does not build");
        }
        check_made_orders();
    }
}

// ---- what the recorded cases cannot show: the program reads a field twice, and ends -------------------------------------------------

uint32_t quiet_selected(void*, KingdomsUnit&) {
    return 0x105;
}

uint8_t quiet_kind(void*, const char*) {
    return 7;
}

int32_t quiet_outside(void*, KingdomsUnit&, int32_t, int32_t) {
    return 1;
}

void quiet_busy(void*, KingdomsUnit&, uint32_t) {
}

void quiet_clear_busy(void*, KingdomsUnit&, uint32_t) {
}

int32_t quiet_span(void*, KingdomsUnit&, int32_t, int32_t) {
    return 0;
}

uint32_t quiet_heading(void*, const CellPoint&, const CellPoint&) {
    return 0;
}

orders::AirPatrolGoal*
quiet_goal(void*, orders::AirPatrolGoal& slot, KingdomsOrder&, const CellPoint&) {
    return &slot;
}

/// A world a hand-built patrol runs in, every call answered at once.
void quiet_world() {
    reset(*g);
    g->hooks = orders::AirPatrolHooks{};
    g->hooks.selected_weapon = quiet_selected;
    g->hooks.definition_weapon = definition_weapon;
    g->hooks.set_weapon_busy = quiet_busy;
    g->hooks.clear_weapon_busy = quiet_clear_busy;
    g->hooks.within_span = quiet_span;
    g->hooks.heading_between = quiet_heading;
    g->hooks.goal_at_point = quiet_goal;
    g->env.hooks.kind_for_name = quiet_kind;
    g->hooks.hold_goal = [](void*, orders::AirPatrolGoal&, int32_t) {};
    g->hooks.replace_bound = [](void*, KingdomsOrder&, orders::AirPatrolGoal*) {};
    KingdomsUnit& unit = g->units[0];
    unit.flags = OA_KINGDOMS_UNIT_ARMED | OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_FIRE_ORDER;
    unit.motion = 0x77;
    g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
    g->weapon.flags = OA_KINGDOMS_WEAPON_DROPPED;
    g->orders[slot_order].state = 1;
    g->orders[slot_order].pos_x = 3 << 16;
    g->orders[slot_order].pos_z = 4 << 16;
}

int held_calls = 0;

/// The altitude the unit holds, as the unit answers the first time it is asked and not the second.
int32_t held_altitude_changing(void*, const KingdomsUnit&) {
    return held_calls++ == 0 ? g->game.altitude_limit : g->game.altitude_limit + 1;
}

/// The altitude step reads the held altitude a second time before it turns the unit back. A unit
/// whose second reading differs waits: no goal is built and the order is left as it was.
void check_second_reading() {
    quiet_world();
    held_calls = 0;
    g->hooks.held_altitude = held_altitude_changing;
    g->hooks.carried_weapon = carried_weapon;
    g->weapon.flags = 0;
    g->weapon.range = 4;
    g->game.altitude_limit = 77;
    KingdomsOrder& order = g->orders[slot_order];
    order.state = 7;
    order.count = 2;
    const int32_t result = orders::sim_order_air_to_air(
        g->units[0], g->defs[0], order, 0, g->random_state, g->env, g->hooks
    );
    OA_CHECK(result == 2);
    OA_CHECK(held_calls == 2);
    OA_CHECK(g->goal_in_use[0] == 0 && g->goal_in_use[1] == 0);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(order.count == 3);
}

void run_quiet() {
    (void)orders::sim_order_vtol_patrol(
        g->units[0], g->defs[0], g->orders[slot_order], 0, g->random_state, g->env, g->hooks
    );
}

/// One state of the order store: which slots hold an order, the slot handed out last, and the slot
/// the next order takes.
struct OrderSlotCase {
    uint8_t in_use[order_capacity]{};
    uint32_t cursor{};
    uint32_t expected{};
};

/// The slot taken is the first free one after the one handed out last, wrapping past the end, and
/// never slot 0.
void check_order_slots() {
    static const OrderSlotCase cases[] = {
        {{1, 1, 1, 1, 0, 0, 0, 0}, 3, 4},
        {{1, 1, 1, 1, 0, 0, 0, 0}, 7, 4},
        {{1, 1, 1, 1, 0, 0, 0, 0}, 4, 5},
        {{1, 1, 1, 1, 1, 0, 1, 1}, 5, 5},
        {{1, 1, 1, 1, 1, 1, 1, 0}, 3, 7},
    };
    for (const OrderSlotCase& c : cases) {
        quiet_world();
        g->orders[slot_order].marks = 0;
        g->orders[slot_order].next = 0;
        std::memcpy(g->order_in_use, c.in_use, sizeof c.in_use);
        g->store.cursor = c.cursor;
        const int32_t result = orders::sim_order_vtol_patrol(
            g->units[0], g->defs[0], g->orders[slot_order], 0x2, g->random_state, g->env, g->hooks
        );
        OA_CHECK(result == 5);
        OA_CHECK(g->store.cursor == c.expected);
        OA_CHECK(g->order_in_use[c.expected] == 1);
        OA_CHECK(g->orders[c.expected].kind == 7);
    }
}

/// One state of the goal store.
struct GoalSlotCase {
    uint8_t in_use[goal_slots]{};
    uint32_t cursor{};
    uint32_t expected{};
};

/// The goal slot taken is the first free one after the one handed out last, wrapping past the end,
/// and the goal's bytes are clear.
void check_goal_slots() {
    static const GoalSlotCase cases[] = {
        {{0, 0, 0, 0}, 3, 0},
        {{0, 0, 0, 0}, 0, 1},
        {{1, 1, 0, 1}, 2, 2},
        {{1, 1, 1, 0}, 0, 3},
        {{0, 1, 1, 1}, 1, 0},
    };
    for (const GoalSlotCase& c : cases) {
        quiet_world();
        std::memset(g->goal_bytes, 0xaa, sizeof g->goal_bytes);
        std::memcpy(g->goal_in_use, c.in_use, sizeof c.in_use);
        g->goals.cursor = c.cursor;
        const int32_t result = orders::sim_order_vtol_patrol(
            g->units[0], g->defs[0], g->orders[slot_order], 0, g->random_state, g->env, g->hooks
        );
        OA_CHECK(result == 1);
        OA_CHECK(g->goals.cursor == c.expected);
        OA_CHECK(g->goal_in_use[c.expected] == 1);
        const uint8_t* goal = g->goal_bytes + c.expected * orders::goal_slot_bytes;
        for (std::size_t at = 0; at < sizeof(orders::AirPatrolGoal); ++at)
            OA_CHECK(goal[at] == 0);
        OA_CHECK(goal[sizeof(orders::AirPatrolGoal)] == 0xaa);
    }
}

void call_full_orders() {
    quiet_world();
    for (uint8_t& held : g->order_in_use)
        held = 1;
    g->orders[slot_order].state = 3;
    g->orders[slot_order].marks = 0x200;
    run_quiet();
}

void call_full_goals() {
    quiet_world();
    g->goals.slot_count = 0;
    run_quiet();
}

void call_unset() {
    quiet_world();
    g->hooks.selected_weapon = nullptr;
    run_quiet();
}

void call_bad_token() {
    quiet_world();
    g->orders[slot_order].target = token_of(1) + 1;
    run_quiet();
}

void call_token_past_units() {
    quiet_world();
    g->orders[slot_order].target = token_of(3);
    run_quiet();
}

void call_token_below_units() {
    quiet_world();
    g->orders[slot_order].target = first_unit_token - 1;
    run_quiet();
}

/// A squad link the span step follows, with the span step's draw going the way that follows it.
void quiet_squad_link(uint32_t slot) {
    quiet_world();
    g->hooks.within_span = quiet_outside;
    g->random_state = 127775;
    g->orders[slot_order].state = 3;
    g->orders[slot_order].marks = 0x08000000;
    g->orders[slot_order].next = slot;
}

void call_link_past_store() {
    quiet_squad_link(order_capacity);
    g->order_in_use[order_capacity] = 1;
    run_quiet();
}

void call_link_free_slot() {
    quiet_squad_link(6);
    run_quiet();
}

void check_ends() {
    oa::test::expect_not_implemented("unit token", call_token_past_units);
    oa::test::expect_not_implemented("unit token", call_token_below_units);
    oa::test::expect_not_implemented("order link", call_link_past_store);
    oa::test::expect_not_implemented("order link", call_link_free_slot);
    oa::test::expect_abort("list full: order\n", call_full_orders);
    oa::test::expect_abort("list full: goal\n", call_full_goals);
    oa::test::expect_not_implemented("selected_weapon", call_unset);
    oa::test::expect_not_implemented("unit token", call_bad_token);
}

} // namespace

int main() {
    static World world;
    g = &world;
    install(world);
    run_block(
        vtol_patrol_cases,
        sizeof vtol_patrol_cases / sizeof vtol_patrol_cases[0],
        vtol_patrol_changes,
        vtol_patrol_calls,
        vtol_patrol_points,
        sizeof vtol_patrol_points / sizeof vtol_patrol_points[0],
        orders::sim_order_vtol_patrol
    );
    run_block(
        air_to_air_cases,
        sizeof air_to_air_cases / sizeof air_to_air_cases[0],
        air_to_air_changes,
        air_to_air_calls,
        air_to_air_points,
        sizeof air_to_air_points / sizeof air_to_air_points[0],
        orders::sim_order_air_to_air
    );
    check_second_reading();
    check_order_slots();
    check_goal_slots();
    check_ends();
    return oa::test::check_exit_status();
}
