// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/factory_controls.hpp"

#include <cstring>

namespace oa::sim::factory_controls {

bool FactoryControls::start(std::size_t slots, rule_state::RuleState& state) {
    flags_ = std::make_unique<uint8_t[]>(slots);
    count_ = slots;
    const rule_state::RuleStateTable table{
        table_name,
        this,
        [](void* context) -> std::span<const uint8_t> {
            const auto& controls = *static_cast<FactoryControls*>(context);
            return {controls.flags_.get(), controls.count_};
        },
        [](void* context, std::span<const uint8_t> bytes) {
            auto& controls = *static_cast<FactoryControls*>(context);
            if (!controls.on() || bytes.size() != controls.count_)
                return false;
            std::memcpy(controls.flags_.get(), bytes.data(), bytes.size());
            return true;
        },
        false
    };
    return rule_state::add_rule_state(state, table);
}

void FactoryControls::set(std::size_t slot, uint8_t bit, bool enabled) noexcept {
    if (!on() || slot >= count_)
        return;
    const uint32_t flags = flags_[slot];
    flags_[slot] = static_cast<uint8_t>(enabled ? flags | bit : flags & ~uint32_t{bit});
}

} // namespace oa::sim::factory_controls
