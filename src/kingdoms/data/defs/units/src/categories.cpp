// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/categories.hpp"

#include "oa/data/defs_shared/category_mask.hpp"
#include "oa/formats/tdf.hpp"

#include <algorithm>
#include <stdexcept>

namespace oa::kingdoms::data::defs_units {
namespace {
/// The same upper-case key is used in both dictionaries.
std::string key(std::string_view text) {
    std::string result(text);
    for (char& letter : result)
        if (letter >= 'a' && letter <= 'z')
            letter = static_cast<char>(letter - 'a' + 'A');
    return result;
}

uint16_t type_id(void* context, std::string_view text) {
    const auto& units = static_cast<CategoryLookup*>(context)->units.units;
    if (units.size() < 2)
        return 0;
    const std::string name(text);
    auto it = std::lower_bound(
        units.begin() + 1, units.end(), name, [](const LoadedUnit& unit, const std::string& value) {
            return formats::tdf::compare_nocase(unit.def.unitname, value.c_str()) < 0;
        }
    );
    return it != units.end() && formats::tdf::compare_nocase(name.c_str(), it->def.unitname) == 0
               ? it->def.id
               : 0;
}

const CategoryMask* named_mask(void* context, std::string_view text) {
    const auto& table = static_cast<CategoryLookup*>(context)->table;
    const auto it = table.names.find(key(text));
    return it == table.names.end() ? nullptr : &table.masks[it->second - 1];
}
} // namespace

CategoryNames CategoryLookup::names() & {
    return {this, type_id, named_mask};
}

bool category_expression(std::string_view text) {
    return text.find_first_of(" ()-!~&^|") != std::string_view::npos;
}

oa_ref32 defs_get_category_mask(UnitCategories& table, std::string_view text) {
    auto name = key(text);
    if (const auto it = table.names.find(name); it != table.names.end())
        return it->second;
    const bool expression = category_expression(name);
    auto& index = expression ? table.expressions : table.names;
    const auto [it, inserted] =
        index.try_emplace(std::move(name), static_cast<oa_ref32>(table.masks.size() + 1));
    if (inserted)
        table.masks.emplace_back();
    return it->second;
}

bool defs_or_name_into_bitset(
    std::span<uint32_t, 16> bits, const char* text, const UnitTable& units, UnitCategories& table
) {
    CategoryLookup lookup{units, table};
    return oa::data::defs_shared::add_type_or_category(
        bits,
        text,
        [&](const char* name) { return type_id(&lookup, name); },
        [&](const char* name) -> std::span<const uint32_t> {
            const auto link = defs_get_category_mask(table, name);
            return table.masks[link - 1];
        },
        [&](uint16_t id) {
            const auto word = static_cast<std::size_t>(id >> 5);
            if (word >= bits.size())
                throw std::out_of_range("unit outside selection mask");
            bits[word] |= uint32_t{1} << (id & 31);
        }
    );
}

void defs_load_category(UnitCategories& table, const LoadedUnit& unit) {
    const auto id = unit.def.id;
    const auto word = static_cast<std::size_t>(id >> 5);
    if (word >= CategoryMask{}.size())
        return;
    for (const auto& token : unit.assets.categories) {
        const auto link = defs_get_category_mask(table, token);
        table.masks[link - 1][word] |= uint32_t{1} << (id & 31);
    }
}

void defs_resolve_category_masks(UnitCategories& table, const UnitTable& units) {
    CategoryLookup lookup{units, table};
    const auto names = lookup.names();
    for (const auto& [name, text] : table.pending) {
        if (table.names.contains(name))
            continue;
        const auto mask = defs_compile_category_mask(text, names);
        table.masks.push_back(mask);
        table.names.emplace(name, static_cast<oa_ref32>(table.masks.size()));
    }
    table.pending.clear();
    for (const auto& [text, link] : table.expressions)
        table.masks[link - 1] = defs_compile_category_mask(text, names);
    table.expressions.clear();
}

void bind_unit_categories(UnitCategories& table, UnitTable& units) {
    for (std::size_t i = 1; i < units.units.size(); ++i) {
        auto& unit = units.units[i];
        const auto& assets = unit.assets;
        unit.def.bad_target_primary = defs_get_category_mask(table, assets.bad_primary);
        unit.def.bad_target_secondary = defs_get_category_mask(table, assets.bad_secondary);
        unit.def.bad_target_special = defs_get_category_mask(table, assets.bad_special);
        unit.def.no_target = defs_get_category_mask(table, assets.no_target);
        defs_load_category(table, unit);
    }
    defs_resolve_category_masks(table, units);
}

} // namespace oa::kingdoms::data::defs_units
