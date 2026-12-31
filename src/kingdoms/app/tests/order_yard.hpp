// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A small match for tests of the routines behind the orders, run as the match's order queue runs
// them.

#include "match_setup.hpp"
#include "match_state.hpp"

#include <filesystem>
#include <memory>

namespace oa::kingdoms::app::tests {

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

    /// Seats the player and the two units, and binds what an order asks of the match.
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
        m.order_queue.activity_hooks = &m.activity;
        m.order_queue.hooks.context = &m;
        m.order_queue.hooks.player_from_ref = [](void* owner, oa_ref32 ref) {
            return &static_cast<match_calls::Setup*>(owner)->game.players[ref - 1];
        };
        m.activity.context = &m;
        m.activity.player_from_ref = m.order_queue.hooks.player_from_ref;
        m.activity.send_notice = [](void*, uint32_t, const sim::orders::ActivityNotice&) {};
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

    /// Runs the order once from a phase, as the queue does.
    ///
    /// @param phase the phase it is in
    /// @param flags the reasons it runs for
    /// @return the scheduler result
    int32_t run(uint8_t phase, uint32_t flags = 0) {
        order.state = phase;
        const auto* script = match->labels.script_at(order.kind);
        return match_calls::order_handler(
            match.get(), script->handler, &match->slots[1], order, flags
        );
    }
};

} // namespace oa::kingdoms::app::tests
