// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Metal makers that rest while their player's metal store is full
// (economy.metal-maker-auto-stop, and Enhanced Mode's metal_maker_auto_stop).
// A bit of Unit.state_flags says a maker is switched on and resting: it is
// saved with the unit, and every machine has it, so one that is captured or
// given away arrives switched on. One byte a player says that the player's
// makers rest: a store that fills starts the rest, and only one with its set
// share free ends it, so makers never flicker at one level.
#include "tick_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace oa::sim::match_runtime {
namespace {

constexpr float whole_percent = 100.0F;

/// Returns a share of a store.
///
/// @param storage what the store holds when full
/// @param percent the share
/// @return the share as an amount; the whole store for 100 percent
float store_share(float storage, int32_t percent) noexcept {
    return storage * (static_cast<float>(percent) / whole_percent);
}

} // namespace

void Match::keep_metal_makers() {
    if (!rules().economy.metal_maker_auto_stop.enabled &&
        !enhanced_features_.has(data::enhanced_mode::Feature::metal_maker_auto_stop))
        return;
    metal_makers_ = std::make_unique<uint8_t[]>(OA_PLAYER_COUNT);
    // Only the machine that runs a player's units settles that player's
    // economy, so each machine keeps its own players' makers.
    const RuleStateTable table{
        "metal-makers",
        this,
        [](void* context) -> std::span<const uint8_t> {
            const auto& match = *static_cast<Match*>(context);
            return {match.metal_makers_.get(), OA_PLAYER_COUNT};
        },
        [](void* context, std::span<const uint8_t> bytes) {
            auto& match = *static_cast<Match*>(context);
            if (bytes.size() != OA_PLAYER_COUNT ||
                std::ranges::any_of(bytes, [](uint8_t mark) { return mark > 1; }))
                return false;
            std::memcpy(match.metal_makers_.get(), bytes.data(), bytes.size());
            return true;
        },
        false
    };
    if (!add_rule_state(rule_state_, table))
        fault_.note("resting metal makers cannot be kept");
}

bool Match::metal_maker(const oa::Unit& unit) const noexcept {
    const auto* def = oa::world_unit_def_of(&state(), &unit);
    return def != nullptr && (unit.flags & OA_UNIT_FLAG_BUILDING) != 0 &&
           (def->abilities & OA_UNIT_DEF_ABILITY_ON_OFFABLE) != 0 && def->makes_metal != 0 &&
           def->energy_use > 0.0F && !(def->extracts_metal > 0.0F);
}

bool Match::metal_maker_resting(uint16_t unit) const noexcept {
    return metal_makers_ != nullptr && unit < slots_.size() &&
           (slots_[unit].record.state_flags & OA_UNIT_STATE_RESTING) != 0;
}

bool Match::switched_on(uint16_t unit) const noexcept {
    return unit < slots_.size() && ((slots_[unit].record.state_flags & OA_UNIT_STATE_ACTIVE) != 0 ||
                                    metal_maker_resting(unit));
}

void Match::clear_metal_maker(uint16_t unit) noexcept {
    if (metal_makers_ != nullptr && unit < slots_.size())
        slots_[unit].record.state_flags &= static_cast<uint8_t>(~OA_UNIT_STATE_RESTING);
}

void Match::switch_unit(sim::unit_spawn::Slot& slot, bool on) {
    if (metal_makers_ != nullptr) {
        auto& unit = slot.record;
        const bool rests = on && (unit.state_flags & OA_UNIT_STATE_ACTIVE) == 0 &&
                           unit.owner_index < OA_PLAYER_COUNT &&
                           metal_makers_[unit.owner_index] != 0 && metal_maker(unit);
        if (rests || !on)
            set_activation(slot, OA_UNIT_STATE_RESTING, rests);
        else
            unit.state_flags &= static_cast<uint8_t>(~OA_UNIT_STATE_RESTING);
        if (rests)
            return;
    }
    set_activation(slot, OA_UNIT_STATE_ACTIVE, on);
}

void Match::rest_metal_makers(uint8_t player_index) {
    if (metal_makers_ == nullptr || player_index >= OA_PLAYER_COUNT)
        return;
    const auto& player = state().game.players[player_index];
    const auto& rule = rules().economy.metal_maker_auto_stop;
    auto& resting = metal_makers_[player_index];
    const bool rested = resting != 0;
    if (!(player.metal_storage > 0.0F))
        // A player with no store cannot fill it: what the makers make is used at once.
        resting = 0;
    else if (!rested)
        resting = player.metal >= store_share(player.metal_storage, rule.stop_percent) ? 1 : 0;
    else {
        // The store always falls some way between the stop and the start.
        const auto start_percent = std::min(100 - rule.free_percent, rule.stop_percent - 1);
        resting = player.metal > store_share(player.metal_storage, start_percent) ? 1 : 0;
    }
    if (!rested && resting == 0)
        return;
    const auto first = oa::oa_unit_slot_from_ref(player.first_unit);
    const auto last = oa::oa_unit_slot_from_ref(player.last_unit);
    for (auto index = first; player.first_unit != 0 && index <= last; ++index) {
        auto& slot = slots_[index];
        auto& unit = slot.record;
        if ((unit.flags & OA_UNIT_FLAG_LIVE) == 0)
            continue;
        // The mark changes first, so that one shared change carries both.
        if (resting == 0) {
            if ((unit.state_flags & OA_UNIT_STATE_RESTING) == 0)
                continue;
            unit.state_flags &= static_cast<uint8_t>(~OA_UNIT_STATE_RESTING);
            set_activation(slot, OA_UNIT_STATE_ACTIVE, true);
        } else if ((unit.state_flags & OA_UNIT_STATE_ACTIVE) != 0 && metal_maker(unit)) {
            unit.state_flags |= OA_UNIT_STATE_RESTING;
            set_activation(slot, OA_UNIT_STATE_ACTIVE, false);
        }
    }
}

} // namespace oa::sim::match_runtime
