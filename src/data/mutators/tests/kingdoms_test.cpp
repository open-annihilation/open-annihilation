// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms mutator changes an inline weapon, a damage category and a
// build-menu grant. The Kingdoms loaders then read the mounted layer.
#include "oa/data/defs/layout.hpp"
#include "oa/data/mutators/match_apply.hpp"
#include "oa/data/mutators/pipeline.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_canbuild.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace mutators = oa::data::mutators;
namespace oamut = oa::formats::oamut;
namespace units = oa::kingdoms::data::defs_units;
namespace menus = oa::kingdoms::data::defs_canbuild;

// The unit file's copyright sentence. The year is compared as 0000.
constexpr char kCopyright[] =
    "Copyright 1999 "
    "\x48\x75\x6d\x6f\x6e\x67\x6f\x75\x73\x20\x45\x6e\x74\x65\x72\x74\x61\x69\x6e\x6d\x65\x6e\x74"
    ". All rights reserved.";

struct Scratch {
    fs::path root;

    explicit Scratch(std::string_view name) : root(oa::test::make_scratch_directory(name)) {}

    ~Scratch() { fs::remove_all(root); }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
};

void write_text(const fs::path& path, std::string_view text) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    OA_CHECK(out.good());
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string unit_file(std::string_view body) {
    return std::string("[UNITINFO]\n{\nCopyright=") + kCopyright + ";\n" + std::string{body} +
           "\n}\n";
}

void write_package(
    const fs::path& package, std::string_view id, std::string_view layers, std::string_view script
) {
    const std::string manifest = std::string("oamut: 1\nid: ") + std::string{id} +
                                 "\nname: \"Keep Range\"\nversion: \"1.0\"\nauthor:\n  name: "
                                 "\"Keep\"\ntags: [\"gameplay\"]\nworks-with: [\"*\"]\nlayers: [" +
                                 std::string{layers} + "]\n";
    write_text(package / "oamut.yaml", manifest);
    write_text(package / "mutator.lua", script);
}

mutators::PipelineMutator load_package(const fs::path& package) {
    mutators::PipelineMutator mutator;
    mutator.package = package;
    std::ifstream in(package / "oamut.yaml", std::ios::binary);
    OA_CHECK(in.good());
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    std::vector<oamut::Problem> problems;
    const bool read = oamut::read_manifest(bytes, mutator.manifest, problems);
    if (!read) {
        for (const oamut::Problem& problem : problems)
            std::fprintf(stderr, "%s: %s\n", problem.key.c_str(), problem.message.c_str());
    }
    OA_CHECK(read);
    return mutator;
}

mutators::PipelineInput input_for(mutators::PipelineMutator mutator) {
    mutators::PipelineInput input;
    input.mutators.push_back(std::move(mutator));
    input.mod.id = "tak-30bb";
    input.mod.version = "1.0";
    input.mod.game = "tak-30bb";
    input.engine_version = "0.8.5";
    input.layout = &oa::data::defs::data_layout();
    input.seed = 1;
    // Kingdoms unit files are not a Total Annihilation unit catalogue.
    input.check_integrity = false;
    return input;
}

void report_failure(const mutators::PipelineResult& result) {
    if (!result.refusal.empty())
        std::fprintf(stderr, "refusal: %s\n", result.refusal.c_str());
    for (const mutators::MutatorResult& one : result.mutators) {
        if (one.outcome == mutators::Outcome::applied)
            continue;
        std::fprintf(stderr, "%s: %s\n", one.id.c_str(), one.message.c_str());
    }
}

std::string text_of(const oa::AssetData& data) {
    return {reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()};
}

void expect_changed_match(const Scratch& scratch) {
    const std::string weapon = "[WEAPON1]\n{\nrange=0;\nreloadtime=1.5;\n[DAMAGE]\n{default=10;\n}"
                               "\n}\n";
    write_text(
        scratch.root / "game" / "units" / "keep.fbi",
        unit_file("unitname=Keep;\nbuilder=1;\nbmcode=1;\nDamageCategory=Core;\n") + weapon
    );
    write_text(
        scratch.root / "game" / "units" / "wall.fbi",
        unit_file("unitname=Wall;\nbmcode=0;\n") + weapon
    );
    write_text(
        scratch.root / "game" / "canbuild" / "Keep" / "Wall.tdf",
        "[Menu]\n{\nPriority=1;\nNote=kept;\n}\n"
    );
    const char script[] =
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      if getmetatable(ctx.kingdoms) ~= false then error(\"meta\") end\n"
        "      if ctx.kingdoms[true] ~= nil then error(\"odd kingdoms\") end\n"
        "      if ctx.kingdoms.nope ~= nil then error(\"missing method\") end\n"
        "      if select(\"#\", ctx.kingdoms:weapon(\"Keep\", 1)) ~= 1 then error(\"weapon "
        "results\") end\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      if getmetatable(weapon) ~= false then error(\"piece meta\") end\n"
        "      weapon.range = 40\n"
        "      weapon.damage.core = 2\n"
        "      weapon.sound = \"boom\"\n"
        "      if weapon.range ~= \"40\" then error(\"range \" .. tostring(weapon.range)) end\n"
        "      if weapon.damage.core ~= \"2\" then error(\"core \" .. "
        "tostring(weapon.damage.core)) end\n"
        "      if weapon.missing ~= nil then error(\"missing field\") end\n"
        "      if weapon[true] ~= nil then error(\"odd weapon\") end\n"
        "      local third = ctx.kingdoms:weapon(\"Keep\", 3)\n"
        "      third.range = 7\n"
        "      ctx.kingdoms:category(\"Keep\", \"God\")\n"
        "      if select(\"#\", ctx.kingdoms:category(\"Keep\", \"God\")) ~= 0 then "
        "error(\"results\") end\n"
        "      ctx.kingdoms:menu(\"keep\", \"wall\", 4)\n"
        "      local wall = ctx.kingdoms:weapon(\"Wall\", 1)\n"
        "      wall.range = 11\n"
        "    end\n"
        "  }\n"
        "end\n";
    write_package(scratch.root / "keep-range", "keep-range", "\"units\", \"menus\"", script);

    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "keep-range")));
    report_failure(result);
    OA_CHECK(result.playable());
    if (!result.playable())
        return;

    const std::string unit_text = text_of(store.read("units/keep.fbi"));
    const std::string wall_text = text_of(store.read("units/wall.fbi"));
    const std::string menu_text = text_of(store.read("canbuild/Keep/Wall.tdf"));
    OA_CHECK(unit_text.find("range=40;") != std::string::npos);
    OA_CHECK(wall_text.find("range=11;") != std::string::npos);
    OA_CHECK(unit_text.find("range=7;") != std::string::npos);
    OA_CHECK(unit_text.find("WEAPON3") != std::string::npos);
    OA_CHECK(unit_text.find("DamageCategory=God;") != std::string::npos);
    OA_CHECK(unit_text.find("core=2;") != std::string::npos);
    OA_CHECK(unit_text.find("sound=boom;") != std::string::npos);
    OA_CHECK(menu_text.find("Priority=4;") != std::string::npos);
    OA_CHECK(menu_text.find("Priority=1;") == std::string::npos);
    OA_CHECK(menu_text.find("Note=kept;") != std::string::npos);
    const mutators::JournalEntry* range_write = nullptr;
    const mutators::JournalEntry* menu_write = nullptr;
    for (const mutators::JournalEntry& entry : result.journal.entries) {
        if (entry.field == "range" && entry.block == "WEAPON1" && entry.record == "Keep")
            range_write = &entry;
        if (entry.field == "priority" && entry.block == "Menu")
            menu_write = &entry;
    }
    OA_CHECK(
        range_write != nullptr && range_write->record == "Keep" && range_write->new_text == "40" &&
        range_write->old_text == "0" && range_write->path == "units/keep.fbi" &&
        range_write->mutators.size() == 1 && range_write->mutators[0] == 0
    );
    OA_CHECK(
        menu_write != nullptr && menu_write->record == "Keep" && menu_write->new_text == "4" &&
        menu_write->old_text == "1" && menu_write->path == "canbuild/keep/wall.tdf" &&
        menu_write->mutators.size() == 1 && menu_write->mutators[0] == 0
    );

    units::UnitTable table;
    OA_CHECK(units::load_installed(store, units::UnitSet::standard, &table, nullptr, nullptr));
    const units::LoadedUnit* keep = units::find_by_unitname(&table, "Keep");
    OA_CHECK(keep != nullptr);
    if (keep == nullptr)
        return;
    OA_CHECK((keep->def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0);
    OA_CHECK(keep->def.weapon_1 != 0 && keep->def.weapon_1 <= table.weapons.size());
    OA_CHECK(keep->def.weapon_3 != 0 && keep->def.weapon_3 <= table.weapons.size());
    if (keep->def.weapon_1 == 0 || keep->def.weapon_1 > table.weapons.size())
        return;
    const auto& loaded = table.weapons[keep->def.weapon_1 - 1];
    if (keep->def.weapon_3 != 0 && keep->def.weapon_3 <= table.weapons.size())
        OA_CHECK(table.weapons[keep->def.weapon_3 - 1].weapon.range == 7);
    OA_CHECK(loaded.weapon.range == 40);
    OA_CHECK(loaded.weapon.reload_time == 45);
    OA_CHECK(loaded.weapon.damage_default == 10);
    OA_CHECK(loaded.assets.damage.size() == 1);
    if (!loaded.assets.damage.empty()) {
        const auto& entry = loaded.assets.damage[0];
        OA_CHECK(entry.name == "core");
        OA_CHECK(entry.damage == static_cast<int32_t>(loaded.weapon.damage_default) * 2);
    }
    OA_CHECK(keep->assets.damage_category == "God");
    const std::string folded = "god";
    const uint32_t hash = oa::formats::tdf::buffer_hash(
        reinterpret_cast<const uint8_t*>(folded.data()), static_cast<int32_t>(folded.size())
    );
    OA_CHECK(keep->def.damage_category == hash);

    menus::MenuTable built;
    OA_CHECK(menus::load_installed(store, &table, &built));
    const menus::BuilderMenu* menu = menus::find_menu(&built, "Keep");
    OA_CHECK(menu != nullptr && menu->count == 1);
    if (menu != nullptr && menu->count == 1) {
        const menus::MenuEntry& grant = built.entries[menu->begin];
        OA_CHECK(grant.unitname == "Wall");
        OA_CHECK(grant.priority == 4.0);
    }
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_refusal(
    const Scratch& scratch,
    std::string_view id,
    std::string_view layers,
    std::string_view script,
    std::string_view sentence
);

/// A mutator that declares the layer asks for units no player owns, and another is refused.
void expect_wild_units(const Scratch& scratch) {
    const auto script = [](const char* count) {
        return "function mutate(ctx)\n"
               "  return { units = function(units, ctx)\n"
               "    ctx.kingdoms:wild(\"wall\", " +
               std::string(count) +
               ")\n"
               "  end }\n"
               "end\n";
    };
    write_package(scratch.root / "wilds", "wilds", "\"units\", \"wild\"", script("3"));
    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "wilds")));
    report_failure(result);
    OA_CHECK(result.playable());
    units::UnitTable table;
    OA_CHECK(units::load_installed(store, units::UnitSet::standard, &table, nullptr, nullptr));
    const units::LoadedUnit* wall = units::find_by_unitname(&table, "Wall");
    const units::LoadedUnit* keep = units::find_by_unitname(&table, "Keep");
    OA_CHECK(wall != nullptr && wall->assets.wild_count == 3);
    OA_CHECK(keep != nullptr && keep->assets.wild_count == 0);
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
    expect_refusal(
        scratch, "wilds-no-layer", "\"units\"", script("3"), "does not declare the wild layer"
    );
    expect_refusal(
        scratch,
        "wilds-count",
        "\"units\", \"wild\"",
        script("21"),
        "a wild count is a whole number from 0 to 20"
    );
}

/// A copy of a unit under another side's prefix is loaded, offered and drawn as a unit of its own.
void expect_borrowed_unit(const Scratch& scratch) {
    const fs::path game = scratch.root / "borrowed";
    write_text(game / "units" / "reekeep.fbi", unit_file("unitname=REEKEEP;\nbuilder=1;\n"));
    write_text(
        game / "units" / "saxguard.fbi",
        unit_file("unitname=SAXGUARD;\nobjectname=SAXGUARD;\nbmcode=1;\nside=SAX;\n")
    );
    write_text(game / "scripts" / "saxguard.cob", "script");
    write_text(game / "anims" / "buildpic" / "saxguard.jpg", "picture");
    write_package(
        scratch.root / "borrow",
        "borrow",
        "\"units\", \"menus\"",
        "function mutate(ctx)\n"
        "  return { units = function(units, ctx)\n"
        "    units:clone(\"SAXGUARD\", \"REEGUARD\", { side = \"REE\" })\n"
        "    ctx.kingdoms:menu(\"REEKEEP\", \"REEGUARD\", 1)\n"
        "  end }\n"
        "end\n"
    );
    oa::AssetStore store(game);
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "borrow")));
    report_failure(result);
    OA_CHECK(result.playable());
    if (!result.playable())
        return;
    OA_CHECK(text_of(store.read("scripts/reeguard.cob")) == "script");
    OA_CHECK(text_of(store.read("anims/buildpic/reeguard.jpg")) == "picture");

    units::UnitTable table;
    OA_CHECK(units::load_installed(store, units::UnitSet::standard, &table, nullptr, nullptr));
    const units::LoadedUnit* guard = units::find_by_unitname(&table, "REEGUARD");
    OA_CHECK(guard != nullptr && guard->assets.object_name == "SAXGUARD");
    menus::MenuTable built;
    OA_CHECK(menus::load_installed(store, &table, &built));
    const menus::BuilderMenu* menu = menus::find_menu(&built, "REEKEEP");
    OA_CHECK(menu != nullptr && menu->count == 1);
    store.unmount_mutator_layer();
}

void expect_refusal(
    const Scratch& scratch,
    std::string_view id,
    std::string_view layers,
    std::string_view script,
    std::string_view sentence
) {
    write_package(scratch.root / id, id, layers, script);
    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / id)));
    OA_CHECK(!result.playable());
    OA_CHECK(result.mutators.size() == 1);
    if (result.mutators.size() != 1)
        return;
    const mutators::MutatorResult& one = result.mutators[0];
    OA_CHECK(one.outcome == mutators::Outcome::failed);
    OA_CHECK(one.cause == mutators::Cause::script_error);
    OA_CHECK(one.phase == mutators::Phase::hooks);
    if (one.message.find(sentence) == std::string::npos)
        std::fprintf(stderr, "message '%s'\n", one.message.c_str());
    OA_CHECK(one.message.find(sentence) != std::string::npos);
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_names_and_stem(const Scratch& scratch) {
    const std::string weapon = "[WEAPON1]\n{\nrange=0;\n[DAMAGE]\n{default=10;\n}\n}\n";
    const std::string wide(64, 'a');
    write_text(
        scratch.root / "game" / "units" / "zed.fbi", unit_file("unitname=Zed;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "ark.fbi", unit_file("unitname=Ark;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "maze_9.fbi", unit_file("unitname=maze_9;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "row_0.fbi", unit_file("unitname=row_0;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "wide.fbi",
        unit_file("unitname=" + wide + ";\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "fort.fbi", unit_file("unitname=Tower;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "quarry.fbi",
        unit_file("unitname=;\nbmcode=0;\n") + weapon
    );
    const std::string script = "function mutate(ctx)\n"
                               "  return {\n"
                               "    units = function(units, ctx)\n"
                               "      ctx.kingdoms:category(\"zed\", \"Bolt\")\n"
                               "      ctx.kingdoms:category(\"ark\", \"Bolt\")\n"
                               "      ctx.kingdoms:category(\"maze_9\", \"Bolt\")\n"
                               "      ctx.kingdoms:category(\"row_0\", \"Bolt\")\n"
                               "      ctx.kingdoms:category(\"" +
                               wide +
                               "\", \"Bolt\")\n"
                               "      ctx.kingdoms:category(\"Tower\", \"Bolt\")\n"
                               "      ctx.kingdoms:menu(\"Keep\", \"Tower\", 6)\n"
                               "      local weapon = ctx.kingdoms:weapon(\"quarry\", 1)\n"
                               "      weapon.range = 11\n"
                               "    end\n"
                               "  }\n"
                               "end\n";
    write_package(scratch.root / "names", "names", "\"units\", \"menus\"", script);
    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "names")));
    report_failure(result);
    OA_CHECK(result.playable());
    if (!result.playable())
        return;
    OA_CHECK(
        text_of(store.read("units/zed.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/ark.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/maze_9.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/row_0.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/wide.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/fort.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("canbuild/Keep/Tower.tdf")).find("Priority=6;") != std::string::npos
    );
    OA_CHECK(text_of(store.read("units/quarry.fbi")).find("range=11;") != std::string::npos);
    bool quarry = false;
    for (const mutators::JournalEntry& entry : result.journal.entries) {
        if (entry.field == "range" && entry.record == "quarry" && entry.block == "WEAPON1")
            quarry = true;
    }
    OA_CHECK(quarry);
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_sought_letters(const Scratch& scratch) {
    write_text(
        scratch.root / "game" / "units" / "buzz.fbi", unit_file("unitname=buzz;\nbmcode=0;\n")
    );
    write_text(
        scratch.root / "game" / "units" / "mica.fbi", unit_file("unitname=mica;\nbmcode=0;\n")
    );
    // The file stem is not the unit name, so the lookup has to fold the stored name.
    write_text(
        scratch.root / "game" / "units" / "quest.fbi", unit_file("unitname=Anvil;\nbmcode=0;\n")
    );
    const char script[] = "function mutate(ctx)\n"
                          "  return {\n"
                          "    units = function(units, ctx)\n"
                          "      ctx.kingdoms:category(\"buzZ\", \"Bolt\")\n"
                          "      ctx.kingdoms:category(\"micA\", \"Bolt\")\n"
                          "      ctx.kingdoms:category(\"anvil\", \"Bolt\")\n"
                          "    end\n"
                          "  }\n"
                          "end\n";
    write_package(scratch.root / "sought", "sought", "\"units\"", script);
    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "sought")));
    report_failure(result);
    OA_CHECK(result.playable());
    if (!result.playable())
        return;
    OA_CHECK(
        text_of(store.read("units/buzz.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/mica.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    OA_CHECK(
        text_of(store.read("units/quest.fbi")).find("DamageCategory=Bolt;") != std::string::npos
    );
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_fraction_and_boundary(const Scratch& scratch) {
    const char script[] = "function mutate(ctx)\n"
                          "  return {\n"
                          "    units = function(units, ctx)\n"
                          "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
                          "      weapon.range = 1.5\n"
                          "      ctx.kingdoms:menu(\"Keep\", \"Wall\", 1000000000000000)\n"
                          "    end\n"
                          "  }\n"
                          "end\n";
    write_package(scratch.root / "numbers", "numbers", "\"units\", \"menus\"", script);
    oa::AssetStore store(scratch.root / "game");
    const mutators::PipelineResult result =
        mutators::run_pipeline(store, input_for(load_package(scratch.root / "numbers")));
    report_failure(result);
    OA_CHECK(result.playable());
    if (!result.playable())
        return;
    OA_CHECK(text_of(store.read("units/keep.fbi")).find("range=1.5;") != std::string::npos);
    OA_CHECK(
        text_of(store.read("canbuild/Keep/Wall.tdf")).find("Priority=1000000000000000;") !=
        std::string::npos
    );
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_text_extension(const Scratch& scratch) {
    write_text(
        scratch.root / "game" / "units" / "keep.txt",
        unit_file("unitname=Keep;\nbuilder=1;\nbmcode=1;\nDamageCategory=Core;\n")
    );
    const char script[] = "function mutate(ctx)\n"
                          "  return {\n"
                          "    units = function(units, ctx)\n"
                          "      ctx.kingdoms:category(\"Keep\", \"Bolt\")\n"
                          "    end\n"
                          "  }\n"
                          "end\n";
    write_package(scratch.root / "text-units", "text-units", "\"units\"", script);
    oa::data::defs::DataLayout layout = oa::data::defs::data_layout();
    layout.unit_extension = "TXT";
    oa::AssetStore store(scratch.root / "game");
    mutators::PipelineInput input = input_for(load_package(scratch.root / "text-units"));
    input.layout = &layout;
    const mutators::PipelineResult result = mutators::run_pipeline(store, input);
    report_failure(result);
    OA_CHECK(result.playable());
    if (result.playable()) {
        OA_CHECK(
            text_of(store.read("units/keep.txt")).find("DamageCategory=Bolt;") != std::string::npos
        );
    }
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

void expect_kingdoms_hook(const Scratch& scratch) {
    write_text(
        scratch.root / "game" / "units" / "flag.fbi", unit_file("unitname=Flag;\nbmcode=0;\n")
    );
    const char present_script[] =
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      if ctx.kingdoms == nil then error(\"kingdoms missing\") end\n"
        "    end\n"
        "  }\n"
        "end\n";
    const char absent_script[] =
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      if ctx.kingdoms ~= nil then error(\"kingdoms present\") end\n"
        "    end\n"
        "  }\n"
        "end\n";
    write_package(scratch.root / "flag-on", "flag-on", "\"units\"", present_script);
    write_package(scratch.root / "flag-off", "flag-off", "\"units\"", absent_script);
    const auto check = [&](const char* package, std::string_view game, bool want) {
        oa::AssetStore store(scratch.root / "game");
        mutators::PipelineInput input = input_for(load_package(scratch.root / package));
        input.mod.id = std::string(game);
        input.mod.game = std::string(game);
        const mutators::PipelineResult result = mutators::run_pipeline(store, input);
        if (!result.playable())
            report_failure(result);
        OA_CHECK(result.playable() == want);
        if (store.mutator_layer_mounted())
            store.unmount_mutator_layer();
    };
    check("flag-on", "kingdoms", true);
    check("flag-on", "TAK-30BB", true);
    check("flag-off", "totala", true);
    check("flag-off", "ta-3.1c", true);
    check("flag-off", "", true);
}

mutators::ResolvedMutator resolved_package(const fs::path& package) {
    mutators::PipelineMutator loaded = load_package(package);
    mutators::ResolvedMutator one;
    one.choice.target = loaded.manifest.id;
    one.package_folder = std::move(loaded.package);
    one.manifest = std::move(loaded.manifest);
    one.options = std::move(loaded.options);
    one.clashes = loaded.clashes;
    return one;
}

void report_run(const mutators::MatchMutatorRun& run) {
    if (!run.result.refusal.empty())
        std::fprintf(stderr, "refusal: %s\n", run.result.refusal.c_str());
    std::fprintf(
        stderr,
        "ok %d reseeded %d left '%s' judged %zu\n",
        run.ok ? 1 : 0,
        run.reseeded ? 1 : 0,
        run.left_out.c_str(),
        run.judged.size()
    );
    for (const mutators::MutatorResult& one : run.result.mutators) {
        if (one.outcome == mutators::Outcome::applied)
            continue;
        std::fprintf(stderr, "%s: %s\n", one.id.c_str(), one.message.c_str());
    }
}

/// The shared match start keeps an applied mutator and runs that list again
/// when another mutator is left out. A list that all applies runs once.
void expect_shared_start(const Scratch& scratch) {
    const fs::path root = scratch.root / "shared";
    const std::string weapon = "[WEAPON1]\n{\nrange=0;\n}\n";
    write_text(
        root / "game" / "units" / "keep.fbi",
        unit_file("unitname=Keep;\nbuilder=1;\nbmcode=1;\n") + weapon
    );
    const char keep_script[] = "function mutate(ctx)\n"
                               "  return {\n"
                               "    units = function(units, ctx)\n"
                               "      ctx.kingdoms:weapon(\"Keep\", 1).range = 40\n"
                               "    end\n"
                               "  }\n"
                               "end\n";
    const char left_script[] = "function mutate(ctx)\n"
                               "  return { hacks = { nope = true } }\n"
                               "end\n";
    write_package(root / "keep-range", "keep-range", "\"units\"", keep_script);
    write_package(root / "left-out", "left-out", "\"units\"", left_script);

    const auto prepare = [](std::span<const mutators::ResolvedMutator> list) {
        mutators::PipelineInput input;
        input.check_integrity = false;
        input.mod.id = "tak-30bb";
        input.mod.game = "tak-30bb";
        input.engine_version = "0.8.5";
        input.layout = &oa::data::defs::data_layout();
        input.seed = 1;
        input.mutators.reserve(list.size());
        for (const mutators::ResolvedMutator& one : list) {
            mutators::PipelineMutator item;
            item.package = one.package_folder;
            item.manifest = one.manifest;
            item.options = one.options;
            item.clashes = one.clashes;
            input.mutators.push_back(std::move(item));
        }
        return input;
    };

    int keeps = 0;
    mutators::MatchMutatorHooks hooks;
    hooks.keep = [&](mutators::PipelineResult&, const mutators::PipelineInput&) { ++keeps; };

    oa::AssetStore store(root / "game");
    const std::vector<mutators::ResolvedMutator> both{
        resolved_package(root / "keep-range"), resolved_package(root / "left-out")
    };
    const mutators::MatchMutatorRun mixed =
        mutators::run_match_mutators(store, both, prepare, hooks);
    if (!mixed.ok || !mixed.reseeded || mixed.left_out != "left-out" || mixed.judged.size() != 1 ||
        keeps != 2) {
        report_run(mixed);
        std::fprintf(stderr, "keeps %d\n", keeps);
    }
    OA_CHECK(mixed.ok);
    OA_CHECK(mixed.reseeded);
    OA_CHECK(mixed.left_out == "left-out");
    OA_CHECK(mixed.judged.size() == 1);
    OA_CHECK(mixed.result.mutators.size() == mixed.judged.size());
    if (mixed.judged.size() == 1)
        OA_CHECK(mixed.judged[0].manifest.id == "keep-range");
    OA_CHECK(keeps == 2);
    OA_CHECK(text_of(store.read("units/keep.fbi")).find("range=40;") != std::string::npos);
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();

    keeps = 0;
    const std::vector<mutators::ResolvedMutator> alone{resolved_package(root / "keep-range")};
    const mutators::MatchMutatorRun played =
        mutators::run_match_mutators(store, alone, prepare, hooks);
    if (!played.ok || played.reseeded || played.judged.size() != 1 || keeps != 1) {
        report_run(played);
        std::fprintf(stderr, "keeps %d\n", keeps);
    }
    OA_CHECK(played.ok);
    OA_CHECK(!played.reseeded);
    OA_CHECK(keeps == 1);
    OA_CHECK(played.judged.size() == 1);
    OA_CHECK(played.result.mutators.size() == alone.size());
    if (played.judged.size() == 1)
        OA_CHECK(played.judged[0].manifest.id == "keep-range");
    OA_CHECK(text_of(store.read("units/keep.fbi")).find("range=40;") != std::string::npos);
    if (store.mutator_layer_mounted())
        store.unmount_mutator_layer();
}

} // namespace

int main() {
    Scratch scratch("kg-k11-10");
    expect_changed_match(scratch);
    expect_borrowed_unit(scratch);
    expect_wild_units(scratch);
    expect_shared_start(scratch);
    expect_kingdoms_hook(scratch);
    expect_names_and_stem(scratch);
    expect_sought_letters(scratch);
    expect_fraction_and_boundary(scratch);
    expect_text_extension(scratch);
    expect_refusal(
        scratch,
        "menus-only",
        "\"menus\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    menus = function(menus, ctx)\n"
        "      ctx.kingdoms:category(\"Keep\", \"God\")\n"
        "    end\n"
        "  }\n"
        "end\n",
        "this mutator does not declare the units layer"
    );
    expect_refusal(
        scratch,
        "units-only",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:menu(\"Keep\", \"Wall\", 4)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "this mutator does not declare the menus layer"
    );
    expect_refusal(
        scratch,
        "slot-zero",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"Keep\", 0)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a weapon slot is 1, 2 or 3"
    );
    expect_refusal(
        scratch,
        "slot-fraction",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"Keep\", 1.5)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a weapon slot is 1, 2 or 3"
    );
    expect_refusal(
        scratch,
        "slot-whole-float",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"Keep\", 1.0)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a weapon slot is 1, 2 or 3"
    );
    expect_refusal(
        scratch,
        "hyphen-name",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:category(\"a-b\", \"Bolt\")\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a name is letters, digits and underscores"
    );
    expect_refusal(
        scratch,
        "slot-four",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"Keep\", 4)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a weapon slot is 1, 2 or 3"
    );
    expect_refusal(
        scratch,
        "empty-name",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"\", 1)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a name is letters, digits and underscores"
    );
    expect_refusal(
        scratch,
        "long-name",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(string.rep(\"a\", 65), 1)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a name is letters, digits and underscores"
    );
    expect_refusal(
        scratch,
        "missing-unit",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms:weapon(\"nosuch\", 1)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "no unit named nosuch"
    );
    expect_refusal(
        scratch,
        "bare-category",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local call = ctx.kingdoms.category\n"
        "      call(\"Keep\", \"God\")\n"
        "    end\n"
        "  }\n"
        "end\n",
        "expected the kingdoms collection"
    );
    expect_refusal(
        scratch,
        "bare-menu",
        "\"units\", \"menus\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local call = ctx.kingdoms.menu\n"
        "      call(\"Keep\", \"Wall\", 4)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "expected the kingdoms collection"
    );
    expect_refusal(
        scratch,
        "assign-kingdoms",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      ctx.kingdoms.extra = 1\n"
        "    end\n"
        "  }\n"
        "end\n",
        "kingdoms is not assigned"
    );
    expect_refusal(
        scratch,
        "assign-damage",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      weapon.damage = 1\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a damage block is not assigned"
    );
    expect_refusal(
        scratch,
        "damage-text",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      weapon.damage.core = \"no\"\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a damage value is a number"
    );
    expect_refusal(
        scratch,
        "not-finite",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      weapon.range = 0/0\n"
        "    end\n"
        "  }\n"
        "end\n",
        "the value is not a finite number"
    );
    expect_refusal(
        scratch,
        "odd-value",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      weapon.range = true\n"
        "    end\n"
        "  }\n"
        "end\n",
        "a field is text or a number"
    );
    expect_refusal(
        scratch,
        "piece-as-root",
        "\"units\"",
        "function mutate(ctx)\n"
        "  return {\n"
        "    units = function(units, ctx)\n"
        "      local weapon = ctx.kingdoms:weapon(\"Keep\", 1)\n"
        "      local call = ctx.kingdoms.weapon\n"
        "      call(weapon, \"Keep\", 1)\n"
        "    end\n"
        "  }\n"
        "end\n",
        "expected the kingdoms collection"
    );
    return oa::test::check_exit_status();
}
