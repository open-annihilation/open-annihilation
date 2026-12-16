// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/kingdoms/data/defs_canbuild/match_definitions.hpp"
#include "oa/kingdoms/present/model/object_pictures.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"

namespace oa::kingdoms::app {

/// The active menus, masks and picture cache share the selected unit ids.
struct MatchTypes {
    data::defs_canbuild::MenuTable menus{};
    std::vector<uint16_t> products{};
    data::defs_units::UnitCategories categories{};
    present::model::ObjectPictures pictures{};
    std::vector<KingdomsDamageHeader> damage_headers{};
    std::vector<KingdomsDamageNode> damage_nodes{};

    /// Rebuilds the match's one-based spell table with resolved category maps.
    /// @param spells definitions and their named damage categories
    /// @param[out] live records used by orders and shots, including empty slot zero
    void bind_spells(
        std::span<const data::defs_units::LoadedWeapon> spells, std::vector<KingdomsWeapon>& live
    );

    /// Rebuilds the unit bodies and masks and caches programs in the placement store.
    /// @param[in,out] game match with the selected count and balance
    /// @param[in,out] tables live definitions, movement classes and snapshot
    /// @param[in,out] scripts program storage for these types
    /// @param width display width in pixels
    /// @param height display height in pixels
    /// @return false if the cache or a required data file could not be opened
    [[nodiscard]] bool load(
        KingdomsGame& game,
        data::defs_canbuild::MatchDefinitions& tables,
        sim::script::UnitScripts& scripts,
        int32_t width,
        int32_t height
    );
};

} // namespace oa::kingdoms::app
