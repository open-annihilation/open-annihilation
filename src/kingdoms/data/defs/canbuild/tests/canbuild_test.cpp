// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menus: priority order, missing keys, and every installed builder.
#include "oa/kingdoms/data/defs_canbuild.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>

namespace {

namespace menus = oa::kingdoms::data::defs_canbuild;
namespace units = oa::kingdoms::data::defs_units;

using menus::BuilderMenu;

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
        FILE* out = oa::platform::open_file(file, "wb");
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
    if (menu->count != static_cast<uint32_t>(count))
        return;
    for (int index = 0; index < count; ++index) {
        const auto& entry = table.entries[menu->begin + static_cast<uint32_t>(index)];
        OA_CHECK(oa::formats::tdf::compare_nocase(entry.unitname.c_str(), names[index]) == 0);
    }
}

void priority_orders_the_menu_and_drops_unknown_units() {
    ScratchTree tree("oa-canbuild-order");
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
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "keep", 1, true);
    add_unit(&defined, "soldier", 2, false);
    add_unit(&defined, "wall", 3, false);
    add_unit(&defined, "gate", 4, false);
    add_unit(&defined, "late", 5, false);
    add_unit(&defined, "blank", 6, false);

    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, &defined, &table, nullptr));
    OA_CHECK(table.builders.size() == 1);
    static const char* order[] = {"gate", "wall", "blank", "late"};
    expect_order(table, "keep", order, 4);
    OA_CHECK(table.entries[0].priority == 1.0);
    OA_CHECK(table.entries[1].priority == 2.0);
    OA_CHECK(table.entries[2].priority == 1410065407.0);
    OA_CHECK(table.entries[3].priority == 9999999999.0);
    OA_CHECK(menus::find_menu(&table, "soldier") == nullptr);
    OA_CHECK(menus::find_menu(nullptr, "keep") == nullptr);
    OA_CHECK(!menus::load_installed(store, nullptr, &table, nullptr));
    OA_CHECK(table.builders.empty());
}

void equal_priorities_can_change_places() {
    ScratchTree tree("oa-canbuild-tie");
    tree.write("canbuild/flag/a.tdf", "[Menu]\n{\nPriority=7;\n}\n");
    tree.write("canbuild/flag/b.tdf", "[Menu]\n{\nPriority=5;\n}\n");
    tree.write("canbuild/flag/c.tdf", "[Menu]\n{\nPriority=5;\n}\n");
    tree.write("canbuild/flag/d.tdf", "[Menu]\n{\nPriority=3;\n}\n");
    tree.write("canbuild/pair/b.tdf", "[Menu]\n{\nPriority=5;\n}\n");
    tree.write("canbuild/pair/c.tdf", "[Menu]\n{\nPriority=5;\n}\n");
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "flag", 1, true);
    add_unit(&defined, "pair", 2, true);
    add_unit(&defined, "a", 3, false);
    add_unit(&defined, "b", 4, false);
    add_unit(&defined, "c", 5, false);
    add_unit(&defined, "d", 6, false);
    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, &defined, &table));
    const char* four[] = {"d", "c", "b", "a"};
    const char* pair[] = {"b", "c"};
    expect_order(table, "flag", four, 4);
    expect_order(table, "pair", pair, 2);
}

void damaged_grants_and_empty_definition() {
    ScratchTree tree("oa-canbuild-damaged");
    const char* damaged = "[Menu]\n{\nPriority=1;\n";
    tree.write("canbuild/tower/wall.tdf", damaged);
    tree.write("canbuild/tower/ghost.tdf", damaged);
    tree.write("canbuild/tower/none.tdf", damaged);
    tree.write("canbuild/tower/.tdf", damaged);
    tree.write("canbuild/tower/gate.tdf", "[Menu]\n{\nPriority=1;\n}\n");
    tree.write("canbuild/dotted/a.b.tdf", damaged);
    for (const char* name : {"None", ""}) {
        units::UnitTable defined;
        add_unit(&defined, name, 0, true);
        add_unit(&defined, "tower", 1, true);
        add_unit(&defined, "dotted", 2, true);
        add_unit(&defined, "wall", 3, false);
        add_unit(&defined, "gate", 4, false);
        add_unit(&defined, "a.b", 5, false);
        oa::AssetStore store(tree.root);
        bool ghost = false;
        store.observe_lookups({&ghost, [](void* context, std::string_view path) {
                                   if (path.ends_with("ghost.tdf"))
                                       *static_cast<bool*>(context) = true;
                               }});
        MenuTable table;
        OA_CHECK(menus::load_installed(store, &defined, &table));
        OA_CHECK(!ghost);
        OA_CHECK(table.builders.size() == 2);
        OA_CHECK(table.entries.size() == 3);
        const char* order[] = {"gate", "wall"};
        const char* dotted[] = {"a.b"};
        expect_order(table, "tower", order, 2);
        expect_order(table, "dotted", dotted, 1);
        OA_CHECK(table.entries[1].priority == 9999999999.0);
        for (const auto& entry : table.entries)
            OA_CHECK(entry.id != 0);
    }
}

void unreadable_grant() {
    ScratchTree tree("oa-canbuild-unreadable");
    tree.write("canbuild/yard/wall.tdf", "[Menu]{Priority=1;}");
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "wall", 1, false);
    add_unit(&defined, "yard", 2, true);
    oa::AssetStore store(tree.root);
    store.observe_lookups({nullptr, [](void*, std::string_view path) {
                               if (path.ends_with("wall.tdf"))
                                   throw std::runtime_error("open failed");
                           }});
    MenuTable table;
    OA_CHECK(menus::load_installed(store, &defined, &table));
    OA_CHECK(table.entries.size() == 1);
    if (!table.entries.empty())
        OA_CHECK(table.entries[0].priority == 9999999999.0);
}

void grant_limit() {
    ScratchTree tree("oa-canbuild-limit");
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "empty", 1, true);
    add_unit(&defined, "yard", 2, true);
    for (uint16_t i = 3; i < 36; ++i) {
        const auto name = "u" + std::to_string(i);
        tree.write(("canbuild/yard/" + name + ".tdf").c_str(), "[Menu]{}");
        if (i < 35)
            add_unit(&defined, name.c_str(), i, false);
    }
    oa::AssetStore store(tree.root);
    MenuTable table;
    std::string overflow;
    OA_CHECK(menus::load_installed(store, &defined, &table, &overflow));
    OA_CHECK(table.entries.size() == 32);
    OA_CHECK(overflow.empty());
    add_unit(&defined, "u35", 35, false);
    OA_CHECK(!menus::load_installed(store, &defined, &table, &overflow));
    OA_CHECK(overflow == "yard");
    OA_CHECK(table.entries.empty() && table.builders.empty());
}

/// A shorter menu keeps its first entries in the menu's order, and the next menu follows them.
void shorter_menus() {
    ScratchTree tree("oa-canbuild-shorter");
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "keep", 1, true);
    add_unit(&defined, "yard", 2, true);
    uint16_t id = 3;
    for (const char* name : {"ant", "bee", "cat"})
        add_unit(&defined, name, id++, false);
    tree.write("canbuild/keep/ant.tdf", "[Menu]{Priority=3;}");
    tree.write("canbuild/keep/bee.tdf", "[Menu]{Priority=1;}");
    tree.write("canbuild/keep/cat.tdf", "[Menu]{Priority=2;}");
    tree.write("canbuild/yard/ant.tdf", "[Menu]{Priority=1;}");
    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, &defined, &table, nullptr, 2));
    OA_CHECK(table.builders.size() == 2 && table.entries.size() == 3);
    if (table.builders.size() != 2 || table.entries.size() != 3)
        return;
    OA_CHECK(table.builders[0].count == 2 && table.builders[1].count == 1);
    OA_CHECK(table.builders[1].begin == 2);
    OA_CHECK(table.entries[0].unitname == "bee" && table.entries[1].unitname == "cat");
    OA_CHECK(table.entries[2].unitname == "ant");
}

void definition_effects() {
    ScratchTree tree("oa-canbuild-effects");
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "armed", 1, true);
    add_unit(&defined, "plain", 2, true);
    add_unit(&defined, "mobile", 3, true);
    add_unit(&defined, "empty", 4, true);
    add_unit(&defined, "wall", 5, false);
    for (auto& unit : defined.units) {
        unit.def.capability_flags = 0x60;
        unit.def.trait_flags |= OA_KINGDOMS_TRAIT_HAS_WEAPONS;
        unit.def.build_list_a = 99;
        unit.def.build_list_b = 99;
    }
    defined.units[2].def.trait_flags = 0x100;
    defined.units[3].def.bmcode = 1;
    tree.write("canbuild/armed/wall.tdf", "[Menu]{}");
    tree.write("canbuild/armed/plain.tdf", "[Menu]{}");
    tree.write("canbuild/plain/wall.tdf", "[Menu]{}");
    tree.write("canbuild/mobile/wall.tdf", "[Menu]{}");
    oa::AssetStore store(tree.root);
    MenuTable table;
    OA_CHECK(menus::load_installed(store, &defined, &table));
    menus::apply_menus(defined, table);
    const uint32_t counts[] = {99, 2, 1, 1, 0, 0};
    const uint32_t flags[] = {0x60, 0, 0x20, 0x60, 0x60, 0x60};
    for (std::size_t i = 0; i < 6; ++i) {
        const auto& def = defined.units[i].def;
        OA_CHECK(def.build_list_a == counts[i]);
        OA_CHECK(def.build_list_b == (i == 0 ? 99u : 0u));
        OA_CHECK(def.capability_flags == flags[i]);
    }
}

void ambiguous_listing() {
    ScratchTree tree("oa-canbuild-case");
    tree.write("canbuild/yard/wall.tdf", "[Menu]{}");
    tree.write("canbuild/yard/WALL.tdf", "[Menu]{}");
    if (std::filesystem::equivalent(
            tree.root / "canbuild/yard/wall.tdf", tree.root / "canbuild/yard/WALL.tdf"
        ))
        return;
    units::UnitTable defined;
    add_unit(&defined, "", 0, false);
    add_unit(&defined, "yard", 1, true);
    oa::AssetStore store(tree.root);
    MenuTable table;
    add_unit(&defined, "wall", 2, false);
    OA_CHECK(!menus::load_installed(store, &defined, &table));
    OA_CHECK(table.builders.empty() && table.entries.empty());

    // A failure of the listing itself reaches the caller.
    store.observe_lookups({nullptr, [](void*, std::string_view path) {
                               if (path.ends_with("*.tdf"))
                                   throw std::runtime_error("listing failed");
                           }});
    bool threw = false;
    try {
        OA_CHECK(menus::load_installed(store, &defined, &table));
    } catch (const std::runtime_error&) {
        threw = true;
    }
    OA_CHECK(threw);
}

void installed_menus() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed build menus");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    static constexpr uint32_t standard_counts[] = {8, 9, 8, 6, 7, 4, 4, 4, 8, 3, 7, 5, 6, 7, 9, 8,
                                                   1, 3, 7, 6, 8, 4, 6, 9, 4, 7, 8, 5, 4, 8, 4, 9};
    static constexpr uint32_t crusades_counts[] = {8, 9, 8, 6, 7, 4, 4, 4, 8, 3, 7, 5, 6, 7, 9, 8,
                                                   1, 3, 7, 6, 8, 4, 6, 9, 4, 7, 8, 5, 4, 8, 4, 9};
    static constexpr const char* builders[] = {
        "arabuild", "aracastl", "arafly",   "arakeep",  "araking", "arapries", "creacad",
        "crechie",  "cremech",  "crenavy",  "cresage",  "cresmit", "tarcastl", "tardung",
        "tarhell",  "tarnecro", "tarprie2", "tarpries", "tartb",   "verasy",   "vercastl",
        "verflag",  "verkeep",  "verliege", "verlihr",  "vermage", "zonhand",  "zonhunt",
        "zonhurt",  "zonlord",  "zonsham",  "zontrain"
    };

    struct Grant {
        const char* name;
        double priority;
    };

    static constexpr Grant expected[] = {
        // arabuild
        {"arawall", 1.0},
        {"aralode", 2.0},
        {"arawar", 3.0},
        {"araat", 4.0},
        {"arassh", 5.0},
        {"aratre", 6.0},
        {"arakeep", 7.0},
        {"aracastl", 8.0},
        // aracastl
        {"arabroad", 1.0},
        {"arabow", 2.0},
        {"arapal", 3.0},
        {"arasmith", 4.0},
        {"aracan", 5.0},
        {"araspy", 6.0},
        {"arasiege", 7.0},
        {"arabuild", 8.0},
        {"arapries", 9.0},
        // arafly
        {"arawall", 1.0},
        {"aratre", 2.0},
        {"aralode", 3.0},
        {"araat", 4.0},
        {"arawar", 5.0},
        {"arassh", 6.0},
        {"arakeep", 7.0},
        {"aracastl", 8.0},
        // arakeep
        {"arafast", 1.0},
        {"arasword", 2.0},
        {"araarch", 3.0},
        {"araknigh", 4.0},
        {"arapult", 5.0},
        {"arabuild", 6.0},
        // araking
        {"arawall", 1.0},
        {"arangate", 2.0},
        {"aralode", 3.0},
        {"araat", 4.0},
        {"aratrans", 5.0},
        {"arakeep", 6.0},
        {"aragod", 10.0},
        // arapries
        {"aragren", 0.5},
        {"aramana", 1.0},
        {"aradrag", 2.0},
        {"arafly", 4.0},
        // creacad
        {"creshoc", 1.0},
        {"crebeas", 2.0},
        {"credrag", 3.0},
        {"crechie", 4.0},
        // crechie
        {"cremana", 1.0},
        {"creaeri", 2.0},
        {"cresmit", 3.0},
        {"creacad", 4.0},
        // cremech
        {"crewall", 1.0},
        {"crelode", 2.0},
        {"cregatl", 3.0},
        {"crebomb", 4.0},
        {"crepris", 5.0},
        {"cresmit", 6.0},
        {"crenavy", 7.0},
        {"creacad", 8.0},
        // crenavy
        {"cresubm", 1.0},
        {"crester", 2.0},
        {"creiron", 3.0},
        // cresage
        {"crewall", 1.0},
        {"crelode", 2.0},
        {"cregate", 3.0},
        {"cregatl", 4.0},
        {"cresmit", 5.0},
        {"crenavy", 6.0},
        {"cregod", 10.0},
        // cresmit
        {"crebarn", 1.0},
        {"creauto", 2.0},
        {"crefire", 3.0},
        {"cretort", 4.0},
        {"cremech", 5.0},
        // tarcastl
        {"targarg", 1.0},
        {"tarzom", 2.0},
        {"tartroop", 3.0},
        {"tarblack", 4.0},
        {"tarship", 5.0},
        {"tartb", 6.0},
        // tardung
        {"tararch", 1.0},
        {"tarfire", 2.0},
        {"tarwitch", 3.0},
        {"tarbeak", 4.0},
        {"tarcan", 5.0},
        {"tarhand", 6.0},
        {"tartb", 7.0},
        // tarhell
        {"tarlich", 1.0},
        {"tarspout", 2.0},
        {"tardemon", 3.0},
        {"tarkam", 4.0},
        {"tarmage", 5.0},
        {"tarmind", 6.0},
        {"tarknigh", 7.0},
        {"tartb", 8.0},
        {"tarpries", 9.0},
        // tarnecro
        {"tarwall", 1.0},
        {"tarlode", 2.0},
        {"tarngate", 3.0},
        {"tarcage", 4.0},
        {"tarcastl", 5.0},
        {"tardung", 6.0},
        {"tarhell", 7.0},
        {"targod", 10.0},
        // tarprie2
        {"npctemp", 1.0},
        // tarpries
        {"tarmana", 1.0},
        {"tarang", 2.0},
        {"tardrag", 3.0},
        // tartb
        {"tarwall", 1.0},
        {"tarlode", 2.0},
        {"tarcage", 3.0},
        {"tarsh", 4.0},
        {"tarcastl", 5.0},
        {"tardung", 6.0},
        {"tarhell", 7.0},
        // verasy
        {"verscout", 1.0},
        {"verharp", 2.0},
        {"vertrans", 3.0},
        {"verman", 4.0},
        {"vertre", 5.0},
        {"verflag", 6.0},
        // vercastl
        {"verbers", 1.0},
        {"vercen", 2.0},
        {"vermusk", 3.0},
        {"vercrus", 4.0},
        {"verknigh", 5.0},
        {"verball", 6.0},
        {"verliege", 7.0},
        {"verlihr", 8.0},
        // verflag
        {"verlode", 1.0},
        {"verfltwr", 2.0},
        {"verkeep", 3.0},
        {"verasy", 4.0},
        // verkeep
        {"verpar", 1.0},
        {"versword", 2.0},
        {"verarch", 3.0},
        {"verpult", 4.0},
        {"vermer", 5.0},
        {"verliege", 6.0},
        // verliege
        {"verwall", 1.0},
        {"verlode", 2.0},
        {"verat", 3.0},
        {"verlight", 4.0},
        {"vermort", 5.0},
        {"vertower", 6.0},
        {"verkeep", 7.0},
        {"verasy", 8.0},
        {"vercastl", 9.0},
        // verlihr
        {"verbal", 1.0},
        {"verpill", 2.0},
        {"vermana", 3.0},
        {"verdrag", 4.0},
        // vermage
        {"verwall", 1.0},
        {"verlode", 2.0},
        {"verngate", 3.0},
        {"verat", 4.0},
        {"verkeep", 5.0},
        {"verasy", 6.0},
        {"vergod", 10.0},
        // zonhand
        {"zongob", 1.0},
        {"zonfire", 2.0},
        {"zonbat", 3.0},
        {"zonter", 4.0},
        {"zontroll", 5.0},
        {"zonlode", 6.0},
        {"zonswamp", 7.0},
        {"zontrain", 8.0},
        // zonhunt
        {"zonfire", 1.0},
        {"zonlode", 2.0},
        {"zonglyph", 2.5},
        {"zonhand", 3.0},
        {"zongod", 10.0},
        // zonhurt
        {"zonfire", 1.0},
        {"zonlode", 2.0},
        {"zonglyph", 3.0},
        {"zonhand", 4.0},
        // zonlord
        {"zonlode", 1.0},
        {"zonroc", 2.0},
        {"zonorc", 3.0},
        {"zonflies", 4.0},
        {"zongiant", 5.0},
        {"zondrake", 6.0},
        {"zontrain", 7.0},
        {"zonsham", 8.0},
        // zonsham
        {"zonamoe", 1.0},
        {"zonbar", 2.0},
        {"zonmana", 3.0},
        {"zondrag", 5.0},
        // zontrain
        {"zonlode", 1.0},
        {"zonkrak", 2.0},
        {"zongryp", 3.0},
        {"zonwolf", 4.0},
        {"zonbasil", 5.0},
        {"zonharp", 6.0},
        {"zonglyph", 7.0},
        {"zonhand", 8.0},
        {"zonlord", 9.0},
    };
    for (auto set : {units::UnitSet::standard, units::UnitSet::crusades}) {
        units::UnitTable defined;
        OA_CHECK(units::load_installed(store, set, &defined, nullptr, nullptr));
        MenuTable table;
        OA_CHECK(menus::load_installed(store, &defined, &table));
        OA_CHECK(table.builders.size() == 32);
        OA_CHECK(table.entries.size() == 196);
        const auto* counts = set == units::UnitSet::standard ? standard_counts : crusades_counts;
        std::size_t index = 0;
        for (std::size_t i = 0; i < 32; ++i) {
            const auto* menu = menus::find_menu(&table, builders[i]);
            OA_CHECK(menu != nullptr);
            if (!menu)
                return;
            OA_CHECK(menu->count == counts[i]);
            for (uint32_t j = 0; j < counts[i]; ++j) {
                const auto& entry = table.entries.at(menu->begin + j);
                const auto& grant = expected[index++];
                OA_CHECK(oa::formats::tdf::compare_nocase(entry.unitname.c_str(), grant.name) == 0);
                OA_CHECK(entry.priority == grant.priority);
                OA_CHECK(
                    oa::formats::tdf::compare_nocase(
                        defined.units.at(entry.id).def.unitname, grant.name
                    ) == 0
                );
            }
        }
        OA_CHECK(index == 196);
    }
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_menus();
    else {
        priority_orders_the_menu_and_drops_unknown_units();
        equal_priorities_can_change_places();
        damaged_grants_and_empty_definition();
        unreadable_grant();
        grant_limit();
        shorter_menus();
        definition_effects();
        ambiguous_listing();
    }
    return oa::test::check_exit_status();
}
