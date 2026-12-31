// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Repeat and Pause of a match's factories, and the table a save keeps them in.
#include "oa/sim/factory_controls.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <vector>

namespace {

namespace controls = oa::sim::factory_controls;
namespace rule_state = oa::sim::rule_state;

void flags_of_each_slot() {
    controls::FactoryControls flags;
    // A match without the rule keeps none, and takes none.
    flags.set_repeating(1, true);
    OA_CHECK(!flags.on() && !flags.repeating(1));
    rule_state::RuleState state{};
    OA_CHECK(flags.start(4, state) && flags.on());
    flags.set_repeating(1, true);
    flags.set_paused(1, true);
    flags.set_kept_open(2, true);
    flags.set_repeating(4, true);
    OA_CHECK(flags.repeating(1) && flags.paused(1) && !flags.kept_open(1));
    OA_CHECK(flags.kept_open(2) && !flags.repeating(2) && !flags.repeating(4));
    flags.set_paused(1, false);
    OA_CHECK(flags.repeating(1) && !flags.paused(1));

    // A save's bytes put them back, and those of another size are refused.
    const auto* table = rule_state::find_rule_state(state, controls::table_name);
    OA_CHECK(table != nullptr && !table->digest);
    const auto kept = table->bytes(table->context);
    const std::vector<uint8_t> saved(kept.begin(), kept.end());
    flags.clear(1);
    OA_CHECK(!flags.repeating(1) && flags.kept_open(2));
    OA_CHECK(table->restore(table->context, saved) && flags.repeating(1));
    OA_CHECK(!table->restore(table->context, std::vector<uint8_t>(3)));
}

void presses() {
    OA_CHECK(controls::press_turns_on(1, 0));
    OA_CHECK(controls::press_turns_on(2, 1));
    OA_CHECK(!controls::press_turns_on(2, 2));
}

} // namespace

int main() {
    flags_of_each_slot();
    presses();
    return oa::test::check_exit_status();
}
