// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_canbuild.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/unit.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::defs_canbuild {
namespace {

using formats::tdf::OwnedDocument;

bool same_name(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return false;
    return formats::tdf::compare_nocase(left, right) == 0;
}

const defs_units::LoadedUnit* unit_named(const defs_units::UnitTable* units, const char* name) {
    if (units == nullptr)
        return nullptr;
    for (const defs_units::LoadedUnit& unit : units->units) {
        if (same_name(unit.def.unitname, name))
            return &unit;
    }
    return nullptr;
}

// The directory lists the rightmost grant against each grant to its left.
// A smaller priority moves left. An equal priority stays where the listing put it.
void order_menu(std::vector<MenuEntry>& grants) {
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

bool append_grant(
    const AssetStore& store,
    const std::string& path,
    const defs_units::UnitTable* units,
    std::vector<MenuEntry>* grants,
    formats::tdf::ParseError* error
) {
    const AssetData file = store.read(path);
    OwnedDocument document;
    const bool parsed = document.parse(
        std::string_view(reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()), error
    );
    if (!parsed)
        return false;
    const auto slash = path.find_last_of("\\/");
    const auto dot = path.find_last_of('.');
    const std::string stem = path.substr(
        slash == std::string::npos ? 0 : slash + 1,
        (dot == std::string::npos || dot < slash ? path.size() : dot) -
            (slash == std::string::npos ? 0 : slash + 1)
    );
    const defs_units::LoadedUnit* product = unit_named(units, stem.c_str());
    if (product == nullptr)
        return true;
    MenuEntry entry;
    entry.unitname = product->def.unitname;
    entry.id = product->def.id;
    entry.priority = priority_of(document.root());
    grants->push_back(std::move(entry));
    return true;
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
    MenuSet set,
    const defs_units::UnitTable* units,
    MenuTable* table,
    formats::tdf::ParseError* error
) {
    if (table == nullptr)
        return false;
    reset(table);
    if (units == nullptr)
        return false;
    const char* directory = set == MenuSet::crusades ? "canbuildcb" : "canbuild";
    for (const defs_units::LoadedUnit& unit : units->units) {
        if ((unit.def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        BuilderMenu menu;
        menu.unitname = unit.def.unitname;
        menu.id = unit.def.id;
        menu.begin = static_cast<uint32_t>(table->entries.size());
        const std::string pattern = std::string(directory) + "\\" + unit.def.unitname + "\\*.tdf";
        const std::vector<FoundEntry> found = store.find(pattern);
        std::vector<MenuEntry> grants;
        for (const FoundEntry& entry : found) {
            if (entry.directory || entry.name.empty() ||
                entry.name.find_first_of("\\/") != std::string::npos)
                continue;
            const std::string path =
                std::string(directory) + "\\" + unit.def.unitname + "\\" + entry.name;
            if (!append_grant(store, path, units, &grants, error))
                return false;
        }
        order_menu(grants);
        menu.count = static_cast<uint32_t>(grants.size());
        for (MenuEntry& grant : grants)
            table->entries.push_back(std::move(grant));
        table->builders.push_back(std::move(menu));
    }
    return true;
}

const BuilderMenu* find_menu(const MenuTable* table, const char* unitname) {
    if (table == nullptr || unitname == nullptr || unitname[0] == '\0')
        return nullptr;
    for (const BuilderMenu& menu : table->builders) {
        if (same_name(menu.unitname.c_str(), unitname))
            return &menu;
    }
    return nullptr;
}

} // namespace oa::kingdoms::data::defs_canbuild
