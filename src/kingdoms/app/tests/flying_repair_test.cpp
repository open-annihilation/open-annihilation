// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The routines behind the orders a unit can be given, run by the match as its order queue runs them:
// a flying builder's repair in full, the feature orders, and a routine for every order there is.

#include "order_yard.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdio>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using oa::kingdoms::app::tests::Yard;

/// Close by, each step of the order heals the target by the builder's work and is paid in mana.
void test_the_order_heals_its_target() {
    Yard yard;
    const int32_t again = 4, circling = 4, repairing = 5;
    OA_CHECK(yard.run(repairing) == again);
    OA_CHECK(yard.order.state == circling);
    OA_CHECK(yard.match->slots[2].health == Yard::damaged + 10);
    OA_CHECK(yard.pool.level < 999.0F && yard.pool.level > 998.0F);
}

/// A builder on foot goes after a target that walks off, and the repair is not over.
void test_a_repair_follows_a_target_that_walks_off() {
    Yard yard;
    constexpr uint32_t walking = 4;
    constexpr int32_t again = 4, repairing = 4, approaching = 1, tried = 3;
    yard.order.kind = yard.match->labels.find("RepairUnit");
    yard.match->slots[2].flags |= walking;
    OA_CHECK(yard.run(repairing) == again);
    OA_CHECK(yard.order.state == approaching && yard.order.extra == tried);
    OA_CHECK(yard.match->slots[2].health == Yard::damaged);
}

/// The match's own rule decides whether the builder may repair this target at all.
void test_a_refused_target_ends_the_order() {
    Yard yard;
    const int32_t over = 8, first = 0;
    Yard::allowed = false;
    OA_CHECK(yard.run(first) == over);
    OA_CHECK(yard.match->slots[2].health == Yard::damaged);
}

/// Every order the game registers has a routine behind it.
void test_every_order_has_a_routine() {
    ui::console::StatusTable labels{};
    labels.register_orders();
    constexpr uint8_t ready = 0; // The label of a unit without an order.
    for (uint32_t kind = ready + 1; kind < labels.count; ++kind) {
        const auto& row = labels.labels.at(kind);
        if (!match_calls::order_routine(labels, row.script.handler)) {
            std::fprintf(stderr, "The order %s has no routine.\n", row.name);
            OA_CHECK(false);
        }
    }
    constexpr uint32_t unknown = 1000;
    OA_CHECK(!match_calls::order_routine(labels, unknown));
}

/// The game does nothing for these orders: a unit given one ends it and goes on.
void test_orders_without_work_end_at_once() {
    Yard yard;
    const int32_t cannot_run = 7, first = 0;
    for (const auto* name :
         {"Standby_Mine",
          "Attack_Kamikaze",
          "VTOL_Landing",
          "VTOL_GetRepaired",
          "BuildWeapon",
          "SelfRepair"}) {
        yard.order.kind = yard.match->labels.find(name);
        OA_CHECK(yard.order.kind != 0);
        OA_CHECK(yard.run(first) == cannot_run);
    }
}

/// The orders to clear or raise a feature run their own routine: each ends at once when it is
/// cancelled, and an area order refuses a target.
void test_the_feature_orders_run() {
    constexpr uint32_t cancelled = 2;
    constexpr int32_t over = 5, refused = 7;
    for (const auto* name : {"Resurrect", "VTOL_Resurrect", "Reclaim", "VTOL_Reclaim"}) {
        Yard yard;
        yard.order.kind = yard.match->labels.find(name);
        OA_CHECK(yard.run(0, cancelled) == over);
    }
    for (const auto* name : {"ReclaimArea", "VTOL_ReclaimArea"}) {
        Yard yard;
        yard.order.kind = yard.match->labels.find(name);
        OA_CHECK(yard.run(0) == refused);
    }
}

/// A player may queue more orders than the match has room for. The newest are refused, the ones
/// before them stay, and the unit still carries its orders out.
void test_a_full_queue_refuses_the_newest() {
    Yard yard;
    auto& m = *yard.match;
    auto& queue = m.order_queue;
    queue.game = &m.game;
    constexpr oa_ref32 first_unit = 0x1000;
    m.game.unit_array_begin = first_unit;
    queue.units = m.slots.data();
    queue.unit_count = 4;
    queue.unit_defs = m.definitions.data();
    queue.orders = &m.orders;
    queue.hooks.script_at = [](void* owner, uint8_t kind) {
        return static_cast<match_calls::Setup*>(owner)->labels.script_at(kind);
    };
    queue.hooks.motion_goal = [](void*, const KingdomsUnit&) { return uint32_t{0}; };
    queue.hooks.signal_effect = [](void*, KingdomsUnit&, int32_t) {};
    auto& flyer = m.slots[1];
    const auto orders_of = [&] {
        uint32_t count = 0;
        for (auto slot = flyer.node_list; slot; slot = m.orders.orders[slot].next)
            ++count;
        return count;
    };
    const auto move = m.labels.find("VTOL_Move");
    constexpr int32_t keep_others = 1, behind = 0;
    const auto queue_move = [&](int32_t x) {
        const int32_t point[] = {x, 0, 1};
        sim::orders::order_issue_built(
            move, keep_others, flyer, nullptr, point, 0, 0, behind, 0, nullptr, nullptr, queue
        );
    };
    for (uint32_t i = 0; i < 2 * m.orders.capacity; ++i)
        queue_move(static_cast<int32_t>(i + 1));
    const auto held = orders_of();
    constexpr uint32_t thousands = 5000;
    OA_CHECK(held > thousands && held == m.orders.capacity - 1 - m.orders.kept);
    OA_CHECK(sim::orders::order_store_take(queue).kind == 0);

    // The first order is over, so there is room for another.
    yard.order = m.orders.orders[flyer.node_list];
    OA_CHECK(yard.order.kind == move && yard.order.pos_x == 1);
    sim::orders::order_unlink_and_destroy(flyer, m.orders.orders[flyer.node_list], queue);
    OA_CHECK(orders_of() == held - 1);
    OA_CHECK(m.orders.orders[flyer.node_list].pos_x == 2);
}

/// The outline Shift shows of a building still to be placed is given back with its order, and the
/// match can use its place again.
void test_an_order_takes_its_outline_along() {
    Yard yard;
    auto& m = *yard.match;
    match_calls::bind_models(m);
    match_calls::bind_order_goals(m);
    constexpr uint32_t outline = 3;
    m.models[outline - 1].state = std::make_unique<present::model::ModelState>();
    yard.order = {};
    yard.order.kind = m.labels.find("MobileBuild");
    yard.order.link_pad = outline;
    sim::orders::order_destroy(yard.order, m.order_queue);
    OA_CHECK(!m.models[outline - 1].state);
    OA_CHECK(m.models[0].state && m.models[1].state);
}

/// A guard far from its formation, which has been told once to catch up, may give up on it: it
/// leaves the formation, and the order starts over.
void test_a_guard_that_falls_behind_leaves_its_formation() {
    Yard yard;
    auto& m = *yard.match;
    constexpr int32_t squad = 1, members = 3, footprint = 4;
    constexpr int32_t far_away = 0x10000000;
    constexpr uint32_t told_to_catch_up = 0x8000000;
    constexpr uint32_t one_in = 4;
    constexpr int32_t start_over = 2, first = 0;
    m.definitions[1].trait_flags = 0;
    auto& guard = m.slots[1];
    guard.squad_index = squad;
    guard.footprint_x = 2;
    guard.footprint_z = 2;
    m.game.players[0].index = 0;
    m.game.players[0].squads = 1;
    sim::orders::FormationSlots slots{};
    auto& row = slots[squad];
    row.occupied = 1;
    row.ground_roster = row.ground_listed = members;
    row.ground_roster_footprint = row.ground_listed_footprint = members * footprint;
    row.ground_roster_average.x = row.ground_listed_average.x = far_away;
    m.formations.movement[0] = slots;
    m.squads[0] = std::bit_cast<sim::ai::squads::SquadTable>(slots);

    // Start the match's draws where the guard's one chance in four comes up.
    uint32_t draws = 0;
    for (auto trial = draws; oa::base::game_math::random_bounded(trial, one_in) != 0; trial = draws)
        ++draws;
    m.env.draw_state = &draws;
    m.order_queue.orders = &m.orders;
    m.order_queue.units = m.slots.data();
    m.order_queue.unit_count = 4;
    m.order_queue.unit_defs = m.definitions.data();
    yard.order.kind = m.labels.find("Follow_Ground");
    yard.order.marks = told_to_catch_up;
    OA_CHECK(yard.run(first) == start_over);
    const auto left = std::bit_cast<sim::orders::FormationSlots>(m.squads[0]);
    OA_CHECK(left[squad].ground_listed == members - 1);
    OA_CHECK(left[squad].ground_listed_footprint == (members - 1) * footprint);
    m.env.draw_state = nullptr;
}

} // namespace

int main() {
    test_an_order_takes_its_outline_along();
    test_a_guard_that_falls_behind_leaves_its_formation();
    test_the_feature_orders_run();
    test_every_order_has_a_routine();
    test_orders_without_work_end_at_once();
    test_a_full_queue_refuses_the_newest();
    test_the_order_heals_its_target();
    test_a_refused_target_ends_the_order();
    test_a_repair_follows_a_target_that_walks_off();
    return oa::test::check_exit_status();
}
