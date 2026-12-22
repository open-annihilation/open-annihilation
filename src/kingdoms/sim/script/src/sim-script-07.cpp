// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carry queries on the unit bound to a script's piece table.

#include "oa/kingdoms/sim/script/pieces.hpp"

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/sim/unit_script.hpp"

namespace oa::kingdoms::sim::script::pieces {
namespace {

/// Resolves the machine slot and carry links and bounds the shared walk by the pool size.
struct UnitPool {
    std::span<const KingdomsUnit> units{};
    std::size_t unit_slot_count{};

    /// Reads the machine's one-based slot.
    const KingdomsUnit* find(oa_ref32 ref) const noexcept {
        if (ref == 0 || ref > units.size())
            return nullptr;
        return &units[ref - 1];
    }

    /// A carry link names a packed unit in the match array.
    const KingdomsUnit* carried(oa_ref32 begin, oa_ref32 link) const noexcept {
        const auto index = map::carried_unit_slot(begin, link);
        return index && index < units.size() ? &units[index] : nullptr;
    }
};

} // namespace

uint32_t cob_chain_has_id(
    const calls::PieceMachine& machine,
    std::span<const KingdomsUnit> units,
    oa_ref32 begin,
    uint32_t unit_id
) noexcept {
    const UnitPool pool{units, units.size()};
    return oa::sim::unit_script::unit_script_is_carrying(
        &pool,
        pool.find(machine.unit),
        unit_id,
        [begin](const UnitPool* world, const KingdomsUnit* unit) {
            return world->carried(begin, unit->chain);
        },
        [begin](const UnitPool* world, const KingdomsUnit* unit) {
            return world->carried(begin, unit->chain_next);
        },
        [](const KingdomsUnit* unit) { return unit->slot_index; }
    );
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    static constexpr std::string_view pending[] = {
        "cob_script_bit3",
    };
    return pending;
}

} // namespace oa::kingdoms::sim::script::pieces
