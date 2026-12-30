// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include "oa/sim/brains/detail/definitions.hpp"
#include "oa/core/feature_def.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/data/unit_definitions.hpp"

namespace oa::sim::brains {
/// Reads one unit field from the loaded record.
///
/// A key the record does not keep, and a key the schema does not have, returns
/// false. The match is `unit` plus `definition` when the load kept typed
/// names there. `definition` may be null; name lists are then empty.
///
/// @param unit the loaded unit record
/// @param definition typed names for that type, or null
/// @param key field name, ignoring ASCII case
/// @param out receives the value when the function returns true
/// @return true when the record keeps the key
[[nodiscard]] bool read_unit_field(
    const oa::UnitDef& unit,
    const data::unit_definitions::UnitDefinition* definition,
    std::string_view key,
    FieldValue& out
) noexcept;
/// Reads one weapon field from the loaded record.
///
/// Sound and art names are not on this record. A key the record does not keep
/// returns false.
///
/// @param weapon the loaded weapon record
/// @param key field name, ignoring ASCII case
/// @param out receives the value when the function returns true
/// @return true when the record keeps the key
[[nodiscard]] bool
read_weapon_field(const oa::WeaponDef& weapon, std::string_view key, FieldValue& out) noexcept;

/// Reads one feature field from the loaded record.
///
/// `featuredead`, `featureburnt` and `featurereclamate` are the name of the
/// feature at that index, or nil when the link is empty or outside `table`.
///
/// @param feature the loaded feature record
/// @param table the match's feature records, so a link can name its target
/// @param key field name, ignoring ASCII case
/// @param out receives the value when the function returns true
/// @return true when the record keeps the key
[[nodiscard]] bool read_feature_field(
    const oa::FeatureDef& feature,
    std::span<const oa::FeatureDef> table,
    std::string_view key,
    FieldValue& out
) noexcept;

} // namespace oa::sim::brains
