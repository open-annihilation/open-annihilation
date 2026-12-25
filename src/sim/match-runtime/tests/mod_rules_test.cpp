// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Rules a mod turns on in a running match, each beside 3.1c's.
#include "combat_fixture.hpp"

#include "oa/sim/match_runtime/rule_state.hpp"
#include "oa/sim/unit_health.hpp"
#include "oa/sim/weapon_execution/projectile_pool.hpp"

#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

namespace {

using namespace combat_fixture;
namespace match_rules = data::match_rules;
namespace runtime = sim::match_runtime;

/// Every player starts at the rule's shares; one player's change is kept for
/// that player, saved and not digested. With the rule off the shares are
/// 3.1c's 20% and cannot be changed.
void patrol_shares_are_each_players() {
    Fixture plain;
    CHECK(plain.match->patrol_reclaim_percent(0, true) == 20);
    CHECK(!plain.match->set_patrol_reclaim_percent(0, true, 50));
    Options options;
    auto& rule = options.rules.orders.patrol_reclaim_thresholds;
    rule.enabled = true;
    rule.metal_percent = 40;
    rule.energy_percent = 10;
    Fixture f(options);
    CHECK(f.match->patrol_reclaim_percent(1, true) == 40);
    CHECK(f.match->patrol_reclaim_percent(1, false) == 10);
    const auto digest = f.match->fold_rule_state(0);
    const auto* table = runtime::find_rule_state(f.match->rule_state(), "patrol-reclaim-shares");
    CHECK(table != nullptr && !table->digest);
    const auto kept = table->bytes(table->context);
    const std::vector<uint8_t> saved(kept.begin(), kept.end());
    CHECK(f.match->set_patrol_reclaim_percent(0, false, 75));
    CHECK(!f.match->set_patrol_reclaim_percent(0, false, 101));
    CHECK(!f.match->set_patrol_reclaim_percent(OA_PLAYER_COUNT, false, 1));
    CHECK(f.match->patrol_reclaim_percent(0, false) == 75);
    CHECK(f.match->patrol_reclaim_percent(1, false) == 10);
    CHECK(f.match->fold_rule_state(0) == digest);
    CHECK(table->restore(table->context, saved));
    CHECK(f.match->patrol_reclaim_percent(0, false) == 10);
    std::vector<uint8_t> damaged(saved);
    damaged[3] = 101;
    CHECK(!table->restore(table->context, damaged));
    std::cout << "patrol shares are each player's passed\n";
}

} // namespace

int main() {
    try {
        patrol_shares_are_each_players();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
