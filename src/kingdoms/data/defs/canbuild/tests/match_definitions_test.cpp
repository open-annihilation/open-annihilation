// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Definition selection, sorting, script loading and the resulting match menus.
#include "oa/kingdoms/data/defs_canbuild/match_definitions.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::data;
using namespace oa::kingdoms::data::defs_canbuild;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/canbuild/tests/cases/match_definitions_test.txt"};

enum ClassSetupBuffer : int8_t { class_setup_game, class_setup_rows, class_setup_cache };

struct ClassSetupCase {
    int32_t game_count{};
    oa::test::Ref game_table{};
    int32_t game_bits{};
    uint32_t game_ready{};
    uint8_t game_progress{};
    uint8_t rows_key0{};
    uint16_t rows_id0{};
    uint32_t rows_list0{};
    uint32_t rows_items0{};
    uint32_t rows_flags0{};
    uint32_t rows_script0{};
    uint8_t rows_key1{};
    uint16_t rows_id1{};
    uint32_t rows_list1{};
    uint32_t rows_items1{};
    uint32_t rows_flags1{};
    uint32_t rows_script1{};
    uint8_t rows_key2{};
    uint16_t rows_id2{};
    uint32_t rows_list2{};
    uint32_t rows_items2{};
    uint32_t rows_flags2{};
    uint32_t rows_script2{};
    uint8_t rows_key3{};
    uint16_t rows_id3{};
    uint32_t rows_list3{};
    uint32_t rows_items3{};
    uint32_t rows_flags3{};
    uint32_t rows_script3{};
    uint8_t rows_key4{};
    uint16_t rows_id4{};
    uint32_t rows_list4{};
    uint32_t rows_items4{};
    uint32_t rows_flags4{};
    uint32_t rows_script4{};
    oa::test::Ref world{};
    /// Index into class_setup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into class_setup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClassSetupCalled : uint8_t { class_setup_calls_new_reader, class_setup_calls_path, class_setup_calls_copy, class_setup_calls_open, class_setup_calls_format, class_setup_calls_root, class_setup_calls_section, class_setup_calls_close, class_setup_calls_release_reader, class_setup_calls_allocate, class_setup_calls_cache_init, class_setup_calls_page_size, class_setup_calls_drop_snapshot, class_setup_calls_lookup, class_setup_calls_skip, class_setup_calls_script, class_setup_calls_evaluate, class_setup_calls_snapshot, class_setup_calls_enumerate };

inline const auto& class_setup_cases = reference_file.cases<ClassSetupCase, 12>("class_setup");
inline const auto& class_setup_changes = reference_file.changes<310>("class_setup");
inline const auto& class_setup_calls = reference_file.calls<ClassSetupCalled, 5, 1409>("class_setup");

// clang-format on

/// Captures the match services in the order they run.
struct Trace {
    oa_ref32 cache{};
    std::vector<ClassSetupCalled> calls;
    std::vector<uint16_t> ids;
    std::string keys;
};

/// Supplies a cache and records requests for each script and the last category pass.
DefinitionHooks services(Trace& trace) {
    return {
        &trace,
        [](void* owner) {
            auto& state = *static_cast<Trace*>(owner);
            state.calls.push_back(class_setup_calls_allocate);
            return state.cache;
        },
        [](void* owner, oa_ref32 cache) {
            auto& state = *static_cast<Trace*>(owner);
            OA_CHECK(cache == state.cache);
            state.calls.push_back(class_setup_calls_page_size);
        },
        [](void* owner, uint16_t id, const char* key) -> oa_ref32 {
            auto& state = *static_cast<Trace*>(owner);
            state.calls.push_back(class_setup_calls_script);
            state.ids.push_back(id);
            state.keys.push_back(key[0]);
            return 123;
        },
        [](void* owner, defs_units::UnitTable&) {
            static_cast<Trace*>(owner)->calls.push_back(class_setup_calls_evaluate);
        }
    };
}

/// Checks all five rows, including discarded rows and storage beyond the active prefix.
void compare(const oa::AssetStore& store, const ClassSetupCase& c) {
    KingdomsGame game{};
    game.unit_def_count = c.game_count;
    game.type_id_bits = static_cast<uint32_t>(c.game_bits);
    game.reload_unit_defs = c.game_ready;
    game.unit_load_percent = c.game_progress;
    std::array<KingdomsUnitDef, 5> packed{};
    packed[0].unitname[0] = static_cast<char>(c.rows_key0);
    packed[0].id = c.rows_id0;
    packed[0].build_list_a = c.rows_list0;
    packed[0].build_list_b = c.rows_items0;
    packed[0].trait_flags = c.rows_flags0;
    packed[0].script = c.rows_script0;
    packed[1].unitname[0] = static_cast<char>(c.rows_key1);
    packed[1].id = c.rows_id1;
    packed[1].build_list_a = c.rows_list1;
    packed[1].build_list_b = c.rows_items1;
    packed[1].trait_flags = c.rows_flags1;
    packed[1].script = c.rows_script1;
    packed[2].unitname[0] = static_cast<char>(c.rows_key2);
    packed[2].id = c.rows_id2;
    packed[2].build_list_a = c.rows_list2;
    packed[2].build_list_b = c.rows_items2;
    packed[2].trait_flags = c.rows_flags2;
    packed[2].script = c.rows_script2;
    packed[3].unitname[0] = static_cast<char>(c.rows_key3);
    packed[3].id = c.rows_id3;
    packed[3].build_list_a = c.rows_list3;
    packed[3].build_list_b = c.rows_items3;
    packed[3].trait_flags = c.rows_flags3;
    packed[3].script = c.rows_script3;
    packed[4].unitname[0] = static_cast<char>(c.rows_key4);
    packed[4].id = c.rows_id4;
    packed[4].build_list_a = c.rows_list4;
    packed[4].build_list_b = c.rows_items4;
    packed[4].trait_flags = c.rows_flags4;
    packed[4].script = c.rows_script4;
    auto expected = packed;
    auto after = game;
    for (const auto& change :
         std::span(class_setup_changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == class_setup_game || change.buffer == class_setup_rows);
        auto* bytes = change.buffer == class_setup_game
                          ? reinterpret_cast<uint8_t*>(&after)
                          : reinterpret_cast<uint8_t*>(expected.data());
        bytes[change.offset] = change.value;
    }
    Trace trace{};
    std::vector<ClassSetupCalled> calls;
    std::vector<uint16_t> ids;
    std::string keys;
    bool delay = false;
    size_t builders = 0;
    uint16_t id = 0;
    for (const auto& call : std::span(class_setup_calls).subspan(c.first_call, c.call_count)) {
        switch (call.called) {
        case class_setup_calls_allocate:
            trace.cache = call.result.buffer == class_setup_cache ? 1u : 0u;
            calls.push_back(call.called);
            break;
        case class_setup_calls_lookup:
            OA_CHECK(call.arguments[0].buffer == class_setup_rows);
            id = static_cast<uint16_t>(call.arguments[0].offset / 676);
            break;
        case class_setup_calls_skip:
            delay = call.result.offset != 0;
            break;
        case class_setup_calls_script:
            ids.push_back(id);
            keys.push_back(expected.at(id).unitname[0]);
            calls.push_back(call.called);
            break;
        case class_setup_calls_page_size:
        case class_setup_calls_evaluate:
            calls.push_back(call.called);
            break;
        case class_setup_calls_enumerate:
            ++builders;
            break;
        default:
            break;
        }
    }
    after.object_cache = after.object_cache ? 1u : 0u;
    defs_movement::MovementTable movement{};
    defs_units::UnitTable catalogue;
    catalogue.units.resize(packed.size());
    for (size_t i = 0; i < packed.size(); ++i)
        catalogue.units[i].stem = packed[i].unitname;
    std::array<uint8_t, 3380> storage{};
    defs_units::UnitSnapshot snapshot{storage, storage, 11, 1};
    MenuTable menus;
    std::vector<uint16_t> products;
    MatchDefinitions tables{store, movement, catalogue, packed, snapshot, menus, products};
    tables.delay_scripts = delay;
    OA_CHECK(tdf_load_moveinfo_and_canbuild(game, tables, services(trace)));
    OA_CHECK(trace.calls == calls);
    OA_CHECK(trace.ids == ids);
    OA_CHECK(trace.keys == keys);
    OA_CHECK(std::memcmp(&game, &after, sizeof(game)) == 0);
    OA_CHECK(std::memcmp(expected.data(), packed.data(), sizeof(packed)) == 0);
    OA_CHECK(catalogue.units.size() == static_cast<size_t>(after.unit_def_count));
    for (const auto& unit : catalogue.units)
        OA_CHECK(unit.stem == unit.def.unitname);
    OA_CHECK(menus.builders.size() == builders);
    OA_CHECK(products.empty());
    OA_CHECK(snapshot.last_check == 0 && !snapshot.restored);
    OA_CHECK(snapshot.image.size() == static_cast<size_t>(after.unit_def_count) * 676);
}

/// Loads both balances and verifies every menu link against the live ordered product list.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("match definitions"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const auto balance : {defs_units::UnitSet::standard, defs_units::UnitSet::crusades}) {
        KingdomsGame game{};
        defs_units::UnitTable catalogue;
        OA_CHECK(defs_units::load_installed(store, balance, &catalogue, nullptr, nullptr));
        std::vector<KingdomsUnitDef> packed;
        for (const auto& unit : catalogue.units)
            packed.push_back(unit.def);
        game.unit_def_count = static_cast<int32_t>(packed.size());
        std::vector<uint8_t> storage(packed.size() * 676);
        defs_units::UnitSnapshot snapshot{storage};
        defs_movement::MovementTable movement{};
        MenuTable menus;
        std::vector<uint16_t> products;
        MatchDefinitions tables{store, movement, catalogue, packed, snapshot, menus, products};
        tables.set = balance;
        tables.delay_scripts = true;
        Trace trace{};
        OA_CHECK(tdf_load_moveinfo_and_canbuild(game, tables, services(trace)));
        OA_CHECK(menus.builders.size() == 32);
        OA_CHECK(products.size() == 196);
        OA_CHECK(!catalogue.weapons.empty());
        for (const auto& menu : menus.builders) {
            const auto& builder = packed.at(menu.id);
            OA_CHECK(builder.build_list_a == menu.count);
            OA_CHECK(builder.build_list_b == menu.begin + 1);
            for (uint32_t i = 0; i < menu.count; ++i) {
                const auto id = products.at(builder.build_list_b - 1 + i);
                OA_CHECK(menus.entries.at(menu.begin + i).unitname == packed.at(id).unitname);
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed();
    else {
        oa::AssetStore store("empty-unit-folder");
        oa::MutatorLayerSpec layer;
        layer.label = "Movement";
        auto& file = layer.entries.emplace_back();
        file.owner = "match";
        file.kind = oa::MutatorSourceKind::contents;
        file.path = "gamedata/moveinfo.tdf";
        const std::string contents = "[Other]\n{\n}\n";
        file.contents =
            std::make_shared<const std::vector<uint8_t>>(contents.begin(), contents.end());
        OA_CHECK(store.mount_mutator_layer(std::move(layer)));
        for (const auto& c : class_setup_cases)
            compare(store, c);
    }
    return oa::test::check_exit_status();
}
