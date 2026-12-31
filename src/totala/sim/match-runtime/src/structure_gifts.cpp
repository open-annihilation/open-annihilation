// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/match_runtime.hpp"
#include "oa/sim/structure_gifts.hpp"

#include <cstdint>
#include <span>

namespace oa::sim::match_runtime {
using namespace structure_gifts;

void Match::keep_structure_gifts() {
    if (!input_.rules.sharing.structure_gift_rate_limit.enabled)
        return;
    structure_gifts_ = std::make_unique<StructureGiftState>();
    const RuleStateTable table{
        structure_gifts_table_name,
        structure_gifts_.get(),
        [](void* context) {
            return encode_structure_gifts(*static_cast<StructureGiftState*>(context));
        },
        [](void* context, std::span<const uint8_t> bytes) {
            return decode_structure_gifts(*static_cast<StructureGiftState*>(context), bytes);
        },
    };
    if (!add_rule_state(rule_state_, table))
        fault_.note("the structure gift state found no room among the rule-state tables");
}

void Match::begin_share_gift() noexcept {
    if (structure_gifts_)
        structure_gifts_->collected_count = 0;
}

void Match::share_gift_unit(uint16_t unit, uint8_t recipient) {
    if (structure_gifts_ && unit < state().unit_slot_count && recipient < OA_PLAYER_COUNT) {
        const Unit& record = state().units[unit];
        const UnitDef* def = world_unit_def_of(&state(), &record);
        auto& gifts = *structure_gifts_;
        if (def != nullptr && def->bm_code == 0) {
            if (gifts.collected_count < gifts.collected.size())
                gifts.collected[gifts.collected_count++] = {
                    record.id, record.type_index, record.owner_index, recipient
                };
            return;
        }
    }
    transfer_unit(unit, recipient);
}

ShareGiftOutcome Match::end_share_gift() {
    if (!structure_gifts_)
        return {};
    return settle_structure_gift(
        *structure_gifts_,
        input_.rules.sharing.structure_gift_rate_limit,
        state().game.tick,
        [this](std::span<const StructureGift> batch) { return give_structure_batch(batch); }
    );
}

void Match::give_due_structure_gifts() {
    if (!structure_gifts_)
        return;
    structure_gifts::give_due_structure_gifts(
        *structure_gifts_,
        input_.rules.sharing.structure_gift_rate_limit,
        state().game.tick,
        [this](std::span<const StructureGift> batch) { return give_structure_batch(batch); }
    );
}

uint16_t Match::give_structure_batch(std::span<const StructureGift> batch) {
    uint16_t given = 0;
    for (const StructureGift& gift : batch) {
        // Each structure goes only while it is still the same live unit of
        // the same player, and the recipient still plays.
        if (gift.unit >= state().unit_slot_count || gift.recipient >= OA_PLAYER_COUNT)
            continue;
        const Unit& unit = state().units[gift.unit];
        if (unit.type_index != gift.type || unit.owner_index != gift.owner ||
            (unit.flags & OA_UNIT_FLAG_LIVE) == 0 || (unit.flags & OA_UNIT_FLAG_DEATH_PENDING) != 0)
            continue;
        if (state().game.players[gift.recipient].in_use == 0)
            continue;
        transfer_unit(gift.unit, gift.recipient);
        ++given;
    }
    return given;
}

} // namespace oa::sim::match_runtime
