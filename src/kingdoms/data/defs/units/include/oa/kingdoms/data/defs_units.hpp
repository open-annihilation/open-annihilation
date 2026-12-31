// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit definitions, their weapons and the damage each weapon deals.
//
// One loader reads both the standard unit directory and the Crusades Balance
// directory. Slot 0 is the empty definition. A definition whose copyright the
// game rejects is left out, and a later definition may move into its slot.
// The name and the description are stored as the file wrote them. The game
// shows a unit's name and description in the player's language, and a caller
// that shows them looks the wording up.
#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_movement.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace oa::kingdoms::data::defs_units {

/// Which unit directory a load reads.
enum class UnitSet : uint8_t {
    /// units/*.fbi
    standard,
    /// The Crusades Balance directory, unitscb/*.fbi.
    crusades,
};

/// Which adjustment the range display uses. none leaves the field clear.
enum class ShowRange : uint8_t { none, joy, armor, attack };

/// How a weapon travels. unset means the type was missing or not recognised,
/// and the weapon then has no behavior record.
enum class BehaviorKind : uint8_t {
    unset,
    melee,
    ballistic,
    dropped,
    lightning,
    fire,
    bluefire,
    dieselflame,
    line_mind,
    line_stone,
    line_frozen,
    line_other,
    earthquake,
    hail,
    remote_mind,
    remote_frozen,
    remote_other,
    guided,
    wandering,
};

/// A picture, model or sound the file named. The packed record keeps a
/// reference only when the pair of keys that store one were both present, and
/// that reference is named_asset until a later load resolves the picture.
inline constexpr uint32_t named_asset = 1;

/// One damage category. The default amount is not an entry. Two loads of the
/// same file match on this set; the tree that holds it does not.
struct DamageEntry {
    std::string name;
    uint32_t hash{};
    int32_t damage{};
};

/// Names and behavior numbers that sit beside one weapon record.
///
/// Sound ids, explosion classes and picture slots stay at their empty
/// sentinels. The names are what the file wrote. A damage section that only
/// has default sets damage_default on the weapon and leaves damage_map false.
struct WeaponAssets {
    std::string model;
    std::string veteran_model;
    std::string weapon_art;
    std::string shadow_gaf;
    std::string shadow_art;
    std::string button_up;
    std::string button_down;
    std::string button_disabled;
    std::string button_selected;
    std::string explosion_class;
    std::string water_or_lava_class;
    std::string sound_start;
    std::string sound_hit;
    std::string sound_hit_class;
    std::string sound_water;
    std::string type;
    std::string subtype;
    BehaviorKind kind{BehaviorKind::unset};
    oa::kingdoms::KingdomsBallisticBehavior ballistic{};
    oa::kingdoms::KingdomsLightningWeapon lightning{};
    oa::kingdoms::KingdomsFlameWeapon flame{};
    oa::kingdoms::KingdomsRemoteBehavior remote{};
    oa::kingdoms::KingdomsHailBehavior hail{};
    oa::kingdoms::KingdomsRemoteBolt bolt{};
    oa::kingdoms::KingdomsGuidedBehavior guided{};
    oa::kingdoms::KingdomsWanderingBehavior wandering{};
    std::string shot_art;
    std::vector<std::string> radius_art;
    std::string wander_start;
    std::string wander_loop;
    std::string wander_end;
    std::string hardware_effect;
    std::vector<DamageEntry> damage;
    bool damage_map{false};
};

/// One loaded weapon. weapon.behavior and weapon.damage are 1 when that
/// record exists and 0 when it does not. The numbers live in assets.
struct LoadedWeapon {
    oa::kingdoms::KingdomsWeapon weapon{};
    WeaponAssets assets{};
};

/// Names and lists that are not inline fields of the definition.
///
/// Category masks, the sound class, the mission byte, the animation type and
/// feature indexes stay unresolved. corpse, stone and frozen stay at the
/// empty feature index. The mission name is Guard_NoMove when an armed
/// structure left the order empty.
struct UnitAssets {
    std::string side;
    std::string movement_class;
    std::string sound_class;
    std::string damage_category;
    /// WildCount: how many of the type a battle starts with that no player owns.
    uint8_t wild_count{};
    std::string bad_primary{"none"};
    std::string bad_secondary{"none"};
    std::string bad_special{"none"};
    std::string no_target{"none"};
    std::vector<std::string> categories;
    std::string mission;
    std::string animate_type;
    std::string corpse;
    std::string stone;
    std::string frozen;
    std::string object_name;
    std::string shadow_gaf;
    std::string shadow_art;
    ShowRange show_range{ShowRange::none};
    std::vector<uint8_t> yard;
};

/// One loaded definition. stem is the file name without its directory or
/// extension, folded to lower case. Slot 0 has an empty stem and the unit
/// name None.
struct LoadedUnit {
    oa::kingdoms::KingdomsUnitDef def{};
    UnitAssets assets{};
    std::string stem;
};

/// The definitions and weapons one load produced.
///
/// units[0] is the empty definition. A weapon reference on a definition is
/// the 1-based index of an entry in weapons, or 0 when that section was
/// absent. Ids are the slot numbers after rejected definitions are removed.
struct UnitTable {
    std::vector<LoadedUnit> units;
    std::vector<LoadedWeapon> weapons;
    /// Yard map text of the building read last. A building without a yard map
    /// takes its cells from what this text leaves behind.
    std::string last_yard{};
};

/// Optional tables a load may resolve against. Null pointers leave the
/// matching references empty and keep the names.
///
/// A movement class that resolves supplies the footprint and the water
/// limits, and the footprint keys in the unit file are not read. A side
/// matches on the side's short prefix. lava_map selects the lava explosion
/// class instead of the water one. hardware_lightning copies a lightning
/// weapon's hardware-effect name into the behavior; otherwise those bytes
/// stay zero and the name is kept on the weapon.
struct LoadContext {
    const defs_movement::MovementTable* movement{};
    const oa::kingdoms::KingdomsSide* sides{};
    int32_t side_count{};
    bool lava_map{false};
    bool hardware_lightning{false};
    /// A live match can load geometry before computing the unit bounds.
    void* model_context{};
    void (*load_model)(void*, KingdomsUnitDef&){};
};

/// Appends a weapon from a unit or a map feature to the supplied store.
/// @param[in,out] table owner of the loaded weapon and its assets
/// @param section weapon definition
/// @param context map and display settings, or null for the defaults
/// @return one-based weapon reference in this store
[[nodiscard]] uint32_t
add_weapon(UnitTable* table, const formats::tdf::Block* section, const LoadContext* context);

/// Clears the definitions and the weapons.
///
/// @param[out] table table to clear; null is ignored
void reset(UnitTable* table) noexcept;

/// Replaces the table with the empty definition and one unit file.
///
/// The year in the copyright sentence is compared as 0000. A sentence that
/// still does not match, or a version of 2 or more, drops the definition.
/// With no unit section the per-key defaults are not applied and the
/// definition is dropped. Adjustment sections are read under the unit
/// section. A section of the same name at the top of the file is ignored.
/// Weapon, explosion and self-destruct sections sit at the top of the file
/// and become weapon records. A short yard repeats its last recognised mark.
/// An unrecognised mark is skipped. A footprint of more than 1048576 cells
/// stores no yard: the definition still loads and the yard reference stays
/// clear.
///
/// @param text definition text; need not be NUL-terminated
/// @param length bytes of text; 0 fails and leaves the table empty
/// @param stem file name used as the definition's identity; null is empty
/// @param[out] table table to fill; cleared even when loading fails
/// @param context movement classes, sides and map choices; null uses none
/// @param[out] error parse failure; may be null
/// @return false when the text is missing or does not parse
/// @quirk The model extent is the footprint's near edge. No model is loaded
/// with the definition, so that edge stands in for the model.
[[nodiscard]] bool load_text(
    const char* text,
    uint32_t length,
    const char* stem,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
);

/// Replaces the table with every unit file of one set, in name order.
///
/// Standard reads units\\*.fbi. Crusades Balance reads unitscb\\*.fbi. Each
/// file name is kept once, in the order the directory lists it. The empty
/// definition is slot 0. A file that does not parse fails the load.
///
/// @param store discovered game files
/// @param set which directory to read
/// @param[out] table table to fill; cleared even when loading fails
/// @param context movement classes, sides and map choices; null uses none
/// @param[out] error parse failure of the first bad file; may be null
/// @return false when a file does not parse
[[nodiscard]] bool load_installed(
    const AssetStore& store,
    UnitSet set,
    UnitTable* table,
    const LoadContext* context,
    formats::tdf::ParseError* error
);

/// Reads the body of an indexed unit file after match selection and renumbering.
/// A file missing from the selected directory leaves the definition unchanged.
/// @param store mounted game files
/// @param set directory of the selected balance
/// @param[in,out] table catalogue with its weapon store
/// @param[in,out] unit selected definition and associated asset names
/// @param context movement classes, sides and map choices
/// @return false on a malformed file
[[nodiscard]] bool load_unit_body(
    const AssetStore& store,
    UnitSet set,
    UnitTable& table,
    LoadedUnit& unit,
    const LoadContext& context
);

/// A SHA-256 of what a match plays from a load: each definition's record, file
/// stem, side, movement class, default order, remains, target categories,
/// model name, categories and yard, then each weapon's record,
/// type, subtype, behavior records and damage table, in table order. Two
/// machines whose loads differ in any unit or weapon value differ here.
///
/// @param table loaded definitions and weapons
/// @return the digest
[[nodiscard]] std::array<uint8_t, 32> table_digest(const UnitTable& table);

/// Finds a definition by its unit name, ignoring ASCII case.
///
/// @param table loaded definitions; null matches nothing
/// @param unitname unit name; null or empty matches nothing
/// @return the definition, or null
[[nodiscard]] const LoadedUnit* find_by_unitname(const UnitTable* table, const char* unitname);

/// Finds a definition by its file stem, ignoring ASCII case.
///
/// @param table loaded definitions; null matches nothing
/// @param stem file stem; null or empty matches nothing
/// @return the definition, or null
[[nodiscard]] const LoadedUnit* find_by_stem(const UnitTable* table, const char* stem);

} // namespace oa::kingdoms::data::defs_units
