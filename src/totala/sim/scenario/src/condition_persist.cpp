// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/scenario/condition_persist.hpp"

#include "oa/sim/victory/apply.hpp"
#include "oa/sim/victory/kinds.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::sim::scenario {
namespace {

// Map kind of the single-player map list, the only one whose saves hold conditions.
constexpr int32_t campaign_map_kind = 1;

// Total Annihilation also saves the mobile units it last counted.
constexpr auto persisted = [] {
    auto rows = oa::sim::victory::account_rows<Condition>();
    auto& mobile = rows[static_cast<std::size_t>(Kind::kill_all_mobile_units)];
    mobile.counter_name = "NumUnits";
    mobile.counter = &Condition::units_counted;
    return rows;
}();

/// Returns the savegame entry of a condition kind.
///
/// @param kind condition kind
/// @return its account name and counter, or null for a kind outside the table
const oa::sim::victory::AccountRow<Condition, Kind>* entry(Kind kind) noexcept {
    const auto index = static_cast<std::size_t>(kind);
    return index < persisted.size() ? &persisted[index] : nullptr;
}

} // namespace

const char* condition_record_name(Kind kind) noexcept {
    const auto* p = entry(kind);
    return p ? p->account : nullptr;
}

void save_condition(const Condition& condition, data::persist::Bank* bank) {
    oa::sim::victory::save_condition(
        condition,
        persisted.data(),
        persisted.size(),
        bank,
        [](data::persist::Bank* opened, const char* name) {
            data::persist::bank_open_account(opened, name);
        },
        [](data::persist::Bank* opened, const char* name, int32_t value) {
            data::persist::bank_set_int(opened, name, value);
        }
    );
}

void load_condition(Condition& condition, data::persist::Bank* bank) {
    oa::sim::victory::load_condition(
        condition,
        persisted.data(),
        persisted.size(),
        bank,
        [](data::persist::Bank* opened, const char* name) {
            data::persist::bank_open_account(opened, name);
        },
        [](data::persist::Bank* opened, const char* name, int32_t fallback) {
            return data::persist::bank_get_int(opened, name, fallback);
        }
    );
}

bool save_conditions(Controller& controller, data::persist::Bank* bank, int32_t map_kind) {
    if (map_kind != campaign_map_kind)
        return true;
    return visit_conditions(controller, [bank](Condition& condition) {
        save_condition(condition, bank);
    });
}

bool load_conditions(Controller& controller, data::persist::Bank* bank, int32_t map_kind) {
    if (map_kind != campaign_map_kind)
        return true;
    return visit_conditions(controller, [bank](Condition& condition) {
        load_condition(condition, bank);
    });
}

} // namespace oa::sim::scenario
