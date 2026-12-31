// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rule-state tables of a match (oa/sim/rule_state.hpp), under the names the
// match uses. Match::rule_state holds them, and Match::fold_rule_state folds
// the shared ones into the match's digest.
#pragma once

#include "oa/sim/rule_state.hpp"

namespace oa::sim::match_runtime {

using oa::sim::rule_state::add_rule_state;
using oa::sim::rule_state::digest_rule_state;
using oa::sim::rule_state::digested_rule_state_count;
using oa::sim::rule_state::find_rule_state;
using oa::sim::rule_state::rule_state_capacity;
using oa::sim::rule_state::rule_state_name_bytes;
using oa::sim::rule_state::RuleState;
using oa::sim::rule_state::RuleStateTable;

} // namespace oa::sim::match_runtime
