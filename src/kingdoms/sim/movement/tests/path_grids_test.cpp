// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples and path grids, against hand-built match state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <cstdio>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::movement::PathGridHooks;
using oa::kingdoms::sim::movement::PathShoreList;
using oa::kingdoms::sim::movement::PathShoreSample;
using oa::kingdoms::sim::movement::PathStartPosition;
using oa::kingdoms::sim::movement::PathTile;
using oa::kingdoms::sim::movement::sim_build_class_paths;
using oa::kingdoms::sim::movement::sim_refresh_movement_classes;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/path_grids_test.txt"};

struct SampleHeadsCase {
    uint32_t starts{};
    uint32_t starts_end{};
    uint32_t sites{};
    uint32_t sites_end{};
    bool starts_written{};
    uint32_t starts_after{};
    bool starts_end_written{};
    uint32_t starts_end_after{};
    bool sites_written{};
    uint32_t sites_after{};
    bool sites_end_written{};
    uint32_t sites_end_after{};
};

inline const auto& sample_heads_cases = reference_file.cases<SampleHeadsCase, 5>("sample_heads");

// clang-format on

void check_sample_heads() {
    for (const auto& c : sample_heads_cases) {
        std::array<PathShoreSample, 10> starts{};
        std::array<PathShoreSample, 50> sites{};
        starts.front().live = 1;
        sites.back().live = 1;
        constexpr uint32_t stride = 101;
        PathShoreList first{starts, static_cast<int32_t>((c.starts_end - c.starts) / stride)};
        PathShoreList second{sites, static_cast<int32_t>((c.sites_end - c.sites) / stride)};
        oa::kingdoms::sim::movement::sim_latch_sample_heads(first, second);
        OA_CHECK(!c.starts_written && !c.sites_written);
        OA_CHECK(first.storage.data() == starts.data() && first.storage.size() == starts.size());
        OA_CHECK(second.storage.data() == sites.data() && second.storage.size() == sites.size());
        OA_CHECK(starts.front().live == 1 && sites.back().live == 1);
        const auto first_end = c.starts_end_written ? c.starts_end_after : c.starts_end;
        const auto second_end = c.sites_end_written ? c.sites_end_after : c.sites_end;
        OA_CHECK(c.starts + static_cast<uint32_t>(first.count) * stride == first_end);
        OA_CHECK(c.sites + static_cast<uint32_t>(second.count) * stride == second_end);
    }
}

struct Classes {
    std::array<MovementClass, 32> table{};

    [[nodiscard]] std::span<MovementClass, 32> span() { return table; }
};

/// Ten start-sample slots. The size is stated here, not taken from the header.
struct StartSamples {
    std::array<PathShoreSample, 10> storage{};
    PathShoreList list{storage, 0};
};

struct Recorder {
    KingdomsGame* game = nullptr;
    std::vector<std::string> log;
    std::vector<int32_t> start_ids;
    uint32_t mission_seen = 0;
    std::vector<int32_t> shore_slots;
    std::vector<uint16_t> shore_columns;
    std::vector<uint16_t> shore_rows;
    std::vector<uint8_t> progress_at_alloc;
    std::vector<int32_t> alloc_x;
    std::vector<int32_t> alloc_y;
    std::vector<MovementClass*> allocated;
    std::vector<MovementClass*> filled;
    std::vector<MovementClass*> refreshed;
    PathShoreList* map_objects = nullptr;
    std::array<PathShoreSample, 2> relocated{};
    bool relocate_on_slot_4 = false;
};

void write_word(PathStartPosition* position, int offset, uint32_t value) {
    auto* bytes = reinterpret_cast<unsigned char*>(position);
    std::memcpy(bytes + offset, &value, sizeof value);
}

void write_cleared(PathShoreSample* sample) {
    auto* bytes = reinterpret_cast<unsigned char*>(sample);
    bytes[0] = 0;
    for (int index = 1; index <= 100; ++index) {
        bytes[index] = 0xff;
    }
}

int32_t on_start(void* context, uint32_t mission, PathStartPosition* position, int32_t id) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("start");
    recorder->start_ids.push_back(id);
    recorder->mission_seen = mission;
    write_word(position, 0, 99u << 16);
    write_word(position, 4, 0xffffffffu);
    write_word(position, 8, 99u << 16);
    if (id == 3) {
        write_word(position, 0, 32u << 16);
        write_word(position, 8, 48u << 16);
        return 1;
    }
    if (id == 7) {
        write_word(position, 0, 0xfff00000u);
        write_word(position, 8, 0x00100000u);
        return 0x100;
    }
    return 0;
}

void on_clear(void* context, PathShoreSample* sample) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("clear");
    write_cleared(sample);
}

int32_t on_shore(void* context, const PathTile* tile, int32_t slot, PathTile* out) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("shore");
    recorder->shore_slots.push_back(slot);
    recorder->shore_columns.push_back(tile->column);
    recorder->shore_rows.push_back(tile->row);
    if (recorder->relocate_on_slot_4 && slot == 4 && recorder->map_objects != nullptr) {
        PathShoreList& list = *recorder->map_objects;
        for (int32_t index = 0; index < list.count; ++index) {
            const auto at = static_cast<std::size_t>(index);
            if (at >= list.storage.size() || at >= recorder->relocated.size()) {
                break;
            }
            recorder->relocated[at] = list.storage[at];
        }
        recorder->relocated[0].tile.column = 7;
        recorder->relocated[0].tile.row = 6;
        list.storage = std::span<PathShoreSample>(recorder->relocated);
    }
    if (tile->column == 0x0fff && tile->row == 1) {
        if (slot == 0) {
            out->column = 0x0b0b;
            out->row = 0x0b0b;
            return 1;
        }
        return 0;
    }
    if (tile->column == 2 && tile->row == 3) {
        if (slot == 2) {
            out->column = 0x2222;
            out->row = 0x2222;
            return 0x100;
        }
        if (slot == 1) {
            out->column = 0x0304;
            out->row = 0x0102;
            return 1;
        }
        if (slot == 5) {
            out->column = 0x0708;
            out->row = 0x0506;
            return 0x101;
        }
        return 0;
    }
    if (recorder->relocate_on_slot_4 && (slot % 2) == 0) {
        out->column = static_cast<uint16_t>(slot);
        out->row = 0xa000;
        return 1;
    }
    return 0;
}

void on_allocate(void* context, MovementClass* move_class, int32_t tiles_x, int32_t tiles_y) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("allocate");
    const uint8_t progress = recorder->game->path_setup_percent;
    recorder->progress_at_alloc.push_back(progress);
    recorder->alloc_x.push_back(tiles_x);
    recorder->alloc_y.push_back(tiles_y);
    recorder->allocated.push_back(move_class);
}

void on_fill(void* context, MovementClass* move_class) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("fill");
    recorder->filled.push_back(move_class);
}

void on_refresh(void* context, MovementClass* move_class) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("refresh");
    recorder->refreshed.push_back(move_class);
}

int32_t noop_start(void*, uint32_t, PathStartPosition*, int32_t) {
    return 0;
}

void noop_clear(void*, PathShoreSample*) {
}

int32_t noop_shore(void*, const PathTile*, int32_t, PathTile*) {
    return 0;
}

void noop_allocate(void*, MovementClass*, int32_t, int32_t) {
}

void noop_fill(void*, MovementClass*) {
}

void noop_refresh(void*, MovementClass*) {
}

int32_t found_start(void*, uint32_t, PathStartPosition*, int32_t) {
    return 1;
}

PathGridHooks hooks_from(Recorder& recorder) {
    PathGridHooks hooks;
    hooks.context = &recorder;
    hooks.start_position = on_start;
    hooks.clear_sample = on_clear;
    hooks.shore_slot = on_shore;
    hooks.allocate_path_grid = on_allocate;
    hooks.fill_path_grid = on_fill;
    hooks.refresh_move_class = on_refresh;
    return hooks;
}

PathGridHooks all_noop() {
    PathGridHooks hooks;
    hooks.start_position = noop_start;
    hooks.clear_sample = noop_clear;
    hooks.shore_slot = noop_shore;
    hooks.allocate_path_grid = noop_allocate;
    hooks.fill_path_grid = noop_fill;
    hooks.refresh_move_class = noop_refresh;
    return hooks;
}

void expect_cleared(const PathShoreSample& sample) {
    unsigned char expected[101];
    expected[0] = 0;
    for (int index = 1; index <= 100; ++index) {
        expected[index] = 0xff;
    }
    OA_CHECK(std::memcmp(&sample, expected, 101) == 0);
}

void check_record_layout() {
    OA_CHECK(sizeof(PathShoreSample) == 101);
    OA_CHECK(offsetof(PathShoreSample, live) == 0);
    OA_CHECK(offsetof(PathShoreSample, tile) == 1);
    OA_CHECK(offsetof(PathShoreSample, shores) == 5);
    OA_CHECK(sizeof(PathTile) == 4);
    OA_CHECK(sizeof(PathStartPosition) == 12);
    OA_CHECK(offsetof(PathStartPosition, horizontal) == 0);
    OA_CHECK(offsetof(PathStartPosition, height) == 4);
    OA_CHECK(offsetof(PathStartPosition, vertical) == 8);
}

void check_start_samples() {
    auto game = std::make_unique<KingdomsGame>();
    game->mission = 0x51a7u;
    Classes classes;
    StartSamples starts;
    PathShoreList map_objects{};
    Recorder recorder;
    recorder.game = game.get();
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks_from(recorder));

    OA_CHECK(recorder.start_ids.size() == 10);
    if (recorder.start_ids.size() == 10) {
        for (int32_t id = 0; id < 10; ++id) {
            OA_CHECK(recorder.start_ids[static_cast<std::size_t>(id)] == id);
        }
    }
    OA_CHECK(recorder.mission_seen == 0x51a7u);
    OA_CHECK(starts.list.count == 10);
    OA_CHECK(starts.list.storage.size() == 10);
    OA_CHECK(game->path_setup_percent == 100);
    OA_CHECK(recorder.allocated.empty());
    OA_CHECK(recorder.filled.empty());
    OA_CHECK(recorder.refreshed.empty());

    std::vector<std::string> expected;
    for (int32_t id = 0; id < 10; ++id) {
        expected.emplace_back("start");
        expected.emplace_back("clear");
        if (id == 3 || id == 7) {
            for (int32_t slot = 0; slot < 24; ++slot) {
                expected.emplace_back("shore");
            }
        }
    }
    OA_CHECK(recorder.log == expected);

    if (starts.list.count != 10 || starts.list.storage.size() < 10) {
        return;
    }
    for (int index = 0; index < 10; ++index) {
        if (index == 3 || index == 7) {
            OA_CHECK(starts.list.storage[static_cast<std::size_t>(index)].live == 1);
            continue;
        }
        expect_cleared(starts.list.storage[static_cast<std::size_t>(index)]);
    }

    const PathShoreSample& found = starts.list.storage[3];
    OA_CHECK(found.tile.column == 2);
    OA_CHECK(found.tile.row == 3);
    for (int slot = 0; slot < 24; ++slot) {
        if (slot == 1) {
            OA_CHECK(found.shores[slot].column == 0x0304);
            OA_CHECK(found.shores[slot].row == 0x0102);
            continue;
        }
        if (slot == 5) {
            OA_CHECK(found.shores[slot].column == 0x0708);
            OA_CHECK(found.shores[slot].row == 0x0506);
            continue;
        }
        OA_CHECK(found.shores[slot].column == 0xffff);
        OA_CHECK(found.shores[slot].row == 0xffff);
    }

    const PathShoreSample& wrapped = starts.list.storage[7];
    OA_CHECK(wrapped.tile.column == 0x0fff);
    OA_CHECK(wrapped.tile.row == 1);
    OA_CHECK(wrapped.shores[0].column == 0x0b0b);
    OA_CHECK(wrapped.shores[0].row == 0x0b0b);
    OA_CHECK(wrapped.shores[1].column == 0xffff);
    OA_CHECK(wrapped.shores[1].row == 0xffff);
}

void check_progress_and_grids() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 64;
    game->map_tiles_y = 48;
    Classes classes;
    classes.table[0].name = 1;
    classes.table[1].name = 0;
    classes.table[4].name = 2;
    StartSamples starts;
    PathShoreList map_objects{};
    Recorder recorder;
    recorder.game = game.get();
    PathGridHooks hooks = all_noop();
    hooks.context = &recorder;
    hooks.allocate_path_grid = on_allocate;
    hooks.fill_path_grid = on_fill;
    hooks.refresh_move_class = on_refresh;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);

    OA_CHECK(recorder.allocated.size() == 2);
    OA_CHECK(recorder.filled == recorder.allocated);
    OA_CHECK(recorder.refreshed == recorder.allocated);
    OA_CHECK(recorder.alloc_x.size() == 2);
    OA_CHECK(recorder.progress_at_alloc.size() == 2);
    OA_CHECK(recorder.log.size() == 6);
    if (recorder.allocated.size() == 2 && recorder.alloc_x.size() == 2 &&
        recorder.progress_at_alloc.size() == 2 && recorder.log.size() == 6) {
        OA_CHECK(recorder.allocated[0] == &classes.table[0]);
        OA_CHECK(recorder.allocated[1] == &classes.table[4]);
        OA_CHECK(recorder.alloc_x[0] == 64 && recorder.alloc_y[0] == 48);
        OA_CHECK(recorder.alloc_x[1] == 64 && recorder.alloc_y[1] == 48);
        OA_CHECK(recorder.progress_at_alloc[0] == 66);
        OA_CHECK(recorder.progress_at_alloc[1] == 100);
        OA_CHECK(recorder.log[0] == "allocate");
        OA_CHECK(recorder.log[1] == "fill");
        OA_CHECK(recorder.log[2] == "refresh");
        OA_CHECK(recorder.log[3] == "allocate");
        OA_CHECK(recorder.log[4] == "fill");
        OA_CHECK(recorder.log[5] == "refresh");
    }
    OA_CHECK(game->path_setup_percent == 100);
    OA_CHECK(starts.list.count == 10);
}

/// Builds classes as parts, last to first: every grid is allocated in order
/// before any is filled, and each class is filled and then refreshed.
void check_classes_built_as_parts() {
    for (const uint32_t script : {0u, 1u}) {
        auto game = std::make_unique<KingdomsGame>();
        game->map_tiles_x = 64;
        game->map_tiles_y = 48;
        game->mission_script = script;
        Classes classes;
        classes.table[0].name = 1;
        classes.table[4].name = 2;
        StartSamples starts;
        PathShoreList map_objects{};
        Recorder recorder;
        recorder.game = game.get();
        PathGridHooks hooks = all_noop();
        hooks.context = &recorder;
        hooks.allocate_path_grid = on_allocate;
        hooks.fill_path_grid = on_fill;
        hooks.refresh_move_class = on_refresh;
        hooks.parts.run = [](void*, uint32_t parts, oa::base::threads::PartEntry entry, void* job) {
            while (parts > 0)
                entry(job, --parts);
        };
        sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);

        const std::vector<MovementClass*> in_order{&classes.table[0], &classes.table[4]};
        const std::vector<MovementClass*> backwards{&classes.table[4], &classes.table[0]};
        OA_CHECK(recorder.allocated == in_order);
        OA_CHECK(recorder.filled == backwards);
        OA_CHECK(recorder.refreshed == (script == 0 ? backwards : std::vector<MovementClass*>{}));
        OA_CHECK(game->path_setup_percent == 100);
        OA_CHECK(starts.list.count == 10);
    }
}

void check_mission_script_skips_refresh() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 64;
    game->map_tiles_y = 48;
    game->mission_script = 1;
    Classes classes;
    classes.table[31].name = 4;
    StartSamples starts;
    PathShoreList map_objects{};
    Recorder recorder;
    recorder.game = game.get();
    PathGridHooks hooks = all_noop();
    hooks.context = &recorder;
    hooks.allocate_path_grid = on_allocate;
    hooks.fill_path_grid = on_fill;
    hooks.refresh_move_class = on_refresh;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);

    OA_CHECK(recorder.allocated.size() == 1);
    OA_CHECK(recorder.filled.size() == 1);
    OA_CHECK(recorder.refreshed.empty());
    OA_CHECK(recorder.progress_at_alloc.size() == 1);
    if (recorder.allocated.size() == 1 && recorder.progress_at_alloc.size() == 1) {
        OA_CHECK(recorder.allocated[0] == &classes.table[31]);
        OA_CHECK(recorder.progress_at_alloc[0] == 100);
    }
    OA_CHECK(game->path_setup_percent == 100);
}

void check_map_object_samples() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    StartSamples starts;
    std::array<PathShoreSample, 2> map_storage{};
    PathShoreList map_objects{map_storage, 2};
    map_storage[0].live = 1;
    map_storage[0].tile.column = 4;
    map_storage[0].tile.row = 5;
    for (int slot = 0; slot < 24; ++slot) {
        map_storage[0].shores[slot].column = 0xffff;
        map_storage[0].shores[slot].row = 0xffff;
    }
    map_storage[1].live = 0;
    map_storage[1].tile.column = 0x2222;
    map_storage[1].tile.row = 0x3333;

    Recorder recorder;
    recorder.game = game.get();
    recorder.map_objects = &map_objects;
    recorder.relocate_on_slot_4 = true;
    PathGridHooks hooks = all_noop();
    hooks.context = &recorder;
    hooks.shore_slot = on_shore;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);

    OA_CHECK(recorder.shore_slots.size() == 24);
    if (recorder.shore_slots.size() == 24) {
        for (int32_t slot = 0; slot < 24; ++slot) {
            const auto at = static_cast<std::size_t>(slot);
            OA_CHECK(recorder.shore_slots[at] == slot);
            if (slot < 5) {
                OA_CHECK(recorder.shore_columns[at] == 4);
                OA_CHECK(recorder.shore_rows[at] == 5);
            } else {
                OA_CHECK(recorder.shore_columns[at] == 7);
                OA_CHECK(recorder.shore_rows[at] == 6);
            }
        }
    }
    OA_CHECK(map_objects.count == 2);
    OA_CHECK(map_objects.storage.size() == 2);
    if (map_objects.count >= 2 && map_objects.storage.size() >= 2) {
        const PathShoreSample& first = map_objects.storage[0];
        const PathShoreSample& second = map_objects.storage[1];
        for (int slot = 0; slot < 24; ++slot) {
            if ((slot % 2) == 0) {
                OA_CHECK(first.shores[slot].column == static_cast<uint16_t>(slot));
                OA_CHECK(first.shores[slot].row == 0xa000);
            } else {
                OA_CHECK(first.shores[slot].column == 0xffff);
                OA_CHECK(first.shores[slot].row == 0xffff);
            }
        }
        OA_CHECK(first.tile.column == 7);
        OA_CHECK(first.tile.row == 6);
        OA_CHECK(second.live == 0);
        OA_CHECK(second.tile.column == 0x2222);
        OA_CHECK(second.tile.row == 0x3333);
    }
    OA_CHECK(game->path_setup_percent == 100);
}

void check_refresh_live_classes() {
    Classes classes;
    classes.table[0].name = 1;
    classes.table[2].name = 9;
    classes.table[31].name = 3;
    Recorder recorder;
    PathGridHooks hooks;
    hooks.context = &recorder;
    hooks.refresh_move_class = on_refresh;
    sim_refresh_movement_classes(classes.span(), hooks);
    OA_CHECK(recorder.refreshed.size() == 3);
    if (recorder.refreshed.size() == 3) {
        OA_CHECK(recorder.refreshed[0] == &classes.table[0]);
        OA_CHECK(recorder.refreshed[1] == &classes.table[2]);
        OA_CHECK(recorder.refreshed[2] == &classes.table[31]);
    }
    OA_CHECK(recorder.allocated.empty());
    OA_CHECK(recorder.log.size() == 3);
}

void call_unset_start() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.start_position = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_unset_clear() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.clear_sample = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_unset_shore() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.start_position = found_start;
    hooks.shore_slot = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_unset_allocate() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    classes.table[0].name = 1;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.allocate_path_grid = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_unset_fill() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    classes.table[0].name = 1;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.fill_path_grid = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_unset_refresh() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    classes.table[0].name = 1;
    StartSamples starts;
    PathShoreList map_objects{};
    PathGridHooks hooks = all_noop();
    hooks.refresh_move_class = nullptr;
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, hooks);
}

void call_full_start_list() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    StartSamples starts;
    starts.list.count = 10;
    PathShoreList map_objects{};
    sim_build_class_paths(*game, classes.span(), starts.list, map_objects, all_noop());
}

void call_unset_refresh_live() {
    Classes classes;
    classes.table[0].name = 1;
    PathGridHooks hooks = all_noop();
    hooks.refresh_move_class = nullptr;
    sim_refresh_movement_classes(classes.span(), hooks);
}

void expect_named_end(const char* name, void (*call)()) {
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    oa::test::expect_abort(expected, call);
}

void check_unset_hooks_end() {
    expect_named_end("start_position", call_unset_start);
    expect_named_end("clear_sample", call_unset_clear);
    expect_named_end("shore_slot", call_unset_shore);
    expect_named_end("allocate_path_grid", call_unset_allocate);
    expect_named_end("fill_path_grid", call_unset_fill);
    expect_named_end("refresh_move_class", call_unset_refresh);
    expect_named_end("refresh_move_class", call_unset_refresh_live);
}

void check_full_start_list_ends() {
    oa::test::expect_abort("list full: start_samples\n", call_full_start_list);
}

} // namespace

int main() {
    check_sample_heads();
    check_record_layout();
    check_start_samples();
    check_progress_and_grids();
    check_classes_built_as_parts();
    check_mission_script_skips_refresh();
    check_map_object_samples();
    check_refresh_live_classes();
    check_unset_hooks_end();
    check_full_start_list_ends();
    return oa::test::check_exit_status();
}
