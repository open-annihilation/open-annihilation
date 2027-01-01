// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection and gesture decisions, callback binding, area repairs and damage lookups.
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "../src/seat_selection.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/command_dispatch_test.txt"};

enum RebindBuffer : int8_t { rebind_node, rebind_unit };

struct RebindCase {
    const char* name{};
    oa::test::Ref node_ref{};
    oa::test::Ref target{};
    uint32_t unit_flags{};
    /// Index into rebind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RebindCalled : uint8_t { rebind_calls_detach, rebind_calls_attach };

inline const auto& rebind_cases = reference_file.cases<RebindCase, 5>("rebind");
inline const auto& rebind_calls = reference_file.calls<RebindCalled, 2, 10>("rebind");

enum VisitBuffer : int8_t { visit_visit, visit_rules, visit_actor, visit_target, visit_owner, visit_other };

struct VisitCase {
    const char* name{};
    oa::test::Ref state{};
    oa::test::Ref candidate{};
    oa::test::Ref visit_actor{};
    oa::test::Ref visit_rules{};
    uint32_t visit_apply{};
    uint32_t visit_count{};
    /// Bit pattern.
    uint32_t rules_scale{};
    int32_t rules_radius{};
    /// Bit pattern.
    uint32_t rules_base{};
    uint8_t rules_enemy{};
    uint8_t rules_factor{};
    uint16_t actor_kind{};
    int32_t actor_x{};
    int32_t actor_z{};
    uint32_t actor_flags{};
    oa::test::Ref actor_seat{};
    uint16_t target_kind{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_flags{};
    oa::test::Ref target_seat{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t owner_allied{};
    uint8_t other_index{};
    /// Index into visit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into visit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisitCalled : uint8_t { visit_calls_repair };

inline const auto& visit_cases = reference_file.cases<VisitCase, 22>("visit");
inline const auto& visit_changes = reference_file.changes<10>("visit");
inline const auto& visit_calls = reference_file.calls<VisitCalled, 4, 6>("visit");

enum DamageBuffer : int8_t { damage_weapon, damage_table, damage_head, damage_root, damage_left, damage_right, damage_nil, damage_unit };

struct DamageCase {
    const char* name{};
    oa::test::Ref source{};
    uint32_t key{};
    oa::test::Ref weapon_tree{};
    uint16_t weapon_fallback{};
    oa::test::Ref table_head{};
    oa::test::Ref table_nil{};
    oa::test::Ref head_left{};
    oa::test::Ref head_parent{};
    oa::test::Ref head_right{};
    uint32_t head_key{};
    int32_t head_amount{};
    oa::test::Ref root_left{};
    oa::test::Ref root_parent{};
    oa::test::Ref root_right{};
    uint32_t root_key{};
    int32_t root_amount{};
    oa::test::Ref left_left{};
    oa::test::Ref left_parent{};
    oa::test::Ref left_right{};
    uint32_t left_key{};
    int32_t left_amount{};
    oa::test::Ref right_left{};
    oa::test::Ref right_parent{};
    oa::test::Ref right_right{};
    uint32_t right_key{};
    int32_t right_amount{};
    uint32_t unit_key{};
    uint32_t result{};
};

inline const auto& damage_cases = reference_file.cases<DamageCase, 8>("damage");

enum CategoryBuffer : int8_t { category_weapon, category_table, category_head, category_root, category_left, category_right, category_nil, category_unit, category_first, category_second };

struct CategoryCase {
    const char* name{};
    oa::test::Ref source{};
    oa::test::Ref target{};
    oa::test::Ref weapon_tree{};
    uint16_t weapon_fallback{};
    oa::test::Ref table_head{};
    oa::test::Ref table_nil{};
    oa::test::Ref head_left{};
    oa::test::Ref head_parent{};
    oa::test::Ref head_right{};
    uint32_t head_key{};
    int32_t head_amount{};
    oa::test::Ref root_left{};
    oa::test::Ref root_parent{};
    oa::test::Ref root_right{};
    uint32_t root_key{};
    int32_t root_amount{};
    oa::test::Ref left_left{};
    oa::test::Ref left_parent{};
    oa::test::Ref left_right{};
    uint32_t left_key{};
    int32_t left_amount{};
    oa::test::Ref right_left{};
    oa::test::Ref right_parent{};
    oa::test::Ref right_right{};
    uint32_t right_key{};
    int32_t right_amount{};
    oa::test::Ref unit_definition{};
    uint32_t first_category{};
    uint32_t second_category{};
    uint32_t result{};
};

inline const auto& category_cases = reference_file.cases<CategoryCase, 8>("category");

enum LatchBuffer : int8_t { latch_game };

struct LatchCase {
    const char* name{};
    uint32_t keep{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into latch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into latch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LatchCalled : uint8_t { latch_calls_reset };
using LatchCall = oa::test::Call<LatchCalled, 1>;

inline const auto& latch_cases = reference_file.cases<LatchCase, 6>("latch");
inline const auto& latch_changes = reference_file.changes<6>("latch");
inline const auto& latch_calls = reference_file.calls<LatchCalled, 1, 2>("latch");

enum ChooseBuffer : int8_t { choose_game, choose_gesture };

struct ChooseCase {
    const char* name{};
    uint32_t scratch{};
    oa::test::Ref gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    oa::test::Ref match{};
    /// Index into choose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChooseCalled : uint8_t { choose_calls_count, choose_calls_allow, choose_calls_issue, choose_calls_reset, choose_calls_drag, choose_calls_clear, choose_calls_show };
using ChooseCall = oa::test::Call<ChooseCalled, 7>;

inline const auto& choose_cases = reference_file.cases<ChooseCase, 8>("choose");
inline const auto& choose_changes = reference_file.changes<4>("choose");
inline const auto& choose_calls = reference_file.calls<ChooseCalled, 7, 28>("choose");

enum DispatchBuffer : int8_t { dispatch_game, dispatch_gesture, dispatch_root, dispatch_settings };

struct DispatchCase {
    const char* name{};
    uint32_t scratch{};
    oa::test::Ref gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    oa::test::Ref root_settings{};
    uint8_t settings_plain{};
    oa::test::Ref match{};
    oa::test::Ref config{};
    /// Index into dispatch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchCalled : uint8_t { dispatch_calls_cursor, dispatch_calls_toggle, dispatch_calls_issue, dispatch_calls_reset, dispatch_calls_clear, dispatch_calls_show };
using DispatchCall = oa::test::Call<DispatchCalled, 7>;

inline const auto& dispatch_cases = reference_file.cases<DispatchCase, 9>("dispatch");
inline const auto& dispatch_changes = reference_file.changes<3>("dispatch");
inline const auto& dispatch_calls = reference_file.calls<DispatchCalled, 7, 18>("dispatch");

enum StoredBuffer : int8_t { stored_game, stored_gesture, stored_root, stored_settings };

struct StoredCase {
    const char* name{};
    oa::test::Ref gesture_ref{};
    uint32_t ecx{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    oa::test::Ref root_settings{};
    uint8_t settings_plain{};
    oa::test::Ref match{};
    oa::test::Ref config{};
    /// Index into stored_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StoredCalled : uint8_t { stored_calls_issue };
using StoredCall = oa::test::Call<StoredCalled, 7>;

inline const auto& stored_cases = reference_file.cases<StoredCase, 12>("stored");
inline const auto& stored_calls = reference_file.calls<StoredCalled, 7, 4>("stored");

enum SeatBuffer : int8_t { seat_game, seat_gesture, seat_units, seat_hot };

struct SeatCase {
    const char* name{};
    uint32_t scratch{};
    oa::test::Ref gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint8_t game_seat{};
    oa::test::Ref game_pool{};
    oa::test::Ref game_end{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_last{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    oa::test::Ref game_hot{};
    int32_t game_count{};
    int32_t game_x0{};
    int32_t game_z0{};
    int32_t game_y0{};
    int32_t game_x1{};
    int32_t game_z1{};
    int32_t game_y1{};
    uint32_t gesture_flags{};
    uint8_t units_seat0{};
    uint8_t units_seat4{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_x1{};
    int32_t units_y1{};
    int32_t units_z1{};
    uint8_t units_seat1{};
    int32_t units_x2{};
    int32_t units_y2{};
    int32_t units_z2{};
    uint8_t units_seat2{};
    int32_t units_x3{};
    int32_t units_y3{};
    int32_t units_z3{};
    uint8_t units_seat3{};
    oa::test::Ref units_carrier{};
    uint32_t units_follow{};
    uint32_t units_remaining{};
    uint16_t hot_ids[6]{};
    oa::test::Ref match{};
    /// Index into seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatCalled : uint8_t { seat_calls_allow, seat_calls_issue, seat_calls_reset, seat_calls_show, seat_calls_refresh, seat_calls_sound };
using SeatCall = oa::test::Call<SeatCalled, 7>;

inline const auto& seat_cases = reference_file.cases<SeatCase, 42>("seat");
inline const auto& seat_changes = reference_file.changes<48>("seat");
inline const auto& seat_calls = reference_file.calls<SeatCalled, 7, 60>("seat");

enum BestBuffer : int8_t { best_game, best_target, best_carrier, best_list, best_a, best_b, best_c };

struct BestCase {
    const char* name{};
    uint32_t command{};
    uint32_t skip{};
    uint8_t game_local{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t target_flags{};
    uint8_t target_seat{};
    /// Bit pattern.
    uint32_t target_build{};
    uint32_t target_follow{};
    oa::test::Ref target_carrier{};
    uint32_t carrier_flags{};
    oa::test::Ref list_first{};
    oa::test::Ref list_second{};
    oa::test::Ref list_third{};
    uint32_t list_length{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into best_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into best_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BestCalled : uint8_t { best_calls_hover, best_calls_collect, best_calls_resolve, best_calls_release };
using BestCall = oa::test::Call<BestCalled, 4>;

inline const auto& best_cases = reference_file.cases<BestCase, 29>("best");
inline const auto& best_changes = reference_file.changes<2>("best");
inline const auto& best_calls = reference_file.calls<BestCalled, 4, 98>("best");

// clang-format on

template <class Record, class Case, class Change>
void check_changes(
    const Record& after, Record before, const Case& c, const Change* changes, int buffer
) {
    auto* data = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(before));
        if (change.offset < sizeof(before))
            data[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&after, &before, sizeof(before)) == 0);
}

void test_rebinding() {
    for (const auto& c : rebind_cases) {
        struct Chain {
            UnitCallbackNode node{};
            KingdomsUnit unit{};
            uint32_t next{};
        } chain;

        chain.unit.flags = c.unit_flags;
        chain.next = c.first_call;
        RebindHooks hooks{};
        hooks.context = &chain;
        hooks.detach = [](void* context, UnitCallbackNode& node) {
            auto& state = *static_cast<Chain*>(context);
            const auto& call = rebind_calls[state.next++];
            OA_CHECK(call.called == rebind_calls_detach);
            OA_CHECK(call.arguments[0].buffer == rebind_node && &state.node == &node);
        };
        hooks.attach = [](void* context, UnitCallbackNode& node, KingdomsUnit* target) {
            auto& state = *static_cast<Chain*>(context);
            const auto& call = rebind_calls[state.next++];
            OA_CHECK(call.called == rebind_calls_attach);
            OA_CHECK(call.arguments[0].buffer == rebind_node && &state.node == &node);
            OA_CHECK(target == (call.arguments[1].buffer == rebind_unit ? &state.unit : nullptr));
        };
        sim_rebind_if_alive(
            chain.node, c.target.buffer == rebind_unit ? &chain.unit : nullptr, hooks
        );
        OA_CHECK(chain.next == c.first_call + c.call_count);
    }
}

void test_visits() {
    for (const auto& c : visit_cases) {
        KingdomsUnit units[4]{};
        auto& actor = units[visit_actor];
        auto& target = units[visit_target];
        actor.seat = visit_owner;
        actor.type_index = c.actor_kind;
        actor.pos_x = c.actor_x;
        actor.pos_z = c.actor_z;
        actor.flags = c.actor_flags;
        target.seat = visit_other;
        target.type_index = c.target_kind;
        target.pos_x = c.target_x;
        target.pos_z = c.target_z;
        target.flags = c.target_flags;
        target.build_remaining = std::bit_cast<float>(c.target_build);
        KingdomsPlayer seats[6]{};
        seats[visit_owner].allied[3] = c.owner_allied;
        seats[visit_owner].block_after_allied[3] = c.owner_allied;
        seats[visit_other].index = c.other_index;
        AreaRepair rules[2]{};
        rules[visit_rules] = {
            0,
            std::bit_cast<float>(c.rules_scale),
            c.rules_radius,
            std::bit_cast<float>(c.rules_base),
            c.rules_enemy,
            c.rules_factor
        };
        RepairVisit state{0, visit_actor, visit_rules, c.visit_apply, c.visit_count};
        const auto before = state;
        OrderCommandWorld world{};
        world.tables.units = units;
        world.tables.unit_count = 4;
        world.players = seats;
        world.player_count = 6;

        struct Repair {
            KingdomsUnit* units;
            uint32_t next;
            uint32_t end;
        } repair{units, c.first_call, c.first_call + c.call_count};

        RepairVisitHooks hooks{&repair, rules};
        hooks.repair = [](void* context,
                          KingdomsUnit& from,
                          KingdomsUnit& to,
                          float amount,
                          uint8_t charge) -> int32_t {
            auto& log = *static_cast<Repair*>(context);
            OA_CHECK(log.next < log.end);
            if (log.next >= log.end)
                return 0;
            const auto& call = visit_calls[log.next++];
            OA_CHECK(call.called == visit_calls_repair);
            OA_CHECK(&from == &log.units[call.arguments[0].buffer]);
            OA_CHECK(&to == &log.units[call.arguments[1].buffer]);
            OA_CHECK(std::bit_cast<uint32_t>(amount) == call.arguments[2].offset);
            OA_CHECK(charge == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        sim_visit_repair_target(state, target, world, hooks);
        OA_CHECK(repair.next == repair.end);
        check_changes(state, before, c, visit_changes, visit_visit);
    }
}

template <class Ref>
oa_ref32 slot(Ref value) {
    return value.buffer < 0 ? 0u : static_cast<oa_ref32>(value.buffer);
}

template <class Case>
void check_damage(const Case& c) {
    KingdomsWeapon weapon{};
    weapon.damage = slot(c.weapon_tree);
    weapon.damage_default = c.weapon_fallback;
    KingdomsDamageHeader headers[2]{};
    headers[1].head = slot(c.table_head);
    headers[1].nil = slot(c.table_nil);
    KingdomsDamageNode nodes[7]{};
    nodes[2].parent = slot(c.head_parent);
    nodes[3].hash = c.root_key;
    nodes[3].damage = c.root_amount;
    nodes[3].left = slot(c.root_left);
    nodes[3].right = slot(c.root_right);
    nodes[4].hash = c.left_key;
    nodes[4].damage = c.left_amount;
    nodes[4].left = slot(c.left_left);
    nodes[4].right = slot(c.left_right);
    nodes[5].hash = c.right_key;
    nodes[5].damage = c.right_amount;
    nodes[5].left = slot(c.right_left);
    nodes[5].right = slot(c.right_right);
    const DamageTables tables{headers, nodes};
    if constexpr (requires { c.unit_definition; }) {
        KingdomsUnitDef definitions[2]{};
        definitions[0].damage_category = c.first_category;
        definitions[1].damage_category = c.second_category;
        KingdomsUnit unit{};
        unit.def = c.unit_definition.buffer == category_first ? 0u : 1u;
        const auto* target = c.target.buffer == category_unit ? &unit : nullptr;
        OA_CHECK(sim_lookup_unit_damage(weapon, target, definitions, tables) == c.result);
    } else {
        OA_CHECK(sim_map_lookup_or_word(weapon, c.key, tables) == c.result);
    }
}

// The test supplies the three command operations at link time. They check the
// order and arguments of the calls and give the answer for the current case.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    template <class Case>
    void start(const Case& c, std::span<const Call> all) {
        remaining = all.subspan(c.first_call, c.call_count);
    }

    Call take(decltype(Call::called) kind) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty())
            return {};
        auto call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

Calls<SeatCall> seat;
Calls<ChooseCall> choose;
Calls<DispatchCall> dispatch;
Calls<StoredCall> stored;
Calls<BestCall> best;
Calls<LatchCall> latch;
KingdomsUnit selection[7]{};
OrderGesture input{};
KingdomsGame game{};
OrderCommandWorld world{};
OrderCommandHooks commands{};
IssueOrderHooks issue_hooks{};
DispatchHooks desktop{};
UnitList collected{}, local_units{};
uint32_t random_state{}, seed{};
sim::core::walk::WalkHooks walk{};

std::array<KingdomsUnit, 5> pool{};
std::array<KingdomsUnitDef, 5> types{};
OrderSoundHooks sounds{};
int clears{};
constexpr oa_ref32 pool_base = 4096;

int32_t clear(KingdomsGame& match, const sim::core::walk::WalkHooks& hooks) {
    OA_CHECK(&match == &game && &hooks == &walk);
    if (!dispatch.remaining.empty())
        return static_cast<int32_t>(dispatch.take(dispatch_calls_clear).result.offset);
    // The core clears live units across the whole pool, including other seats.
    constexpr uint32_t alive = 0x01000000u;
    constexpr uint32_t selected = 0x10u;
    constexpr uint32_t keep = 0xffffff2fu;
    if (game.unit_array_begin > game.unit_array_end)
        return 0;
    int32_t prior = 0;
    for (auto& unit : std::span(pool).first(
             (game.unit_array_end - game.unit_array_begin) / sizeof(KingdomsUnit) + 1
         )) {
        if ((unit.flags & alive) == 0)
            continue;
        if ((unit.flags & selected) != 0)
            ++prior;
        unit.flags &= keep;
    }
    if (!choose.remaining.empty() && ++clears == 2) {
        const auto call = choose.take(choose_calls_drag);
        OA_CHECK(call.arguments[0].buffer == choose_gesture && call.result.offset == 0);
        OA_CHECK(choose.take(choose_calls_clear).result.offset == prior);
    }
    return prior;
}

DispatchEnv env{
    game,
    world,
    commands,
    issue_hooks,
    desktop,
    collected,
    local_units,
    random_state,
    seed,
    walk,
    clear
};

template <class Call>
void check_issue(
    const Call& call,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script,
    const int32_t* point,
    int32_t a,
    int32_t b,
    int32_t d
) {
    const auto& args = call.arguments;
    OA_CHECK(call.argument_count == 7);
    OA_CHECK(&gesture == &input && args[0].buffer == 1);
    // The mode argument is a byte. Its unused high bytes may belong to the match reference.
    OA_CHECK(command == static_cast<uint8_t>(args[1].offset));
    OA_CHECK(script == args[2].offset);
    OA_CHECK((point != nullptr) == (args[3].buffer == 0));
    if (point) {
        OA_CHECK(args[3].offset == offsetof(KingdomsGame, point_x));
        OA_CHECK(point[0] == game.point_x && point[1] == game.point_z && point[2] == game.point_y);
    }
    OA_CHECK(a == args[4].offset && b == args[5].offset && d == args[6].offset);
}

} // namespace

namespace oa::kingdoms::sim::orders {

int32_t order_command_allowed_without_target(
    uint32_t command,
    const KingdomsGame& match,
    const OrderCommandWorld& view,
    const OrderCommandHooks& hooks
) noexcept {
    OA_CHECK(&match == &game && &view == &world && &hooks == &commands);
    if (!seat.remaining.empty()) {
        const auto call = seat.take(seat_calls_allow);
        OA_CHECK(command == static_cast<uint8_t>(call.arguments[0].offset));
        return static_cast<int32_t>(call.result.offset);
    }
    const auto call = choose.take(choose_calls_allow);
    OA_CHECK(command == static_cast<uint8_t>(call.arguments[0].offset));
    return static_cast<int32_t>(call.result.offset);
}

void sim_issue_build_or_move(
    KingdomsGame& match,
    const IssueTables& tables,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script,
    int32_t* point,
    int32_t a,
    int32_t b,
    int32_t d,
    UnitList& drag,
    UnitList& local,
    uint32_t& state,
    uint32_t& crt,
    const IssueOrderHooks& hooks
) {
    OA_CHECK(&match == &game && &tables == &world.tables && &hooks == &issue_hooks);
    OA_CHECK(&drag == &collected && &local == &local_units);
    OA_CHECK(&state == &random_state && &crt == &seed);
    if (!seat.remaining.empty())
        check_issue(seat.take(seat_calls_issue), gesture, command, script, point, a, b, d);
    else if (!choose.remaining.empty())
        check_issue(choose.take(choose_calls_issue), gesture, command, script, point, a, b, d);
    else if (!dispatch.remaining.empty())
        check_issue(dispatch.take(dispatch_calls_issue), gesture, command, script, point, a, b, d);
    else
        check_issue(stored.take(stored_calls_issue), gesture, command, script, point, a, b, d);
}

int32_t sim_resolve_order_command(
    uint32_t command,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& match,
    const OrderCommandWorld& view,
    const OrderCommandHooks& hooks
) noexcept {
    OA_CHECK(&match == &game && &view == &world && &hooks == &commands);
    const auto call = best.take(best_calls_resolve);
    const auto& args = call.arguments;
    OA_CHECK(command == args[0].offset);
    OA_CHECK(&unit == &selection[args[1].buffer]);
    OA_CHECK(target == (args[2].buffer == best_target ? &selection[best_target] : nullptr));
    OA_CHECK((point != nullptr) == (args[3].buffer == best_game));
    if (point) {
        OA_CHECK(args[3].offset == offsetof(KingdomsGame, point_x));
        OA_CHECK(point->x == game.point_x && point->y == game.point_z && point->z == game.point_y);
    }
    return static_cast<int32_t>(call.result.offset);
}

} // namespace oa::kingdoms::sim::orders

namespace {

void reset(void*, KingdomsGame& match) {
    OA_CHECK(&match == &game);
    if (!choose.remaining.empty())
        choose.take(choose_calls_reset);
    else if (!dispatch.remaining.empty())
        dispatch.take(dispatch_calls_reset);
    else
        latch.take(latch_calls_reset);
    match.order_mode = 1;
    match.command_flags &= ~64u;
}

void test_best() {
    issue_hooks.hover_unit = [](void*, KingdomsGame& match) -> KingdomsUnit* {
        OA_CHECK(&match == &game);
        const auto call = best.take(best_calls_hover);
        return call.result.buffer == best_target ? &selection[best_target] : nullptr;
    };
    uint32_t length{};
    desktop.context = &length;
    desktop.collect = [](void* context, UnitList& list) {
        const auto call = best.take(best_calls_collect);
        OA_CHECK(call.arguments[0].buffer == -2);
        OA_CHECK(list.count == 0 && list.capacity == 3);
        list.count = static_cast<int32_t>(*static_cast<const uint32_t*>(context));
    };
    world.tables.units = selection;
    world.tables.unit_count = 7;
    // A carrier link holds the carrier's place in the match's unit array.
    constexpr oa_ref32 selection_base = 8192;
    const auto saved_begin = game.unit_array_begin;
    const auto saved_end = game.unit_array_end;
    game.unit_array_begin = selection_base;
    game.unit_array_end = selection_base + 6 * sizeof(KingdomsUnit);
    for (const auto& c : best_cases) {
        best.start(c, best_calls);
        game.local_seat = c.game_local;
        game.point_x = c.game_x;
        game.point_z = c.game_z;
        game.point_y = c.game_y;
        auto& target = selection[best_target];
        target.flags = c.target_flags;
        target.seat_byte = c.target_seat;
        target.build_remaining = std::bit_cast<float>(c.target_build);
        target.occupy_follow = c.target_follow;
        target.carrier = c.target_carrier.buffer < 0
                             ? 0u
                             : selection_base + static_cast<oa_ref32>(c.target_carrier.buffer) *
                                                    sizeof(KingdomsUnit);
        selection[best_carrier].flags = c.carrier_flags;
        oa::test::Ref refs[]{c.list_first, c.list_second, c.list_third};
        length = c.list_length;
        KingdomsUnit* list[3]{};
        for (size_t i = 0; i < 3; ++i)
            if (refs[i].buffer >= 0)
                list[i] = &selection[refs[i].buffer];
        OA_CHECK(
            sim_best_order_command(c.command, static_cast<int32_t>(c.skip), {list, 0, 3}, env) ==
            c.result
        );
        // The scratch list is caller-owned. Its release marks the end of the walk.
        const auto release = best.take(best_calls_release);
        OA_CHECK(
            release.arguments[0].buffer == (refs[0].buffer < 0 ? -1 : static_cast<int>(best_list))
        );
        OA_CHECK(best.remaining.empty());
        // The four unit buffers differ in byte one of their list entries.
        constexpr uint32_t tokens[]{0, 0x8800, 0, 0, 0x8d00, 0x8f00, 0x9100};
        std::array<uint32_t, 3> before{}, after{};
        for (size_t i = 0; i < 3; ++i) {
            before[i] = tokens[slot(refs[i])];
            if (list[i])
                after[i] = tokens[list[i] - selection];
        }
        check_changes(after, before, c, best_changes, best_list);
    }
    game.unit_array_begin = saved_begin;
    game.unit_array_end = saved_end;
    desktop.context = nullptr;
}

template <class Case>
void prepare(const Case& c) {
    game.order_mode = c.game_mode;
    game.command_flags = c.game_flags;
    game.point_x = c.game_x;
    game.point_z = c.game_z;
    game.point_y = c.game_y;
    input.flags = c.gesture_flags;
    if constexpr (requires { c.settings_plain; })
        world.plain_command_byte = c.settings_plain;
}

void initialize_pool() {
    game = {};
    pool = {};
    world = {};
    game.unit_array_begin = pool_base;
    game.unit_array_end = pool_base + 4 * sizeof(KingdomsUnit);
    game.players[0].units_begin = game.unit_array_begin;
    game.players[0].units_end = game.unit_array_end;
    world.tables.units = pool.data();
    world.tables.unit_count = static_cast<uint32_t>(pool.size());
    world.tables.definitions = types.data();
    world.tables.definition_count = static_cast<uint32_t>(types.size());
    issue_hooks.envs.sound_hooks = &sounds;
    issue_hooks.envs.sound_override = -1;
    issue_hooks.envs.sound_voice = 1;
    sounds.context = nullptr;
    sounds.play_named_sound = [](void* context,
                                 int32_t id,
                                 const char* cue,
                                 int32_t mode,
                                 int32_t volume) {
        OA_CHECK(std::strcmp(cue, "select") == 0 && mode == 7 && volume == 127);
        if (context == &seat) {
            const auto call = seat.take(seat_calls_sound);
            OA_CHECK(call.arguments[0].buffer == seat_units);
            OA_CHECK(call.arguments[0].offset == id * static_cast<int32_t>(sizeof(KingdomsUnit)));
            OA_CHECK(call.arguments[1].offset == 15);
        } else {
            OA_CHECK(id == 0);
        }
    };
}

void test_seats() {
    for (const auto& c : seat_cases) {
        initialize_pool();
        seat.start(c, seat_calls);
        sounds.context = &seat;
        prepare(c);
        game.local_seat = c.game_seat;
        game.unit_array_begin = pool_base + static_cast<uint32_t>(c.game_pool.offset);
        game.unit_array_end = pool_base + static_cast<uint32_t>(c.game_end.offset);
        auto& player = game.players[game.local_seat];
        player.units_begin = pool_base + static_cast<uint32_t>(c.game_begin.offset);
        player.units_end = pool_base + static_cast<uint32_t>(c.game_last.offset);
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.hot_ids = slot(c.game_hot);
        game.hot_index = c.game_count;
        world.tables.hot_ids = c.game_count > 0 ? c.hot_ids : nullptr;
        world.tables.hot_capacity = std::size(c.hot_ids);
        game.drag_x0 = c.game_x0;
        game.drag_z0 = c.game_z0;
        game.drag_y0 = c.game_y0;
        game.drag_x1 = c.game_x1;
        game.drag_z1 = c.game_z1;
        game.drag_y1 = c.game_y1;
        pool[0].seat_byte = c.units_seat0;
        pool[4].seat_byte = c.units_seat4;
        pool[0].flags = c.units_flags0;
        pool[1].flags = c.units_flags1;
        pool[2].flags = c.units_flags2;
        pool[3].flags = c.units_flags3;
        pool[4].flags = c.units_flags4;
        pool[1].pos_x = c.units_x1;
        pool[1].pos_y = c.units_y1;
        pool[1].pos_z = c.units_z1;
        pool[1].seat_byte = c.units_seat1;
        pool[2].pos_x = c.units_x2;
        pool[2].pos_y = c.units_y2;
        pool[2].pos_z = c.units_z2;
        pool[2].seat_byte = c.units_seat2;
        pool[3].pos_x = c.units_x3;
        pool[3].pos_y = c.units_y3;
        pool[3].pos_z = c.units_z3;
        pool[3].seat_byte = c.units_seat3;
        pool[1].carrier = c.units_carrier.buffer < 0
                              ? 0u
                              : pool_base + static_cast<uint32_t>(c.units_carrier.offset);
        pool[1].occupy_follow = c.units_follow;
        pool[1].build_remaining = std::bit_cast<float>(c.units_remaining);
        for (uint32_t i = 0; i < pool.size(); ++i) {
            pool[i].def = i;
            types[i].sound_class = static_cast<int32_t>(i);
        }
        auto expected_game = game;
        auto expected_units = pool;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto change = seat_changes[i];
            if (change.buffer == seat_game) {
                OA_CHECK(change.offset < sizeof(expected_game));
                if (change.offset < sizeof(expected_game))
                    reinterpret_cast<uint8_t*>(&expected_game)[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == seat_units && change.offset < sizeof(expected_units));
                if (change.offset < sizeof(expected_units))
                    reinterpret_cast<uint8_t*>(&expected_units)[change.offset] = change.value;
            }
        }
        sim_issue_or_select(input, c.scratch, env);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&pool, &expected_units, sizeof(pool)) == 0);
        OA_CHECK(seat.remaining.empty());
    }
}

void test_clicks() {
    desktop.reset = reset;
    desktop.refresh_selection = [](void*) {
        if (!choose.remaining.empty()) {
            const auto call = choose.take(choose_calls_drag);
            OA_CHECK(call.arguments[0].buffer == choose_gesture);
            OA_CHECK(call.result.offset == 1);
        } else {
            seat.take(seat_calls_refresh);
        }
    };
    desktop.cursor = [](void*) {
        return static_cast<int32_t>(dispatch.take(dispatch_calls_cursor).result.offset);
    };
    desktop.toggle = [](void*, const OrderGesture& gesture) {
        const auto call = dispatch.take(dispatch_calls_toggle);
        OA_CHECK(&gesture == &input && call.arguments[0].buffer == dispatch_gesture);
    };
    desktop.show_desktop = [](void*) {
        if (!choose.remaining.empty()) {
            choose.take(choose_calls_show);
        } else if (!dispatch.remaining.empty()) {
            dispatch.take(dispatch_calls_show);
        } else {
            seat.take(seat_calls_show);
        }
    };
    for (const auto& c : latch_cases) {
        latch.start(c, latch_calls);
        game.command_flags = c.game_flags;
        game.order_mode = c.game_mode;
        const auto before = game;
        sim_latch_command_bit(game, c.keep, desktop);
        check_changes(game, before, c, latch_changes, latch_game);
        OA_CHECK(latch.remaining.empty());
    }
    // The box is a point at the origin. A previously selected unit stands
    // outside it so that a toggle can preserve that selection.
    initialize_pool();
    for (const auto& c : choose_cases) {
        choose.start(c, choose_calls);
        clears = 0;
        prepare(c);
        pool = {};
        const auto name = std::string_view(c.name);
        if (name == "select" || name == "drag")
            pool[1].flags = 0x01000020;
        if (name != "none" && name != "select") {
            pool[2].flags = 0x01000030;
            pool[2].pos_x = 65536;
        }
        if (name == "reset")
            pool[3].flags = 0x01000030;
        OA_CHECK(
            seat_selection::selected_count(game, world.tables) ==
            choose.take(choose_calls_count).result.offset
        );
        const auto before = game;
        sim_issue_or_select(input, c.scratch, env);
        check_changes(game, before, c, choose_changes, choose_game);
        OA_CHECK(choose.remaining.empty());
    }
    for (const auto& c : dispatch_cases) {
        dispatch.start(c, dispatch_calls);
        prepare(c);
        const auto before = game;
        sim_dispatch_order_command(input, c.scratch, env);
        check_changes(game, before, c, dispatch_changes, dispatch_game);
        OA_CHECK(dispatch.remaining.empty());
    }
    for (const auto& c : stored_cases) {
        stored.start(c, stored_calls);
        prepare(c);
        const auto before = game;
        sim_issue_stored_order(input, c.ecx, env);
        OA_CHECK(std::memcmp(&game, &before, sizeof(game)) == 0);
        OA_CHECK(stored.remaining.empty());
    }
}

void test_invalid_bindings() {
    oa::test::expect_abort([] {
        KingdomsUnit units[2]{};
        units[0].flags = 1;
        units[1].type_index = 1;
        units[1].seat = 1;
        units[1].flags = 0x1000000;
        KingdomsPlayer players[2]{};
        players[1].index = 11;
        OrderCommandWorld view{};
        view.tables.units = units;
        view.tables.unit_count = 2;
        view.players = players;
        view.player_count = 2;
        AreaRepair rules[1]{};
        RepairVisit state{};
        sim_visit_repair_target(state, units[1], view, {nullptr, rules});
    });
    oa::test::expect_abort([] {
        desktop.collect = [](void*, UnitList& list) { list.count = -1; };
        (void)sim_best_order_command(1, 1, {}, env);
    });
    oa::test::expect_abort([] {
        desktop.collect = [](void*, UnitList& list) { list.count = 1; };
        KingdomsUnit* spare[1]{&selection[best_a]};
        (void)sim_best_order_command(1, 1, {spare, 0, 0}, env);
    });
    oa::test::expect_abort([] { sim_latch_command_bit(game, 0, {}); });
    oa::test::expect_abort([] {
        initialize_pool();
        game.local_seat = 11;
        (void)seat_selection::local_window(game);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        game.unit_array_begin = 0;
        (void)seat_selection::unit_at(game, world.tables, 0);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        (void)seat_selection::unit_at(game, world.tables, pool_base - 312);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        (void)seat_selection::unit_at(game, world.tables, pool_base + 1);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        game.unit_array_end = pool_base + 3 * 312;
        (void)seat_selection::unit_at(game, world.tables, pool_base + 4 * 312);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        world.tables.unit_count = 4;
        (void)seat_selection::unit_at(game, world.tables, pool_base + 4 * 312);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        world.tables.units = nullptr;
        (void)seat_selection::unit_at(game, world.tables, pool_base);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        desktop.show_desktop = [](void*) {};
        game.hot_index = 1;
        world.tables.hot_capacity = 1;
        sim_issue_or_select(input, 0, env);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        desktop.show_desktop = [](void*) {};
        uint16_t ids[1]{};
        world.tables.hot_ids = ids;
        game.hot_index = 1;
        sim_issue_or_select(input, 0, env);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        pool[0].flags = 0x01000020;
        sim_issue_or_select(input, 0, env);
    });
    oa::test::expect_abort([] {
        initialize_pool();
        desktop.refresh_selection = [](void*) {};
        issue_hooks.envs.sound_hooks = nullptr;
        pool[0].flags = 0x01000020;
        sim_issue_or_select(input, 0, env);
    });
}

} // namespace

int main() {
    test_invalid_bindings();
    test_rebinding();
    test_visits();
    for (const auto& c : damage_cases)
        check_damage(c);
    for (const auto& c : category_cases)
        check_damage(c);
    test_best();
    test_clicks();
    test_seats();
    return oa::test::check_exit_status();
}
