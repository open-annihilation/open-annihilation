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
    const UnitDef* unit_defs{};
    uint32_t unit_def_count{};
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

/// Reads what the match's unit types say into the set.
void read_types(Held& held, const World& world, const data::defs::CategoryRegistry& categories) {
    const auto installed = held.shading.shaders();
    std::vector<shaders::TypeFacts> facts(world.unit_def_count);
    std::vector<uint32_t> tag_words(std::size_t{world.unit_def_count} * installed.size(), 0);
    for (uint32_t type = 0; type < world.unit_def_count; ++type) {
        const UnitDef& def = world.unit_defs[type];
        facts[type].side = shaders::name_number(field_text(def.side));
        facts[type].unit_name = shaders::name_number(field_text(def.unit_name));
        facts[type].max_health = def.max_damage;
        for (std::size_t shader = 0; shader < installed.size(); ++shader) {
            const auto& tags = installed[shader].shader.tags;
            uint32_t word = 0;
            for (std::size_t tag = 0; tag < tags.size(); ++tag) {
                const data::defs::CategoryMask* mask =
                    data::defs::category_registry_find(&categories, tags[tag].c_str());
                if (mask != nullptr && data::defs::category_mask_contains(mask, def.type_id))
                    word |= uint32_t{1} << tag;
            }
            tag_words[std::size_t{type} * installed.size() + shader] = word;
        }
    }
    held.shading.set_types(std::move(facts), std::move(tag_words), level_of, &held.rules);
    held.unit_defs = world.unit_defs;
    held.unit_def_count = world.unit_def_count;
}

} // namespace

shaders::UnitShading* bind_live_unit_shading(
    const present::materials::Lookup* lookup,
    const World& world,
    const data::defs::CategoryRegistry& categories,
    const data::match_rules::MatchRulesView& rules
) {
    Held& held = held_shading();
    if (lookup == nullptr) {
        unbind_live_unit_shading();
        return nullptr;
    }
    held.rules = rules;
    const uint64_t generation = lookup->shader_generation();
    if (held.shader_generation != generation) {
        held.shading.set_shaders(lookup->installed_shaders());
        held.shader_generation = generation;
        held.unit_defs = nullptr;
    }
    if (held.shading.shaders().empty()) {
        shaders::bind_unit_shading(nullptr);
        return nullptr;
    }
    if (held.unit_defs != world.unit_defs || held.unit_def_count != world.unit_def_count)
        read_types(held, world, categories);
    shaders::bind_unit_shading(&held.shading);
    return &held.shading;
}

void unbind_live_unit_shading() noexcept {
    shaders::bind_unit_shading(nullptr);
}

} // namespace oa::app
