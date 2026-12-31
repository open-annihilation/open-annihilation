// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/sim/unit_script.hpp"

namespace oa::kingdoms::sim::combat {
struct Announcements;
}

namespace oa::kingdoms::present::effects {
struct EnergyStore;
}

namespace oa::kingdoms::present::model {
struct BuildSlot;
}

namespace oa::kingdoms::app {

class BattleKeys;
struct BattleKeyboard;

/// The unit walk and script calls share the records allocated during placement.
struct MatchWalk {
    sim::core::units::UnitEnv& env;
    sim::script::UnitScripts& scripts;
    std::span<KingdomsPlayerInfo> info;
    sim::scenario::mission_state::Mission& mission;
    sim::core::pool::GodSchedule& gods;
    sim::scenario::ActiveMapScript& map_script;
    sim::features::FeatureTable& features;
    data::defs_units::UnitTable& types;
    data::defs_effects::AnimationCache& animations;
    /// The match's standard hacks (Setup::mod_rules).
    const oa::data::match_rules::MatchRules& rules;
    int32_t veteran_limit{sim::health::initial_veteran_limit};

    const sim::scenario::map_script::MapScriptHooks* events{};
    BattleKeyboard* keyboard{};
    const BattleKeys* keys{}; ///< the player's keys, which say what queues orders in place of Shift
    sim::combat::Announcements* announcements{};
    sim::movement::FlyerWorld flyers{};

    present::effects::EnergyStore* energy{};
    std::span<present::model::BuildSlot> construction{};

    /// Refreshes references to the live match stores.
    /// @param[in,out] hooks services used by placement, combat and the unit walk
    void bind(sim::core::walk::WalkHooks& hooks);

    /// Resolves an attached script by its one-based slot.
    /// @param ref machine reference, or zero for a unit with no script
    /// @return a view of the live machine, which is null for a unit with no script
    [[nodiscard]] oa::sim::unit_script::UnitScript<oa::sim::script_vm::Vm>
    unit_script(oa_ref32 ref);

    /// Returns the count of what the unit scripts have run in the present tick.
    [[nodiscard]] sim::script::machine::Allowance& script_allowance() const;

    /// Steps every script of one unit. One that cannot go on, or never sleeps, ends alone.
    /// @param[in,out] machine the unit's machine
    /// @param elapsed scheduler ticks since the previous step
    void step_script(oa::sim::script_vm::Vm& machine, uint32_t elapsed) const;

    /// Resolves the current program's function names.
    /// @param unit owner of the script
    /// @return temporary list until the next named call, empty for a type with no script
    [[nodiscard]] std::span<const char* const> names(const KingdomsUnit& unit);

    /// Resolves an installed behavior shared by the target and range queries.
    /// @param behavior one-based spell link
    /// @return the active spell kind
    [[nodiscard]] data::defs_units::BehaviorKind spell_kind(oa_ref32 behavior) const;

    /// Whether a spell uses the extra melee draws when rating nearby units.
    /// @param behavior one-based link to the loaded spell's behavior
    /// @return the behavior's melee flag
    [[nodiscard]] uint8_t melee_spell(oa_ref32 behavior) const;

    /// Applies a repair and charges the builder's seat when requested.
    /// @param[in,out] source unit doing the work
    /// @param[in,out] target unit receiving the repair
    /// @param amount fractional work this tick
    /// @param charge nonzero for paid work
    /// @return whether a repair hit was submitted
    [[nodiscard]] int32_t
    repair(KingdomsUnit& source, KingdomsUnit& target, float amount, uint8_t charge);

    /// Reads experience using this match's limit.
    /// @param unit unit to query
    /// @return the unit's veteran level
    [[nodiscard]] int32_t level(const KingdomsUnit& unit) const;

    /// Checks creation and map triggers on each visit after the unit script runs.
    /// @param unit unit receiving the event
    void present_unit(KingdomsUnit& unit) const;
};

} // namespace oa::kingdoms::app
