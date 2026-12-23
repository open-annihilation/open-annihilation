// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Makes and binds the unit shaders Full 3D draws with.
#include "live_unit_shading.hpp"

#include "oa/sim/unit_health/veterancy.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

namespace shaders = present::shader_packs;

/// The set and what it was made from.
struct Held {
    shaders::UnitShading shading{};
    uint64_t shader_generation{};
    /// The types it has read; without functions, none.
    shaders::TypeSource types{};
    /// The match's rules as the veterancy hook reads them.
    data::match_rules::MatchRulesView rules{};
};

Held& held_shading() {
    static Held held;
    return held;
}

/// A fixed text field up to its first zero.
template <std::size_t size>
std::string_view field_text(const char (&text)[size]) {
    return {text, static_cast<std::size_t>(std::find(text, text + size, '\0') - text)};
}

/// The veterancy level of a type's kills under the held rules.
uint32_t level_of(const void* context, uint16_t type_index, uint16_t kills) {
    const auto& rules = *static_cast<const data::match_rules::MatchRulesView*>(context);
    return sim::unit_health::veterancy_level(rules, type_index, kills);
}

/// A match's unit types and categories, as the set reads them.
struct WorldTypes {
    const World& world;
    const data::defs::CategoryRegistry& categories;
};

/// Says what a type of the match is.
shaders::TypeFacts world_facts(const void* context, uint32_t type) {
    const UnitDef& def = static_cast<const WorldTypes*>(context)->world.unit_defs[type];
    return {
        shaders::name_number(field_text(def.side)),
        shaders::name_number(field_text(def.unit_name)),
        def.max_damage
    };
}

/// Tells whether a type of the match is in a category.
bool world_tagged(const void* context, uint32_t type, const char* tag) {
    const auto& types = *static_cast<const WorldTypes*>(context);
    const data::defs::CategoryMask* mask =
        data::defs::category_registry_find(&types.categories, tag);
    return mask != nullptr &&
           data::defs::category_mask_contains(mask, types.world.unit_defs[type].type_id);
}

/// Binds the installed shaders over a match's types, reading what changed.
shaders::UnitShading* bind_over(
    const present::materials::Lookup* lookup,
    const shaders::TypeSource& types,
    shaders::UnitShading::VeterancyLevel veterancy
) {
    Held& held = held_shading();
    if (lookup == nullptr) {
        unbind_live_unit_shading();
        return nullptr;
    }
    const uint64_t generation = lookup->shader_generation();
    if (held.shader_generation != generation) {
        held.shading.set_shaders(lookup->installed_shaders());
        held.shader_generation = generation;
        held.types = {};
    }
    if (held.shading.shaders().empty()) {
        shaders::bind_unit_shading(nullptr);
        return nullptr;
    }
    if (held.types.facts != types.facts || held.types.types != types.types ||
        held.types.revision != types.revision || held.types.count != types.count) {
        held.shading.read_types(types, veterancy, &held.rules);
        held.types = types;
        held.types.context = nullptr; // the caller's, gone once it returns
    }
    shaders::bind_unit_shading(&held.shading);
    return &held.shading;
}

} // namespace

shaders::UnitShading* bind_live_unit_shading(
    const present::materials::Lookup* lookup,
    const World& world,
    const data::defs::CategoryRegistry& categories,
    const data::match_rules::MatchRulesView& rules
) {
    held_shading().rules = rules;
    const WorldTypes types{world, categories};
    return bind_over(
        lookup,
        {&types, world.unit_defs, 0, world.unit_def_count, world_facts, world_tagged},
        level_of
    );
}

shaders::UnitShading*
bind_live_unit_shading(const present::materials::Lookup* lookup, const shaders::TypeSource& types) {
    return bind_over(lookup, types, nullptr);
}

void unbind_live_unit_shading() noexcept {
    shaders::bind_unit_shading(nullptr);
}

} // namespace oa::app
