// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A flying builder's repair order, and the orders the game has no code for, run by the match as its
// order queue runs them.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/test/check.hpp"

#include <filesystem>
#include <memory>
#include <sstream>
#include <string>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;

/// A match of one player with a flying builder in slot 1 beside a damaged unit in slot 2.
struct Yard {
    static constexpr int16_t damaged = 40;
    static constexpr uint32_t on_the_ground = 1;

    oa::AssetStore artwork{std::filesystem::path{"."}};
    std::unique_ptr<MatchState> state = std::make_unique<MatchState>();
    std::unique_ptr<match_calls::Setup> match =
        std::make_unique<match_calls::Setup>(artwork, *state);
    KingdomsPlayerPool pool{};
    sim::orders::KingdomsOrder order{};
    inline static bool allowed{true};

    Yard() {
        auto& m = *match;
        m.size_pool(m.rules.unit_modulus); // As the match does before it seats anyone.
        m.labels.register_orders();
        m.definitions.resize(3);
        m.scripts.definitions = m.definitions;
        auto& builder = m.definitions[1];
        builder.trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        builder.build_distance = 100;
        builder.worker_time = 3.15F; // Just over a tenth of the work each tick, at 30 a second.
        auto& tower = m.definitions[2];
        tower.max_damage = 100;
        tower.build_rate = 1.0F;
        tower.build_cost = 10.0F;

        pool.level = 1000.0F;
        pool.ratio = 1.0F;
        auto& seat = m.game.players[0];
        seat.occupied = 1;
        seat.status = 1;
        seat.float_object = 1;

        auto& world = m.env;
        world.units = m.slots.data();
        world.unit_count = 4;
        world.defs = m.definitions.data();
        world.def_count = 3;
        world.pools = &pool;
        world.pool_count = 1;
        for (uint16_t slot : {uint16_t{1}, uint16_t{2}}) {
            auto& unit = m.slots[slot];
            unit.slot_index = slot;
            unit.def = slot;
            unit.seat = 1;
            unit.script_machine = slot;
            unit.motion = slot;
            unit.flags = OA_KINGDOMS_UNIT_ALIVE | on_the_ground;
            m.models[slot - 1].state = std::make_unique<present::model::ModelState>();
        }
        m.slots[2].health = damaged;
        m.game.altitude_limit = -1;
        m.options.chat_level = 0; // No language is loaded for the builder to speak in.

        m.walk_state.announcements = &m.announcements;
        m.sight.context = &m;
        m.sight.definition = [](void* owner, oa_ref32 id) -> const KingdomsUnitDef* {
            return &static_cast<match_calls::Setup*>(owner)->definitions.at(id);
        };
        m.alerts.definition = [](void* owner, oa_ref32 id) -> const KingdomsUnitDef& {
            return static_cast<match_calls::Setup*>(owner)->definitions.at(id);
        };
        m.order_queue.hooks.context = &m;
        m.order_queue.hooks.player_from_ref = [](void* owner, oa_ref32 ref) {
            return &static_cast<match_calls::Setup*>(owner)->game.players[ref - 1];
        };
        m.pieces.hooks.unit_for_ref = [](void* owner, oa_ref32 ref) {
            return ref ? &static_cast<match_calls::Setup*>(owner)->slots.at(ref) : nullptr;
        };
        m.pieces.choice.can_repair = [](void*, const KingdomsUnit&, const KingdomsUnit&) {
            return int32_t{allowed};
        };
        order.kind = m.labels.find("VTOL_RepairUnit");
        order.target = 2;
    }

    /// The units are this test's own, so the match has none to free.
    ~Yard() { match->env.units = nullptr; }

    Yard(const Yard&) = delete;
    Yard& operator=(const Yard&) = delete;

    int32_t run(uint8_t phase) {
        order.state = phase;
        const auto* script = match->labels.script_at(order.kind);
        return match_calls::order_handler(match.get(), script->handler, &match->slots[1], order, 0);
    }
};

/// Close by, each step of the order heals the target by the builder's work and is paid in mana.
void test_the_order_heals_its_target() {
    Yard yard;
    const int32_t again = 4, circling = 4, repairing = 5;
    OA_CHECK(yard.run(repairing) == again);
    OA_CHECK(yard.order.state == circling);
    OA_CHECK(yard.match->slots[2].health == Yard::damaged + 10);
    OA_CHECK(yard.pool.level < 999.0F && yard.pool.level > 998.0F);
}

/// The match's own rule decides whether the builder may repair this target at all.
void test_a_refused_target_ends_the_order() {
    Yard yard;
    const int32_t over = 8, first = 0;
    Yard::allowed = false;
    OA_CHECK(yard.run(first) == over);
    OA_CHECK(yard.match->slots[2].health == Yard::damaged);
}

/// An order the game has no code for is given up, and the report names each kind once.
void test_an_unwritten_order_is_given_up() {
    Yard yard;
    std::ostringstream report;
    yard.match->report = &report;
    const int32_t over = 8, first = 0;
    std::string expected;
    for (const auto* name :
         {"Standby_Mine",
          "Attack_Kamikaze",
          "AttackSpecial",
          "Resurrect",
          "ReclaimArea",
          "VTOL_Landing",
          "AirStrike",
          "VTOL_Resurrect",
          "VTOL_Reclaim",
          "VTOL_ReclaimArea",
          "VTOL_SeekGuard",
          "VTOL_GetRepaired",
          "BuildWeapon",
          "SelfRepair"}) {
        yard.order.kind = yard.match->labels.find(name);
        OA_CHECK(yard.order.kind != 0);
        OA_CHECK(yard.run(first) == over && yard.run(first) == over);
        expected +=
            std::string("Order ") + name + " is not implemented. Units given it do nothing.\n";
    }
    OA_CHECK(report.str() == expected);
}

} // namespace

int main() {
    test_an_unwritten_order_is_given_up();
    test_the_order_heals_its_target();
    test_a_refused_target_ends_the_order();
    return oa::test::check_exit_status();
}
