// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight disks, free cells, typed fields, and the lists a map load builds,
// against hand-built match state.

#include "oa/kingdoms/sim/map/areas.hpp"

#include "oa/kingdoms/sim/core/effect_slot.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#ifndef _WIN32
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsSight;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::tick::EffectSlot;
using oa::kingdoms::sim::map::AreaEntry;
using oa::kingdoms::sim::map::AreaHooks;
using oa::kingdoms::sim::map::AreaLoadRecord;
using oa::kingdoms::sim::map::AreaRecord;
using oa::kingdoms::sim::map::CellHeightHooks;
using oa::kingdoms::sim::map::KeptPair;
using oa::kingdoms::sim::map::LoadedMapHooks;
using oa::kingdoms::sim::map::LoadedPictures;
using oa::kingdoms::sim::map::MapListHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::PackedPair;
using oa::kingdoms::sim::map::PictureBody;
using oa::kingdoms::sim::map::PictureRow;
using oa::kingdoms::sim::map::SightHooks;
using oa::kingdoms::sim::map::TypedField;
using oa::kingdoms::sim::map::TypedInput;
using oa::kingdoms::sim::map::area_entry_limit;
using oa::kingdoms::sim::map::area_not_implemented;
using oa::kingdoms::sim::map::area_pair_limit;
using oa::kingdoms::sim::map::area_record_bytes;
using oa::kingdoms::sim::map::area_record_limit;
using oa::kingdoms::sim::map::clamp_height_above_sea;
using oa::kingdoms::sim::map::decode_typed_fields;
using oa::kingdoms::sim::map::find_free_cell;
using oa::kingdoms::sim::map::find_record_by_name;
using oa::kingdoms::sim::map::is_space;
using oa::kingdoms::sim::map::load_areas;
using oa::kingdoms::sim::map::map_name_limit;
using oa::kingdoms::sim::map::member_slot_count;
using oa::kingdoms::sim::map::open_first_listed_map;
using oa::kingdoms::sim::map::refresh_sight_disk;
using oa::kingdoms::sim::map::release_loaded_maps;
using oa::kingdoms::sim::map::release_member_buffers;
using oa::kingdoms::sim::map::seat_note_limit;
using oa::kingdoms::sim::map::seat_record_limit;
using oa::kingdoms::sim::map::stamp_sight_disk;

constexpr int32_t kept_pair_cap = 32;
constexpr int32_t area_cap = 32;
constexpr int32_t entry_cap = 16;
constexpr int32_t seat_cap = 10;
constexpr int32_t note_cap = 256;
constexpr int32_t name_cap = 256;
constexpr int32_t slot_cap = 10;

#ifndef _WIN32
template <class Fn>
[[nodiscard]] bool died(Fn&& fn) {
    const pid_t pid = fork();
    if (pid < 0) {
        return false;
    }
    if (pid == 0) {
        if (std::freopen("/dev/null", "w", stderr) == nullptr) {
            std::_Exit(1);
        }
        fn();
        std::_Exit(0);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        return false;
    }
    return WIFSIGNALED(status) != 0;
}

template <class Fn>
void expect_end(const char* expected, Fn&& fn) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            fn();
        }
        std::_Exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#else
// Windows has no fork: the checks that a call ends the program run on the other systems.
template <class Fn>
[[nodiscard]] bool died(Fn&&) {
    return true;
}

template <class Fn>
void expect_end(const char*, Fn&&) {
}
#endif

void put_name(AreaRecord& record, const char* text) {
    std::memset(record.name, 0, sizeof record.name);
    std::memcpy(record.name, text, std::strlen(text));
}

void check_space_and_names() {
    const char space[] = " ";
    const char letter[] = "A";
    const char empty[] = "";
    const char tab[] = "\t";
    const char line[] = "\n";
    OA_CHECK(is_space(space) == 1);
    OA_CHECK(is_space(letter) == 0);
    OA_CHECK(is_space(empty) == 0);
    OA_CHECK(is_space(tab) == 0);
    OA_CHECK(is_space(line) == 0);

    AreaRecord records[4]{};
    put_name(records[0], "alpha");
    put_name(records[1], "alpha");
    put_name(records[2], "Beta");
    put_name(records[3], "");
    OA_CHECK(find_record_by_name(records, 4, "ALPHA") == 0);
    OA_CHECK(find_record_by_name(records, 4, "beta") == 2);
    OA_CHECK(find_record_by_name(records, 4, "") == 3);
    OA_CHECK(find_record_by_name(records, 4, "beta!") == -1);
    OA_CHECK(find_record_by_name(records, 4, "bet") == -1);
    OA_CHECK(find_record_by_name(nullptr, 4, "alpha") == -1);
    OA_CHECK(find_record_by_name(records, 0, "alpha") == -1);
    OA_CHECK(find_record_by_name(records, -1, "alpha") == -1);

    AreaRecord folded[2]{};
    put_name(folded[0], "Z");
    put_name(folded[1], "@");
    OA_CHECK(find_record_by_name(folded, 1, "z") == 0);
    OA_CHECK(find_record_by_name(folded + 1, 1, "`") == -1);
}

struct DiskWorld {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsPlayer player{};
    KingdomsMatchSettings settings{};
    KingdomsSight sight{};
    std::vector<uint8_t> los;
    std::vector<uint16_t> words;
    std::vector<uint8_t> heights;
    EffectSlot effect{};
    int effect_calls = 0;

    DiskWorld(int32_t tiles_x, int32_t tiles_y, int32_t columns, int32_t rows, int32_t pitch) {
        game->map_tiles_x = tiles_x;
        game->map_tiles_y = tiles_y;
        game->height_columns = columns;
        game->height_rows = rows;
        game->periodic_seat = 4;
        player.index = 1;
        player.los_pitch = pitch;
        los.assign(static_cast<std::size_t>(pitch * tiles_y), 0);
        const int32_t half_x = tiles_x / 2;
        const int32_t half_y = tiles_y / 2;
        words.assign(static_cast<std::size_t>(half_x * half_y), 0);
        heights.assign(static_cast<std::size_t>(columns * rows * 2), 0);
    }
};

EffectSlot* effect_object(void* context) {
    auto* world = static_cast<DiskWorld*>(context);
    ++world->effect_calls;
    return &world->effect;
}

SightHooks sight_hooks(DiskWorld& world) {
    SightHooks hooks{};
    hooks.context = &world;
    hooks.effect_object = effect_object;
    return hooks;
}

void stamp(DiskWorld& world, uint8_t apply, uint8_t mark) {
    stamp_sight_disk(
        world.sight,
        world.player,
        world.los.data(),
        *world.game,
        world.words.data(),
        world.heights.data(),
        apply,
        mark,
        sight_hooks(world)
    );
}

void refresh(DiskWorld& world) {
    refresh_sight_disk(
        world.sight,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.words.data(),
        world.heights.data(),
        sight_hooks(world)
    );
}

void check_stamp_and_refresh() {
    DiskWorld world(8, 8, 8, 8, 8);
    world.sight.live = 0;
    world.sight.cell_x = 2;
    world.sight.cell_z = 2;
    stamp(world, 0, 1);
    OA_CHECK(world.sight.live == 0);
    OA_CHECK(world.los[0] == 0);
    OA_CHECK(world.effect_calls == 0);

    world.sight.live = 1;
    stamp(world, 7, 1);
    OA_CHECK(world.sight.live == 1);
    OA_CHECK(world.los[2 + 2 * 8] == 0);

    world.sight.live = 0;
    world.sight.sight_distance = 32;
    world.sight.extent = 1;
    world.sight.height = 2;
    stamp(world, 1, 1);
    OA_CHECK(world.sight.live == 1);
    OA_CHECK(world.los[2 + 2 * 8] == 1);
    OA_CHECK(world.los[0 + 2 * 8] == 1);
    OA_CHECK(world.words[2 + 2 * 4] == 2);
    OA_CHECK(world.words[0 + 2 * 4] == 2);
    OA_CHECK(world.effect_calls == 0);

    world.los[0 + 2 * 8] = 0;
    world.words[0 + 2 * 4] = 0;
    world.sight.height = 1;
    world.sight.live = 0;
    stamp(world, 1, 0);
    OA_CHECK(world.los[0 + 2 * 8] == 0);
    OA_CHECK(world.words[0 + 2 * 4] == 0);

    world.sight.live = 0;
    world.sight.height = 0;
    std::fill(world.los.begin(), world.los.end(), uint8_t{0});
    std::fill(world.words.begin(), world.words.end(), uint16_t{0});
    stamp(world, 1, 1);
    OA_CHECK(world.los[3 + 3 * 8] == 1);
    OA_CHECK(world.los[0 + 2 * 8] == 0);

    world.player.index = 16;
    world.sight.live = 0;
    world.sight.height = 2;
    world.los[2 + 2 * 8] = 0;
    world.words[2 + 2 * 4] = 0;
    stamp(world, 1, 1);
    OA_CHECK(world.words[2 + 2 * 4] == 0);
    OA_CHECK(world.los[2 + 2 * 8] == 1);

    world.player.index = 4;
    world.game->periodic_seat = 4;
    world.sight.live = 1;
    world.los[2 + 2 * 8] = 0;
    stamp(world, 0, 0);
    OA_CHECK(world.sight.live == 0);
    OA_CHECK(world.los[2 + 2 * 8] == 255);
    OA_CHECK(world.effect_calls == 1);
    OA_CHECK(world.effect.mark == 1);
    OA_CHECK(world.effect.panel.camera_height == 0);

    world.sight.cell_x = 100;
    world.sight.cell_z = 100;
    world.sight.live = 0;
    world.sight.sight_distance = 0;
    const uint8_t before = world.los[0];
    stamp(world, 1, 1);
    OA_CHECK(world.sight.live == 1);
    OA_CHECK(world.los[0] == before);

    world.sight = {};
    world.sight.pos_copy[0] = 32 << 16;
    world.sight.pos_copy[1] = 10 << 16;
    world.sight.pos_copy[2] = 32 << 16;
    world.sight.cell_x = 1;
    world.sight.cell_z = 1;
    world.sight.height = 15;
    world.sight.extent = 0;
    std::fill(world.los.begin(), world.los.end(), uint8_t{0});
    std::fill(world.words.begin(), world.words.end(), uint16_t{0});
    world.effect_calls = 0;
    world.player.index = 0;
    world.game->periodic_seat = 9;
    refresh(world);
    OA_CHECK(world.sight.cell_x == 1);
    OA_CHECK(world.sight.height == 15);
    OA_CHECK(world.los[1 + 8] == 0);

    world.sight.height = 16;
    world.settings.mapping_on = 1;
    refresh(world);
    OA_CHECK(world.sight.cell_x == 1);
    OA_CHECK(world.sight.cell_z == 1);
    OA_CHECK(world.sight.height == 10);
    OA_CHECK(world.los[1 + 8] == 1);
    OA_CHECK(world.words[1 + 4] == 1);

    std::fill(world.los.begin(), world.los.end(), uint8_t{0});
    std::fill(world.words.begin(), world.words.end(), uint16_t{0});
    world.sight.pos_copy[0] = static_cast<int32_t>(0xffff0000u);
    world.sight.cell_x = 3;
    world.sight.height = 0;
    world.settings.mapping_on = 0;
    refresh(world);
    OA_CHECK(world.sight.cell_x == 0);
    OA_CHECK(world.los[0] == 0);

    world.sight.pos_copy[0] = static_cast<int32_t>(0xffe00000u);
    world.sight.cell_x = 0;
    world.sight.cell_z = 1;
    world.sight.height = 0;
    world.sight.live = 0;
    refresh(world);
    OA_CHECK(world.sight.cell_x == -1);
    OA_CHECK(world.los[0] == 0);

    // A live disk moves with line of sight off: the old cell clears and
    // the new cell stamps.
    DiskWorld moved(8, 8, 8, 8, 8);
    moved.sight.cell_x = 1;
    moved.sight.cell_z = 1;
    moved.sight.live = 1;
    moved.sight.sight_distance = 0;
    moved.sight.extent = 1;
    moved.sight.height = 2;
    moved.sight.pos_copy[0] = 64 << 16;
    moved.sight.pos_copy[1] = 1 << 16;
    moved.sight.pos_copy[2] = 32 << 16;
    moved.player.index = 0;
    moved.game->periodic_seat = 9;
    moved.los[1 + 8] = 1;
    refresh(moved);
    OA_CHECK(moved.sight.cell_x == 2 && moved.sight.live == 1);
    OA_CHECK(moved.los[1 + 8] == 0);
    OA_CHECK(moved.los[2 + 8] == 1);

    // Past the height grid in either axis the moved disk is taken off
    // and not stamped again.
    DiskWorld past_row(8, 8, 8, 8, 8);
    past_row.sight.cell_x = 1;
    past_row.sight.cell_z = 1;
    past_row.sight.live = 1;
    past_row.sight.sight_distance = 32;
    past_row.sight.extent = 1;
    past_row.sight.height = 2;
    past_row.sight.pos_copy[0] = 32 << 16;
    past_row.sight.pos_copy[1] = 1 << 16;
    past_row.sight.pos_copy[2] = 256 << 16;
    past_row.player.index = 0;
    past_row.game->periodic_seat = 9;
    refresh(past_row);
    OA_CHECK(past_row.sight.cell_z == 8 && past_row.sight.live == 0);

    DiskWorld past_column(8, 8, 8, 8, 8);
    past_column.sight.cell_x = 1;
    past_column.sight.cell_z = 1;
    past_column.sight.live = 1;
    past_column.sight.sight_distance = 32;
    past_column.sight.extent = 1;
    past_column.sight.height = 2;
    past_column.sight.pos_copy[0] = 256 << 16;
    past_column.sight.pos_copy[1] = 1 << 16;
    past_column.sight.pos_copy[2] = 32 << 16;
    past_column.player.index = 0;
    past_column.game->periodic_seat = 9;
    refresh(past_column);
    OA_CHECK(past_column.sight.cell_x == 8 && past_column.sight.live == 0);
}

void check_stamp_edges() {
    DiskWorld live(8, 8, 8, 8, 8);
    live.sight.cell_x = 100;
    live.sight.cell_z = 100;
    live.sight.live = 0;
    live.sight.sight_distance = 0;
    stamp(live, 7, 0);
    OA_CHECK(live.sight.live == 7);

    DiskWorld mark(8, 8, 8, 8, 8);
    mark.player.index = 1;
    mark.sight.cell_x = 2;
    mark.sight.cell_z = 2;
    mark.sight.sight_distance = 32;
    mark.sight.extent = 1;
    mark.sight.height = 2;
    stamp(mark, 1, 2);
    OA_CHECK(mark.words[2 + 2 * 4] == 2);

    DiskWorld drop(8, 8, 8, 8, 8);
    drop.sight.cell_x = 2;
    drop.sight.cell_z = 2;
    drop.sight.sight_distance = 32;
    drop.sight.extent = 0;
    drop.sight.height = 0;
    stamp(drop, 1, 0);
    OA_CHECK(drop.los[2] == 1);

    DiskWorld bytes(8, 8, 8, 8, 8);
    bytes.sight.cell_x = 2;
    bytes.sight.cell_z = 2;
    bytes.sight.sight_distance = 32;
    bytes.sight.extent = 1;
    bytes.sight.height = 2;
    bytes.heights[4] = 3;
    bytes.heights[5] = 0;
    stamp(bytes, 1, 0);
    OA_CHECK(bytes.los[2] == 1);

    DiskWorld edge(8, 8, 8, 8, 8);
    edge.sight.cell_x = 3;
    edge.sight.cell_z = 3;
    edge.sight.sight_distance = 16;
    edge.sight.extent = 1;
    edge.sight.height = 2;
    stamp(edge, 1, 0);
    OA_CHECK(edge.los[3 + 3 * 8] == 1);
    OA_CHECK(edge.los[4 + 3 * 8] == 0);
    OA_CHECK(edge.los[3 + 4 * 8] == 0);

    DiskWorld origin(8, 8, 8, 8, 8);
    origin.sight.cell_x = 0;
    origin.sight.cell_z = 0;
    origin.sight.sight_distance = 0;
    stamp(origin, 1, 0);
    OA_CHECK(origin.los[0] == 1);

    DiskWorld square(8, 16, 16, 16, 8);
    square.sight.cell_x = 1;
    square.sight.cell_z = 6;
    square.sight.sight_distance = 16;
    square.sight.extent = 1;
    square.sight.height = 2;
    stamp(square, 1, 0);
    OA_CHECK(square.los[1 + 6 * 8] == 1);

    DiskWorld pitch(8, 8, 8, 8, 10);
    pitch.sight.cell_x = 1;
    pitch.sight.cell_z = 1;
    pitch.sight.sight_distance = 16;
    pitch.sight.extent = 1;
    pitch.sight.height = 2;
    stamp(pitch, 1, 0);
    OA_CHECK(pitch.los[1 + 1 * 10] == 1);
    OA_CHECK(pitch.los[1 + 1 * 4] == 0);

    DiskWorld wide(8, 8, 10, 8, 8);
    wide.sight.cell_x = 1;
    wide.sight.cell_z = 1;
    wide.sight.sight_distance = 32;
    wide.sight.extent = 1;
    wide.sight.height = 2;
    wide.heights[62] = 0;
    wide.heights[63] = 0;
    wide.heights[26] = 255;
    wide.heights[27] = 255;
    // One column left of cell (1, 3). A drop from that pair must not cover the cell.
    wide.heights[58] = 255;
    wide.heights[59] = 255;
    stamp(wide, 1, 0);
    OA_CHECK(wide.los[1 + 3 * 8] == 1);

    DiskWorld quotient(22, 22, 22, 22, 22);
    quotient.sight.cell_x = 5;
    quotient.sight.cell_z = 5;
    quotient.sight.sight_distance = 80;
    quotient.sight.extent = 3;
    quotient.sight.height = 6;
    stamp(quotient, 1, 0);
    OA_CHECK(quotient.los[5 + 5 * 22] == 1);
    OA_CHECK(quotient.los[10 + 5 * 22] == 0);

    DiskWorld scaled(22, 22, 22, 22, 22);
    scaled.sight.cell_x = 5;
    scaled.sight.cell_z = 5;
    scaled.sight.sight_distance = 80;
    scaled.sight.extent = 3;
    scaled.sight.height = 5;
    stamp(scaled, 1, 0);
    OA_CHECK(scaled.los[6 + 9 * 22] == 1);
}

void check_refresh_edges() {
    DiskWorld clear_on(8, 8, 8, 8, 8);
    clear_on.sight.cell_x = 1;
    clear_on.sight.cell_z = 1;
    clear_on.sight.height = 0;
    clear_on.sight.live = 0;
    clear_on.sight.pos_copy[0] = 64 << 16;
    clear_on.sight.pos_copy[2] = 32 << 16;
    clear_on.settings.los_on = 1;
    clear_on.los[1 + 8] = 5;
    refresh(clear_on);
    // A dead disk asked to clear returns before any byte changes, so the old
    // cell stays. The new cell is painted.
    OA_CHECK(clear_on.los[1 + 8] == 5);
    OA_CHECK(clear_on.los[2 + 8] == 1);
    OA_CHECK(clear_on.sight.live == 1);
    OA_CHECK(clear_on.sight.cell_x == 2);

    DiskWorld clear_off(8, 8, 8, 8, 8);
    clear_off.sight.cell_x = 1;
    clear_off.sight.cell_z = 1;
    clear_off.sight.height = 0;
    clear_off.sight.live = 1;
    clear_off.sight.pos_copy[0] = 64 << 16;
    clear_off.sight.pos_copy[2] = 32 << 16;
    clear_off.settings.los_on = 0;
    clear_off.los[1 + 8] = 5;
    refresh(clear_off);
    OA_CHECK(clear_off.los[1 + 8] == 4);

    DiskWorld only_z(8, 8, 8, 8, 8);
    only_z.sight.cell_x = 1;
    only_z.sight.cell_z = 1;
    only_z.sight.height = 0;
    only_z.sight.pos_copy[0] = 32 << 16;
    only_z.sight.pos_copy[2] = 64 << 16;
    refresh(only_z);
    OA_CHECK(only_z.sight.cell_x == 1);
    OA_CHECK(only_z.sight.cell_z == 2);

    DiskWorld extent(8, 8, 8, 8, 8);
    extent.sight.cell_x = 1;
    extent.sight.cell_z = 1;
    extent.sight.height = 0;
    extent.sight.extent = 3;
    extent.sight.pos_copy[0] = 32 << 16;
    extent.sight.pos_copy[1] = 10 << 16;
    extent.sight.pos_copy[2] = 32 << 16;
    refresh(extent);
    OA_CHECK(extent.sight.height == 13);

    DiskWorld neg_z(8, 8, 8, 8, 8);
    neg_z.sight.cell_x = 1;
    neg_z.sight.cell_z = 5;
    neg_z.sight.height = 0;
    neg_z.sight.pos_copy[0] = 32 << 16;
    neg_z.sight.pos_copy[2] = -33 << 16;
    refresh(neg_z);
    OA_CHECK(neg_z.sight.cell_z == -1);

    DiskWorld rows(20, 20, 8, 4, 8);
    rows.sight.cell_x = 0;
    rows.sight.cell_z = 0;
    rows.sight.height = 0;
    rows.sight.sight_distance = 64;
    rows.sight.pos_copy[0] = 32 << 16;
    rows.sight.pos_copy[2] = 160 << 16;
    refresh(rows);
    OA_CHECK(rows.sight.cell_z == 5);
    OA_CHECK(rows.los[1 + 5 * 8] == 0);

    DiskWorld negative(40, 40, 8, 8, 8);
    negative.sight.cell_x = 0;
    negative.sight.cell_z = 1;
    negative.sight.height = 0;
    negative.sight.sight_distance = 320;
    negative.sight.pos_copy[0] = -32 << 16;
    negative.sight.pos_copy[2] = 32 << 16;
    refresh(negative);
    OA_CHECK(negative.sight.cell_x == -1);
    OA_CHECK(negative.los[0 + 1 * 8] == 0);

    // The new column equals the height grid's column count, so it is not painted.
    DiskWorld column(16, 16, 2, 8, 8);
    column.sight.cell_x = 0;
    column.sight.cell_z = 1;
    column.sight.pos_copy[0] = 64 << 16;
    column.sight.pos_copy[2] = 0;
    refresh(column);
    OA_CHECK(column.sight.cell_x == 2);
    OA_CHECK(column.los[2] == 0);
}

void check_clamp() {
    DiskWorld world(8, 8, 8, 8, 8);
    auto unit = std::make_unique<KingdomsUnit>();
    unit->pos_x = 64 << 16;
    unit->pos_y = 0;
    unit->pos_z = 96 << 16;
    unit->sight.cell_x = 2;
    unit->sight.cell_z = 3;
    unit->sight.height = 3;
    world.game->sea_level = 2;
    clamp_height_above_sea(
        *unit,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.words.data(),
        world.heights.data(),
        sight_hooks(world)
    );
    OA_CHECK(unit->pos_y == 0);
    OA_CHECK(unit->pos_x == (64 << 16));
    OA_CHECK(unit->pos_z == (96 << 16));
    OA_CHECK(unit->sight.pos_copy[0] == (64 << 16));
    OA_CHECK(unit->sight.pos_copy[1] == 0x30000);
    OA_CHECK(unit->sight.pos_copy[2] == (96 << 16));
    OA_CHECK(unit->sight.cell_x == 2);
}

struct PlotWorld {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::unique_ptr<KingdomsUnitDef> def = std::make_unique<KingdomsUnitDef>();
    std::vector<MapPlot> plots;
    std::vector<KingdomsUnit> units;
    int heights = 0;

    PlotWorld() {
        game->map_tiles_x = 4;
        game->map_tiles_y = 2;
        plots.assign(8, {});
        units.resize(3);
    }
};

uint8_t footprint_height(void* context, const KingdomsUnitDef*, uint32_t) {
    auto* world = static_cast<PlotWorld*>(context);
    ++world->heights;
    return 7;
}

void check_free_cell() {
    PlotWorld world;
    CellHeightHooks hooks{};
    hooks.context = &world;
    hooks.footprint_height = footprint_height;
    int32_t x = 5;
    int32_t y = 5;
    int32_t z = 5;
    find_free_cell(
        x,
        y,
        z,
        nullptr,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0 && y == 0 && z == 0);
    x = 5;
    find_free_cell(x, y, z, nullptr, nullptr, *world.game, nullptr, nullptr, 0, hooks);
    AreaRecord window{};
    find_free_cell(
        x, y, z, &window, nullptr, *world.game, world.plots.data(), world.units.data(), 3, hooks
    );
    OA_CHECK(x == 0 && y == 0 && z == 0);

    window.x0 = 0;
    window.z0 = 0;
    window.x1 = 1;
    window.z1 = 0;
    world.plots[0].ground_unit = 1;
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    world.def->bmcode = 1;
    world.def->footprint_x = 0;
    world.def->footprint_z = 0;
    find_free_cell(
        x,
        y,
        z,
        &window,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0x100000 && y == 0 && z == 0);
    OA_CHECK(world.heights == 0);

    world.units[1].flags = 0;
    find_free_cell(
        x,
        y,
        z,
        &window,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0 && y == 0 && z == 0);
    OA_CHECK(world.heights == 0);

    world.plots[0].ground_unit = 0;
    world.def->bmcode = 0;
    find_free_cell(
        x,
        y,
        z,
        &window,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0 && y == 0x70000 && z == 0);
    OA_CHECK(world.heights == 1);

    window.x0 = 0;
    window.x1 = 2;
    window.z0 = 0;
    window.z1 = 0;
    world.def->bmcode = 1;
    for (MapPlot& plot : world.plots) {
        plot.ground_unit = 1;
    }
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    find_free_cell(
        x,
        y,
        z,
        &window,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0x100000 && y == 0 && z == 0);
    OA_CHECK(world.heights == 1);

    world.game->map_tiles_x = 40000;
    world.game->map_tiles_y = 1;
    window.x0 = 40000;
    window.x1 = 40000;
    window.z0 = 0;
    window.z1 = 0;
    find_free_cell(x, y, z, &window, world.def.get(), *world.game, nullptr, nullptr, 0, hooks);
    OA_CHECK(x == -1006632960 && y == 0 && z == 0);
    OA_CHECK(world.heights == 1);

    // The far edge wraps, so the search goes straight to the centre.
    world.game->map_tiles_x = 4;
    world.game->map_tiles_y = 2;
    window.x0 = 1;
    window.z0 = 1;
    window.x1 = static_cast<int32_t>(0x80000000u);
    window.z1 = static_cast<int32_t>(0x80000000u);
    find_free_cell(
        x,
        y,
        z,
        &window,
        world.def.get(),
        *world.game,
        world.plots.data(),
        world.units.data(),
        3,
        hooks
    );
    OA_CHECK(x == 0 && y == 0 && z == 0);
    OA_CHECK(world.heights == 1);

#ifndef _WIN32
    // The first row is already past the last, so the centre is written and the missing height ends
    // the program. The shared words are that centre: x 0x300000, y 0, z 0x400000.
    auto* pos = static_cast<int32_t*>(mmap(
        nullptr, sizeof(int32_t) * 3, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0
    ));
    OA_CHECK(pos != MAP_FAILED);
    if (pos == MAP_FAILED) {
        return;
    }
    pos[0] = 1;
    pos[1] = 1;
    pos[2] = 1;
    auto centre_game = std::make_unique<KingdomsGame>();
    centre_game->map_tiles_x = 8;
    centre_game->map_tiles_y = 8;
    auto centre_def = std::make_unique<KingdomsUnitDef>();
    centre_def->footprint_x = 0;
    centre_def->footprint_z = 0;
    AreaRecord centre{};
    centre.x0 = 1;
    centre.x1 = 5;
    centre.z0 = 5;
    centre.z1 = 3;
    OA_CHECK(died([&] {
        find_free_cell(
            pos[0], pos[1], pos[2], &centre, centre_def.get(), *centre_game, nullptr, nullptr, 0, {}
        );
    }));
    OA_CHECK(pos[0] == 0x00300000);
    OA_CHECK(pos[1] == 0);
    OA_CHECK(pos[2] == 0x00400000);
    munmap(pos, sizeof(int32_t) * 3);
#endif
}

void put_text(TypedInput& in, int offset, const char* text) {
    std::memcpy(reinterpret_cast<char*>(&in) + offset, text, std::strlen(text) + 1);
}

uint32_t unit_type(void*, const char*) {
    return 0x12345u;
}

void check_decode() {
    AreaRecord records[2]{};
    put_name(records[0], "alpha");
    put_name(records[1], "Beta");
    AreaHooks hooks{};
    hooks.find_unit_type = unit_type;
    TypedField out{};

    TypedInput in{};
    in.type = 0;
    put_text(in, 4, "  -2");
    put_text(in, 0x44, "+12");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 0);
    OA_CHECK(out.first == -2);
    OA_CHECK(out.second == 12);
    OA_CHECK(out.mark == 0);
    OA_CHECK(out.name_index == 0);

    in = {};
    in.type = 1;
    put_text(in, 4, "  -2");
    put_text(in, 0x44, "+12");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 1);
    OA_CHECK(out.first == -2);
    OA_CHECK(out.second == 12);

    in = {};
    in.type = 2;
    reinterpret_cast<uint8_t*>(&in)[4] = 7;
    put_text(in, 0x44, "5");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.mark == 7);
    OA_CHECK(out.first == 5);
    OA_CHECK(out.second == 0);

    in = {};
    in.type = 4;
    put_text(in, 4, "9");
    reinterpret_cast<uint8_t*>(&in)[0x44] = 3;
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 9);
    OA_CHECK(out.mark == 3);

    in = {};
    in.type = 5;
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 5);
    OA_CHECK(out.first == 0);
    OA_CHECK(out.type_word == 0);

    in = {};
    in.type = 8;
    put_text(in, 4, "soldier");
    put_text(in, 0x44, "beta");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type_word == 0x2345);
    OA_CHECK(out.name_index == 1);

    in = {};
    in.type = 10;
    put_text(in, 4, "soldier");
    put_text(in, 0x44, "6");
    put_text(in, 0x84, "beta");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type_word == 0x2345);
    OA_CHECK(out.first == 6);
    OA_CHECK(out.name_index == 1);

    in = {};
    in.type = 11;
    put_text(in, 4, "soldier");
    put_text(in, 0x44, "6");
    put_text(in, 0x84, "alpha");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 11);
    OA_CHECK(out.first == 6);
    OA_CHECK(out.name_index == 0);

    in = {};
    in.type = 12;
    put_text(in, 4, "15");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 12);
    OA_CHECK(out.first == 0);

    in = {};
    in.type = 0xd;
    put_text(in, 4, "All Players");
    put_text(in, 0x44, "Gate");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == -1);
    OA_CHECK(std::strcmp(out.text, "Gate") == 0);
    OA_CHECK(out.type_word == 0);

    in = {};
    in.type = 0xd;
    put_text(in, 4, "All PlayersX");
    put_text(in, 0x44, "Gate");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == -1);
    OA_CHECK(std::strcmp(out.text, "Gate") == 0);

    in = {};
    in.type = 0xd;
    put_text(in, 4, "Player 4");
    put_text(in, 0x44, "Gate");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 3);

    in = {};
    in.type = 0xd;
    put_text(in, 4, "Player 12");
    put_text(in, 0x44, "Gate");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 11);

    in = {};
    in.type = 0xd;
    put_text(in, 4, "ABCDEF25");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 4);

    std::string spill(66, 'A');
    in = {};
    in.type = 0xd;
    put_text(in, 4, "none");
    put_text(in, 0x44, spill.c_str());
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type_word == 0x4141);

    in = {};
    in.type = 0xf;
    put_text(in, 4, "soldier");
    put_text(in, 0x44, "alpha");
    put_text(in, 0x84, "BETA");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.name_index == 0);
    OA_CHECK(out.name_index_b == 1);
    OA_CHECK(out.type_word == 0x2345);

    in = {};
    in.type = 0x11;
    put_text(in, 4, "15");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 0x11);
    OA_CHECK(out.first == 15);
    OA_CHECK(out.second == 0);

    in = {};
    in.type = 0x12;
    put_text(in, 4, "15");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 15);
    OA_CHECK(out.second == 0);

    in = {};
    in.type = 0x14;
    put_text(in, 4, "15");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 0x14);
    OA_CHECK(out.first == 0);

    in = {};
    in.type = 256;
    put_text(in, 4, "8");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type == 256);
    OA_CHECK(out.first == 0);

    in = {};
    in.type = 0x19;
    put_text(in, 4, "All Players");
    put_text(in, 0x44, "Gate");
    reinterpret_cast<uint8_t*>(&in)[0x84] = 6;
    put_text(in, 0xc4, "West");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == -1);
    OA_CHECK(out.mark == 6);
    OA_CHECK(std::strcmp(out.text, "Gate %d West") == 0);
}

struct NameList {
    std::vector<std::string> calls;
    const char* first[4] = {"a.map", "b.map", nullptr, nullptr};
    const char* second[4] = {"c.kmp", "d.kmp", nullptr, nullptr};
    int32_t first_count = 2;
    int32_t second_count = 2;
    int32_t capacity = -1;
};

void list_names(
    void* context,
    const char** first,
    int32_t* first_count,
    const char** second,
    int32_t* second_count,
    int32_t capacity
) {
    auto* list = static_cast<NameList*>(context);
    list->capacity = capacity;
    list->calls.emplace_back("list");
    const int32_t first_n = list->first_count < capacity ? list->first_count : capacity;
    for (int32_t index = 0; index < first_n && index < 4; ++index) {
        first[index] = list->first[index];
    }
    const int32_t second_room = list->second_count < capacity ? list->second_count : capacity;
    for (int32_t index = 0; index < second_room; ++index) {
        second[index] = index < 4 && list->second[index] != nullptr ? list->second[index] : "m.kmp";
    }
    *first_count = list->first_count;
    *second_count = list->second_count;
}

void open_name(void* context, const char* name) {
    auto* list = static_cast<NameList*>(context);
    list->calls.emplace_back(std::string("open:") + name);
}

void release_name(void* context, const char** slot) {
    auto* list = static_cast<NameList*>(context);
    list->calls.emplace_back(std::string("drop:") + *slot);
}

void check_map_list() {
    NameList list;
    MapListHooks hooks{};
    hooks.context = &list;
    hooks.list_map_files = list_names;
    hooks.open_listed_map = open_name;
    hooks.release_shared_text = release_name;
    open_first_listed_map(hooks);
    OA_CHECK(list.capacity == 256);
    OA_CHECK(list.calls.size() == 6);
    OA_CHECK(list.calls[0] == "list");
    OA_CHECK(list.calls[1] == "open:c.kmp");
    OA_CHECK(list.calls[2] == "drop:c.kmp");
    OA_CHECK(list.calls[3] == "drop:d.kmp");
    OA_CHECK(list.calls[4] == "drop:a.map");
    OA_CHECK(list.calls[5] == "drop:b.map");

    list.second_count = 0;
    OA_CHECK(died([&] { open_first_listed_map(hooks); }));
    list.second_count = name_cap + 1;
    OA_CHECK(died([&] { open_first_listed_map(hooks); }));
    list.second_count = name_cap;
    for (int32_t index = 0; index < 4; ++index) {
        list.second[index] = "m.kmp";
    }
    list.calls.clear();
    open_first_listed_map(hooks);
    OA_CHECK(list.calls[1] == "open:m.kmp");
}

void check_member_release() {
    AreaLoadRecord record{};
    record.head.areas.tag = 9;
    record.areas[0].name[0] = 'Z';
    record.area_count = 3;
    record.head.areas.words.begin = 4;
    record.head.areas.words.end = 41;
    record.head.areas.words.cap = 42;
    record.head.nines.words.begin = 5;
    record.head.nines.words.end = 51;
    record.head.nines.words.cap = 52;
    record.head.notes.words.begin = 6;
    record.head.notes.words.end = 61;
    record.head.notes.words.cap = 62;
    record.head.pairs.words.end = 71;
    record.head.pairs.words.cap = 72;
    record.notes[0].code = 0x73;
    record.note_count = 1;
    for (int32_t index = 0; index < 10; ++index) {
        record.head.slots[index].tag = static_cast<uint8_t>(index + 1);
        record.head.slots[index].tag_b = static_cast<uint8_t>(index + 11);
        record.head.slots[index].first.begin = 20 + index;
        record.head.slots[index].first.end = 30 + index;
        record.head.slots[index].first.cap = 31 + index;
        record.head.slots[index].second.begin = 40 + index;
        record.head.slots[index].second.end = 50 + index;
        record.head.slots[index].second.cap = 51 + index;
    }
    record.packed[0].mark = 11;
    record.packed[0].rule_pad[0] = 12;
    record.packed[0].field_tag = 13;
    record.packed[0].rule_begin = 70;
    record.packed[0].field_begin = 80;
    record.packed[1].rule_end = 90;
    record.packed[2].rule_begin = 21;
    record.packed[2].rule_end = 22;
    record.packed[2].rule_cap = 23;
    record.packed[2].field_begin = 24;
    record.packed[2].field_end = 25;
    record.packed[2].field_cap = 26;
    record.packed_count = 2;
    release_member_buffers(record);
    OA_CHECK(record.head.areas.tag == 9);
    OA_CHECK(record.areas[0].name[0] == 'Z');
    OA_CHECK(record.area_count == 0);
    OA_CHECK(record.head.areas.words.begin == 0);
    OA_CHECK(record.head.areas.words.end == 0);
    OA_CHECK(record.head.areas.words.cap == 0);
    OA_CHECK(record.head.nines.words.begin == 0);
    OA_CHECK(record.head.nines.words.end == 0);
    OA_CHECK(record.head.nines.words.cap == 0);
    OA_CHECK(record.head.notes.words.begin == 0);
    OA_CHECK(record.head.notes.words.end == 0);
    OA_CHECK(record.head.notes.words.cap == 0);
    OA_CHECK(record.head.pairs.words.end == 0);
    OA_CHECK(record.head.pairs.words.cap == 0);
    OA_CHECK(record.notes[0].code == 0x73);
    OA_CHECK(record.packed_count == 0);
    OA_CHECK(record.head.pairs.words.begin == 0);
    OA_CHECK(record.packed[0].mark == 11);
    OA_CHECK(record.packed[0].rule_pad[0] == 12);
    OA_CHECK(record.packed[0].field_tag == 13);
    OA_CHECK(record.packed[0].rule_begin == 0);
    OA_CHECK(record.packed[0].field_begin == 0);
    OA_CHECK(record.packed[1].rule_end == 0);
    OA_CHECK(record.packed[2].rule_begin == 21);
    OA_CHECK(record.packed[2].rule_end == 22);
    OA_CHECK(record.packed[2].rule_cap == 23);
    OA_CHECK(record.packed[2].field_begin == 24);
    OA_CHECK(record.packed[2].field_end == 25);
    OA_CHECK(record.packed[2].field_cap == 26);
    for (int32_t index = 0; index < 10; ++index) {
        OA_CHECK(record.head.slots[index].tag == static_cast<uint8_t>(index + 1));
        OA_CHECK(record.head.slots[index].tag_b == static_cast<uint8_t>(index + 11));
        OA_CHECK(record.head.slots[index].first.begin == 0);
        OA_CHECK(record.head.slots[index].first.end == 0);
        OA_CHECK(record.head.slots[index].first.cap == 0);
        OA_CHECK(record.head.slots[index].second.begin == 0);
        OA_CHECK(record.head.slots[index].second.end == 0);
        OA_CHECK(record.head.slots[index].second.cap == 0);
    }
}

struct SeenPair {
    uint8_t tag = 0;
    uint8_t tag_b = 0;
    int32_t first_count = 0;
    int32_t second_count = 0;
    int32_t head[2] = {};
    uint8_t mark[2] = {};
    int32_t second_head[2] = {};
    uint8_t second_mark[2] = {};
};

char area_file_token = 0;

struct AreaFile {
    std::vector<uint8_t> bytes;
    int32_t pos = 0;
    bool overflow = false;
    int closes = 0;
    std::vector<int32_t> seeks;
    std::vector<std::string> packs;
    SeenPair seen[4]{};
    int32_t seen_count = 0;

    void add_bytes(const void* data, int32_t size) {
        const auto* raw = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), raw, raw + size);
    }

    void add_i32(int32_t value) { add_bytes(&value, 4); }

    void add_f32(float value) { add_bytes(&value, 4); }

    void add_pad(int32_t size) { bytes.insert(bytes.end(), static_cast<std::size_t>(size), 0); }
};

void* open_area(void*, const char* path) {
    if (std::strcmp(path, "missing") == 0) {
        return nullptr;
    }
    return &area_file_token;
}

void read_area(void* context, void*, void* dest, int32_t size) {
    auto* file = static_cast<AreaFile*>(context);
    if (file->pos < 0 || size < 0 ||
        static_cast<std::size_t>(file->pos) + static_cast<std::size_t>(size) > file->bytes.size()) {
        file->overflow = true;
        return;
    }
    std::memcpy(dest, file->bytes.data() + file->pos, static_cast<std::size_t>(size));
    file->pos += size;
}

void close_area(void* context, void* file) {
    if (file != &area_file_token) {
        std::abort();
    }
    ++static_cast<AreaFile*>(context)->closes;
}

int32_t tell_area(void* context, void*) {
    return static_cast<AreaFile*>(context)->pos;
}

void seek_area(void* context, void*, int32_t position) {
    auto* file = static_cast<AreaFile*>(context);
    file->seeks.push_back(position);
    file->pos = position;
}

void remember_entry(const AreaEntry& entry, int32_t& head, uint8_t& mark) {
    head = entry.head;
    mark = entry.parts[0][0];
}

void pack_area(void* context, PackedPair* out, const KeptPair* kept) {
    auto* file = static_cast<AreaFile*>(context);
    if (file->seen_count < 4) {
        SeenPair& seen = file->seen[file->seen_count];
        seen.tag = kept->tag;
        seen.tag_b = kept->tag_b;
        seen.first_count = kept->first_count;
        seen.second_count = kept->second_count;
        if (kept->first_count > 0) {
            remember_entry(kept->first[0], seen.head[0], seen.mark[0]);
        }
        if (kept->first_count > 1) {
            remember_entry(kept->first[1], seen.head[1], seen.mark[1]);
        }
        if (kept->second_count > 0) {
            remember_entry(kept->second[0], seen.second_head[0], seen.second_mark[0]);
        }
        if (kept->second_count > 1) {
            remember_entry(kept->second[1], seen.second_head[1], seen.second_mark[1]);
        }
        ++file->seen_count;
    }
    *out = {};
    out->mark = 0xab;
    file->packs.emplace_back("pack");
}

AreaHooks area_hooks(AreaFile& file) {
    AreaHooks hooks{};
    hooks.context = &file;
    hooks.open_file = open_area;
    hooks.read_file = read_area;
    hooks.close_file = close_area;
    hooks.tell_file = tell_area;
    hooks.seek_file = seek_area;
    hooks.pack_rule = pack_area;
    return hooks;
}

void add_item(AreaFile& file, int32_t first, int32_t second) {
    file.add_i32(first);
    file.add_pad(first * 0x144);
    file.add_i32(second);
    file.add_pad(second * 0x144);
}

void add_marked_entry(AreaFile& file, int32_t head, uint8_t mark) {
    file.add_i32(head);
    uint8_t part[0x40]{};
    part[0] = mark;
    file.add_bytes(part, 0x40);
    file.add_pad(0x40 * 4);
}

AreaFile sample_file() {
    AreaFile file;
    file.add_f32(1.f);
    file.add_i32(1);
    file.add_pad(0x110);
    file.add_i32(1);
    file.add_pad(0x238);
    file.add_i32(3);
    for (int32_t group = 0; group < 3; ++group) {
        file.add_i32(1);
        add_item(file, group + 1, group + 2);
    }
    file.add_i32(1);
    AreaRecord north{};
    std::memcpy(north.name, "North", 5);
    north.x0 = 1;
    north.z0 = 2;
    north.x1 = 3;
    north.z1 = 4;
    file.add_bytes(&north, static_cast<int32_t>(area_record_bytes));
    return file;
}

void check_load() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 20;
    game->map_tiles_y = 30;
    AreaFile closed;
    closed.add_f32(0.f);
    AreaLoadRecord records[4]{};
    int32_t record_count = 0;
    auto hooks = area_hooks(closed);
    load_areas("areas", 0, 3, 9, *game, records, record_count, hooks);
    OA_CHECK(closed.closes == 1);
    OA_CHECK(record_count == 0);

    AreaFile half;
    half.add_f32(0.5f);
    load_areas("areas", 0, 3, 9, *game, records, record_count, area_hooks(half));
    OA_CHECK(half.closes == 1);
    OA_CHECK(record_count == 0);

    AreaFile unclosed;
    unclosed.add_f32(0.5f);
    AreaHooks bare = area_hooks(unclosed);
    bare.close_file = nullptr;
    expect_end("not implemented: close file\n", [&] {
        AreaLoadRecord ignored[1]{};
        int32_t ignored_count = 0;
        load_areas("areas", 0, 0, 0, *game, ignored, ignored_count, bare);
    });

    AreaFile two;
    two.add_f32(2.f);
    load_areas("areas", 0, 3, 9, *game, records, record_count, area_hooks(two));
    OA_CHECK(two.closes == 1);
    OA_CHECK(record_count == 0);

    AreaFile missing;
    load_areas("missing", 0, 3, 9, *game, records, record_count, area_hooks(missing));
    OA_CHECK(missing.closes == 0);
    OA_CHECK(record_count == 0);

    AreaFile file = sample_file();
    hooks = area_hooks(file);
    load_areas("areas", 0, 3, 9, *game, records, record_count, hooks);
    OA_CHECK(!file.overflow);
    OA_CHECK(file.closes == 1);
    OA_CHECK(file.seeks.size() == 2);
    OA_CHECK(file.seeks[0] == 0x118);
    OA_CHECK(file.seeks[1] == 0x354);
    OA_CHECK(record_count == 1);
    OA_CHECK(records[0].head.seat == 3);
    OA_CHECK(records[0].packed_count == 2);
    OA_CHECK(records[0].packed[0].mark == 0xab);
    OA_CHECK(records[0].packed[1].mark == 0xab);
    OA_CHECK(file.seen_count == 2);
    OA_CHECK(file.seen[0].first_count == 1);
    OA_CHECK(file.seen[0].second_count == 2);
    OA_CHECK(file.seen[1].first_count == 2);
    OA_CHECK(file.seen[1].second_count == 3);
    OA_CHECK(records[0].note_count == 1);
    OA_CHECK(records[0].notes[0].code == 0x73);
    OA_CHECK(records[0].notes[0].value == 9);
    OA_CHECK(records[0].area_count == 2);
    OA_CHECK(std::strcmp(records[0].areas[0].name, "Anywhere") == 0);
    OA_CHECK(records[0].areas[0].x0 == -10000);
    OA_CHECK(records[0].areas[0].z0 == -10000);
    OA_CHECK(records[0].areas[0].x1 == 10020);
    OA_CHECK(records[0].areas[0].z1 == 10030);
    OA_CHECK(std::strcmp(records[0].areas[1].name, "North") == 0);
    OA_CHECK(records[0].areas[1].x0 == 1);
    OA_CHECK(records[0].areas[1].z1 == 4);
    OA_CHECK(records[0].head.areas.tag == 0);
    OA_CHECK(records[0].head.pairs.tag == 0);
    OA_CHECK(records[0].head.slots[0].tag == 0);
    OA_CHECK(records[0].head.slots[9].tag_b == 0);
    OA_CHECK(file.packs.size() == 2);

    AreaFile tagged;
    tagged.add_f32(1.f);
    tagged.add_i32(0);
    tagged.add_i32(0);
    tagged.add_i32(1);
    tagged.add_i32(1);
    add_item(tagged, 1, 0);
    tagged.add_i32(0);
    AreaLoadRecord tagged_records[2]{};
    int32_t tagged_count = 0;
    load_areas("areas", 0x01000000, 1, 0, *game, tagged_records, tagged_count, area_hooks(tagged));
    OA_CHECK(tagged_count == 1);
    OA_CHECK(tagged_records[0].packed_count == 1);
    OA_CHECK(tagged.seen[0].tag == 1);
    OA_CHECK(tagged.seen[0].tag_b == 1);

    // Seat 0x00fffffe plus one still has high byte 0. The kept pair carries that byte.
    AreaFile carried;
    carried.add_f32(1.f);
    carried.add_i32(0);
    carried.add_i32(0);
    carried.add_i32(1);
    carried.add_i32(1);
    add_item(carried, 1, 0);
    carried.add_i32(0);
    AreaLoadRecord carried_records[2]{};
    int32_t carried_count = 0;
    load_areas(
        "areas", 0x00fffffe, 1, 0, *game, carried_records, carried_count, area_hooks(carried)
    );
    OA_CHECK(carried_count == 1);
    OA_CHECK(carried.seen_count == 1);
    OA_CHECK(carried.seen[0].tag == 0);
    OA_CHECK(carried.seen[0].tag_b == 0);

    AreaFile bytes;
    bytes.add_f32(1.f);
    bytes.add_i32(0);
    bytes.add_i32(0);
    bytes.add_i32(1);
    bytes.add_i32(1);
    bytes.add_i32(2);
    add_marked_entry(bytes, 0x11111111, 0x11);
    add_marked_entry(bytes, 0x22222222, 0x22);
    bytes.add_i32(2);
    add_marked_entry(bytes, 0x33333333, 0x33);
    add_marked_entry(bytes, 0x44444444, 0x44);
    bytes.add_i32(0);
    AreaLoadRecord byte_records[2]{};
    int32_t byte_count = 0;
    load_areas("areas", 0, 0, 0, *game, byte_records, byte_count, area_hooks(bytes));
    OA_CHECK(!bytes.overflow);
    OA_CHECK(byte_count == 1);
    OA_CHECK(bytes.seen_count == 1);
    OA_CHECK(bytes.seen[0].first_count == 2);
    OA_CHECK(bytes.seen[0].head[0] == 0x11111111);
    OA_CHECK(bytes.seen[0].mark[0] == 0x11);
    OA_CHECK(bytes.seen[0].head[1] == 0x22222222);
    OA_CHECK(bytes.seen[0].mark[1] == 0x22);
    OA_CHECK(bytes.seen[0].second_count == 2);
    OA_CHECK(bytes.seen[0].second_head[0] == 0x33333333);
    OA_CHECK(bytes.seen[0].second_mark[0] == 0x33);
    OA_CHECK(bytes.seen[0].second_head[1] == 0x44444444);
    OA_CHECK(bytes.seen[0].second_mark[1] == 0x44);
    OA_CHECK(byte_records[0].packed[0].mark == 0xab);
    OA_CHECK(byte_records[0].area_count == 1);

    uint32_t nan_bits = 0x7fc00000u;
    float nan_version = 0.f;
    std::memcpy(&nan_version, &nan_bits, 4);
    AreaFile nan_file;
    nan_file.add_f32(nan_version);
    nan_file.add_i32(0);
    nan_file.add_i32(0);
    nan_file.add_i32(0);
    nan_file.add_i32(0);
    AreaLoadRecord nan_records[2]{};
    int32_t nan_count = 0;
    load_areas("areas", 0, 4, 1, *game, nan_records, nan_count, area_hooks(nan_file));
    OA_CHECK(nan_file.closes == 1);
    OA_CHECK(nan_count == 1);
    OA_CHECK(nan_records[0].head.seat == 4);
    OA_CHECK(nan_records[0].area_count == 1);
    OA_CHECK(std::strcmp(nan_records[0].areas[0].name, "Anywhere") == 0);
}

AreaFile pair_file(int32_t items) {
    AreaFile file;
    file.add_f32(1.f);
    file.add_i32(0);
    file.add_i32(0);
    file.add_i32(1);
    file.add_i32(items);
    for (int32_t index = 0; index < items; ++index) {
        add_item(file, 0, 0);
    }
    file.add_i32(0);
    return file;
}

AreaFile entry_file(int32_t entries) {
    AreaFile file;
    file.add_f32(1.f);
    file.add_i32(0);
    file.add_i32(0);
    file.add_i32(1);
    file.add_i32(1);
    add_item(file, entries, 0);
    file.add_i32(0);
    return file;
}

void check_bounds() {
    OA_CHECK(area_pair_limit == kept_pair_cap);
    OA_CHECK(area_record_limit == area_cap);
    OA_CHECK(area_entry_limit == entry_cap);
    OA_CHECK(seat_record_limit == seat_cap);
    OA_CHECK(seat_note_limit == note_cap);
    OA_CHECK(map_name_limit == name_cap);
    OA_CHECK(member_slot_count == slot_cap);

    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 1;
    game->map_tiles_y = 1;
    AreaLoadRecord records[2]{};
    int32_t count = 0;
    AreaFile full = pair_file(kept_pair_cap);
    load_areas("areas", 0, 0, 0, *game, records, count, area_hooks(full));
    OA_CHECK(count == 1);
    OA_CHECK(records[0].packed_count == kept_pair_cap);
    OA_CHECK(died([&] {
        AreaFile over = pair_file(kept_pair_cap + 1);
        AreaLoadRecord over_records[2]{};
        int32_t over_count = 0;
        load_areas("areas", 0, 0, 0, *game, over_records, over_count, area_hooks(over));
    }));
    OA_CHECK(died([&] {
        AreaFile over = entry_file(entry_cap + 1);
        AreaLoadRecord over_records[2]{};
        int32_t over_count = 0;
        load_areas("areas", 0, 0, 0, *game, over_records, over_count, area_hooks(over));
    }));

    auto many = std::make_unique<AreaLoadRecord[]>(16);
    int32_t many_count = 0;
    for (int32_t index = 0; index < seat_cap; ++index) {
        AreaFile one = pair_file(0);
        load_areas("areas", 0, index, 0, *game, many.get(), many_count, area_hooks(one));
    }
    OA_CHECK(many_count == seat_cap);
    OA_CHECK(died([&] {
        AreaFile one = pair_file(0);
        load_areas("areas", 0, 0, 0, *game, many.get(), many_count, area_hooks(one));
    }));
}

struct PictureLog {
    std::vector<std::string> calls;
    std::vector<void*> renders;
};

void* lock_surface(void* context) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back("lock");
    return log;
}

void* open_surface(void* context, void* lock) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back(lock == log ? "open" : "open-bad");
    return log;
}

void unlock_surface(void* context, void* lock) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back(lock == log ? "unlock" : "unlock-bad");
}

void destroy_one(void* context, void* effect) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back(effect == nullptr ? "effect-null" : "effect");
}

void release_one_def(void* context, void* def) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back(std::string("def:") + (def == nullptr ? "0" : "1"));
}

void release_one_render(void* context, void* extra) {
    auto* log = static_cast<PictureLog*>(context);
    log->renders.push_back(extra);
    log->calls.emplace_back(extra == nullptr ? "render-null" : "render");
}

void release_one_slot(void* context, void*, void* field, int32_t kind) {
    auto* log = static_cast<PictureLog*>(context);
    log->calls.emplace_back(
        "slot:" + std::to_string(kind) + ":" + std::to_string(reinterpret_cast<uintptr_t>(field))
    );
}

void check_release_maps() {
    PictureLog log;
    LoadedMapHooks hooks{};
    hooks.context = &log;
    hooks.lock_surfaces = lock_surface;
    hooks.open_surface = open_surface;
    hooks.unlock_surfaces = unlock_surface;
    hooks.destroy_effect = destroy_one;
    hooks.release_def = release_one_def;
    hooks.release_render = release_one_render;
    hooks.release_slot = release_one_slot;

    auto game = std::make_unique<KingdomsGame>();
    LoadedPictures pictures{};
    int effect_a = 1;
    int effect_b = 2;
    void* effects[] = {nullptr, &effect_a, &effect_b};
    pictures.effects = effects;
    pictures.effect_count = 3;
    pictures.colorlogos_tail = &effect_a;
    pictures.surface_slot[0] = 11;
    pictures.surface_slot[1] = 12;
    pictures.surface_slot[2] = 13;
    pictures.surface_slot[3] = 14;

    void* full_slots[] = {&effect_a, &effect_b};
    PictureBody full{};
    full.slot_count = 2;
    full.slots = full_slots;
    full.extra = &effect_a;
    PictureRow full_rows[] = {{&full}};

    void* partial_slots[] = {&effect_b};
    PictureBody partial{};
    partial.slot_count = 1;
    partial.slots = partial_slots;
    partial.extra = &effect_b;
    PictureRow partial_rows[] = {{&partial}};

    void* free_slots[] = {&effect_a};
    PictureBody freed{};
    freed.slot_count = 4;
    freed.slots = free_slots;
    PictureRow free_rows[] = {{&freed}};

    pictures.rows_full = full_rows;
    pictures.rows_full_count = 1;
    pictures.rows_partial = partial_rows;
    pictures.rows_partial_count = 1;
    pictures.rows_free = free_rows;
    pictures.rows_free_count = 1;

    release_loaded_maps(*game, pictures, hooks);
    OA_CHECK(effects[0] == nullptr);
    OA_CHECK(effects[1] == nullptr);
    OA_CHECK(effects[2] == nullptr);
    OA_CHECK(pictures.effects == nullptr);
    OA_CHECK(pictures.effect_count == 0);
    OA_CHECK(pictures.colorlogos_tail == &effect_a);
    OA_CHECK(full_slots[0] == nullptr);
    OA_CHECK(full_rows[0].body == nullptr);
    OA_CHECK(full.extra == nullptr);
    OA_CHECK(partial_slots[0] == &effect_b);
    OA_CHECK(partial.extra == nullptr);
    OA_CHECK(partial_rows[0].body == nullptr);
    OA_CHECK(free_slots[0] == &effect_a);
    OA_CHECK(free_rows[0].body == nullptr);
    OA_CHECK(pictures.rows_full == nullptr);
    OA_CHECK(pictures.rows_partial_count == 0);
    OA_CHECK(pictures.rows_free_count == 0);

    OA_CHECK(log.calls[0] == "lock");
    OA_CHECK(log.calls[1] == "open");
    OA_CHECK(log.calls[2] == "effect");
    OA_CHECK(log.calls[3] == "effect");
    const auto slot = std::string("slot:0:");
    OA_CHECK(
        log.calls[4] ==
        slot + std::to_string(reinterpret_cast<uintptr_t>(&pictures.surface_slot[0]))
    );
    OA_CHECK(
        log.calls[5] ==
        slot + std::to_string(reinterpret_cast<uintptr_t>(&pictures.surface_slot[1]))
    );
    OA_CHECK(
        log.calls[6] ==
        slot + std::to_string(reinterpret_cast<uintptr_t>(&pictures.surface_slot[2]))
    );
    OA_CHECK(
        log.calls[7] ==
        slot + std::to_string(reinterpret_cast<uintptr_t>(&pictures.surface_slot[3]))
    );
    OA_CHECK(log.calls[8] == slot + std::to_string(reinterpret_cast<uintptr_t>(&game->weapon_up)));
    OA_CHECK(
        log.calls[9] == slot + std::to_string(reinterpret_cast<uintptr_t>(&game->weapon_down))
    );
    OA_CHECK(
        log.calls[10] == slot + std::to_string(reinterpret_cast<uintptr_t>(&game->weapon_selected))
    );
    OA_CHECK(
        log.calls[11] == slot + std::to_string(reinterpret_cast<uintptr_t>(&game->weapon_disabled))
    );
    OA_CHECK(log.calls[12] == "def:1");
    OA_CHECK(log.calls[13] == "def:1");
    OA_CHECK(log.calls[14] == "render");
    OA_CHECK(log.renders[0] == static_cast<uint8_t*>(static_cast<void*>(&effect_a)) + 4);
    OA_CHECK(log.calls[15] == "def:1");
    OA_CHECK(log.calls[16] == "render");
    OA_CHECK(log.renders[1] == static_cast<uint8_t*>(static_cast<void*>(&effect_b)) + 4);
    const auto picture = std::string("slot:1:");
    OA_CHECK(
        log.calls[17] == picture + std::to_string(reinterpret_cast<uintptr_t>(&game->gameart_pcx))
    );
    OA_CHECK(log.calls[18] == picture + std::to_string(reinterpret_cast<uintptr_t>(&game->fx_pcx)));
    OA_CHECK(
        log.calls[19] == picture + std::to_string(reinterpret_cast<uintptr_t>(&game->cursors_pcx))
    );
    OA_CHECK(
        log.calls[20] ==
        picture + std::to_string(reinterpret_cast<uintptr_t>(&game->colorlogos_pcx))
    );
    OA_CHECK(log.calls[21] == "lock");
    OA_CHECK(log.calls[22] == "unlock");
    OA_CHECK(log.calls.size() == 23);
}

// Reference cases, generated: set wgmnzmkxgg, 2 cases. Do not edit by hand.
enum IsSpaceBuffer : int8_t { is_space_bytes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IsSpaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IsSpaceCase {
    const char* name{};
    IsSpaceRef text{};
    uint8_t bytes_first{};
    int32_t result{};
};

inline constexpr IsSpaceCase is_space_cases[] = {
    {"space", {is_space_bytes, 0}, 32u, 1},
    {"letter", {is_space_bytes, 0}, 65u, 0},
};
// End of reference cases wgmnzmkxgg.

// Reference cases, generated: set krstmnxrgj, 2 cases. Do not edit by hand.
enum FindRecordByNameBuffer : int8_t {
    find_record_by_name_object,
    find_record_by_name_records,
    find_record_by_name_sought
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindRecordByNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindRecordByNameCase {
    const char* name{};
    FindRecordByNameRef object_arg{};
    FindRecordByNameRef sought_arg{};
    FindRecordByNameRef object_begin{};
    FindRecordByNameRef object_end{};
    int32_t result{};
};

inline constexpr FindRecordByNameCase find_record_by_name_cases[] = {
    {"first of two",
     {find_record_by_name_object, 0},
     {find_record_by_name_sought, 0},
     {find_record_by_name_records, 0},
     {-1, 939528992},
     0},
    {"at is not backtick",
     {find_record_by_name_object, 0},
     {find_record_by_name_sought, 0},
     {find_record_by_name_records, 272},
     {-1, 939528992},
     -1},
};
// End of reference cases krstmnxrgj.

// Reference cases, generated: set jphqqnxskk, 1 case. Do not edit by hand.
enum StampSightDiskBuffer : int8_t {
    stamp_sight_disk_game,
    stamp_sight_disk_owner,
    stamp_sight_disk_settings,
    stamp_sight_disk_player,
    stamp_sight_disk_los,
    stamp_sight_disk_heights,
    stamp_sight_disk_words,
    stamp_sight_disk_effect,
    stamp_sight_disk_sight
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StampSightDiskRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StampSightDiskCase {
    const char* name{};
    StampSightDiskRef sight_arg{};
    uint32_t apply{};
    uint32_t mark{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    StampSightDiskRef game_words{};
    uint8_t game_sea{};
    StampSightDiskRef game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    StampSightDiskRef owner_settings{};
    uint8_t settings_los_on{};
    uint8_t settings_mapping{};
    StampSightDiskRef player_los{};
    int32_t player_pitch{};
    uint8_t player_index{};
    StampSightDiskRef sight_player{};
    int32_t sight_pos_x{};
    int32_t sight_pos_y{};
    int32_t sight_pos_z{};
    int16_t sight_cell_x{};
    int16_t sight_cell_z{};
    int32_t sight_height{};
    int16_t sight_distance{};
    uint8_t sight_extent{};
    uint8_t sight_live{};
    StampSightDiskRef game_ptr{};
    StampSightDiskRef owner_ptr{};
    /// Index into stamp_sight_disk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stamp_sight_disk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StampSightDiskCase stamp_sight_disk_cases[] = {
    {"paint",
     {stamp_sight_disk_sight, 0},
     1u,
     1u,
     1u,
     8,
     8,
     {stamp_sight_disk_words, 0},
     2u,
     {stamp_sight_disk_heights, 0},
     8,
     8,
     {stamp_sight_disk_settings, 0},
     0u,
     0u,
     {stamp_sight_disk_los, 0},
     8,
     1u,
     {stamp_sight_disk_player, 0},
     0,
     0,
     0,
     2,
     2,
     2,
     32,
     1u,
     0u,
     {stamp_sight_disk_game, 0},
     {stamp_sight_disk_owner, 0},
     0,
     24,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StampSightDiskChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StampSightDiskChange stamp_sight_disk_changes[] = {
    {stamp_sight_disk_los, 2, 0x01},     {stamp_sight_disk_los, 9, 0x01},
    {stamp_sight_disk_los, 10, 0x01},    {stamp_sight_disk_los, 11, 0x01},
    {stamp_sight_disk_los, 16, 0x01},    {stamp_sight_disk_los, 17, 0x01},
    {stamp_sight_disk_los, 18, 0x01},    {stamp_sight_disk_los, 19, 0x01},
    {stamp_sight_disk_los, 25, 0x01},    {stamp_sight_disk_los, 26, 0x01},
    {stamp_sight_disk_los, 27, 0x01},    {stamp_sight_disk_words, 4, 0x02},
    {stamp_sight_disk_words, 10, 0x02},  {stamp_sight_disk_words, 12, 0x02},
    {stamp_sight_disk_words, 14, 0x02},  {stamp_sight_disk_words, 16, 0x02},
    {stamp_sight_disk_words, 18, 0x02},  {stamp_sight_disk_words, 20, 0x02},
    {stamp_sight_disk_words, 22, 0x02},  {stamp_sight_disk_words, 26, 0x02},
    {stamp_sight_disk_words, 28, 0x02},  {stamp_sight_disk_words, 30, 0x02},
    {stamp_sight_disk_effect, 72, 0x01}, {stamp_sight_disk_sight, 31, 0x01},
};

enum StampSightDiskCalled : uint8_t { stamp_sight_disk_calls_effect };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StampSightDiskCall {
    StampSightDiskCalled called{};
    uint8_t argument_count{};
    StampSightDiskRef arguments[1]{};
    StampSightDiskRef result{};
};

inline constexpr StampSightDiskCall stamp_sight_disk_calls[] = {
    {stamp_sight_disk_calls_effect, 0, {}, {stamp_sight_disk_effect, 0}},
};
// End of reference cases jphqqnxskk.

// Reference cases, generated: set jhywxhnwxx, 1 case. Do not edit by hand.
enum RefreshSightDiskBuffer : int8_t {
    refresh_sight_disk_game,
    refresh_sight_disk_owner,
    refresh_sight_disk_settings,
    refresh_sight_disk_player,
    refresh_sight_disk_los,
    refresh_sight_disk_heights,
    refresh_sight_disk_words,
    refresh_sight_disk_effect,
    refresh_sight_disk_sight
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshSightDiskRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RefreshSightDiskCase {
    const char* name{};
    RefreshSightDiskRef sight_arg{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    RefreshSightDiskRef game_words{};
    uint8_t game_sea{};
    RefreshSightDiskRef game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    RefreshSightDiskRef owner_settings{};
    uint8_t settings_los_on{};
    uint8_t settings_mapping{};
    RefreshSightDiskRef player_los{};
    int32_t player_pitch{};
    uint8_t player_index{};
    RefreshSightDiskRef sight_player{};
    int32_t sight_pos_x{};
    int32_t sight_pos_y{};
    int32_t sight_pos_z{};
    int16_t sight_cell_x{};
    int16_t sight_cell_z{};
    int32_t sight_height{};
    int16_t sight_distance{};
    uint8_t sight_extent{};
    uint8_t sight_live{};
    RefreshSightDiskRef game_ptr{};
    RefreshSightDiskRef owner_ptr{};
    /// Index into refresh_sight_disk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_sight_disk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RefreshSightDiskCase refresh_sight_disk_cases[] = {
    {"move x",
     {refresh_sight_disk_sight, 0},
     1u,
     8,
     8,
     {refresh_sight_disk_words, 0},
     2u,
     {refresh_sight_disk_heights, 0},
     8,
     8,
     {refresh_sight_disk_settings, 0},
     1u,
     0u,
     {refresh_sight_disk_los, 0},
     8,
     1u,
     {refresh_sight_disk_player, 0},
     4194304,
     0,
     2097152,
     1,
     1,
     0,
     0,
     0u,
     0u,
     {refresh_sight_disk_game, 0},
     {refresh_sight_disk_owner, 0},
     0,
     4,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RefreshSightDiskChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RefreshSightDiskChange refresh_sight_disk_changes[] = {
    {refresh_sight_disk_los, 10, 0x01},
    {refresh_sight_disk_effect, 72, 0x01},
    {refresh_sight_disk_sight, 20, 0x02},
    {refresh_sight_disk_sight, 31, 0x01},
};

enum RefreshSightDiskCalled : uint8_t { refresh_sight_disk_calls_effect };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshSightDiskCall {
    RefreshSightDiskCalled called{};
    uint8_t argument_count{};
    RefreshSightDiskRef arguments[1]{};
    RefreshSightDiskRef result{};
};

inline constexpr RefreshSightDiskCall refresh_sight_disk_calls[] = {
    {refresh_sight_disk_calls_effect, 0, {}, {refresh_sight_disk_effect, 0}},
};
// End of reference cases jhywxhnwxx.

// Reference cases, generated: set xvtrwttwhz, 1 case. Do not edit by hand.
enum ClampHeightAboveSeaBuffer : int8_t {
    clamp_height_above_sea_game,
    clamp_height_above_sea_owner,
    clamp_height_above_sea_settings,
    clamp_height_above_sea_player,
    clamp_height_above_sea_los,
    clamp_height_above_sea_heights,
    clamp_height_above_sea_words,
    clamp_height_above_sea_effect,
    clamp_height_above_sea_unit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClampHeightAboveSeaRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClampHeightAboveSeaCase {
    const char* name{};
    ClampHeightAboveSeaRef unit_arg{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    ClampHeightAboveSeaRef game_words{};
    uint8_t game_sea{};
    ClampHeightAboveSeaRef game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    ClampHeightAboveSeaRef owner_settings{};
    uint8_t settings_los_on{};
    uint8_t settings_mapping{};
    ClampHeightAboveSeaRef player_los{};
    int32_t player_pitch{};
    uint8_t player_index{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    ClampHeightAboveSeaRef unit_sight_player{};
    int32_t unit_sight_pos_x{};
    int32_t unit_sight_pos_y{};
    int32_t unit_sight_pos_z{};
    int16_t unit_sight_cell_x{};
    int16_t unit_sight_cell_z{};
    int32_t unit_sight_height{};
    int16_t unit_sight_distance{};
    uint8_t unit_sight_extent{};
    uint8_t unit_sight_live{};
    ClampHeightAboveSeaRef game_ptr{};
    ClampHeightAboveSeaRef owner_ptr{};
    /// Index into clamp_height_above_sea_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClampHeightAboveSeaCase clamp_height_above_sea_cases[] = {
    {"lift",
     {clamp_height_above_sea_unit, 0},
     9u,
     8,
     8,
     {clamp_height_above_sea_words, 0},
     2u,
     {clamp_height_above_sea_heights, 0},
     8,
     8,
     {clamp_height_above_sea_settings, 0},
     0u,
     0u,
     {clamp_height_above_sea_los, 0},
     8,
     1u,
     4194304,
     0,
     6291456,
     {clamp_height_above_sea_player, 0},
     0,
     0,
     0,
     2,
     3,
     3,
     0,
     0u,
     0u,
     {clamp_height_above_sea_game, 0},
     {clamp_height_above_sea_owner, 0},
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClampHeightAboveSeaChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClampHeightAboveSeaChange clamp_height_above_sea_changes[] = {
    {clamp_height_above_sea_unit, 142, 0x40},
    {clamp_height_above_sea_unit, 146, 0x03},
    {clamp_height_above_sea_unit, 150, 0x60},
};
// End of reference cases xvtrwttwhz.

// Reference cases, generated: set qyvpkpmkvr, 1 case. Do not edit by hand.
enum DecodeTypedFieldsBuffer : int8_t {
    decode_typed_fields_object,
    decode_typed_fields_records,
    decode_typed_fields_out,
    decode_typed_fields_inp
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DecodeTypedFieldsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DecodeTypedFieldsCase {
    const char* name{};
    DecodeTypedFieldsRef object_arg{};
    DecodeTypedFieldsRef out_arg{};
    DecodeTypedFieldsRef inp_arg{};
    DecodeTypedFieldsRef object_begin{};
    DecodeTypedFieldsRef object_end{};
    /// Index into decode_typed_fields_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DecodeTypedFieldsCase decode_typed_fields_cases[] = {
    {"type one",
     {decode_typed_fields_object, 0},
     {decode_typed_fields_out, 0},
     {decode_typed_fields_inp, 0},
     {decode_typed_fields_records, 0},
     {-1, 939528720},
     0,
     87},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DecodeTypedFieldsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DecodeTypedFieldsChange decode_typed_fields_changes[] = {
    {decode_typed_fields_out, 0, 0x01},  {decode_typed_fields_out, 1, 0x00},
    {decode_typed_fields_out, 2, 0x00},  {decode_typed_fields_out, 3, 0x00},
    {decode_typed_fields_out, 4, 0xfe},  {decode_typed_fields_out, 5, 0xff},
    {decode_typed_fields_out, 6, 0xff},  {decode_typed_fields_out, 7, 0xff},
    {decode_typed_fields_out, 8, 0x0c},  {decode_typed_fields_out, 9, 0x00},
    {decode_typed_fields_out, 10, 0x00}, {decode_typed_fields_out, 11, 0x00},
    {decode_typed_fields_out, 12, 0x00}, {decode_typed_fields_out, 13, 0x00},
    {decode_typed_fields_out, 14, 0x00}, {decode_typed_fields_out, 15, 0x00},
    {decode_typed_fields_out, 16, 0x00}, {decode_typed_fields_out, 17, 0x00},
    {decode_typed_fields_out, 18, 0x00}, {decode_typed_fields_out, 19, 0x00},
    {decode_typed_fields_out, 20, 0x00}, {decode_typed_fields_out, 21, 0x00},
    {decode_typed_fields_out, 22, 0x00}, {decode_typed_fields_out, 23, 0x00},
    {decode_typed_fields_out, 24, 0x00}, {decode_typed_fields_out, 25, 0x00},
    {decode_typed_fields_out, 26, 0x00}, {decode_typed_fields_out, 27, 0x00},
    {decode_typed_fields_out, 28, 0x00}, {decode_typed_fields_out, 29, 0x00},
    {decode_typed_fields_out, 30, 0x00}, {decode_typed_fields_out, 31, 0x00},
    {decode_typed_fields_out, 32, 0x00}, {decode_typed_fields_out, 33, 0x00},
    {decode_typed_fields_out, 34, 0x00}, {decode_typed_fields_out, 35, 0x00},
    {decode_typed_fields_out, 36, 0x00}, {decode_typed_fields_out, 37, 0x00},
    {decode_typed_fields_out, 38, 0x00}, {decode_typed_fields_out, 39, 0x00},
    {decode_typed_fields_out, 40, 0x00}, {decode_typed_fields_out, 41, 0x00},
    {decode_typed_fields_out, 42, 0x00}, {decode_typed_fields_out, 43, 0x00},
    {decode_typed_fields_out, 44, 0x00}, {decode_typed_fields_out, 45, 0x00},
    {decode_typed_fields_out, 46, 0x00}, {decode_typed_fields_out, 47, 0x00},
    {decode_typed_fields_out, 48, 0x00}, {decode_typed_fields_out, 49, 0x00},
    {decode_typed_fields_out, 50, 0x00}, {decode_typed_fields_out, 51, 0x00},
    {decode_typed_fields_out, 52, 0x00}, {decode_typed_fields_out, 53, 0x00},
    {decode_typed_fields_out, 54, 0x00}, {decode_typed_fields_out, 55, 0x00},
    {decode_typed_fields_out, 56, 0x00}, {decode_typed_fields_out, 57, 0x00},
    {decode_typed_fields_out, 58, 0x00}, {decode_typed_fields_out, 59, 0x00},
    {decode_typed_fields_out, 60, 0x00}, {decode_typed_fields_out, 61, 0x00},
    {decode_typed_fields_out, 62, 0x00}, {decode_typed_fields_out, 63, 0x00},
    {decode_typed_fields_out, 64, 0x00}, {decode_typed_fields_out, 65, 0x00},
    {decode_typed_fields_out, 66, 0x00}, {decode_typed_fields_out, 67, 0x00},
    {decode_typed_fields_out, 68, 0x00}, {decode_typed_fields_out, 69, 0x00},
    {decode_typed_fields_out, 70, 0x00}, {decode_typed_fields_out, 71, 0x00},
    {decode_typed_fields_out, 72, 0x00}, {decode_typed_fields_out, 73, 0x00},
    {decode_typed_fields_out, 74, 0x00}, {decode_typed_fields_out, 75, 0x00},
    {decode_typed_fields_out, 76, 0x00}, {decode_typed_fields_out, 77, 0x00},
    {decode_typed_fields_out, 78, 0x00}, {decode_typed_fields_out, 79, 0x00},
    {decode_typed_fields_out, 80, 0x00}, {decode_typed_fields_out, 81, 0x00},
    {decode_typed_fields_out, 82, 0x00}, {decode_typed_fields_out, 83, 0x00},
    {decode_typed_fields_out, 84, 0x00}, {decode_typed_fields_out, 85, 0x00},
    {decode_typed_fields_out, 86, 0x00},
};
// End of reference cases qyvpkpmkvr.

// Reference cases, generated: set wjzmgmyqmk, 2 cases. Do not edit by hand.
enum FindFreeCellBuffer : int8_t {
    find_free_cell_game,
    find_free_cell_out,
    find_free_cell_window,
    find_free_cell_defn,
    find_free_cell_plots,
    find_free_cell_units
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindFreeCellRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindFreeCellCase {
    const char* name{};
    FindFreeCellRef out_arg{};
    FindFreeCellRef window_arg{};
    uint32_t def_index{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    FindFreeCellRef game_words{};
    uint8_t game_sea{};
    FindFreeCellRef game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    FindFreeCellRef game_defs{};
    FindFreeCellRef game_plots{};
    FindFreeCellRef game_units{};
    FindFreeCellRef game_units_end{};
    int32_t window_x0{};
    int32_t window_z0{};
    int32_t window_x1{};
    int32_t window_z1{};
    int16_t defn_foot_x{};
    int16_t defn_foot_z{};
    FindFreeCellRef game_ptr{};
    /// Index into find_free_cell_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into find_free_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindFreeCellCase find_free_cell_cases[] = {
    {"null window",
     {find_free_cell_out, 0},
     {-1, 0},
     0u,
     0u,
     4,
     2,
     {find_free_cell_plots, 0},
     0u,
     {find_free_cell_plots, 0},
     4,
     2,
     {find_free_cell_defn, 0},
     {find_free_cell_plots, 0},
     {find_free_cell_units, 0},
     {find_free_cell_units, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     {find_free_cell_game, 0},
     0,
     12,
     0,
     0},
    {"wrap centre",
     {find_free_cell_out, 0},
     {find_free_cell_window, 0},
     0u,
     0u,
     4,
     2,
     {find_free_cell_plots, 0},
     0u,
     {find_free_cell_plots, 0},
     4,
     2,
     {find_free_cell_defn, 0},
     {find_free_cell_plots, 0},
     {find_free_cell_units, 0},
     {find_free_cell_units, 0},
     1,
     1,
     (-2147483647 - 1),
     (-2147483647 - 1),
     0,
     0,
     {find_free_cell_game, 0},
     12,
     12,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FindFreeCellChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FindFreeCellChange find_free_cell_changes[] = {
    {find_free_cell_out, 0, 0x00}, {find_free_cell_out, 1, 0x00},  {find_free_cell_out, 2, 0x00},
    {find_free_cell_out, 3, 0x00}, {find_free_cell_out, 4, 0x00},  {find_free_cell_out, 5, 0x00},
    {find_free_cell_out, 6, 0x00}, {find_free_cell_out, 7, 0x00},  {find_free_cell_out, 8, 0x00},
    {find_free_cell_out, 9, 0x00}, {find_free_cell_out, 10, 0x00}, {find_free_cell_out, 11, 0x00},
    {find_free_cell_out, 0, 0x00}, {find_free_cell_out, 1, 0x00},  {find_free_cell_out, 2, 0x00},
    {find_free_cell_out, 3, 0x00}, {find_free_cell_out, 4, 0x00},  {find_free_cell_out, 5, 0x00},
    {find_free_cell_out, 6, 0x00}, {find_free_cell_out, 7, 0x00},  {find_free_cell_out, 8, 0x00},
    {find_free_cell_out, 9, 0x00}, {find_free_cell_out, 10, 0x00}, {find_free_cell_out, 11, 0x00},
};

enum FindFreeCellCalled : uint8_t { find_free_cell_calls_snap };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindFreeCellCall {
    FindFreeCellCalled called{};
    uint8_t argument_count{};
    FindFreeCellRef arguments[2]{};
    FindFreeCellRef result{};
};

inline constexpr FindFreeCellCall find_free_cell_calls[] = {
    {find_free_cell_calls_snap, 2, {{find_free_cell_defn, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases wjzmgmyqmk.

// Reference cases, generated: set nrkznrjxxk, 1 case. Do not edit by hand.
enum ReleaseMemberBuffersBuffer : int8_t {
    release_member_buffers_object,
    release_member_buffers_packed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseMemberBuffersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseMemberBuffersCase {
    const char* name{};
    ReleaseMemberBuffersRef object_arg{};
    int32_t object_areas{};
    ReleaseMemberBuffersRef object_pairs{};
    ReleaseMemberBuffersRef object_pairs_end{};
    int32_t object_nines{};
    int32_t object_notes{};
    int32_t object_slot0_first{};
    int32_t object_slot0_second{};
    int32_t object_slot9_first{};
    int32_t object_slot9_second{};
    int32_t packed_rule{};
    int32_t packed_field{};
    /// Index into release_member_buffers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_member_buffers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseMemberBuffersCase release_member_buffers_cases[] = {
    {"one pair",
     {release_member_buffers_object, 0},
     11,
     {release_member_buffers_packed, 0},
     {-1, 939528737},
     22,
     33,
     44,
     55,
     66,
     77,
     88,
     99,
     0,
     282,
     0,
     26},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseMemberBuffersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseMemberBuffersChange release_member_buffers_changes[] = {
    {release_member_buffers_object, 12, 0x00},  {release_member_buffers_object, 16, 0x00},
    {release_member_buffers_object, 17, 0x00},  {release_member_buffers_object, 18, 0x00},
    {release_member_buffers_object, 19, 0x00},  {release_member_buffers_object, 20, 0x00},
    {release_member_buffers_object, 21, 0x00},  {release_member_buffers_object, 22, 0x00},
    {release_member_buffers_object, 23, 0x00},  {release_member_buffers_object, 29, 0x00},
    {release_member_buffers_object, 31, 0x00},  {release_member_buffers_object, 32, 0x00},
    {release_member_buffers_object, 33, 0x00},  {release_member_buffers_object, 35, 0x00},
    {release_member_buffers_object, 36, 0x00},  {release_member_buffers_object, 37, 0x00},
    {release_member_buffers_object, 38, 0x00},  {release_member_buffers_object, 39, 0x00},
    {release_member_buffers_object, 44, 0x00},  {release_member_buffers_object, 48, 0x00},
    {release_member_buffers_object, 49, 0x00},  {release_member_buffers_object, 50, 0x00},
    {release_member_buffers_object, 51, 0x00},  {release_member_buffers_object, 52, 0x00},
    {release_member_buffers_object, 53, 0x00},  {release_member_buffers_object, 54, 0x00},
    {release_member_buffers_object, 55, 0x00},  {release_member_buffers_object, 60, 0x00},
    {release_member_buffers_object, 64, 0x00},  {release_member_buffers_object, 65, 0x00},
    {release_member_buffers_object, 66, 0x00},  {release_member_buffers_object, 67, 0x00},
    {release_member_buffers_object, 68, 0x00},  {release_member_buffers_object, 69, 0x00},
    {release_member_buffers_object, 70, 0x00},  {release_member_buffers_object, 71, 0x00},
    {release_member_buffers_object, 76, 0x00},  {release_member_buffers_object, 80, 0x00},
    {release_member_buffers_object, 81, 0x00},  {release_member_buffers_object, 82, 0x00},
    {release_member_buffers_object, 83, 0x00},  {release_member_buffers_object, 84, 0x00},
    {release_member_buffers_object, 85, 0x00},  {release_member_buffers_object, 86, 0x00},
    {release_member_buffers_object, 87, 0x00},  {release_member_buffers_object, 92, 0x00},
    {release_member_buffers_object, 96, 0x00},  {release_member_buffers_object, 97, 0x00},
    {release_member_buffers_object, 98, 0x00},  {release_member_buffers_object, 99, 0x00},
    {release_member_buffers_object, 100, 0x00}, {release_member_buffers_object, 101, 0x00},
    {release_member_buffers_object, 102, 0x00}, {release_member_buffers_object, 103, 0x00},
    {release_member_buffers_object, 108, 0x00}, {release_member_buffers_object, 109, 0x00},
    {release_member_buffers_object, 110, 0x00}, {release_member_buffers_object, 111, 0x00},
    {release_member_buffers_object, 112, 0x00}, {release_member_buffers_object, 113, 0x00},
    {release_member_buffers_object, 114, 0x00}, {release_member_buffers_object, 115, 0x00},
    {release_member_buffers_object, 116, 0x00}, {release_member_buffers_object, 117, 0x00},
    {release_member_buffers_object, 118, 0x00}, {release_member_buffers_object, 119, 0x00},
    {release_member_buffers_object, 124, 0x00}, {release_member_buffers_object, 125, 0x00},
    {release_member_buffers_object, 126, 0x00}, {release_member_buffers_object, 127, 0x00},
    {release_member_buffers_object, 128, 0x00}, {release_member_buffers_object, 129, 0x00},
    {release_member_buffers_object, 130, 0x00}, {release_member_buffers_object, 131, 0x00},
    {release_member_buffers_object, 132, 0x00}, {release_member_buffers_object, 133, 0x00},
    {release_member_buffers_object, 134, 0x00}, {release_member_buffers_object, 135, 0x00},
    {release_member_buffers_object, 140, 0x00}, {release_member_buffers_object, 141, 0x00},
    {release_member_buffers_object, 142, 0x00}, {release_member_buffers_object, 143, 0x00},
    {release_member_buffers_object, 144, 0x00}, {release_member_buffers_object, 145, 0x00},
    {release_member_buffers_object, 146, 0x00}, {release_member_buffers_object, 147, 0x00},
    {release_member_buffers_object, 148, 0x00}, {release_member_buffers_object, 149, 0x00},
    {release_member_buffers_object, 150, 0x00}, {release_member_buffers_object, 151, 0x00},
    {release_member_buffers_object, 156, 0x00}, {release_member_buffers_object, 157, 0x00},
    {release_member_buffers_object, 158, 0x00}, {release_member_buffers_object, 159, 0x00},
    {release_member_buffers_object, 160, 0x00}, {release_member_buffers_object, 161, 0x00},
    {release_member_buffers_object, 162, 0x00}, {release_member_buffers_object, 163, 0x00},
    {release_member_buffers_object, 164, 0x00}, {release_member_buffers_object, 165, 0x00},
    {release_member_buffers_object, 166, 0x00}, {release_member_buffers_object, 167, 0x00},
    {release_member_buffers_object, 172, 0x00}, {release_member_buffers_object, 173, 0x00},
    {release_member_buffers_object, 174, 0x00}, {release_member_buffers_object, 175, 0x00},
    {release_member_buffers_object, 176, 0x00}, {release_member_buffers_object, 177, 0x00},
    {release_member_buffers_object, 178, 0x00}, {release_member_buffers_object, 179, 0x00},
    {release_member_buffers_object, 180, 0x00}, {release_member_buffers_object, 181, 0x00},
    {release_member_buffers_object, 182, 0x00}, {release_member_buffers_object, 183, 0x00},
    {release_member_buffers_object, 188, 0x00}, {release_member_buffers_object, 189, 0x00},
    {release_member_buffers_object, 190, 0x00}, {release_member_buffers_object, 191, 0x00},
    {release_member_buffers_object, 192, 0x00}, {release_member_buffers_object, 193, 0x00},
    {release_member_buffers_object, 194, 0x00}, {release_member_buffers_object, 195, 0x00},
    {release_member_buffers_object, 196, 0x00}, {release_member_buffers_object, 197, 0x00},
    {release_member_buffers_object, 198, 0x00}, {release_member_buffers_object, 199, 0x00},
    {release_member_buffers_object, 204, 0x00}, {release_member_buffers_object, 205, 0x00},
    {release_member_buffers_object, 206, 0x00}, {release_member_buffers_object, 207, 0x00},
    {release_member_buffers_object, 208, 0x00}, {release_member_buffers_object, 209, 0x00},
    {release_member_buffers_object, 210, 0x00}, {release_member_buffers_object, 211, 0x00},
    {release_member_buffers_object, 212, 0x00}, {release_member_buffers_object, 213, 0x00},
    {release_member_buffers_object, 214, 0x00}, {release_member_buffers_object, 215, 0x00},
    {release_member_buffers_object, 220, 0x00}, {release_member_buffers_object, 221, 0x00},
    {release_member_buffers_object, 222, 0x00}, {release_member_buffers_object, 223, 0x00},
    {release_member_buffers_object, 224, 0x00}, {release_member_buffers_object, 225, 0x00},
    {release_member_buffers_object, 226, 0x00}, {release_member_buffers_object, 227, 0x00},
    {release_member_buffers_object, 228, 0x00}, {release_member_buffers_object, 229, 0x00},
    {release_member_buffers_object, 230, 0x00}, {release_member_buffers_object, 231, 0x00},
    {release_member_buffers_object, 236, 0x00}, {release_member_buffers_object, 237, 0x00},
    {release_member_buffers_object, 238, 0x00}, {release_member_buffers_object, 239, 0x00},
    {release_member_buffers_object, 240, 0x00}, {release_member_buffers_object, 241, 0x00},
    {release_member_buffers_object, 242, 0x00}, {release_member_buffers_object, 243, 0x00},
    {release_member_buffers_object, 244, 0x00}, {release_member_buffers_object, 245, 0x00},
    {release_member_buffers_object, 246, 0x00}, {release_member_buffers_object, 247, 0x00},
    {release_member_buffers_object, 252, 0x00}, {release_member_buffers_object, 253, 0x00},
    {release_member_buffers_object, 254, 0x00}, {release_member_buffers_object, 255, 0x00},
    {release_member_buffers_object, 256, 0x00}, {release_member_buffers_object, 257, 0x00},
    {release_member_buffers_object, 258, 0x00}, {release_member_buffers_object, 259, 0x00},
    {release_member_buffers_object, 260, 0x00}, {release_member_buffers_object, 261, 0x00},
    {release_member_buffers_object, 262, 0x00}, {release_member_buffers_object, 263, 0x00},
    {release_member_buffers_object, 268, 0x00}, {release_member_buffers_object, 269, 0x00},
    {release_member_buffers_object, 270, 0x00}, {release_member_buffers_object, 271, 0x00},
    {release_member_buffers_object, 272, 0x00}, {release_member_buffers_object, 273, 0x00},
    {release_member_buffers_object, 274, 0x00}, {release_member_buffers_object, 275, 0x00},
    {release_member_buffers_object, 276, 0x00}, {release_member_buffers_object, 277, 0x00},
    {release_member_buffers_object, 278, 0x00}, {release_member_buffers_object, 279, 0x00},
    {release_member_buffers_object, 284, 0x00}, {release_member_buffers_object, 285, 0x00},
    {release_member_buffers_object, 286, 0x00}, {release_member_buffers_object, 287, 0x00},
    {release_member_buffers_object, 288, 0x00}, {release_member_buffers_object, 289, 0x00},
    {release_member_buffers_object, 290, 0x00}, {release_member_buffers_object, 291, 0x00},
    {release_member_buffers_object, 292, 0x00}, {release_member_buffers_object, 293, 0x00},
    {release_member_buffers_object, 294, 0x00}, {release_member_buffers_object, 295, 0x00},
    {release_member_buffers_object, 300, 0x00}, {release_member_buffers_object, 301, 0x00},
    {release_member_buffers_object, 302, 0x00}, {release_member_buffers_object, 303, 0x00},
    {release_member_buffers_object, 304, 0x00}, {release_member_buffers_object, 305, 0x00},
    {release_member_buffers_object, 306, 0x00}, {release_member_buffers_object, 307, 0x00},
    {release_member_buffers_object, 308, 0x00}, {release_member_buffers_object, 309, 0x00},
    {release_member_buffers_object, 310, 0x00}, {release_member_buffers_object, 311, 0x00},
    {release_member_buffers_object, 316, 0x00}, {release_member_buffers_object, 317, 0x00},
    {release_member_buffers_object, 318, 0x00}, {release_member_buffers_object, 319, 0x00},
    {release_member_buffers_object, 320, 0x00}, {release_member_buffers_object, 321, 0x00},
    {release_member_buffers_object, 322, 0x00}, {release_member_buffers_object, 323, 0x00},
    {release_member_buffers_object, 324, 0x00}, {release_member_buffers_object, 325, 0x00},
    {release_member_buffers_object, 326, 0x00}, {release_member_buffers_object, 327, 0x00},
    {release_member_buffers_object, 332, 0x00}, {release_member_buffers_object, 333, 0x00},
    {release_member_buffers_object, 334, 0x00}, {release_member_buffers_object, 335, 0x00},
    {release_member_buffers_object, 336, 0x00}, {release_member_buffers_object, 337, 0x00},
    {release_member_buffers_object, 338, 0x00}, {release_member_buffers_object, 339, 0x00},
    {release_member_buffers_object, 340, 0x00}, {release_member_buffers_object, 341, 0x00},
    {release_member_buffers_object, 342, 0x00}, {release_member_buffers_object, 343, 0x00},
    {release_member_buffers_object, 348, 0x00}, {release_member_buffers_object, 349, 0x00},
    {release_member_buffers_object, 350, 0x00}, {release_member_buffers_object, 351, 0x00},
    {release_member_buffers_object, 352, 0x00}, {release_member_buffers_object, 353, 0x00},
    {release_member_buffers_object, 354, 0x00}, {release_member_buffers_object, 355, 0x00},
    {release_member_buffers_object, 356, 0x00}, {release_member_buffers_object, 357, 0x00},
    {release_member_buffers_object, 358, 0x00}, {release_member_buffers_object, 359, 0x00},
    {release_member_buffers_object, 364, 0x00}, {release_member_buffers_object, 368, 0x00},
    {release_member_buffers_object, 369, 0x00}, {release_member_buffers_object, 370, 0x00},
    {release_member_buffers_object, 371, 0x00}, {release_member_buffers_object, 372, 0x00},
    {release_member_buffers_object, 373, 0x00}, {release_member_buffers_object, 374, 0x00},
    {release_member_buffers_object, 375, 0x00}, {release_member_buffers_object, 380, 0x00},
    {release_member_buffers_object, 384, 0x00}, {release_member_buffers_object, 385, 0x00},
    {release_member_buffers_object, 386, 0x00}, {release_member_buffers_object, 387, 0x00},
    {release_member_buffers_object, 388, 0x00}, {release_member_buffers_object, 389, 0x00},
    {release_member_buffers_object, 390, 0x00}, {release_member_buffers_object, 391, 0x00},
    {release_member_buffers_packed, 5, 0x00},   {release_member_buffers_packed, 9, 0x00},
    {release_member_buffers_packed, 10, 0x00},  {release_member_buffers_packed, 11, 0x00},
    {release_member_buffers_packed, 12, 0x00},  {release_member_buffers_packed, 13, 0x00},
    {release_member_buffers_packed, 14, 0x00},  {release_member_buffers_packed, 15, 0x00},
    {release_member_buffers_packed, 16, 0x00},  {release_member_buffers_packed, 21, 0x00},
    {release_member_buffers_packed, 25, 0x00},  {release_member_buffers_packed, 26, 0x00},
    {release_member_buffers_packed, 27, 0x00},  {release_member_buffers_packed, 28, 0x00},
    {release_member_buffers_packed, 29, 0x00},  {release_member_buffers_packed, 30, 0x00},
    {release_member_buffers_packed, 31, 0x00},  {release_member_buffers_packed, 32, 0x00},
};

enum ReleaseMemberBuffersCalled : uint8_t { release_member_buffers_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseMemberBuffersCall {
    ReleaseMemberBuffersCalled called{};
    uint8_t argument_count{};
    ReleaseMemberBuffersRef arguments[1]{};
    ReleaseMemberBuffersRef result{};
};

inline constexpr ReleaseMemberBuffersCall release_member_buffers_calls[] = {
    {release_member_buffers_calls_release, 1, {{-1, 77}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 66}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 2779096485}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 55}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 44}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 33}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 99}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 88}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{release_member_buffers_packed, 0}}, {-1, 0}},
    {release_member_buffers_calls_release, 1, {{-1, 11}}, {-1, 0}},
};
// End of reference cases nrkznrjxxk.

// Reference cases, generated: set ywwwhtktmg, 3 cases. Do not edit by hand.
enum LoadAreasBuffer : int8_t { load_areas_owner, load_areas_path };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadAreasRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadAreasCase {
    const char* name{};
    LoadAreasRef this_arg{};
    LoadAreasRef path_arg{};
    int32_t group_seat{};
    int32_t seat_index{};
    /// Index into load_areas_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadAreasCase load_areas_cases[] = {
    {"version two", {load_areas_owner, 0}, {load_areas_path, 0}, 0, 3, 0, 3},
    {"version half", {load_areas_owner, 0}, {load_areas_path, 0}, 0, 3, 3, 3},
    {"missing", {load_areas_owner, 0}, {load_areas_path, 0}, 0, 3, 6, 1},
};

enum LoadAreasCalled : uint8_t {
    load_areas_calls_open_file,
    load_areas_calls_read_file,
    load_areas_calls_close_file
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadAreasCall {
    LoadAreasCalled called{};
    uint8_t argument_count{};
    LoadAreasRef arguments[3]{};
    LoadAreasRef result{};
};

inline constexpr LoadAreasCall load_areas_calls[] = {
    {load_areas_calls_open_file, 1, {{load_areas_owner, 5}}, {-1, 1}},
    {load_areas_calls_read_file, 3, {{-1, 1}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {load_areas_calls_close_file, 1, {{-1, 1}}, {-1, 0}},
    {load_areas_calls_open_file, 1, {{load_areas_owner, 5}}, {-1, 1}},
    {load_areas_calls_read_file, 3, {{-1, 1}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {load_areas_calls_close_file, 1, {{-1, 1}}, {-1, 0}},
    {load_areas_calls_open_file, 1, {{load_areas_owner, 5}}, {-1, 0}},
};
// End of reference cases ywwwhtktmg.

// Reference cases, generated: set jhzywrgnmx, 1 case. Do not edit by hand.
enum OpenFirstListedMapBuffer : int8_t { open_first_listed_map_names, open_first_listed_map_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenFirstListedMapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenFirstListedMapCase {
    const char* name{};
    OpenFirstListedMapRef names_slot{};
    /// Index into open_first_listed_map_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenFirstListedMapCase open_first_listed_map_cases[] = {
    {"one each", {open_first_listed_map_text, 0}, 0, 6},
};

enum OpenFirstListedMapCalled : uint8_t {
    open_first_listed_map_calls_list_files,
    open_first_listed_map_calls_open_map,
    open_first_listed_map_calls_release_text,
    open_first_listed_map_calls_free_list
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenFirstListedMapCall {
    OpenFirstListedMapCalled called{};
    uint8_t argument_count{};
    OpenFirstListedMapRef arguments[2]{};
    OpenFirstListedMapRef result{};
};

inline constexpr OpenFirstListedMapCall open_first_listed_map_calls[] = {
    {open_first_listed_map_calls_list_files, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {open_first_listed_map_calls_open_map, 1, {{-1, 3435921411}}, {-1, 0}},
    {open_first_listed_map_calls_release_text,
     2,
     {{open_first_listed_map_names, 0}, {open_first_listed_map_text, 0}},
     {-1, 0}},
    {open_first_listed_map_calls_free_list, 1, {{open_first_listed_map_names, 0}}, {-1, 0}},
    {open_first_listed_map_calls_release_text,
     2,
     {{open_first_listed_map_names, 0}, {open_first_listed_map_text, 0}},
     {-1, 0}},
    {open_first_listed_map_calls_free_list, 1, {{open_first_listed_map_names, 0}}, {-1, 0}},
};
// End of reference cases jhzywrgnmx.

void check_program_cases() {
    for (const IsSpaceCase& item : is_space_cases) {
        const char text[2] = {static_cast<char>(item.bytes_first), '\0'};
        OA_CHECK(is_space(text) == item.result);
    }

    // Two records, 272 bytes each. The block's end word is not a buffer offset.
    AreaRecord named[2]{};
    put_name(named[0], "alpha");
    OA_CHECK(find_record_by_name(named, 2, "ALPHA") == find_record_by_name_cases[0].result);
    AreaRecord at_name{};
    at_name.name[0] = '@';
    OA_CHECK(find_record_by_name(&at_name, 1, "`") == find_record_by_name_cases[1].result);

    {
        const StampSightDiskCase& item = stamp_sight_disk_cases[0];
        DiskWorld world(
            item.game_tiles_x,
            item.game_tiles_y,
            item.game_columns,
            item.game_rows,
            item.player_pitch
        );
        world.game->periodic_seat = item.game_periodic;
        world.game->sea_level = item.game_sea;
        world.player.index = item.player_index;
        world.settings.los_on = item.settings_los_on;
        world.settings.mapping_on = item.settings_mapping;
        world.sight.pos_copy[0] = item.sight_pos_x;
        world.sight.pos_copy[1] = item.sight_pos_y;
        world.sight.pos_copy[2] = item.sight_pos_z;
        world.sight.cell_x = item.sight_cell_x;
        world.sight.cell_z = item.sight_cell_z;
        world.sight.height = item.sight_height;
        world.sight.sight_distance = item.sight_distance;
        world.sight.extent = item.sight_extent;
        world.sight.live = item.sight_live;
        stamp(world, static_cast<uint8_t>(item.apply), static_cast<uint8_t>(item.mark));
        OA_CHECK(world.effect_calls == static_cast<int>(item.call_count));
        OA_CHECK(stamp_sight_disk_calls[item.first_call].called == stamp_sight_disk_calls_effect);
        OA_CHECK(stamp_sight_disk_calls[item.first_call].argument_count == 0);
        const auto* los = world.los.data();
        const auto* words = reinterpret_cast<const uint8_t*>(world.words.data());
        const auto* effect = reinterpret_cast<const uint8_t*>(&world.effect);
        const auto* sight = reinterpret_cast<const uint8_t*>(&world.sight);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const StampSightDiskChange& change =
                stamp_sight_disk_changes[item.first_change + index];
            if (change.buffer == stamp_sight_disk_los) {
                OA_CHECK(change.offset < world.los.size());
                OA_CHECK(los[change.offset] == change.value);
            } else if (change.buffer == stamp_sight_disk_words) {
                OA_CHECK(change.offset < world.words.size() * sizeof(uint16_t));
                OA_CHECK(words[change.offset] == change.value);
            } else if (change.buffer == stamp_sight_disk_effect) {
                OA_CHECK(change.offset < sizeof world.effect);
                OA_CHECK(effect[change.offset] == change.value);
            } else if (change.buffer == stamp_sight_disk_sight) {
                OA_CHECK(change.offset < sizeof world.sight);
                OA_CHECK(sight[change.offset] == change.value);
            } else {
                OA_CHECK(change.buffer == stamp_sight_disk_los);
            }
        }
    }

    {
        const RefreshSightDiskCase& item = refresh_sight_disk_cases[0];
        DiskWorld world(
            item.game_tiles_x,
            item.game_tiles_y,
            item.game_columns,
            item.game_rows,
            item.player_pitch
        );
        world.game->periodic_seat = item.game_periodic;
        world.game->sea_level = item.game_sea;
        world.player.index = item.player_index;
        world.settings.los_on = item.settings_los_on;
        world.settings.mapping_on = item.settings_mapping;
        world.sight.pos_copy[0] = item.sight_pos_x;
        world.sight.pos_copy[1] = item.sight_pos_y;
        world.sight.pos_copy[2] = item.sight_pos_z;
        world.sight.cell_x = item.sight_cell_x;
        world.sight.cell_z = item.sight_cell_z;
        world.sight.height = item.sight_height;
        world.sight.sight_distance = item.sight_distance;
        world.sight.extent = item.sight_extent;
        world.sight.live = item.sight_live;
        refresh(world);
        OA_CHECK(world.effect_calls == static_cast<int>(item.call_count));
        OA_CHECK(
            refresh_sight_disk_calls[item.first_call].called == refresh_sight_disk_calls_effect
        );
        OA_CHECK(refresh_sight_disk_calls[item.first_call].argument_count == 0);
        const auto* los = world.los.data();
        const auto* effect = reinterpret_cast<const uint8_t*>(&world.effect);
        const auto* sight = reinterpret_cast<const uint8_t*>(&world.sight);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const RefreshSightDiskChange& change =
                refresh_sight_disk_changes[item.first_change + index];
            if (change.buffer == refresh_sight_disk_los) {
                OA_CHECK(change.offset < world.los.size());
                OA_CHECK(los[change.offset] == change.value);
            } else if (change.buffer == refresh_sight_disk_effect) {
                OA_CHECK(change.offset < sizeof world.effect);
                OA_CHECK(effect[change.offset] == change.value);
            } else if (change.buffer == refresh_sight_disk_sight) {
                OA_CHECK(change.offset < sizeof world.sight);
                OA_CHECK(sight[change.offset] == change.value);
            } else {
                OA_CHECK(change.buffer == refresh_sight_disk_los);
            }
        }
    }

    {
        const ClampHeightAboveSeaCase& item = clamp_height_above_sea_cases[0];
        DiskWorld world(
            item.game_tiles_x,
            item.game_tiles_y,
            item.game_columns,
            item.game_rows,
            item.player_pitch
        );
        world.game->periodic_seat = item.game_periodic;
        world.game->sea_level = item.game_sea;
        world.player.index = item.player_index;
        world.settings.los_on = item.settings_los_on;
        world.settings.mapping_on = item.settings_mapping;
        auto unit = std::make_unique<KingdomsUnit>();
        unit->pos_x = item.unit_pos_x;
        unit->pos_y = item.unit_pos_y;
        unit->pos_z = item.unit_pos_z;
        unit->sight.cell_x = item.unit_sight_cell_x;
        unit->sight.cell_z = item.unit_sight_cell_z;
        unit->sight.height = item.unit_sight_height;
        unit->sight.sight_distance = item.unit_sight_distance;
        unit->sight.extent = item.unit_sight_extent;
        unit->sight.live = item.unit_sight_live;
        clamp_height_above_sea(
            *unit,
            world.player,
            world.los.data(),
            *world.game,
            world.settings,
            world.words.data(),
            world.heights.data(),
            sight_hooks(world)
        );
        const auto* bytes = reinterpret_cast<const uint8_t*>(unit.get());
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const ClampHeightAboveSeaChange& change =
                clamp_height_above_sea_changes[item.first_change + index];
            OA_CHECK(change.buffer == clamp_height_above_sea_unit);
            OA_CHECK(change.offset < sizeof(KingdomsUnit));
            OA_CHECK(bytes[change.offset] == change.value);
        }
    }

    {
        const DecodeTypedFieldsCase& item = decode_typed_fields_cases[0];
        AreaRecord records[1]{};
        put_name(records[0], "alpha");
        TypedInput in{};
        in.type = 1;
        std::memcpy(in.rest, "  -2", 4);
        std::memcpy(in.rest + 0x40, "+12", 3);
        TypedField out{};
        AreaHooks hooks{};
        decode_typed_fields(records, 1, out, in, hooks);
        const auto* bytes = reinterpret_cast<const uint8_t*>(&out);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const DecodeTypedFieldsChange& change =
                decode_typed_fields_changes[item.first_change + index];
            OA_CHECK(change.buffer == decode_typed_fields_out);
            OA_CHECK(change.offset < sizeof out);
            OA_CHECK(bytes[change.offset] == change.value);
        }
    }

    {
        const FindFreeCellCase& item = find_free_cell_cases[0];
        PlotWorld world;
        world.game->map_tiles_x = item.game_tiles_x;
        world.game->map_tiles_y = item.game_tiles_y;
        CellHeightHooks hooks{};
        int32_t out[3] = {9, 9, 9};
        find_free_cell(
            out[0],
            out[1],
            out[2],
            nullptr,
            world.def.get(),
            *world.game,
            nullptr,
            nullptr,
            0,
            hooks
        );
        OA_CHECK(item.call_count == 0);
        const auto* bytes = reinterpret_cast<const uint8_t*>(out);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const FindFreeCellChange& change = find_free_cell_changes[item.first_change + index];
            OA_CHECK(change.buffer == find_free_cell_out);
            OA_CHECK(change.offset < sizeof out);
            OA_CHECK(bytes[change.offset] == change.value);
        }
    }

#ifndef _WIN32
    {
        // The missing height ends the program after the position is written. The shared words hold
        // that position, which must be the recorded x, y and z (all 0).
        const FindFreeCellCase& item = find_free_cell_cases[1];
        PlotWorld world;
        world.game->map_tiles_x = item.game_tiles_x;
        world.game->map_tiles_y = item.game_tiles_y;
        world.def->footprint_x = item.defn_foot_x;
        world.def->footprint_z = item.defn_foot_z;
        AreaRecord window{};
        window.x0 = item.window_x0;
        window.z0 = item.window_z0;
        window.x1 = item.window_x1;
        window.z1 = item.window_z1;
        CellHeightHooks hooks{};
        auto* pos = static_cast<int32_t*>(mmap(
            nullptr, sizeof(int32_t) * 3, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0
        ));
        OA_CHECK(pos != MAP_FAILED);
        if (pos == MAP_FAILED) {
            return;
        }
        pos[0] = 9;
        pos[1] = 9;
        pos[2] = 9;
        OA_CHECK(item.call_count == 1);
        OA_CHECK(find_free_cell_calls[item.first_call].called == find_free_cell_calls_snap);
        OA_CHECK(died([&] {
            find_free_cell(
                pos[0],
                pos[1],
                pos[2],
                &window,
                world.def.get(),
                *world.game,
                world.plots.data(),
                world.units.data(),
                3,
                hooks
            );
        }));
        uint8_t written[12] = {9, 0, 0, 0, 9, 0, 0, 0, 9, 0, 0, 0};
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const FindFreeCellChange& change = find_free_cell_changes[item.first_change + index];
            OA_CHECK(change.buffer == find_free_cell_out);
            if (change.offset < sizeof written) {
                written[change.offset] = change.value;
            }
        }
        OA_CHECK(std::memcmp(pos, written, sizeof written) == 0);
        munmap(pos, sizeof(int32_t) * 3);
    }
#endif

    {
        // The recorded calls are the runtime frees. This store clears the same words and does
        // not call out. Each recorded call is a release.
        const ReleaseMemberBuffersCase& item = release_member_buffers_cases[0];
        AreaLoadRecord record{};
        record.head.areas.words.begin = item.object_areas;
        record.head.nines.words.begin = item.object_nines;
        record.head.notes.words.begin = item.object_notes;
        record.head.slots[0].first.begin = item.object_slot0_first;
        record.head.slots[0].second.begin = item.object_slot0_second;
        record.head.slots[9].first.begin = item.object_slot9_first;
        record.head.slots[9].second.begin = item.object_slot9_second;
        record.packed[0].rule_begin = item.packed_rule;
        record.packed[0].field_begin = item.packed_field;
        record.packed_count = 1;
        record.area_count = 1;
        record.head.areas.tag = 9;
        record.packed[0].mark = 11;
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const ReleaseMemberBuffersCall& call =
                release_member_buffers_calls[item.first_call + index];
            OA_CHECK(call.called == release_member_buffers_calls_release);
        }
        release_member_buffers(record);
        const auto* head = reinterpret_cast<const uint8_t*>(&record.head);
        const auto* pair = reinterpret_cast<const uint8_t*>(&record.packed[0]);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const ReleaseMemberBuffersChange& change =
                release_member_buffers_changes[item.first_change + index];
            if (change.buffer == release_member_buffers_object) {
                OA_CHECK(change.offset < sizeof record.head);
                OA_CHECK(head[change.offset] == change.value);
            } else {
                OA_CHECK(change.buffer == release_member_buffers_packed);
                OA_CHECK(change.offset < sizeof record.packed[0]);
                OA_CHECK(pair[change.offset] == change.value);
            }
        }
        OA_CHECK(record.area_count == 0);
        OA_CHECK(record.packed_count == 0);
        OA_CHECK(record.head.areas.tag == 9);
        OA_CHECK(record.packed[0].mark == 11);
    }

    {
        auto game = std::make_unique<KingdomsGame>();
        for (const LoadAreasCase& item : load_areas_cases) {
            AreaFile file;
            const bool missing = std::strcmp(item.name, "missing") == 0;
            if (std::strcmp(item.name, "version two") == 0) {
                file.add_f32(2.f);
            } else if (std::strcmp(item.name, "version half") == 0) {
                file.add_f32(0.5f);
            }
            std::vector<AreaLoadRecord> records(1);
            int32_t count = 0;
            load_areas(
                missing ? "missing" : "areas",
                item.group_seat,
                item.seat_index,
                0,
                *game,
                records.data(),
                count,
                area_hooks(file)
            );
            OA_CHECK(count == 0);
            const LoadAreasCall& opened = load_areas_calls[item.first_call];
            OA_CHECK(opened.called == load_areas_calls_open_file);
            OA_CHECK(opened.result.buffer == -1);
            if (opened.result.offset == 0) {
                OA_CHECK(item.call_count == 1);
                OA_CHECK(file.closes == 0);
            } else {
                OA_CHECK(item.call_count == 3);
                OA_CHECK(
                    load_areas_calls[item.first_call + 1].called == load_areas_calls_read_file
                );
                OA_CHECK(
                    load_areas_calls[item.first_call + 2].called == load_areas_calls_close_file
                );
                OA_CHECK(file.closes == 1);
            }
        }
    }

    {
        // The two free calls drop list bases this store does not allocate.
        const OpenFirstListedMapCase& item = open_first_listed_map_cases[0];
        NameList list;
        list.first_count = 1;
        list.second_count = 1;
        MapListHooks hooks{};
        hooks.context = &list;
        hooks.list_map_files = list_names;
        hooks.open_listed_map = open_name;
        hooks.release_shared_text = release_name;
        open_first_listed_map(hooks);
        const OpenFirstListedMapCalled kept[] = {
            open_first_listed_map_calls_list_files,
            open_first_listed_map_calls_open_map,
            open_first_listed_map_calls_release_text,
            open_first_listed_map_calls_release_text,
        };
        uint32_t seen = 0;
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const OpenFirstListedMapCall& call =
                open_first_listed_map_calls[item.first_call + index];
            if (call.called == open_first_listed_map_calls_free_list) {
                continue;
            }
            if (seen < 4) {
                OA_CHECK(call.called == kept[seen]);
            }
            ++seen;
        }
        OA_CHECK(seen == list.calls.size());
        OA_CHECK(list.calls[0] == "list");
        OA_CHECK(list.calls[1] == "open:c.kmp");
        OA_CHECK(list.calls[2] == "drop:c.kmp");
        OA_CHECK(list.calls[3] == "drop:a.map");
    }
}

} // namespace

int main() {
    check_space_and_names();
    check_stamp_and_refresh();
    check_stamp_edges();
    check_refresh_edges();
    check_clamp();
    check_free_cell();
    check_decode();
    check_map_list();
    check_member_release();
    check_load();
    check_bounds();
    check_release_maps();
    check_program_cases();
    OA_CHECK(area_not_implemented().empty());
    return oa::test::check_exit_status();
}
