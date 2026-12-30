// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The call a unit script gets when the wind changes.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::script::wind {

/// Script started when the wind changes and the unit's definition allows it.
inline constexpr const char* wind_change_name = "WindChange";

/// Queues WindChange on the attached machine when both wind flags are set.
///
/// The script receives the wind speed and the difference of two unsigned
/// headings. The difference can span -65535 to 65535. No callback is set.
///
/// @param[in,out] script machine attached to the unit
/// @param game current wind sample
/// @param unit unit whose heading is sampled
/// @param definition unit's resolved definition
/// @param names function names in script order
inline void cob_start_wind_change(
    oa::sim::unit_script::UnitScript<oa::sim::script_vm::Vm>& script,
    const KingdomsGame& game,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    std::span<const char* const> names
) {
    if ((game.wind_changed & OA_KINGDOMS_WIND_CHANGED_BIT) == 0 ||
        (definition.trait_flags & OA_KINGDOMS_TRAIT_WIND) == 0)
        return;
    namespace us = oa::sim::unit_script;
    namespace vm = oa::sim::script_vm;
    const int32_t relative = static_cast<uint16_t>(game.wind_dir) - unit.heading;
    us::unit_script_call_name(
        script,
        wind_change_name,
        names,
        vm::find_script,
        us::script_args(game.wind_speed, relative),
        us::CallForm::arguments,
        us::ScriptRun::deferred
    );
}

} // namespace oa::kingdoms::sim::script::wind
