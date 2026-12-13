// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menus: priority order, missing keys, and every installed builder.
#include "oa/kingdoms/data/defs_canbuild.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

namespace menus = oa::kingdoms::data::defs_canbuild;
namespace units = oa::kingdoms::data::defs_units;

using menus::BuilderMenu;
using menus::MenuSet;
using menus::MenuTable;

void add_unit(units::UnitTable* table, const char* name, uint16_t id, bool builder) {
    units::LoadedUnit unit;
    std::snprintf(unit.def.unitname, sizeof unit.def.unitname, "%s", name);
    unit.def.id = id;
    unit.stem = name;
    if (builder)
        unit.def.trait_flags |= OA_KINGDOMS_TRAIT_BUILDER;
    table->units.push_back(std::move(unit));
}

// A directory the test writes, in the order the names are given.
struct ScratchTree {
    std::filesystem::path root;

    explicit ScratchTree(const char* name) {
        root = std::filesystem::temp_directory_path() / name;
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
    }

    ~ScratchTree() {
        std::error_code error;
        std::filesystem::remove_all(root, error);
    }

    void write(const char* path, const char* text) const {
        const std::filesystem::path file = root / path;
        std::filesystem::create_directories(file.parent_path());
        FILE* out = std::fopen(file.string().c_str(), "wb");
        OA_CHECK(out != nullptr);
        if (out == nullptr)
            return;
        std::fwrite(text, 1, std::strlen(text), out);
        std::fclose(out);
    }
};

void expect_order(
    const MenuTable& table, const char* builder, const char* const* names, int count
) {
    const BuilderMenu* menu = menus::find_menu(&table, builder);
    OA_CHECK(menu != nullptr);
    if (menu == nullptr)
        return;
    OA_CHECK(menu->count == static_cast<uint32_t>(count));
    for (int index = 0; index < count; ++index) {
        const auto& entry = table.entries[menu->begin + static_cast<uint32_t>(index)];
        OA_CHECK(oa::formats::tdf::compare_nocase(entry.unitname.c_str(), names[index]) == 0);
    }
}

void priority_orders_the_menu_and_drops_unknown_units() {
    ScratchTree tree("oa-canbuild-order");
    // Listed second, but the smaller priority is earlier.
    tree.write("canbuild/keep/wall.tdf", "[Menu]\n{\nPriority=2;\n}\n");
    tree.write("canbuild/keep/gate.tdf", "[Menu]\n{\nPriority=1;\n}\n");
    // No menu section sorts after any real priority.
    tree.write("canbuild/keep/late.tdf", "[Other]\n{\nPriority=0;\n}\n");
    // A menu with no priority sorts after a real one and before a missing section.
    tree.write("canbuild/keep/blank.tdf", "[Menu]\n{\n}\n");
    // Not a loaded unit.
    tree.write("canbuild/keep/ghost.tdf", "[Menu]\n{\nPriority=0;\n}\n");
    // Not a builder, so the directory is ignored.
    tree.write("canbuild/soldier/wall.tdf", "[Menu]\n{\nPriority=1;\n}\n");

    units::UnitTable defined;
    add_unit(&defined, "keep", 1, true);
    add_unit(&defined, "soldier", 2, false);
    add_unit(&defined, "wall", 3, false);
    add_unit(&defined, "gate", 4, false);
    add_unit(&defined, "late", 5, false);
    add_unit(&defined, "blank", 6, false);

    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, MenuSet::standard, &defined, &table, nullptr));
    OA_CHECK(table.builders.size() == 1);
    static const char* order[] = {"gate", "wall", "blank", "late"};
    expect_order(table, "keep", order, 4);
    OA_CHECK(table.entries[0].priority == 1.0);
    OA_CHECK(table.entries[1].priority == 2.0);
    OA_CHECK(table.entries[2].priority == menus::priority_when_key_missing);
    OA_CHECK(table.entries[3].priority == menus::priority_when_menu_missing);
    OA_CHECK(menus::find_menu(&table, "soldier") == nullptr);
    OA_CHECK(menus::find_menu(nullptr, "keep") == nullptr);
    OA_CHECK(!menus::load_installed(store, MenuSet::standard, nullptr, &table, nullptr));
    OA_CHECK(table.builders.empty());
}

void equal_priorities_keep_listing_order() {
    ScratchTree tree("oa-canbuild-tie");
    tree.write("canbuildcb/flag/second.tdf", "[Menu]\n{\nPriority=4;\n}\n");
    tree.write("canbuildcb/flag/first.tdf", "[Menu]\n{\nPriority=4;\n}\n");
    units::UnitTable defined;
    add_unit(&defined, "flag", 1, true);
    add_unit(&defined, "second", 2, false);
    add_unit(&defined, "first", 3, false);
    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, MenuSet::crusades, &defined, &table, nullptr));
    const BuilderMenu* menu = menus::find_menu(&table, "flag");
    OA_CHECK(menu != nullptr && menu->count == 2);
    if (menu == nullptr)
        return;
    int index = 0;
    for (const oa::FoundEntry& entry : store.find("canbuildcb\\flag\\*.tdf")) {
        if (entry.directory)
            continue;
        const std::string stem = entry.name.substr(0, entry.name.find_last_of('.'));
        const auto& grant = table.entries[menu->begin + static_cast<uint32_t>(index)];
        OA_CHECK(oa::formats::tdf::compare_nocase(grant.unitname.c_str(), stem.c_str()) == 0);
        OA_CHECK(grant.priority == 4.0);
        ++index;
    }
    OA_CHECK(index == 2);
}

bool same_text(const char* left, const char* right) {
    return std::strcmp(left, right) == 0;
}

void expect_pinned(
    const MenuTable& table, const char* builder, const char* const* names, int count
) {
    const BuilderMenu* menu = menus::find_menu(&table, builder);
    OA_CHECK(menu != nullptr);
    if (menu == nullptr)
        return;
    OA_CHECK(static_cast<int>(menu->count) == count);
    for (int index = 0; index < count; ++index) {
        const auto& entry = table.entries[menu->begin + static_cast<uint32_t>(index)];
        OA_CHECK(oa::formats::tdf::compare_nocase(entry.unitname.c_str(), names[index]) == 0);
    }
}

double priority_in(const oa::AssetStore& store, const std::string& path) {
    const oa::AssetData file = store.read(path);
    const std::string text(reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size());
    const auto menu = text.find("[Menu]");
    const auto menu_fold = text.find("[menu]");
    if (menu == std::string::npos && menu_fold == std::string::npos)
        return menus::priority_when_menu_missing;
    const auto key = text.find("Priority");
    const auto key_fold = text.find("priority");
    const auto at = key != std::string::npos ? key : key_fold;
    if (at == std::string::npos)
        return menus::priority_when_key_missing;
    const char* cursor = text.c_str() + at;
    while (*cursor != '\0' && *cursor != '=')
        ++cursor;
    if (*cursor == '=')
        ++cursor;
    return std::atof(cursor);
}

void expect_matches_files(
    const oa::AssetStore& store,
    MenuSet set,
    const units::UnitTable& defined,
    const MenuTable& table
) {
    const char* directory = set == MenuSet::crusades ? "canbuildcb" : "canbuild";
    uint32_t builders = 0;
    for (const units::LoadedUnit& unit : defined.units) {
        if ((unit.def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) == 0)
            continue;
        const BuilderMenu* menu = menus::find_menu(&table, unit.def.unitname);
        OA_CHECK(menu != nullptr);
        if (menu == nullptr)
            return;
        const std::string pattern = std::string(directory) + "\\" + unit.def.unitname + "\\*.tdf";

        struct Grant {
            std::string name;
            double priority;
        };

        std::vector<Grant> grants;
        for (const oa::FoundEntry& entry : store.find(pattern)) {
            if (entry.directory || entry.name.find_first_of("\\/") != std::string::npos)
                continue;
            const std::string stem = entry.name.substr(0, entry.name.find_last_of('.'));
            const units::LoadedUnit* product = units::find_by_unitname(&defined, stem.c_str());
            if (product == nullptr)
                continue;
            const std::string path =
                std::string(directory) + "\\" + unit.def.unitname + "\\" + entry.name;
            grants.push_back(Grant{product->def.unitname, priority_in(store, path)});
        }
        // Smallest priority first. Equals keep the directory order.
        for (int end = static_cast<int>(grants.size()) - 1; end > 0; --end) {
            for (int left = end; left > 0; --left) {
                if (grants[static_cast<std::size_t>(end)].priority <
                    grants[static_cast<std::size_t>(left - 1)].priority)
                    std::swap(
                        grants[static_cast<std::size_t>(end)],
                        grants[static_cast<std::size_t>(left - 1)]
                    );
            }
        }
        OA_CHECK(menu->count == grants.size());
        for (uint32_t index = 0; index < menu->count; ++index) {
            const auto& entry = table.entries[menu->begin + index];
            OA_CHECK(same_text(entry.unitname.c_str(), grants[index].name.c_str()));
            OA_CHECK(entry.priority == grants[index].priority);
            OA_CHECK(entry.id == units::find_by_unitname(&defined, entry.unitname.c_str())->def.id);
        }
        ++builders;
    }
    OA_CHECK(table.builders.size() == builders);
}

void installed_menus() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed build menus");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    units::UnitTable standard;
    units::UnitTable crusades;
    OA_CHECK(units::load_installed(store, units::UnitSet::standard, &standard, nullptr, nullptr));
    OA_CHECK(units::load_installed(store, units::UnitSet::crusades, &crusades, nullptr, nullptr));
    MenuTable menus_standard;
    MenuTable menus_crusades;
    OA_CHECK(menus::load_installed(store, MenuSet::standard, &standard, &menus_standard, nullptr));
    OA_CHECK(menus::load_installed(store, MenuSet::crusades, &crusades, &menus_crusades, nullptr));

    expect_matches_files(store, MenuSet::standard, standard, menus_standard);
    expect_matches_files(store, MenuSet::crusades, crusades, menus_crusades);

    uint32_t standard_entries = 0;
    uint32_t crusades_entries = 0;
    for (const BuilderMenu& menu : menus_standard.builders)
        standard_entries += menu.count;
    for (const BuilderMenu& menu : menus_crusades.builders)
        crusades_entries += menu.count;
    OA_CHECK(menus_standard.builders.size() == 32);
    OA_CHECK(standard_entries == 196);
    OA_CHECK(menus_crusades.builders.size() == 32);
    // 171 files, minus the three transport grants (that unit is not a builder
    // in this set) and the spider grant (that unit is not in this set).
    OA_CHECK(crusades_entries == 167);
    OA_CHECK(menus::find_menu(&menus_crusades, "aratrans") == nullptr);
    const BuilderMenu* creon = menus::find_menu(&menus_crusades, "creacad");
    OA_CHECK(creon != nullptr && creon->count == 0);

    static const char* arabuild[] = {
        "arawall",
        "aralode",
        "arawar",
        "araat",
        "arassh",
        "aratre",
        "arakeep",
        "aracastl",
    };
    expect_pinned(menus_standard, "arabuild", arabuild, 8);
    static const char* araking[] = {
        "arawall",
        "arangate",
        "aralode",
        "araat",
        "aratrans",
        "arakeep",
        "aragod",
    };
    expect_pinned(menus_standard, "araking", araking, 7);
    static const char* arapries[] = {"aragren", "aramana", "aradrag", "arafly"};
    expect_pinned(menus_standard, "arapries", arapries, 4);
    static const char* tarnecro[] = {
        "tarwall",
        "tarlode",
        "tarngate",
        "tarcage",
        "tarcastl",
        "tardung",
        "tarhell",
        "targod",
    };
    expect_pinned(menus_standard, "tarnecro", tarnecro, 8);
    static const char* zonhunt[] = {"zonfire", "zonlode", "zonglyph", "zonhand", "zongod"};
    expect_pinned(menus_standard, "zonhunt", zonhunt, 5);
    static const char* zontrain[] = {
        "zonlode",
        "zonkrak",
        "zongryp",
        "zonwolf",
        "zonbasil",
        "zonharp",
        "zonglyph",
        "zonhand",
        "zonlord",
    };
    expect_pinned(menus_standard, "zontrain", zontrain, 9);

    static const char* araking_cb[] = {
        "arawall",
        "arangate",
        "aralode",
        "araat",
        "aratrans",
        "arakeep",
    };
    expect_pinned(menus_crusades, "araking", araking_cb, 6);
    static const char* arapries_cb[] = {"aramana", "aradrag", "arafly", "aragod"};
    expect_pinned(menus_crusades, "arapries", arapries_cb, 4);
    static const char* tarpries_cb[] = {"tarmana", "tarang", "tardrag", "targod"};
    expect_pinned(menus_crusades, "tarpries", tarpries_cb, 4);
    static const char* zonsham_cb[] = {"zonmana", "zondrag", "zongod"};
    expect_pinned(menus_crusades, "zonsham", zonsham_cb, 3);
    static const char* zontrain_cb[] = {
        "zonlode",
        "zonkrak",
        "zonbar",
        "zongryp",
        "zonwolf",
        "zonbasil",
        "zonamoe",
        "zonswamp",
        "zonharp",
        "zonglyph",
        "zonhand",
        "zonlord",
    };
    expect_pinned(menus_crusades, "zontrain", zontrain_cb, 12);
    // Two grants share priority 4. The directory lists the asylum before the light.
    static const char* verflag_cb[] = {"verlode", "verfltwr", "verkeep", "verasy", "verlight"};
    expect_pinned(menus_crusades, "verflag", verflag_cb, 5);
    const BuilderMenu* flag = menus::find_menu(&menus_crusades, "verflag");
    OA_CHECK(flag != nullptr);
    if (flag != nullptr) {
        OA_CHECK(menus_crusades.entries[flag->begin + 3].priority == 4.0);
        OA_CHECK(menus_crusades.entries[flag->begin + 4].priority == 4.0);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_menus();
    else {
        priority_orders_the_menu_and_drops_unknown_units();
        equal_priorities_keep_listing_order();
    }
    return oa::test::check_exit_status();
}
