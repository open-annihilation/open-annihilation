// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carry queries on the unit bound to a script's piece table.

#include "oa/kingdoms/sim/script/pieces.hpp"

#include "oa/sim/unit_script.hpp"

namespace oa::kingdoms::sim::script::pieces {
namespace {

/// Resolves one-based unit references and bounds the shared walk by the pool size.
struct UnitPool {
    std::span<const KingdomsUnit> units{};
    std::size_t unit_slot_count{};

    /// Returns the unit at a link, or null for a missing link.
    const KingdomsUnit* find(oa_ref32 ref) const noexcept {
        if (ref == 0 || ref > units.size())
            return nullptr;
        return &units[ref - 1];
    }
};

} // namespace

uint32_t cob_chain_has_id(
    const calls::PieceMachine& machine, std::span<const KingdomsUnit> units, uint32_t unit_id
) noexcept {
    const UnitPool pool{units, units.size()};
    return oa::sim::unit_script::unit_script_is_carrying(
        &pool,
        pool.find(machine.unit),
        unit_id,
        [](const UnitPool* world, const KingdomsUnit* unit) { return world->find(unit->chain); },
        [](const UnitPool* world, const KingdomsUnit* unit) {
            return world->find(unit->chain_next);
        },
        [](const KingdomsUnit* unit) { return unit->slot_index; }
    );
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view pending[] = {
        "cob_write_script_short",
        "cob_bind_script_object",
        "cob_write_script_bit0",
        "cob_set_script_bit1",
        "cob_set_script_bit2",
        "cob_set_script_bit3",
        "cob_script_bit0",
        "cob_script_bit1",
        "cob_script_bit2",
        "cob_script_bit3",
    };
    return pending;
}

} // namespace oa::kingdoms::sim::script::pieces
