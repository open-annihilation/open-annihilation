// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shoreline samples and path grids, against hand-built match state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::movement::PathGridHooks;
using oa::kingdoms::sim::movement::PathSampleList;
using oa::kingdoms::sim::movement::path_move_class_count;
using oa::kingdoms::sim::movement::path_position_bytes;
using oa::kingdoms::sim::movement::path_position_tile_shift;
using oa::kingdoms::sim::movement::path_position_z;
using oa::kingdoms::sim::movement::path_progress_done;
using oa::kingdoms::sim::movement::path_sample_bytes;
using oa::kingdoms::sim::movement::path_sample_header_bytes;
using oa::kingdoms::sim::movement::path_setup_progress;
using oa::kingdoms::sim::movement::path_shore_slots;
using oa::kingdoms::sim::movement::path_start_count;
using oa::kingdoms::sim::movement::prepare_path_grids;
using oa::kingdoms::sim::movement::refresh_live_move_classes;

constexpr uint32_t k_cleared_slot = 0xffffffffu;

[[nodiscard]] uint32_t load_u32(const uint8_t* bytes) {
    uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof value);
    return value;
}

void store_u32(uint8_t* bytes, uint32_t value) {
    std::memcpy(bytes, &value, sizeof value);
}

void clear_like_the_list(uint8_t* sample) {
    sample[0] = 0;
    store_u32(sample + 1, k_cleared_slot);
    for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
        store_u32(
            sample + path_sample_header_bytes + static_cast<std::size_t>(slot) * 4, k_cleared_slot
        );
    }
}

struct Classes {
    std::array<MovementClass, path_move_class_count> table{};

    [[nodiscard]] std::span<MovementClass, path_move_class_count> span() { return table; }
};

struct Recorder {
    KingdomsGame* game = nullptr;
    std::vector<std::string> log;
    uint32_t mission_seen = 0;
    int start_calls = 0;
    int inserts = 0;
    std::vector<int32_t> shore_slots;
    std::vector<uint32_t> shore_tiles;
    std::vector<uint8_t> progress_at_alloc;
    std::vector<int32_t> alloc_x;
    std::vector<int32_t> alloc_y;
    std::vector<MovementClass*> allocated;
    std::vector<MovementClass*> filled;
    std::vector<MovementClass*> refreshed;
    PathSampleList* kept = nullptr;
    uint8_t* relocated = nullptr;
    bool relocate_on_slot_4 = false;
};

int32_t on_start(void* context, uint32_t mission, uint8_t* position, int32_t id) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("start");
    recorder->mission_seen = mission;
    ++recorder->start_calls;
    std::memset(position, 0, path_position_bytes);
    store_u32(position + 4, 0xffffffffu);
    if (id == 3) {
        store_u32(position, 32u << 16);
        store_u32(position + path_position_z, 48u << 16);
        return 1;
    }
    if (id == 7) {
        store_u32(position, 0xfff00000u);
        store_u32(position + path_position_z, 0x00100000u);
        return 0x100;
    }
    store_u32(position, 99u << 16);
    store_u32(position + path_position_z, 99u << 16);
    return 0;
}

void on_clear(void* context, uint8_t* sample) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("clear");
    clear_like_the_list(sample);
}

int32_t on_shore(void* context, const uint8_t* tile, int32_t slot, uint8_t* out) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("shore");
    recorder->shore_slots.push_back(slot);
    const uint32_t packed = load_u32(tile);
    recorder->shore_tiles.push_back(packed);
    if (recorder->relocate_on_slot_4 && slot == 4 && recorder->kept != nullptr &&
        recorder->relocated != nullptr) {
        const auto bytes = static_cast<std::size_t>(recorder->kept->end - recorder->kept->begin);
        std::memcpy(recorder->relocated, recorder->kept->begin, bytes);
        store_u32(recorder->relocated + 1, 0x00060007u);
        recorder->kept->begin = recorder->relocated;
        recorder->kept->end = recorder->relocated + bytes;
    }
    if (packed == 0x00010fffu) {
        if (slot == 0) {
            store_u32(out, 0x0b0b0b0bu);
            return 1;
        }
        return 0;
    }
    if (packed == 0x00030002u) {
        if (slot == 2) {
            store_u32(out, 0x22222222u);
            return 0x100;
        }
        if (slot == 1) {
            store_u32(out, 0x01020304u);
            return 1;
        }
        if (slot == 5) {
            store_u32(out, 0x05060708u);
            return 0x101;
        }
        return 0;
    }
    if (recorder->relocate_on_slot_4 && (slot % 2) == 0) {
        store_u32(out, 0xa0000000u | static_cast<uint32_t>(slot));
        return 1;
    }
    return 0;
}

void on_insert(
    void* context, PathSampleList* list, uint8_t* at, uint32_t count, const uint8_t* sample
) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("insert");
    ++recorder->inserts;
    OA_CHECK(count == 1);
    OA_CHECK(at == list->end);
    OA_CHECK(list->end != nullptr);
    OA_CHECK(list->limit != nullptr);
    if (list->end == nullptr || list->limit == nullptr ||
        list->end + path_sample_bytes > list->limit) {
        return;
    }
    std::memcpy(list->end, sample, path_sample_bytes);
    list->end += path_sample_bytes;
}

void on_allocate(void* context, MovementClass* move_class, int32_t tiles_x, int32_t tiles_y) {
    auto* recorder = static_cast<Recorder*>(context);
    recorder->log.emplace_back("allocate");
    recorder->progress_at_alloc.push_back(path_setup_progress(*recorder->game));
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

PathGridHooks hooks_from(Recorder& recorder) {
    PathGridHooks hooks;
    hooks.context = &recorder;
    hooks.start_position = on_start;
    hooks.clear_sample = on_clear;
    hooks.shore_slot = on_shore;
    hooks.insert_samples = on_insert;
    hooks.allocate_path_grid = on_allocate;
    hooks.fill_path_grid = on_fill;
    hooks.refresh_move_class = on_refresh;
    return hooks;
}

[[nodiscard]] const uint8_t* sample_at(const PathSampleList& list, int index) {
    return list.begin + static_cast<std::size_t>(index) * path_sample_bytes;
}

void check_names() {
    OA_CHECK(oa::kingdoms::sim::movement::path_grids_not_implemented().empty());
}

void check_start_samples() {
    auto game = std::make_unique<KingdomsGame>();
    game->mission = 0x51a7u;
    Classes classes;
    std::array<uint8_t, path_sample_bytes* static_cast<std::size_t>(path_start_count)> storage{};
    PathSampleList starts;
    starts.begin = storage.data();
    starts.end = storage.data();
    starts.limit = storage.data() + storage.size();
    PathSampleList kept;

    Recorder recorder;
    recorder.game = game.get();
    prepare_path_grids(*game, classes.span(), starts, kept, hooks_from(recorder));

    OA_CHECK(recorder.start_calls == path_start_count);
    OA_CHECK(recorder.mission_seen == 0x51a7u);
    OA_CHECK(recorder.inserts == path_start_count);
    OA_CHECK(starts.end - starts.begin == path_start_count * static_cast<int>(path_sample_bytes));
    OA_CHECK(path_setup_progress(*game) == path_progress_done);
    OA_CHECK(recorder.allocated.empty());
    OA_CHECK(recorder.filled.empty());
    OA_CHECK(recorder.refreshed.empty());

    std::vector<std::string> expected;
    for (int32_t id = 0; id < path_start_count; ++id) {
        expected.emplace_back("start");
        expected.emplace_back("clear");
        if (id == 3 || id == 7) {
            for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
                expected.emplace_back("shore");
            }
        }
        expected.emplace_back("insert");
    }
    OA_CHECK(recorder.log == expected);

    for (int index = 0; index < path_start_count; ++index) {
        const uint8_t* sample = sample_at(starts, index);
        if (index != 3 && index != 7) {
            OA_CHECK(sample[0] == 0);
            OA_CHECK(load_u32(sample + 1) == k_cleared_slot);
            OA_CHECK(load_u32(sample + path_sample_header_bytes) == k_cleared_slot);
            continue;
        }
        OA_CHECK(sample[0] == 1);
    }

    const uint8_t* found = sample_at(starts, 3);
    const uint32_t near_tile =
        static_cast<uint32_t>(static_cast<uint16_t>((32u << 16) >> path_position_tile_shift)) |
        (static_cast<uint32_t>(static_cast<uint16_t>((48u << 16) >> path_position_tile_shift))
         << 16);
    OA_CHECK(load_u32(found + 1) == near_tile);
    OA_CHECK(near_tile == 0x00030002u);
    OA_CHECK(load_u32(found + path_sample_header_bytes + 4) == 0x01020304u);
    OA_CHECK(load_u32(found + path_sample_header_bytes + 8) == k_cleared_slot);
    OA_CHECK(load_u32(found + path_sample_header_bytes + 20) == 0x05060708u);
    OA_CHECK(load_u32(found + path_sample_header_bytes) == k_cleared_slot);

    const uint8_t* wrapped = sample_at(starts, 7);
    OA_CHECK(load_u32(wrapped + 1) == 0x00010fffu);
    OA_CHECK(load_u32(wrapped + path_sample_header_bytes) == 0x0b0b0b0bu);
    OA_CHECK(load_u32(wrapped + path_sample_header_bytes + 4) == k_cleared_slot);
}

void check_progress_and_grids() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 64;
    game->map_tiles_y = 48;
    Classes classes;
    classes.table[0].name = 1;
    classes.table[1].name = 0;
    classes.table[4].name = 2;
    PathSampleList starts;
    PathSampleList kept;

    Recorder recorder;
    recorder.game = game.get();
    PathGridHooks hooks = hooks_from(recorder);
    hooks.start_position = nullptr;
    hooks.clear_sample = nullptr;
    hooks.shore_slot = nullptr;
    hooks.insert_samples = nullptr;
    prepare_path_grids(*game, classes.span(), starts, kept, hooks);

    OA_CHECK(recorder.allocated.size() == 2);
    OA_CHECK(recorder.allocated[0] == &classes.table[0]);
    OA_CHECK(recorder.allocated[1] == &classes.table[4]);
    OA_CHECK(recorder.filled == recorder.allocated);
    OA_CHECK(recorder.refreshed == recorder.allocated);
    OA_CHECK(recorder.alloc_x.size() == 2);
    OA_CHECK(recorder.alloc_x[0] == 64 && recorder.alloc_y[0] == 48);
    OA_CHECK(recorder.alloc_x[1] == 64 && recorder.alloc_y[1] == 48);
    OA_CHECK(recorder.progress_at_alloc.size() == 2);
    OA_CHECK(recorder.progress_at_alloc[0] == 66);
    OA_CHECK(recorder.progress_at_alloc[1] == 100);
    OA_CHECK(path_setup_progress(*game) == path_progress_done);
    OA_CHECK(recorder.log.size() == 6);
    OA_CHECK(recorder.log[0] == "allocate");
    OA_CHECK(recorder.log[1] == "fill");
    OA_CHECK(recorder.log[2] == "refresh");
    OA_CHECK(recorder.log[3] == "allocate");
    OA_CHECK(recorder.log[4] == "fill");
    OA_CHECK(recorder.log[5] == "refresh");
}

void check_mission_script_skips_refresh() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 64;
    game->map_tiles_y = 48;
    game->mission_script = 1;
    Classes classes;
    classes.table[31].name = 4;
    PathSampleList starts;
    PathSampleList kept;

    Recorder recorder;
    recorder.game = game.get();
    PathGridHooks hooks = hooks_from(recorder);
    hooks.start_position = nullptr;
    hooks.shore_slot = nullptr;
    hooks.insert_samples = nullptr;
    prepare_path_grids(*game, classes.span(), starts, kept, hooks);

    OA_CHECK(recorder.allocated.size() == 1);
    OA_CHECK(recorder.allocated[0] == &classes.table[31]);
    OA_CHECK(recorder.filled.size() == 1);
    OA_CHECK(recorder.refreshed.empty());
    OA_CHECK(recorder.progress_at_alloc.size() == 1);
    OA_CHECK(recorder.progress_at_alloc[0] == 100);
    OA_CHECK(path_setup_progress(*game) == path_progress_done);
}

void check_kept_samples() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    std::array<uint8_t, path_sample_bytes * 2> original{};
    std::array<uint8_t, path_sample_bytes * 2> moved{};
    original[0] = 1;
    store_u32(original.data() + 1, 0x00050004u);
    for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
        store_u32(
            original.data() + path_sample_header_bytes + static_cast<std::size_t>(slot) * 4,
            0x11111111u
        );
    }
    std::memset(original.data() + path_sample_bytes, 0x22, path_sample_bytes);
    original[path_sample_bytes] = 0;

    PathSampleList starts;
    PathSampleList kept;
    kept.begin = original.data();
    kept.end = original.data() + original.size();
    kept.limit = kept.end;

    Recorder recorder;
    recorder.game = game.get();
    recorder.kept = &kept;
    recorder.relocated = moved.data();
    recorder.relocate_on_slot_4 = true;
    PathGridHooks hooks = hooks_from(recorder);
    hooks.start_position = nullptr;
    hooks.clear_sample = nullptr;
    hooks.insert_samples = nullptr;
    hooks.allocate_path_grid = nullptr;
    hooks.fill_path_grid = nullptr;
    hooks.refresh_move_class = nullptr;
    prepare_path_grids(*game, classes.span(), starts, kept, hooks);

    OA_CHECK(recorder.shore_slots.size() == static_cast<std::size_t>(path_shore_slots));
    for (int32_t slot = 0; slot < path_shore_slots; ++slot) {
        OA_CHECK(recorder.shore_slots[static_cast<std::size_t>(slot)] == slot);
        const uint32_t tile = slot < 5 ? 0x00050004u : 0x00060007u;
        OA_CHECK(recorder.shore_tiles[static_cast<std::size_t>(slot)] == tile);
    }
    OA_CHECK(kept.begin == moved.data());
    OA_CHECK(load_u32(moved.data() + path_sample_header_bytes) == 0xa0000000u);
    OA_CHECK(load_u32(moved.data() + path_sample_header_bytes + 4) == 0x11111111u);
    OA_CHECK(load_u32(moved.data() + path_sample_header_bytes + 8) == 0xa0000002u);
    OA_CHECK(load_u32(moved.data() + path_sample_header_bytes + 16) == 0xa0000004u);
    OA_CHECK(load_u32(original.data() + path_sample_header_bytes + 16) == 0x11111111u);
    OA_CHECK(moved[path_sample_bytes] == 0);
    OA_CHECK(moved[path_sample_bytes + 1] == 0x22);
    OA_CHECK(path_setup_progress(*game) == path_progress_done);
}

void check_refresh_live_classes() {
    Classes classes;
    classes.table[0].name = 1;
    classes.table[2].name = 9;
    classes.table[31].name = 3;
    Recorder recorder;
    refresh_live_move_classes(classes.span(), hooks_from(recorder));
    OA_CHECK(recorder.refreshed.size() == 3);
    OA_CHECK(recorder.refreshed[0] == &classes.table[0]);
    OA_CHECK(recorder.refreshed[1] == &classes.table[2]);
    OA_CHECK(recorder.refreshed[2] == &classes.table[31]);
    OA_CHECK(recorder.allocated.empty());
    OA_CHECK(recorder.log.size() == 3);

    Recorder silent;
    PathGridHooks hooks;
    hooks.context = &silent;
    refresh_live_move_classes(classes.span(), hooks);
    OA_CHECK(silent.refreshed.empty());
}

void check_null_hooks_finish() {
    auto game = std::make_unique<KingdomsGame>();
    Classes classes;
    classes.table[0].name = 1;
    PathSampleList starts;
    PathSampleList kept;
    prepare_path_grids(*game, classes.span(), starts, kept, {});
    OA_CHECK(path_setup_progress(*game) == path_progress_done);
    OA_CHECK(starts.begin == nullptr);
    OA_CHECK(kept.begin == nullptr);
}

} // namespace

int main() {
    check_names();
    check_start_samples();
    check_progress_and_grids();
    check_mission_script_skips_refresh();
    check_kept_samples();
    check_refresh_live_classes();
    check_null_hooks_finish();
    return oa::test::check_exit_status();
}
