// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Script file checksums and wind changes.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/sim/script_checksum.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::wind {

/// Script started when the wind changes and the unit's definition allows it.
inline constexpr const char* wind_change_name = "WindChange";

/// Access to the definition table and the script files during loading.
struct ScriptFileHooks {
    void* context{};
    /// Makes the unit definitions writable. Null ends the program.
    void (*unlock)(void* context){};
    /// Reads the named unit's script, trying the active variant first. Returns
    /// borrowed bytes until reload, or a missing file. Null ends the program.
    oa::sim::script_checksum::ScriptFile (*read)(
        void* context,
        std::string_view directory,
        std::string_view unit_name,
        std::string_view extension,
        uint32_t version
    ){};
    /// Drops the borrowed file and refreshes the definition table, even if
    /// the read failed. Null ends the program.
    void (*reload)(void* context){};
};

/// Folds the raw script bytes into a unit definition with no stored checksum.
///
/// @param[in,out] definition unit whose script hash may change
/// @param hooks definition loader and file access
void cob_hash_scripts_file(KingdomsUnitDef& definition, const ScriptFileHooks& hooks);

/// Queues WindChange on the attached machine when both wind flags are set.
///
/// The script receives the wind speed and the difference of two unsigned
/// headings. The difference can span -65535 to 65535. No callback is set.
///
/// @tparam World owner of the unit table and its script attachments
/// @param[in,out] world world holding the unit's attached machine
/// @param game current wind sample
/// @param unit unit in the world's table
/// @param definition unit's resolved definition
/// @param names function names in script order
template <class World>
void cob_start_wind_change(
    World& world,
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
    us::unit_script_call_name<vm::Vm>(
        &world,
        &unit,
        wind_change_name,
        names,
        vm::find_script,
        us::script_args(game.wind_speed, relative),
        us::CallForm::arguments,
        us::ScriptRun::deferred
    );
}

/// Names of this group that have no body yet.
///
/// @return no names
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::script::wind
