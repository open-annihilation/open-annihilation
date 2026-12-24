// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules of a map's scenario: conditions, actions and the pass each second.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/scenario/map_script.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::scenario {

/// The match a scenario's rules read and change.
///
/// Every pointer and call a rule reaches is required; a missing one ends the
/// program and names it. The script services supply the unit environment, the
/// seat info, the type ids, the start markers and the change of owner.
struct ScenarioRuleHooks {
    void* context{};
    const map_script::MapScriptHooks* script{};
    /// The stores the packed rules' list words count bytes of.
    std::span<const map::PackedRule> conditions{};
    std::span<const map::TypedField> actions{};
    /// Deaths and hits, as the match announces them.
    combat::Announcements* announcements{};
    orders::OrderQueueEnv* queue{};
    uint32_t* chance_state{}; ///< fifteen-bit stream behind the chance condition
    uint32_t* minstd_state{}; ///< generator behind a missing start marker

    /// Shows the match clock for the rest of the battle.
    void (*show_clock)(void* context){};
    /// Decides the match for a seat of this machine.
    void (*finish)(void* context, uint8_t seat, bool won){};
    /// Tells the machine of another player that the match is decided for that player.
    void (*send_finish)(void* context, const KingdomsPlayer& player, bool won){};
    /// Shows a line to one player, on whichever machine that player sits.
    void (*say)(void* context, const KingdomsPlayer& player, const char* line){};
};

/// Tests one condition of a seat's rule.
///
/// Time is the match tick in whole seconds. A type of zero stands for every
/// type. A counter, variable, area or resource pool that is missing fails the
/// condition. The comparisons with other seats leave out the seats that watch.
///
/// @param cart scenario holding the seats' type totals
/// @param seat rules and lists of the seat the condition belongs to
/// @param condition packed condition
/// @param hooks match services
/// @return true when the condition holds; an unknown opcode does not
[[nodiscard]] bool sim_test_scenario_condition(
    const ScenarioScript& cart,
    const map::AreaLoadRecord& seat,
    const PackedCondition& condition,
    const ScenarioRuleHooks& hooks
);

/// Carries out one action of a seat's rule.
///
/// @param[in,out] seat lists of the seat the action belongs to
/// @param[in,out] rule rule holding the action, which an action can switch off
/// @param action decoded action; an unknown opcode does nothing
/// @param hooks match services
void sim_run_scenario_action(
    map::AreaLoadRecord& seat,
    map::PackedPair& rule,
    const map::TypedField& action,
    const ScenarioRuleHooks& hooks
);

/// Runs one enabled rule: every action in order, once all its conditions hold.
void sim_run_scenario_rule(
    const ScenarioScript& cart,
    map::AreaLoadRecord& seat,
    map::PackedPair& rule,
    const ScenarioRuleHooks& hooks
);

/// Moves the counters and runs the rules of every seat that is still in play.
///
/// The pass runs once in each second of the match, and also when the scenario
/// starts. Every counter moves before the first rule runs. Conditions that ask
/// for the start hold only in the pass that starts the scenario.
///
/// @param[in,out] cart scenario whose seats' rules run
/// @param hooks match services
void sim_run_scenario(ScenarioScript& cart, const ScenarioRuleHooks& hooks);

} // namespace oa::kingdoms::sim::scenario
