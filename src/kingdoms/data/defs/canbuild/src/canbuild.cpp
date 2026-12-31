// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_canbuild.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/unit.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace oa::kingdoms::data::defs_canbuild {
using base::text::iequals;

namespace {

using formats::tdf::OwnedDocument;

const defs_units::LoadedUnit* unit_named(const defs_units::UnitTable* units, const char* name) {
    for (std::size_t i = 1; i < units->units.size(); ++i) {
        const auto& unit = units->units[i];
        if (iequals(unit.def.unitname, name))
            return &unit;
    }
    return nullptr;
}

// From the last entry down, compare with every earlier entry backwards.
// Swap only when strictly smaller. Equal priorities can change places.
void order_menu(std::span<MenuEntry> grants) {
    const int count = static_cast<int>(grants.size());
    for (int end = count - 1; end > 0; --end) {
        for (int left = end; left > 0; --left) {
            MenuEntry& right = grants[static_cast<std::size_t>(end)];
            MenuEntry& earlier = grants[static_cast<std::size_t>(left - 1)];
            if (right.priority < earlier.priority)
                std::swap(right, earlier);
        }
    }
}

double priority_of(const formats::tdf::Block* root) noexcept {
    const formats::tdf::Block* menu = formats::tdf::find_child(root, "Menu");
    if (menu == nullptr)
        return priority_when_menu_missing;
    return formats::tdf::get_double(menu, "Priority", priority_when_key_missing);
}

double read_priority(const AssetStore& store, const std::string& path) {
    try {
        const AssetData file = store.read(path);
        OwnedDocument document;
        if (!file.bytes.empty() &&
            document.parse(
                std::string_view(
                    reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()
                )
            ))
            return priority_of(document.root());
    } catch (const std::runtime_error&) {
        // A listed product is still granted if its file cannot be opened.
    }
    return priority_when_menu_missing;
}

} // namespace

void reset(MenuTable* table) noexcept {
    if (table == nullptr)
        return;
    table->builders.clear();
    table->entries.clear();
}

bool load_installed(
    const AssetStore& store,
    const defs_units::UnitTable* units,
    MenuTable* table,
    std::string* overflow_builder,
    uint32_t kept
) {
    if (overflow_builder != nullptr)
        overflow_builder->clear();
    if (table == nullptr)
        return false;
    reset(table);
    if (units == nullptr)
        return false;
    MenuTable loaded;
    for (std::size_t i = 1; i < units->units.size(); ++i) {
        const auto& unit = units->units[i];
        if ((unit.def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        BuilderMenu menu;
        menu.unitname = unit.def.unitname;
        menu.id = unit.def.id;
        menu.begin = static_cast<uint32_t>(loaded.entries.size());
        const std::string folder = "canbuild\\" + menu.unitname + "\\";
        for (const FoundEntry& entry : store.find(folder + "*.tdf")) {
            const auto& path = entry.name;
            if (entry.directory || path.empty() || path.find_first_of("\\/") != std::string::npos)
                continue;
            const auto stem = path.substr(0, path.find_last_of('.'));
            const auto* product = unit_named(units, stem.c_str());
            if (product == nullptr)
                continue;
            // Loose folders can list two spellings of the same product.
            const auto grants = std::span(loaded.entries).subspan(menu.begin);
            if (std::ranges::any_of(grants, [&](const MenuEntry& grant) {
                    return grant.id == product->def.id;
                }))
                return false;
            if (menu.count == max_grants) {
                if (overflow_builder != nullptr)
                    *overflow_builder = menu.unitname;
                return false;
            }
            loaded.entries.push_back(
                {product->def.unitname, product->def.id, read_priority(store, folder + path)}
            );
            ++menu.count;
        }
        order_menu(std::span(loaded.entries).subspan(menu.begin));
        if (menu.count > kept) {
            menu.count = kept;
            loaded.entries.resize(std::size_t{menu.begin} + kept);
        }
        loaded.builders.push_back(std::move(menu));
    }
    *table = std::move(loaded);
    return true;
}

void apply_menus(defs_units::UnitTable& units, const MenuTable& table) {
    for (std::size_t i = 1; i < units.units.size(); ++i) {
        auto& def = units.units[i].def;
        def.build_list_a = 0;
        def.build_list_b = 0;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        const auto* menu = find_menu(&table, def.unitname);
        if (menu == nullptr || menu->count == 0)
            continue;
        def.build_list_a = menu->count;
        if (def.bmcode != 0)
            continue;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0)
            def.capability_flags &= ~OA_KINGDOMS_CAP_WEAPON1;
        def.capability_flags &= ~OA_KINGDOMS_CAP_CAN_GUARD;
    }
}

const BuilderMenu* find_menu(const MenuTable* table, const char* unitname) {
    if (table == nullptr || unitname == nullptr || unitname[0] == '\0')
        return nullptr;
    for (const BuilderMenu& menu : table->builders) {
        if (iequals(menu.unitname.c_str(), unitname))
            return &menu;
    }
    return nullptr;
}

} // namespace oa::kingdoms::data::defs_canbuild
