// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One digest of a loaded unit table, for two machines to compare.

#include "oa/kingdoms/data/defs_units.hpp"

#include "oa/base/sha256.hpp"

#include <initializer_list>
#include <span>
#include <string_view>

namespace oa::kingdoms::data::defs_units {
namespace {

namespace sha = oa::base::sha256;

/// Adds a record's bytes as they are laid out. The records are packed.
template <class Record>
void add_record(sha::Hasher& hash, const Record& record) {
    sha::update(hash, {reinterpret_cast<const uint8_t*>(&record), sizeof record});
}

/// Adds a count or number as four little-endian bytes.
void add_word(sha::Hasher& hash, uint32_t value) {
    const uint8_t bytes[4] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8),
        static_cast<uint8_t>(value >> 16),
        static_cast<uint8_t>(value >> 24)
    };
    sha::update(hash, bytes);
}

/// Adds a text after its length, so two texts cannot run together.
void add_text(sha::Hasher& hash, std::string_view text) {
    add_word(hash, static_cast<uint32_t>(text.size()));
    sha::update(hash, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

} // namespace

std::array<uint8_t, 32> table_digest(const UnitTable& table) {
    sha::Hasher hash;
    add_word(hash, static_cast<uint32_t>(table.units.size()));
    for (const LoadedUnit& unit : table.units) {
        add_record(hash, unit.def);
        add_text(hash, unit.stem);
        add_text(hash, unit.assets.side);
        add_text(hash, unit.assets.movement_class);
        // Names the match resolves after the load: the default order, the
        // remains, the target categories and the model.
        for (const std::string* text :
             {&unit.assets.mission,
              &unit.assets.corpse,
              &unit.assets.stone,
              &unit.assets.frozen,
              &unit.assets.bad_primary,
              &unit.assets.bad_secondary,
              &unit.assets.bad_special,
              &unit.assets.no_target,
              &unit.assets.object_name})
            add_text(hash, *text);
        add_word(hash, static_cast<uint32_t>(unit.assets.categories.size()));
        for (const std::string& category : unit.assets.categories)
            add_text(hash, category);
        add_word(hash, static_cast<uint32_t>(unit.assets.yard.size()));
        sha::update(hash, unit.assets.yard);
    }
    add_word(hash, static_cast<uint32_t>(table.weapons.size()));
    for (const LoadedWeapon& weapon : table.weapons) {
        const WeaponAssets& assets = weapon.assets;
        add_record(hash, weapon.weapon);
        add_text(hash, assets.type);
        add_text(hash, assets.subtype);
        add_word(hash, static_cast<uint32_t>(assets.kind));
        add_record(hash, assets.ballistic);
        add_record(hash, assets.lightning);
        add_record(hash, assets.flame);
        add_record(hash, assets.remote);
        add_record(hash, assets.hail);
        add_record(hash, assets.bolt);
        add_record(hash, assets.guided);
        add_record(hash, assets.wandering);
        add_word(hash, assets.damage_map ? 1u : 0u);
        add_word(hash, static_cast<uint32_t>(assets.damage.size()));
        for (const DamageEntry& entry : assets.damage) {
            add_text(hash, entry.name);
            add_word(hash, entry.hash);
            add_word(hash, static_cast<uint32_t>(entry.damage));
        }
    }
    return sha::finish(hash);
}

} // namespace oa::kingdoms::data::defs_units
