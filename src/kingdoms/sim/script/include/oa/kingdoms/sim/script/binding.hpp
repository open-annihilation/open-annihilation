// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/kingdoms/sim/script/program.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script {

/// Room for the script path, including its terminator.
inline constexpr std::size_t script_path_bytes = 256;
/// A full unit key and a terminator for the machine's private copy.
inline constexpr std::size_t script_title_bytes = sizeof(KingdomsUnitDef::unitname) + 1;

/// A unit's machine, its private title and its one-based model reference.
struct UnitScriptSlot {
    char title[script_title_bytes]{};
    std::optional<program::ScriptOwner> owner{};
    oa_ref32 object{};
};

namespace pieces {

/// Binds the machine's piece table, clearing the binding on zero.
///
/// @param[in,out] slot unit script that will access the pieces
/// @param object one-based model reference
void cob_bind_script_object(UnitScriptSlot& slot, oa_ref32 object) noexcept;

} // namespace pieces

/// Unit operations that must stay live as long as the machine.
struct UnitScriptHost {
    oa::sim::script_vm::Host& host;
    oa::sim::script_vm::MachineHooks hooks{};
};

/// File, geometry and unit services. A missing service ends the program when needed.
struct BindingHooks {
    /// Match supplied to every service.
    void* context{};
    /// Releases the packed definition cache and enables writes. Required on either miss.
    void (*unlock)(void* context){};
    /// Resolves the definition's object name, possibly empty. Required for named objects.
    std::string_view (*object_name)(void* context, const KingdomsUnitDef& definition){};
    /// Loads or finds the named geometry and returns its root. Required on a model miss.
    oa_ref32 (*geometry)(void* context, std::string_view name){};
    /// Returns the root's maximum height in 16.16. Required for newly loaded geometry.
    int32_t (*height)(void* context, oa_ref32 root){};
    /// Probes and closes the file. Required only with a variant.
    bool (*exists)(void* context, const char* path){};
    /// Borrows bytes through decoding, empty on a miss. Required on a script miss.
    std::span<const uint8_t> (*read)(void* context, const char* path){};
    /// Supplies the unit's persistent machine services. Required for a loaded script.
    UnitScriptHost (*host)(void* context, KingdomsUnit& unit){};
    /// Allocates the model without a script and returns its one-based reference.
    /// The palette argument names the side's palette slot. Required on a script miss.
    oa_ref32 (*allocate_object)(void* context, oa_ref32 root, oa_ref32 palette_slot){};
    /// Builds pieces in script order, sets the unit link and returns the one-based
    /// model reference. Required for a loaded script.
    oa_ref32 (*build_object)(
        void* context, oa_ref32 root, const oa::formats::cob::CobProgram& image, KingdomsUnit& unit
    ){};
    /// Resolves a separately owned model. Leave empty for a contiguous object pool.
    KingdomsModelObject& (*model_object)(void* context, oa_ref32 object){};
    /// Returns the geometry of a single piece with nothing to draw. Required for a model whose
    /// file is missing or unreadable, which the match reports by its name.
    oa_ref32 (*empty_geometry)(void* context, std::string_view name){};
};

/// Match storage. Keep all spans stable until the last machine is released.
struct UnitScripts {
    /// Writable view of UnitEnv::defs, indexed by the unit's definition number.
    std::span<KingdomsUnitDef> definitions{};
    /// One decoded image per definition. The definition's script link is one-based.
    std::span<oa::formats::cob::CobProgram> images{};
    /// One machine per unit pool slot. Reset the owner on release before reusing a slot.
    std::span<UnitScriptSlot> slots{};
    /// Live model objects, the same array as ValueWorld::machines.
    std::span<KingdomsModelObject> objects{};
    /// Temporary lookup space for the largest loaded script's function count.
    std::span<const char*> names{};
    /// Active directory suffix, null or empty when no variant is selected.
    const char* variant{};
    /// Machine scheduler ticks per second.
    int32_t time_scale{};
    BindingHooks hooks{};
    /// What the scripts have run in the match's present tick.
    machine::Allowance allowance{};
};

/// Resolves the attached model in either the match store or a contiguous pool.
/// @param scripts live model owner
/// @param object nonzero model reference
/// @return the attached object
[[nodiscard]] KingdomsModelObject& model_object(UnitScripts& scripts, oa_ref32 object);

/// Finds or loads the geometry shared by a unit type and caches its height. A type whose model
/// file is missing or unreadable gets the match's empty geometry, so it plays without a picture.
/// @param[in,out] def unit type with the cached links
/// @param name terminated unit name used when the object name is empty
/// @param hooks definition and model owners
/// @return root of the loaded model
[[nodiscard]] oa_ref32
unit_model(KingdomsUnitDef& def, const char* name, const BindingHooks& hooks);

/// Rebuilds the temporary name table in script order.
/// @param image program supplying the function names
/// @param storage caller's scratch space
/// @return the names, valid until the next use of this storage
[[nodiscard]] std::span<const char* const>
script_names(const formats::cob::CobProgram& image, std::span<const char*> storage);

/// Reads the variant or base script into the matching image slot.
/// @param[in,out] scripts match storage and file operations
/// @param type definition index
/// @param name unit name without the extension
/// @return the one-based image reference or zero for an unreadable program
[[nodiscard]] oa_ref32 load_unit_program(UnitScripts& scripts, uint32_t type, const char* name);

/// Binds a placed unit's model and script, then runs Create immediately.
///
/// A missing or rejected script leaves the unit with just the model.
/// @param[in,out] scripts match storage and services
/// @param[in,out] unit placed unit with its slot and definition set
void sim_bind_unit_script(UnitScripts& scripts, KingdomsUnit& unit);

} // namespace oa::kingdoms::sim::script
