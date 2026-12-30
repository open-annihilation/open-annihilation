// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_types.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

namespace {
/// Link a sorted range of read-only category records into the search tree.
/// Slot zero is the shared nil record. The head owns the root and the two extremes.
oa_ref32
link_damage(std::span<KingdomsDamageNode> nodes, oa_ref32 first, oa_ref32 end, oa_ref32 parent) {
    if (first == end)
        return 0;
    const auto middle = first + (end - first) / 2;
    auto& node = nodes[middle];
    node.parent = parent;
    node.left = link_damage(nodes, first, middle, middle);
    node.right = link_damage(nodes, middle + 1, end, middle);
    return middle;
}
} // namespace

std::vector<std::string> MatchTypes::mend(data::defs_units::UnitTable& types) {
    using Kind = data::defs_units::BehaviorKind;
    const auto usable = [&](oa_ref32 number) {
        const auto& [weapon, assets] = types.weapons.at(number - 1);
        const auto speed = weapon.velocity_step * static_cast<uint32_t>(weapon.velocity_divisor);
        return assets.kind == Kind::melee || (assets.kind != Kind::unset && speed != 0);
    };
    std::vector<std::string> changed;
    for (std::size_t id = 1; id < types.units.size(); ++id) {
        auto& def = types.units[id].def;
        bool mended = false;
        // The weapon fields are packed. Read them by value.
        const auto checked_weapon = [&](oa_ref32 weapon) -> oa_ref32 {
            if (weapon == 0 || usable(weapon))
                return weapon;
            mended = true;
            return 0;
        };
        def.weapon_1 = checked_weapon(def.weapon_1);
        def.weapon_2 = checked_weapon(def.weapon_2);
        def.weapon_3 = checked_weapon(def.weapon_3);
        if (mended && !def.weapon_1)
            def.capability_flags &= ~OA_KINGDOMS_CAP_WEAPON1;
        if (mended && !def.weapon_1 && !def.weapon_2 && !def.weapon_3)
            def.trait_flags &= ~OA_KINGDOMS_TRAIT_HAS_WEAPONS;
        if (!def.max_damage) {
            def.max_damage = 1;
            mended = true;
        }
        if (mended)
            changed.emplace_back(def.unitname);
    }
    return changed;
}

void MatchTypes::bind_spells(
    std::span<const data::defs_units::LoadedWeapon> spells, std::vector<KingdomsWeapon>& live
) {
    live.resize(spells.size() + 1);
    damage_headers.assign(1, {});
    damage_nodes.assign(1, {});
    damage_nodes.front().colour = 1;
    damage_nodes.front().nil_flag = 1;
    for (std::size_t i = 0; i < spells.size(); ++i) {
        auto& spell = live[i + 1];
        spell = spells[i].weapon;
        if (spell.behavior)
            spell.behavior = static_cast<oa_ref32>(i + 1);
        const auto& damage_entries = spells[i].assets.damage;
        if (damage_entries.empty())
            continue;
        spell.damage = static_cast<oa_ref32>(damage_headers.size());
        auto& header = damage_headers.emplace_back();
        const auto head = static_cast<oa_ref32>(damage_nodes.size());
        header.head = head;
        damage_nodes.emplace_back();
        for (const auto& category : damage_entries) {
            auto& node = damage_nodes.emplace_back();
            node.hash = category.hash;
            node.damage = category.damage;
        }
        auto first = damage_nodes.begin() + head + 1;
        std::stable_sort(first, damage_nodes.end(), [](const auto& a, const auto& b) {
            return a.hash < b.hash;
        });
        damage_nodes.erase(
            std::unique(
                first,
                damage_nodes.end(),
                [](const auto& a, const auto& b) { return a.hash == b.hash; }
            ),
            damage_nodes.end()
        );
        const auto end = static_cast<oa_ref32>(damage_nodes.size());
        header.count = static_cast<int32_t>(end - head - 1);
        damage_nodes[head].left = head + 1;
        damage_nodes[head].right = end - 1;
        damage_nodes[head].parent = link_damage(damage_nodes, head + 1, end, head);
    }
}

bool MatchTypes::load(
    KingdomsGame& game,
    data::defs_canbuild::MatchDefinitions& tables,
    sim::script::UnitScripts& scripts,
    int32_t width,
    int32_t height
) {
    struct Load {
        MatchTypes& types;
        sim::script::UnitScripts& scripts;
        int32_t width{};
        int32_t height{};
        bool sized{};
    } state{*this, scripts, width, height};

    data::defs_canbuild::DefinitionHooks hooks{};
    hooks.context = &state;
    hooks.create_cache = [](void* context) -> oa_ref32 {
        auto& cache = static_cast<Load*>(context)->types.pictures;
        present::model::initialize_object_pictures(cache.record);
        return 1;
    };
    hooks.size_cache = [](void* context, oa_ref32 cache) {
        auto& load = *static_cast<Load*>(context);
        constexpr float initial_scale = 1.0f;
        load.sized = cache == 1 && present::model::resize_object_pictures(
                                       load.types.pictures, load.width, load.height, initial_scale
                                   );
    };
    hooks.load_script = [](void* context, uint16_t type, const char* name) {
        return sim::script::load_unit_program(static_cast<Load*>(context)->scripts, type, name);
    };
    hooks.resolve_masks = [](void* context, data::defs_units::UnitTable& units) {
        data::defs_units::bind_unit_categories(
            static_cast<Load*>(context)->types.categories, units
        );
    };
    if (!data::defs_canbuild::tdf_load_moveinfo_and_canbuild(game, tables, hooks) || !state.sized)
        return false;
    scripts.definitions = tables.definitions.first(static_cast<std::size_t>(game.unit_def_count));
    return true;
}

} // namespace oa::kingdoms::app
