// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight disks, free cells, typed fields, and the lists a map load builds,
// against hand-built match state.

#include "oa/kingdoms/sim/map/areas.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>
#include <sys/wait.h>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::map::AreaHooks;
using oa::kingdoms::sim::map::AreaRecord;
using oa::kingdoms::sim::map::CellHeightHooks;
using oa::kingdoms::sim::map::HeightGrid;
using oa::kingdoms::sim::map::LoadedMapHooks;
using oa::kingdoms::sim::map::LoadedPictures;
using oa::kingdoms::sim::map::LosDisk;
using oa::kingdoms::sim::map::MapListHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::MemberBuffers;
using oa::kingdoms::sim::map::MemberRecord;
using oa::kingdoms::sim::map::NameRecord;
using oa::kingdoms::sim::map::PictureBody;
using oa::kingdoms::sim::map::PictureRow;
using oa::kingdoms::sim::map::SeatRecord;
using oa::kingdoms::sim::map::SightHooks;
using oa::kingdoms::sim::map::TypedField;
using oa::kingdoms::sim::map::TypedInput;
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
using oa::kingdoms::sim::map::seat_record_limit;
using oa::kingdoms::sim::map::stamp_sight_disk;

// The caps below are named so a one-step edit of the header is visible here
// as a literal count, not as the constant itself.
constexpr int32_t kept_pair_cap = 32;
constexpr int32_t area_cap = 32;
constexpr int32_t seat_cap = 8;
constexpr int32_t name_cap = 256;
constexpr int32_t slot_cap = 10;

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

void put_name(NameRecord& record, const char* text) {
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

    NameRecord records[3]{};
    put_name(records[0], "alpha");
    put_name(records[1], "Beta");
    put_name(records[2], "");
    OA_CHECK(find_record_by_name(records, 3, "ALPHA") == 0);
    OA_CHECK(find_record_by_name(records, 3, "beta") == 1);
    OA_CHECK(find_record_by_name(records, 3, "") == 2);
    OA_CHECK(find_record_by_name(records, 3, "beta!") == -1);
    OA_CHECK(find_record_by_name(records, 3, "bet") == -1);
    OA_CHECK(find_record_by_name(nullptr, 3, "alpha") == -1);
    OA_CHECK(find_record_by_name(records, 0, "alpha") == -1);
    OA_CHECK(find_record_by_name(records, -1, "alpha") == -1);

    // Sixteen records are contiguous, so a scan can walk 4096 bytes and still
    // find the empty byte that follows them.
    auto block = std::make_unique<NameRecord[]>(16);
    auto* bytes = reinterpret_cast<unsigned char*>(block.get());
    std::memset(bytes, 'b', 4096);
    std::string long_name(4096, 'b');
    OA_CHECK(find_record_by_name(block.get(), 1, long_name.c_str()) == 0);
    std::memset(bytes, 'c', 4097);
    auto wide = std::make_unique<char[]>(4098);
    std::memset(wide.get(), 'c', 4097);
    wide[4097] = '\0';
    OA_CHECK(died([&] { (void)find_record_by_name(block.get(), 1, wide.get()); }));
}

struct DiskWorld {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsPlayer player{};
    KingdomsMatchSettings settings{};
    LosDisk disk{};
    std::vector<uint8_t> los;
    std::vector<uint16_t> sight;
    std::vector<uint8_t> heights;
    HeightGrid grid{};
    uint8_t effect[0x50]{};
    int effect_calls = 0;

    DiskWorld() {
        game->map_tiles_x = 8;
        game->map_tiles_y = 8;
        game->periodic_seat = 4;
        player.index = 1;
        player.los_pitch = 8;
        los.assign(64, 0);
        sight.assign(32, 0);
        heights.assign(128, 0);
        grid.bytes = heights.data();
        grid.columns = 8;
        grid.rows = 8;
    }
};

uint8_t* effect_object(void* context) {
    auto* world = static_cast<DiskWorld*>(context);
    ++world->effect_calls;
    return world->effect;
}

SightHooks sight_hooks(DiskWorld& world) {
    SightHooks hooks{};
    hooks.context = &world;
    hooks.effect_object = effect_object;
    return hooks;
}

void check_stamp_and_refresh() {
    DiskWorld world;
    auto hooks = sight_hooks(world);
    world.disk.live = 0;
    world.disk.cell_x = 2;
    world.disk.cell_z = 2;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        0,
        1,
        hooks
    );
    OA_CHECK(world.disk.live == 0);
    OA_CHECK(world.los[0] == 0);
    OA_CHECK(world.effect_calls == 0);

    world.disk.live = 1;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        7,
        1,
        hooks
    );
    OA_CHECK(world.disk.live == 1);
    OA_CHECK(world.los[2 + 2 * 8] == 0);

    world.disk.live = 0;
    world.disk.sight_distance = 32;
    world.disk.extent = 1;
    world.disk.height = 2;
    world.player.index = 1;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        1,
        1,
        hooks
    );
    OA_CHECK(world.disk.live == 1);
    OA_CHECK(world.los[2 + 2 * 8] == 1);
    OA_CHECK(world.los[0 + 2 * 8] == 1);
    OA_CHECK(world.sight[2 + 2 * 4] == 2);
    OA_CHECK(world.sight[0 + 2 * 4] == 2);
    OA_CHECK(world.effect_calls == 0);

    world.los[0 + 2 * 8] = 0;
    world.sight[0 + 2 * 4] = 0;
    world.disk.height = 1;
    world.disk.live = 0;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        1,
        0,
        hooks
    );
    OA_CHECK(world.los[0 + 2 * 8] == 0);
    OA_CHECK(world.sight[0 + 2 * 4] == 0);

    world.disk.live = 0;
    world.disk.height = 0;
    world.los.assign(64, 0);
    world.sight.assign(32, 0);
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        1,
        1,
        hooks
    );
    OA_CHECK(world.los[3 + 3 * 8] == 1);
    OA_CHECK(world.los[0 + 2 * 8] == 0);

    world.player.index = 16;
    world.disk.live = 0;
    world.disk.height = 2;
    world.los[2 + 2 * 8] = 0;
    world.sight[2 + 2 * 4] = 0;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        1,
        1,
        hooks
    );
    OA_CHECK(world.sight[2 + 2 * 4] == 0);
    OA_CHECK(world.los[2 + 2 * 8] == 1);

    world.player.index = 4;
    world.game->periodic_seat = 4;
    world.disk.live = 1;
    world.los[2 + 2 * 8] = 0;
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        0,
        0,
        hooks
    );
    OA_CHECK(world.disk.live == 0);
    OA_CHECK(world.los[2 + 2 * 8] == 255);
    OA_CHECK(world.effect_calls == 1);
    OA_CHECK(world.effect[0x48] == 1);
    OA_CHECK(world.effect[0x47] == 0);

    world.disk.cell_x = 100;
    world.disk.cell_z = 100;
    world.disk.live = 0;
    world.disk.sight_distance = 0;
    const uint8_t before = world.los[0];
    stamp_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.sight.data(),
        world.grid,
        1,
        1,
        hooks
    );
    OA_CHECK(world.disk.live == 1);
    OA_CHECK(world.los[0] == before);

    world.disk = {};
    world.disk.pos_x = 32 << 16;
    world.disk.pos_y = 10 << 16;
    world.disk.pos_z = 32 << 16;
    world.disk.cell_x = 1;
    world.disk.cell_z = 1;
    world.disk.height = 15;
    world.disk.extent = 0;
    world.los.assign(64, 0);
    world.sight.assign(32, 0);
    world.effect_calls = 0;
    refresh_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.sight.data(),
        world.grid,
        hooks
    );
    OA_CHECK(world.disk.cell_x == 1);
    OA_CHECK(world.disk.height == 15);
    OA_CHECK(world.los[1 + 8] == 0);

    world.disk.height = 16;
    world.settings.mapping_on = 1;
    world.player.index = 0;
    world.game->periodic_seat = 9;
    refresh_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.sight.data(),
        world.grid,
        hooks
    );
    OA_CHECK(world.disk.cell_x == 1);
    OA_CHECK(world.disk.cell_z == 1);
    OA_CHECK(world.disk.height == 10);
    OA_CHECK(world.los[1 + 8] == 1);
    OA_CHECK(world.sight[1 + 4] == 1);

    world.los.assign(64, 0);
    world.sight.assign(32, 0);
    world.disk.pos_x = static_cast<int32_t>(0xffff0000u);
    world.disk.cell_x = 3;
    world.disk.height = 0;
    world.settings.mapping_on = 0;
    refresh_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.sight.data(),
        world.grid,
        hooks
    );
    OA_CHECK(world.disk.cell_x == 0);
    OA_CHECK(world.los[0] == 0);

    world.disk.pos_x = static_cast<int32_t>(0xffe00000u);
    world.disk.cell_x = 0;
    world.disk.cell_z = 1;
    world.disk.height = 0;
    world.disk.live = 0;
    refresh_sight_disk(
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.sight.data(),
        world.grid,
        hooks
    );
    OA_CHECK(world.disk.cell_x == -1);
    OA_CHECK(world.los[0] == 0);

    auto unit = std::make_unique<KingdomsUnit>();
    unit->pos_x = 64 << 16;
    unit->pos_y = 0;
    unit->pos_z = 64 << 16;
    world.game->sea_level = 2;
    world.disk = {};
    world.los.assign(64, 0);
    clamp_height_above_sea(
        *unit,
        world.disk,
        world.player,
        world.los.data(),
        *world.game,
        world.settings,
        world.sight.data(),
        world.grid,
        hooks
    );
    OA_CHECK(unit->pos_y == 0);
    OA_CHECK(unit->pos_x == (64 << 16));
    OA_CHECK(world.disk.pos_y == 0x30000);
    OA_CHECK(unit->sight.pos_copy[1] == 0x30000);
    OA_CHECK(world.disk.pos_x == (64 << 16));
    OA_CHECK(world.disk.cell_x == 2);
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
    // The footprint snap has no body yet, so a cell that is free ends the program.
    OA_CHECK(died([&] {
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
    }));

    world.units[1].flags = 0;
    OA_CHECK(died([&] {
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
    }));

    world.plots[0].ground_unit = 0;
    world.def->bmcode = 0;
    OA_CHECK(died([&] {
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
    }));

    window.x0 = 0;
    window.x1 = 2;
    window.z0 = 0;
    window.z1 = 0;
    world.def->bmcode = 1;
    for (MapPlot& plot : world.plots) {
        plot.ground_unit = 1;
    }
    world.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
    OA_CHECK(died([&] {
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
    }));

    world.game->map_tiles_x = 40000;
    world.game->map_tiles_y = 1;
    window.x0 = 40000;
    window.x1 = 40000;
    window.z0 = 0;
    window.z1 = 0;
    OA_CHECK(died([&] {
        find_free_cell(x, y, z, &window, world.def.get(), *world.game, nullptr, nullptr, 0, hooks);
    }));
}

void put_text(TypedInput& in, int offset, const char* text) {
    std::memcpy(reinterpret_cast<char*>(&in) + offset, text, std::strlen(text) + 1);
}

uint32_t unit_type(void*, const char*) {
    return 0x12345u;
}

void check_decode() {
    NameRecord records[2]{};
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
    put_text(in, 0x84, "missing");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.type_word == 0x2345);
    OA_CHECK(out.first == 6);
    OA_CHECK(out.name_index == -1);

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
    put_text(in, 4, "Player 4");
    put_text(in, 0x44, "Gate");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 3);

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
    in.type = 0x12;
    put_text(in, 4, "15");
    decode_typed_fields(records, 2, out, in, hooks);
    OA_CHECK(out.first == 15);
    OA_CHECK(out.second == 0);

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
};

void list_names(
    void* context,
    const char** first,
    int32_t* first_count,
    const char** second,
    int32_t* second_count
) {
    auto* list = static_cast<NameList*>(context);
    list->calls.emplace_back("list");
    const int32_t first_n = list->first_count < 4 ? list->first_count : 4;
    for (int32_t index = 0; index < first_n; ++index) {
        first[index] = list->first[index];
    }
    const int32_t second_room =
        list->second_count < map_name_limit ? list->second_count : map_name_limit;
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
    MemberBuffers buffers{};
    buffers.tag_areas = 9;
    buffers.area_items[0].name[0] = 'Z';
    buffers.area_count = 3;
    buffers.areas.begin = 4;
    buffers.mid.begin = 5;
    buffers.high.begin = 6;
    for (int32_t index = 0; index < member_slot_count; ++index) {
        buffers.slots[index].tag = static_cast<uint8_t>(index + 1);
        buffers.slots[index].first.begin = 20 + index;
        buffers.slots[index].second.begin = 40 + index;
    }
    MemberRecord records[2]{};
    records[0].head[0] = 11;
    records[0].head[4] = 12;
    records[0].gap[0] = 13;
    records[0].low.begin = 70;
    records[0].high.begin = 80;
    records[1].low.end = 90;
    buffers.records = records;
    buffers.record_count = 2;
    release_member_buffers(buffers);
    OA_CHECK(buffers.tag_areas == 9);
    OA_CHECK(buffers.area_items[0].name[0] == 'Z');
    OA_CHECK(buffers.area_count == 0);
    OA_CHECK(buffers.areas.begin == 0);
    OA_CHECK(buffers.mid.begin == 0);
    OA_CHECK(buffers.high.begin == 0);
    OA_CHECK(buffers.records == nullptr);
    OA_CHECK(buffers.record_count == 0);
    OA_CHECK(records[0].head[0] == 11);
    OA_CHECK(records[0].head[4] == 12);
    OA_CHECK(records[0].gap[0] == 13);
    OA_CHECK(records[0].low.begin == 0);
    OA_CHECK(records[0].high.begin == 0);
    OA_CHECK(records[1].low.end == 0);
    for (int32_t index = 0; index < member_slot_count; ++index) {
        OA_CHECK(buffers.slots[index].tag == static_cast<uint8_t>(index + 1));
        OA_CHECK(buffers.slots[index].first.begin == 0);
        OA_CHECK(buffers.slots[index].second.begin == 0);
    }
}

struct AreaFile {
    std::vector<uint8_t> bytes;
    int32_t pos = 0;
    bool overflow = false;
    int closes = 0;
    std::vector<int32_t> seeks;
    std::vector<std::string> packs;

    void add_bytes(const void* data, int32_t size) {
        const auto* raw = static_cast<const uint8_t*>(data);
        bytes.insert(bytes.end(), raw, raw + size);
    }

    void add_i32(int32_t value) { add_bytes(&value, 4); }

    void add_f32(float value) { add_bytes(&value, 4); }

    void add_pad(int32_t size) { bytes.insert(bytes.end(), static_cast<std::size_t>(size), 0); }
};

void* open_area(void* context, const char* path) {
    auto* file = static_cast<AreaFile*>(context);
    if (std::strcmp(path, "missing") == 0) {
        return nullptr;
    }
    return file;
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

void close_area(void* context, void*) {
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

void pack_area(void* context, uint8_t* pair, const uint8_t* kept) {
    auto* file = static_cast<AreaFile*>(context);
    std::memcpy(pair, kept, 0x20);
    pair[1] = 0xab;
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
    MemberBuffers scratch{};
    SeatRecord seats[16]{};
    int32_t seat_count = 0;
    auto hooks = area_hooks(closed);
    load_areas("areas", 0, 3, 9, *game, scratch, seats, seat_count, hooks);
    OA_CHECK(closed.closes == 1);
    OA_CHECK(seat_count == 0);
    OA_CHECK(scratch.tag_areas == 0);

    AreaFile missing;
    load_areas("missing", 0, 3, 9, *game, scratch, seats, seat_count, area_hooks(missing));
    OA_CHECK(missing.closes == 0);
    OA_CHECK(seat_count == 0);

    AreaFile file = sample_file();
    hooks = area_hooks(file);
    load_areas("areas", 0, 3, 9, *game, scratch, seats, seat_count, hooks);
    OA_CHECK(!file.overflow);
    OA_CHECK(file.closes == 1);
    OA_CHECK(file.seeks.size() == 2);
    OA_CHECK(file.seeks[0] == 0x118);
    OA_CHECK(file.seeks[1] == 0x354);
    OA_CHECK(seat_count == 1);
    OA_CHECK(seats[0].seat == 3);
    OA_CHECK(seats[0].nested_count == 2);
    OA_CHECK(seats[0].nested[0][1] == 0xab);
    OA_CHECK(seats[0].nested[0][8] == 1);
    OA_CHECK(seats[0].nested[0][0x18] == 2);
    OA_CHECK(seats[0].nested[1][8] == 2);
    OA_CHECK(seats[0].nested[1][0x18] == 3);
    OA_CHECK(seats[0].note_count == 1);
    OA_CHECK(seats[0].notes[0].code == 0x73);
    OA_CHECK(seats[0].notes[0].value == 9);
    OA_CHECK(std::strcmp(scratch.area_items[0].name, "Anywhere") == 0);
    OA_CHECK(scratch.area_items[0].x0 == -10000);
    OA_CHECK(scratch.area_items[0].z0 == -10000);
    OA_CHECK(scratch.area_items[0].x1 == 10020);
    OA_CHECK(scratch.area_items[0].z1 == 10030);
    OA_CHECK(std::strcmp(scratch.area_items[1].name, "North") == 0);
    OA_CHECK(scratch.area_items[1].x0 == 1);
    OA_CHECK(scratch.area_items[1].z1 == 4);
    OA_CHECK(scratch.area_count == 0);
    const auto tag = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&scratch) >> 24);
    OA_CHECK(scratch.tag_areas == tag);
    OA_CHECK(scratch.tag_records == tag);
    OA_CHECK(scratch.slots[0].tag == tag);
    OA_CHECK(scratch.slots[member_slot_count - 1].tag_b == tag);
    OA_CHECK(file.packs.size() == 2);

    AreaFile tagged;
    tagged.add_f32(1.f);
    tagged.add_i32(0);
    tagged.add_i32(0);
    tagged.add_i32(1);
    tagged.add_i32(1);
    add_item(tagged, 1, 0);
    tagged.add_i32(0);
    MemberBuffers tagged_scratch{};
    int32_t tagged_count = 0;
    SeatRecord tagged_seats[2]{};
    load_areas(
        "areas",
        0x01000000,
        1,
        0,
        *game,
        tagged_scratch,
        tagged_seats,
        tagged_count,
        area_hooks(tagged)
    );
    OA_CHECK(tagged_seats[0].nested_count == 1);
    OA_CHECK(tagged_seats[0].nested[0][0] == 1);
    OA_CHECK(tagged_seats[0].nested[0][0x10] == 1);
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

void check_bounds() {
    OA_CHECK(area_pair_limit == kept_pair_cap);
    OA_CHECK(area_record_limit == area_cap);
    OA_CHECK(seat_record_limit == seat_cap);
    OA_CHECK(map_name_limit == name_cap);
    OA_CHECK(member_slot_count == slot_cap);

    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 1;
    game->map_tiles_y = 1;
    MemberBuffers scratch{};
    SeatRecord seats[2]{};
    int32_t count = 0;
    AreaFile full = pair_file(kept_pair_cap);
    load_areas("areas", 0, 0, 0, *game, scratch, seats, count, area_hooks(full));
    OA_CHECK(count == 1);
    OA_CHECK(seats[0].nested_count == kept_pair_cap);
    OA_CHECK(died([&] {
        AreaFile over = pair_file(kept_pair_cap + 1);
        MemberBuffers over_scratch{};
        SeatRecord over_seats[2]{};
        int32_t over_count = 0;
        load_areas("areas", 0, 0, 0, *game, over_scratch, over_seats, over_count, area_hooks(over));
    }));

    SeatRecord many[16]{};
    int32_t many_count = 0;
    for (int32_t index = 0; index < seat_cap; ++index) {
        AreaFile one = pair_file(0);
        load_areas("areas", 0, index, 0, *game, scratch, many, many_count, area_hooks(one));
    }
    OA_CHECK(many_count == seat_cap);
    OA_CHECK(died([&] {
        AreaFile one = pair_file(0);
        load_areas("areas", 0, 0, 0, *game, scratch, many, many_count, area_hooks(one));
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
    PictureRow full_rows[] = {&full};

    void* partial_slots[] = {&effect_b};
    PictureBody partial{};
    partial.slot_count = 1;
    partial.slots = partial_slots;
    partial.extra = &effect_b;
    PictureRow partial_rows[] = {&partial};

    void* free_slots[] = {&effect_a};
    PictureBody freed{};
    freed.slot_count = 4;
    freed.slots = free_slots;
    PictureRow free_rows[] = {&freed};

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
    OA_CHECK(pictures.colorlogos_tail == nullptr);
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

} // namespace

int main() {
    check_space_and_names();
    check_stamp_and_refresh();
    check_free_cell();
    check_decode();
    check_map_list();
    check_member_release();
    check_load();
    check_bounds();
    check_release_maps();
    OA_CHECK(area_not_implemented().empty());
    return oa::test::check_exit_status();
}
