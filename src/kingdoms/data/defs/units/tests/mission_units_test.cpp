// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/mission_units.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
namespace units = oa::kingdoms::data::defs_units;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/data/defs/units/tests/cases/mission_units_test.txt"
};

enum DirtyAtLoadBuffer : int8_t { dirty_at_load_game, dirty_at_load_after };

struct DirtyAtLoadCase {
    int32_t game_count{};
    uint32_t game_dirty{};
    oa::test::Ref match_state{};
    uint8_t current{};
    uint8_t previous{};
    uint8_t first{};
    bool current_written{};
    uint8_t current_after{};
    bool previous_written{};
    uint8_t previous_after{};
    bool first_written{};
    uint8_t first_after{};
    /// Index into dirty_at_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dirty_at_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DirtyAtLoadCalled : uint8_t { dirty_at_load_calls_load };

inline const auto& dirty_at_load_cases = reference_file.cases<DirtyAtLoadCase, 3>("dirty_at_load");
inline const auto& dirty_at_load_changes = reference_file.changes<1>("dirty_at_load");
inline const auto& dirty_at_load_calls =
    reference_file.calls<DirtyAtLoadCalled, 1, 3>("dirty_at_load");

enum ReloadBuffer : int8_t { reload_game };

struct ReloadCase {
    int32_t game_count{};
    uint32_t game_dirty{};
    oa::test::Ref match_state{};
    uint8_t current{};
    uint8_t previous{};
    uint8_t first{};
    bool current_written{};
    uint8_t current_after{};
    bool previous_written{};
    uint8_t previous_after{};
    bool first_written{};
    uint8_t first_after{};
    /// Index into reload_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReloadCalled : uint8_t { reload_calls_load };

inline const auto& reload_cases = reference_file.cases<ReloadCase, 10>("reload");
inline const auto& reload_changes = reference_file.changes<10>("reload");
inline const auto& reload_calls = reference_file.calls<ReloadCalled, 1, 8>("reload");

enum SelectUnitsBuffer : int8_t {
    select_units_game,
    select_units_defs,
    select_units_mission,
    select_units_rows
};

struct SelectUnitsCase {
    int32_t game_count{};
    int32_t game_sides{};
    uint8_t game_leader_one{};
    uint8_t game_leader_two{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_mission{};
    uint8_t defs_name0{};
    uint32_t defs_flags0{};
    uint8_t defs_name1{};
    uint32_t defs_flags1{};
    uint8_t defs_name2{};
    uint32_t defs_flags2{};
    uint8_t defs_name3{};
    uint32_t defs_flags3{};
    uint8_t defs_name4{};
    uint32_t defs_flags4{};
    uint8_t mission_path{};
    oa::test::Ref rows_begin{};
    oa::test::Ref rows_end{};
    oa::test::Ref rows_first{};
    oa::test::Ref rows_second{};
    oa::test::Ref rows_first_text{};
    oa::test::Ref rows_second_text{};
    uint8_t rows_first_name{};
    uint8_t rows_second_name{};
    oa::test::Ref match_state{};
    /// Index into select_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectUnitsCalled : uint8_t {
    select_units_calls_open,
    select_units_calls_discard,
    select_units_calls_store,
    select_units_calls_release
};

inline const auto& select_units_cases = reference_file.cases<SelectUnitsCase, 16>("select_units");
inline const auto& select_units_changes = reference_file.changes<27>("select_units");
inline const auto& select_units_calls =
    reference_file.calls<SelectUnitsCalled, 3, 59>("select_units");

void check_reload() {
    // The directory has no files, so a reload installs just the empty definition.
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    for (const auto& row : reload_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.reload_unit_defs = row.game_dirty;
        KingdomsGame expected = game;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = reload_changes[row.first_change + i];
            OA_CHECK(change.buffer == reload_game);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        units::UnitTable table{};
        std::array<KingdomsUnitDef, 2> definitions{};
        units::MissionUnits units{};
        units.initial_load = row.first;
        units.previous_balance = row.previous;
        units.filter.crusades_balance = row.current;
        units.filter.filter_by_side = 0;
        units.definitions = definitions;
        units.files = &files;
        units.loaded = &table;
        units::defs_reload_unit_fbi(game, units);
        OA_CHECK(std::memcmp(&expected, &game, sizeof game) == 0);
        OA_CHECK(units.initial_load == (row.first_written ? row.first_after : row.first));
        OA_CHECK(
            units.previous_balance == (row.previous_written ? row.previous_after : row.previous)
        );
        OA_CHECK(
            units.filter.crusades_balance == (row.current_written ? row.current_after : row.current)
        );
        OA_CHECK(units.filter.requested == row.call_count);
        OA_CHECK(table.units.size() == row.call_count);
        if (row.call_count) {
            OA_CHECK(reload_calls[row.first_call].called == reload_calls_load);
            OA_CHECK(std::strcmp(definitions[0].unitname, "None") == 0);
        }
        OA_CHECK(definitions[1].unitname[0] == '\0');
    }
}

using Table = std::array<KingdomsUnitDef, 5>;

struct Snapshots {
    std::vector<SelectUnitsCalled> calls{};
    Table before{};
    Table after{};
    size_t count{};
};

void discard(void* context, std::span<KingdomsUnitDef> active) {
    auto& snapshots = *static_cast<Snapshots*>(context);
    snapshots.calls.push_back(select_units_calls_discard);
    OA_CHECK(active.size() == snapshots.count);
    OA_CHECK(std::memcmp(active.data(), snapshots.before.data(), active.size_bytes()) == 0);
}

void store(void* context, std::span<const KingdomsUnitDef> active) {
    auto& snapshots = *static_cast<Snapshots*>(context);
    snapshots.calls.push_back(select_units_calls_store);
    OA_CHECK(active.size() == snapshots.count);
    OA_CHECK(std::memcmp(active.data(), snapshots.after.data(), active.size_bytes()) == 0);
}

std::weak_ptr<const std::vector<uint8_t>>
install_list(oa::AssetStore& files, const SelectUnitsCase& row) {
    std::string text = " ";
    for (const uint8_t name : {row.rows_first_name, row.rows_second_name}) {
        if (name != 0) {
            text += '[';
            text += static_cast<char>(name);
            text += "]{}\n";
        }
    }
    oa::MutatorLayerEntry entry{};
    entry.path = "a";
    entry.owner = "mission";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.contents = std::make_shared<const std::vector<uint8_t>>(text.begin(), text.end());
    const std::weak_ptr<const std::vector<uint8_t>> contents = entry.contents;
    oa::MutatorLayerSpec layer{};
    layer.label = "available units";
    layer.entries.push_back(std::move(entry));
    OA_CHECK(files.mount_mutator_layer(std::move(layer)));
    return contents;
}

void check_selection() {
    for (const auto& row : select_units_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.side_count = row.game_sides;
        game.sides[0].commander[0] = static_cast<char>(row.game_leader_one);
        game.sides[1].commander[0] = static_cast<char>(row.game_leader_two);
        const KingdomsGame original = game;
        const uint8_t names[] = {
            row.defs_name0, row.defs_name1, row.defs_name2, row.defs_name3, row.defs_name4
        };
        const uint32_t flags[] = {
            row.defs_flags0, row.defs_flags1, row.defs_flags2, row.defs_flags3, row.defs_flags4
        };
        Table definitions{};
        for (size_t i = 0; i < definitions.size(); ++i) {
            definitions[i].unitname[0] = static_cast<char>(names[i]);
            definitions[i].trait_flags = flags[i];
        }

        Snapshots snapshots{};
        snapshots.count = static_cast<size_t>(row.game_count);
        snapshots.before = definitions;
        snapshots.after = definitions;
        auto bytes = std::as_writable_bytes(std::span(snapshots.after));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = select_units_changes[row.first_change + i];
            OA_CHECK(change.buffer == select_units_defs);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        oa::AssetStore files(std::filesystem::path("no-mission-files"));
        const auto contents = install_list(files, row);
        units::MissionUnits units{};
        units.definitions = definitions;
        units.files = &files;
        units.snapshots = {&snapshots, discard, store};
        const char path[] = {static_cast<char>(row.mission_path), '\0'};
        units::defs_select_mission_units(game, units, path[0] == '\0' ? nullptr : path);
        OA_CHECK(std::memcmp(&original, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&snapshots.after, &definitions, sizeof definitions) == 0);

        // Opening and releasing the document run in the file reader. Only the
        // image operations cross the match boundary.
        std::vector<SelectUnitsCalled> expected;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = select_units_calls[row.first_call + i];
            switch (call.called) {
            case select_units_calls_open:
                OA_CHECK(i == 0 && call.arguments[1].buffer == select_units_mission);
                OA_CHECK(call.arguments[2].offset == 0);
                OA_CHECK(files.read_if_present(path).has_value() == (call.result.offset != 0));
                break;
            case select_units_calls_release:
                OA_CHECK(i + 1 == row.call_count);
                break;
            default:
                expected.push_back(call.called);
            }
        }
        OA_CHECK(snapshots.calls == expected);
        OA_CHECK(files.unmount_mutator_layer());
        OA_CHECK(contents.expired());
    }
}

void check_during_reload() {
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    for (const auto& row : dirty_at_load_cases) {
        KingdomsGame game{};
        game.unit_def_count = row.game_count;
        game.reload_unit_defs = row.game_dirty;
        KingdomsGame expected = game;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = dirty_at_load_changes[row.first_change + i];
            OA_CHECK(change.buffer == dirty_at_load_game);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }

        // The reload flag is visible while the catalogue is being scanned,
        // before the match clears it on return.
        struct Observed {
            const KingdomsGame& game;
            uint32_t dirty{};
            uint32_t scans{};
        } observed{game};

        units::UnitTable table{};
        std::array<KingdomsUnitDef, 1> definitions{};
        units::MissionUnits units{};
        units.files = &files;
        units.definitions = definitions;
        units.loaded = &table;
        units.initial_load = row.first;
        units.previous_balance = row.previous;
        units.filter.crusades_balance = row.current;
        units.filter.hooks.context = &observed;
        units.filter.hooks.mission_kind = [](void* context, oa_ref32) -> int32_t {
            auto& load = *static_cast<Observed*>(context);
            load.dirty = load.game.reload_unit_defs;
            ++load.scans;
            return 1;
        };
        units::defs_reload_unit_fbi(game, units);
        OA_CHECK(dirty_at_load_calls[row.first_call].called == dirty_at_load_calls_load);
        OA_CHECK(observed.scans == row.call_count);
        OA_CHECK(observed.dirty == expected.reload_unit_defs);
        OA_CHECK(
            units.previous_balance == (row.previous_written ? row.previous_after : row.previous)
        );
        OA_CHECK(units.initial_load == (row.first_written ? row.first_after : row.first));
    }
}

void check_unreadable_list() {
    const auto folder = oa::test::make_scratch_directory("mission-units");
    oa::test::write_damaged_archive(folder / "damaged.hpi", "units.tdf", "[ARAKING]{}");
    {
        oa::AssetStore files(folder);
        files.mount(folder / "damaged.hpi");
        KingdomsGame game{};
        game.unit_def_count = 1;
        Table definitions{};
        const Table untouched = definitions;
        units::MissionUnits units{};
        units.definitions = definitions;
        units.files = &files;
        oa::test::expect_abort_with("mission unit list: cannot read definition file\n", [&] {
            units::defs_select_mission_units(game, units, "units.tdf");
        });
        units::defs_select_mission_units(game, units, "absent.tdf");
        OA_CHECK(std::memcmp(&untouched, &definitions, sizeof definitions) == 0);
    }
    std::filesystem::remove_all(folder);
}

void check_load_stops() {
    oa::AssetStore files(std::filesystem::path("no-unit-files"));
    install_list(files, select_units_cases[0]);
    KingdomsGame game{};
    units::UnitTable table{};
    units::MissionUnits units{};
    units.files = &files;
    units.filter.filter_by_side = 0;
    oa::test::expect_abort([&] { units::defs_reload_unit_fbi(game, units); });
    units.loaded = &table;
    units.files = nullptr;
    oa::test::expect_abort([&] { units::defs_reload_unit_fbi(game, units); });
    units.files = &files;
    oa::test::expect_abort([&] { units::defs_reload_unit_fbi(game, units); });

    Table definitions{};
    units.definitions = definitions;
    game.unit_def_count = 2;
    oa::test::expect_abort([&] { units::defs_select_mission_units(game, units, "a"); });
    Snapshots snapshots{};
    snapshots.count = 2;
    units.snapshots = {&snapshots, discard, nullptr};
    oa::test::expect_abort([&] { units::defs_select_mission_units(game, units, "a"); });
    units.snapshots.store = store;
    game.side_count = 17;
    oa::test::expect_abort([&] { units::defs_select_mission_units(game, units, "a"); });
    game.side_count = 0;
    game.unit_def_count = 6;
    oa::test::expect_abort([&] { units::defs_select_mission_units(game, units, "a"); });
}

} // namespace

int main() {
    OA_CHECK(units::MissionUnits{}.initial_load == 1);
    check_reload();
    check_during_reload();
    check_load_stops();
    check_unreadable_list();
    check_selection();
    return oa::test::check_exit_status();
}
