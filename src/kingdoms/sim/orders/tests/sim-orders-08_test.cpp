// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Nearby units, the build drawn from a seat picture, and the cell class.

#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using orders::CellSearch;
using orders::NearbyHooks;
using orders::NearbyPlot;
using orders::NearbyUnitList;
using orders::ProbeCells;
using orders::SearchGrid;
using orders::SeatPicture;
using orders::WorldPoint;

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x00001000u;

struct World {
    KingdomsUnitDef def{};
    KingdomsWeapon defined{};
    KingdomsWeapon live{};
    KingdomsPlayer owner{};
    uint32_t self_bits = 0;
    uint32_t slot_bits = 0;
    uint32_t words[4]{};
    const char* side_match = "AR";
    const char* side_other = "AR";
    const KingdomsUnitDef* factory = nullptr;
    uint8_t yard_byte = 0;
    const uint16_t* entries = nullptr;
    int32_t limit_result = 1;
    int32_t limit_seen = -1;
    uint8_t extra = 0;
    uint8_t stone = 0;
    uint8_t freeze = 0;
    uint8_t hold = 0;
    int32_t ranges[2]{100, 100};
    int range_calls = 0;
    int32_t damage = 1;
    int32_t min_range = 0;
    int32_t min_only_y = -1;
    int min_calls = 0;
    int32_t divisor = 4;
    int divisor_calls = 0;
    int16_t gap_y0 = 0;
    int16_t gap_y1 = 0;
    int heading_calls = 0;
    uint16_t marks = 0;
    int refresh_calls = 0;
    int priority_calls = 0;
    SeatPicture* priority_arg = nullptr;
    int init_calls = 0;
    SeatPicture* init_return = nullptr;
    uint8_t accept = 1;
    uint32_t cell_written = 0;
    int feature_calls = 0;
    int yard_calls = 0;
    const NearbyPlot* plot = nullptr;
    int plot_calls = 0;
    int32_t plot_xs[8]{};
    int32_t plot_zs[8]{};
    uint8_t gate_byte = 1;
    int gate_calls = 0;
    int32_t occupied_result = 6;
    int occupied_calls = 0;
    int32_t occupied_x = 0;
    int32_t occupied_y = -1;
    int32_t occupied_z = 0;
    void* occupied_probe = nullptr;
    int32_t sight = 1;
    int which_seen = -1;
    bool null_weapon = false;
    bool null_owner = false;
    bool null_def = false;
    NearbyHooks hooks{};

    World() { bind(); }

    void bind() {
        hooks.context = this;
        hooks.unit_definition = &World::on_def;
        hooks.defined_weapon = &World::on_defined;
        hooks.slot_weapon = &World::on_slot;
        hooks.unit_owner = &World::on_owner;
        hooks.motion_marks = &World::on_marks;
        hooks.category_words = &World::on_categories;
        hooks.side_text = &World::on_side;
        hooks.yard_mark = &World::on_yard;
        hooks.build_entries = &World::on_entries;
        hooks.type_limit = &World::on_limit;
        hooks.refresh_counts = &World::on_refresh;
        hooks.init_picture = &World::on_init;
        hooks.write_priorities = &World::on_priority;
        hooks.behavior_extra = &World::on_extra;
        hooks.behavior_stone = &World::on_stone;
        hooks.behavior_freeze = &World::on_freeze;
        hooks.behavior_hold = &World::on_hold;
        hooks.weapon_range = &World::on_range;
        hooks.weapon_damage = &World::on_damage;
        hooks.weapon_min_range = &World::on_min;
        hooks.damage_divisor = &World::on_divisor;
        hooks.heading_between = &World::on_heading;
        hooks.feature_cell = &World::on_feature;
        hooks.yard_cell = &World::on_yard_cell;
        hooks.plot_at = &World::on_plot;
        hooks.squad_gate = &World::on_gate;
        hooks.occupied_cell = &World::on_occupied;
        hooks.sight_bit = &World::on_sight;
        def.trait_flags = 0x00008000u;
    }

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit& unit) {
        auto* self = static_cast<World*>(ctx);
        if (self->null_def)
            return nullptr;
        if (unit.type_index == 1)
            return &self->def;
        return &self->def;
    }

    static const KingdomsWeapon* on_defined(void* ctx, const KingdomsUnitDef&, int32_t) {
        auto* self = static_cast<World*>(ctx);
        return self->null_weapon ? nullptr : &self->defined;
    }

    static const KingdomsWeapon* on_slot(void* ctx, const KingdomsUnit&, int32_t) {
        return &static_cast<World*>(ctx)->live;
    }

    static KingdomsPlayer* on_owner(void* ctx, const KingdomsUnit&) {
        auto* self = static_cast<World*>(ctx);
        return self->null_owner ? nullptr : &self->owner;
    }

    static uint16_t on_marks(void* ctx, const KingdomsUnit&) {
        return static_cast<World*>(ctx)->marks;
    }

    static const uint32_t* on_categories(void* ctx, const KingdomsUnitDef&, int32_t which) {
        auto* self = static_cast<World*>(ctx);
        self->which_seen = which;
        if (which == 3)
            return &self->self_bits;
        return &self->slot_bits;
    }

    static const char* on_side(void* ctx, const KingdomsUnitDef& definition) {
        auto* self = static_cast<World*>(ctx);
        if (self->factory != nullptr && &definition == self->factory)
            return self->side_match;
        return self->side_other;
    }

    static const uint8_t* on_yard(void* ctx, const KingdomsUnitDef&) {
        return &static_cast<World*>(ctx)->yard_byte;
    }

    static const uint16_t* on_entries(void* ctx, const KingdomsUnitDef&) {
        return static_cast<World*>(ctx)->entries;
    }

    static int32_t on_limit(void* ctx, int32_t, uint32_t, int32_t limit_word) {
        auto* self = static_cast<World*>(ctx);
        self->limit_seen = limit_word;
        return self->limit_result;
    }

    static void on_refresh(void* ctx, SeatPicture&) {
        static_cast<World*>(ctx)->refresh_calls += 1;
    }

    static SeatPicture* on_init(void* ctx, SeatPicture&, int32_t) {
        auto* self = static_cast<World*>(ctx);
        self->init_calls += 1;
        return self->init_return;
    }

    static void on_priority(void* ctx, SeatPicture* picture) {
        auto* self = static_cast<World*>(ctx);
        self->priority_calls += 1;
        self->priority_arg = picture;
    }

    static uint8_t on_extra(void* ctx, const KingdomsWeapon&) {
        return static_cast<World*>(ctx)->extra;
    }

    static uint8_t on_stone(void* ctx, const KingdomsWeapon&) {
        return static_cast<World*>(ctx)->stone;
    }

    static uint8_t on_freeze(void* ctx, const KingdomsWeapon&) {
        return static_cast<World*>(ctx)->freeze;
    }

    static uint8_t on_hold(void* ctx, const KingdomsWeapon&) {
        return static_cast<World*>(ctx)->hold;
    }

    static int32_t on_range(void* ctx, const KingdomsUnit&, uint32_t) {
        auto* self = static_cast<World*>(ctx);
        const int32_t value = self->ranges[self->range_calls < 2 ? self->range_calls : 1];
        self->range_calls += 1;
        return value;
    }

    static int32_t on_damage(void* ctx, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
        return static_cast<World*>(ctx)->damage;
    }

    static int32_t on_min(void* ctx, const KingdomsUnit&, const KingdomsUnit& target, uint32_t) {
        auto* self = static_cast<World*>(ctx);
        self->min_calls += 1;
        if (self->min_only_y >= 0 && target.pos_y != self->min_only_y)
            return 0;
        return self->min_range;
    }

    static int32_t on_divisor(void* ctx, const KingdomsWeapon&, const KingdomsUnit&) {
        auto* self = static_cast<World*>(ctx);
        self->divisor_calls += 1;
        return self->divisor;
    }

    static int16_t on_heading(void* ctx, const WorldPoint&, const WorldPoint& to) {
        auto* self = static_cast<World*>(ctx);
        self->heading_calls += 1;
        return to.y == 0 ? self->gap_y0 : self->gap_y1;
    }

    static uint8_t
    on_feature(void* ctx, SeatPicture&, const KingdomsUnitDef&, uint32_t, uint32_t& cell) {
        auto* self = static_cast<World*>(ctx);
        self->feature_calls += 1;
        cell = self->cell_written;
        return self->accept;
    }

    static uint8_t
    on_yard_cell(void* ctx, SeatPicture&, const KingdomsUnitDef&, uint32_t, uint32_t& cell) {
        auto* self = static_cast<World*>(ctx);
        self->yard_calls += 1;
        cell = self->cell_written;
        return self->accept;
    }

    static const NearbyPlot* on_plot(void* ctx, int32_t x, int32_t z) {
        auto* self = static_cast<World*>(ctx);
        if (self->plot_calls < 8) {
            self->plot_xs[self->plot_calls] = x;
            self->plot_zs[self->plot_calls] = z;
        }
        self->plot_calls += 1;
        return self->plot;
    }

    static uint8_t on_gate(void* ctx, const KingdomsPlayer&) {
        auto* self = static_cast<World*>(ctx);
        self->gate_calls += 1;
        return self->gate_byte;
    }

    static int32_t on_occupied(void* ctx, void* probe, int32_t x, int32_t y, int32_t z) {
        auto* self = static_cast<World*>(ctx);
        self->occupied_calls += 1;
        self->occupied_probe = probe;
        self->occupied_x = x;
        self->occupied_y = y;
        self->occupied_z = z;
        return self->occupied_result;
    }

    static int32_t on_sight(void* ctx, const SearchGrid&, uint8_t, int32_t, int32_t) {
        return static_cast<World*>(ctx)->sight;
    }
};

World* g_world = nullptr;

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    return unit;
}

SeatPicture picture_with(KingdomsUnit** units, int32_t count, NearbyUnitList SeatPicture::* list) {
    SeatPicture picture{};
    (picture.*list).units = units;
    (picture.*list).count = count;
    (picture.*list).capacity = count;
    return picture;
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_missing_picture() {
    SeatPicture* seats[11] = {};
    orders::read_picture_build_dword(0, seats);
}

void abort_unset_definition() {
    KingdomsUnit unit = living();
    KingdomsUnit* store[1] = {&unit};
    SeatPicture picture = picture_with(store, 1, &SeatPicture::yard);
    SeatPicture* seats[11] = {&picture};
    NearbyUnitList out{};
    KingdomsUnit* out_store[4] = {};
    out.units = out_store;
    out.capacity = 4;
    WorldPoint point{};
    NearbyHooks hooks{};
    orders::append_yard_units_inside_radius(0, point, 1, out, seats, hooks);
}

void abort_full_list() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(6000);
    NearbyUnitList out{storage.get(), 5001, 6000};
    SeatPicture* seats[11] = {&picture};
    WorldPoint point{};
    orders::sim_insert_sorted(0, point, 1, 99, out, seats);
}

void abort_player() {
    World world;
    g_world = &world;
    uint32_t classes[1] = {3u};
    SearchGrid grid{};
    grid.width = 1;
    grid.height = 1;
    grid.span_x = 1;
    grid.span_z = 1;
    grid.classes = classes;
    CellSearch search{};
    search.grid = &grid;
    search.seat = 255;
    search.depth = 1;
    auto game = std::make_unique<KingdomsGame>();
    KingdomsUnit pool[1]{};
    (void)orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks);
}
#endif

void check_names() {
    OA_CHECK(orders::nearby_units_not_implemented.empty());
}

void check_readers_and_anchor() {
    SeatPicture picture{};
    picture.build_dword = 44;
    picture.stored_dword = -8;
    picture.second_list_flag = 3;
    picture.anchor = WorldPoint{11, 22, 33};
    SeatPicture* seats[11] = {};
    seats[4] = &picture;
    OA_CHECK(orders::read_picture_build_dword(4, seats) == 44);
    OA_CHECK(orders::read_picture_stored_dword(4, seats) == -8);
    OA_CHECK(orders::read_picture_second_list_flag(4, seats) == 3);
    WorldPoint out{1, 1, 1};
    orders::copy_picture_anchor(4, out, seats);
    OA_CHECK(out.x == 11);
    OA_CHECK(out.y == 22);
    OA_CHECK(out.z == 33);
    auto game = std::make_unique<KingdomsGame>();
    game->map_pixels_x = 3;
    WorldPoint mirrored{7, 7, 7};
    orders::copy_picture_anchor_mirrored(4, 55, mirrored, seats, *game);
    OA_CHECK(mirrored.x == 196597);
    OA_CHECK(mirrored.y == 0);
    OA_CHECK(mirrored.z == 196575);
}

void check_radius_walks() {
    KingdomsUnit near = living();
    KingdomsUnit far = living();
    far.pos_x = 0x20000;
    KingdomsUnit held = living();
    held.flags = k_alive | k_held;
    KingdomsUnit dead{};
    KingdomsUnit wrapped = living();
    wrapped.pos_x = static_cast<int32_t>(0x80000000u);
    wrapped.pos_z = static_cast<int32_t>(0x80000000u);
    KingdomsUnit* primary[4] = {&near, &far, &held, &dead};
    SeatPicture picture = picture_with(primary, 4, &SeatPicture::primary);
    int8_t weights[2] = {7, -3};
    picture.weights = weights;
    near.type_index = 0;
    KingdomsUnit second = living();
    second.type_index = 1;
    KingdomsUnit* second_store[1] = {&second};
    picture.second = NearbyUnitList{second_store, 1, 1};
    picture.second_list_flag = 1;
    SeatPicture* seats[11] = {};
    seats[9] = &picture;
    seats[10] = &picture;
    WorldPoint origin{};
    OA_CHECK(orders::any_unit_inside_radius(9, origin, 0, seats) == 1);
    OA_CHECK(orders::any_unit_inside_radius(10, origin, 0, seats) == 0);
    OA_CHECK(orders::any_unit_inside_radius(-1, origin, 0, seats) == 0);
    KingdomsUnit* only_far[1] = {&far};
    SeatPicture far_only = picture_with(only_far, 1, &SeatPicture::primary);
    seats[9] = &far_only;
    OA_CHECK(orders::any_unit_inside_radius(9, origin, 2, seats) == 1);
    OA_CHECK(orders::any_unit_inside_radius(9, origin, 1, seats) == 0);
    seats[9] = &picture;
    KingdomsUnit* just_wrap[1] = {&wrapped};
    SeatPicture wrap_picture = picture_with(just_wrap, 1, &SeatPicture::primary);
    seats[0] = &wrap_picture;
    OA_CHECK(orders::any_unit_inside_radius(0, origin, 0, seats) == 1);

    seats[9] = &picture;
    OA_CHECK(orders::sum_weights_inside_radius(9, origin, 0, seats) == 7);
    KingdomsUnit both[2] = {living(), living()};
    both[1].type_index = 1;
    KingdomsUnit* both_ptr[2] = {&both[0], &both[1]};
    SeatPicture weighted = picture_with(both_ptr, 2, &SeatPicture::primary);
    weighted.weights = weights;
    seats[1] = &weighted;
    OA_CHECK(orders::sum_weights_inside_radius(1, origin, 0, seats) == 4);

    KingdomsUnit* out_store[4] = {};
    NearbyUnitList out{out_store, 0, 4};
    orders::sim_insert_sorted(9, origin, 0, 99, out, seats);
    OA_CHECK(out.count == 1);
    OA_CHECK(out_store[0] == &near);
    out.count = 0;
    picture.primary.count = 0;
    orders::sim_insert_sorted(9, origin, 0, 99, out, seats);
    OA_CHECK(out.count == 1);
    OA_CHECK(out_store[0] == &second);
    out.count = 0;
    picture.second_list_flag = 0;
    orders::sim_insert_sorted(9, origin, 0, 99, out, seats);
    OA_CHECK(out.count == 0);
    orders::sim_insert_sorted(10, origin, 0, 99, out, seats);
    OA_CHECK(out.count == 0);

    KingdomsUnit third = living();
    KingdomsUnit* third_store[1] = {&third};
    picture.third = NearbyUnitList{third_store, 1, 1};
    out.count = 0;
    orders::append_third_list_inside_radius(9, origin, 0, 77, out, seats);
    OA_CHECK(out.count == 1);
    OA_CHECK(out_store[0] == &third);
    orders::append_third_list_inside_radius(-1, origin, 0, 77, out, seats);
    OA_CHECK(out.count == 1);
}

void check_yard_open_close() {
    World world;
    KingdomsUnit yard = living();
    yard.flags = 0;
    yard.activity = 1;
    world.def.trait_flags = 0x00000100u | 0x00000200u;
    KingdomsUnit* store[1] = {&yard};
    SeatPicture picture = picture_with(store, 1, &SeatPicture::yard);
    SeatPicture* seats[11] = {&picture};
    KingdomsUnit* out_store[2] = {};
    NearbyUnitList out{out_store, 0, 2};
    WorldPoint origin{};
    orders::append_yard_units_inside_radius(0, origin, 0, out, seats, world.hooks);
    OA_CHECK(out.count == 1);
    OA_CHECK(out_store[0] == &yard);
    yard.activity = 0;
    out.count = 0;
    orders::append_yard_units_inside_radius(0, origin, 0, out, seats, world.hooks);
    OA_CHECK(out.count == 0);
    yard.activity = 1;
    world.def.trait_flags = 0x00000100u;
    orders::append_yard_units_inside_radius(0, origin, 0, out, seats, world.hooks);
    OA_CHECK(out.count == 0);

    SeatPicture storage{};
    SeatPicture replacement{};
    world.init_return = &replacement;
    SeatPicture* open_seats[11] = {&storage};
    orders::open_seat_picture(0, &storage, open_seats, world.hooks);
    OA_CHECK(open_seats[0] == &replacement);
    OA_CHECK(world.init_calls == 1);
    OA_CHECK(world.priority_calls == 1);
    OA_CHECK(world.priority_arg == &replacement);
    orders::open_seat_picture(1, nullptr, open_seats, world.hooks);
    OA_CHECK(open_seats[1] == nullptr);
    OA_CHECK(world.priority_arg == nullptr);
    orders::refresh_picture_counts(0, open_seats, world.hooks);
    OA_CHECK(world.refresh_calls == 1);
    orders::refresh_picture_counts(2, open_seats, world.hooks);
    OA_CHECK(world.refresh_calls == 1);
    open_seats[3] = &storage;
    storage.primary.count = 4;
    orders::close_seat_picture(3, open_seats);
    OA_CHECK(open_seats[3] == nullptr);
    OA_CHECK(storage.primary.count == 0);
    orders::close_seat_picture(4, open_seats);
    OA_CHECK(open_seats[4] == nullptr);
}

void check_weight_draw_snap() {
    World world;
    SeatPicture picture{};
    int16_t limits[101] = {};
    uint8_t counts[101] = {};
    int8_t priorities[101] = {};
    limits[7] = 15;
    counts[7] = 40;
    priorities[7] = 50;
    counts[8] = 40;
    priorities[8] = -25;
    counts[9] = 100;
    priorities[9] = 100;
    counts[4] = 1;
    priorities[4] = 100;
    counts[0] = 1;
    priorities[0] = 100;
    picture.limits = limits;
    picture.limit_counts = counts;
    picture.priorities = priorities;
    SeatPicture* seats[11] = {&picture};
    OA_CHECK(orders::build_type_weight(0, 7u, seats, world.hooks) == 20);
    OA_CHECK(world.limit_seen == 15);
    OA_CHECK(orders::build_type_weight(0, 8u, seats, world.hooks) == -10);
    OA_CHECK(orders::build_type_weight(0, 9u, seats, world.hooks) == 100);
    world.limit_result = 0;
    OA_CHECK(orders::build_type_weight(0, 7u, seats, world.hooks) == 0);

    world.limit_result = 1;
    KingdomsUnitDef defs[5]{};
    KingdomsUnit factory{};
    world.factory = &defs[0];
    world.def.build_list_a = 1;
    uint16_t entries[2] = {4u, 0u};
    world.entries = entries;
    world.side_other = "AR";
    uint32_t state = 1;
    defs[0].build_list_a = 1;
    // The factory definition is the hooked record. The drawn side uses defs[type].
    world.factory = &world.def;
    world.def.build_list_a = 1;
    OA_CHECK(orders::draw_build_entry(0, factory, 0, defs, seats, state, world.hooks) == 4);
    world.side_other = "VR";
    state = 1;
    OA_CHECK(orders::draw_build_entry(0, factory, 0, defs, seats, state, world.hooks) == 0);
    world.side_other = "AR";
    entries[0] = 0;
    state = 1;
    OA_CHECK(orders::draw_build_entry(0, factory, 0, defs, seats, state, world.hooks) == 0);
    world.def.build_list_a = 0;
    OA_CHECK(orders::draw_build_entry(0, factory, 0, defs, seats, state, world.hooks) == 0);

    world.def.footprint_x = 4;
    world.cell_written = 0x00050007u;
    world.accept = 0;
    WorldPoint snapped{9, 9, 9};
    uint32_t cell = 1;
    orders::snap_build_cell(0, 0x00030000u, cell, world.def, snapped, seats, world.hooks);
    OA_CHECK(snapped.x == 9);
    OA_CHECK(snapped.y == 9);
    OA_CHECK(world.yard_calls == 1);
    OA_CHECK(world.feature_calls == 0);
    world.accept = 1;
    orders::snap_build_cell(0, 0x00030000u, cell, world.def, snapped, seats, world.hooks);
    OA_CHECK(snapped.x == 9437184);
    OA_CHECK(snapped.z == 6815744);
    OA_CHECK(snapped.y == 9);
    world.yard_byte = 0x80u;
    world.accept = 1;
    orders::snap_build_cell(0, 0x00030000u, cell, world.def, snapped, seats, world.hooks);
    OA_CHECK(world.feature_calls == 1);
}

KingdomsUnit* pick_pair(
    World& world,
    KingdomsUnit& first,
    KingdomsUnit& second,
    uint32_t& state,
    int32_t use_range,
    uint32_t motion
) {
    KingdomsUnit* listed[2] = {&first, &second};
    SeatPicture picture = picture_with(listed, 2, &SeatPicture::primary);
    SeatPicture* seats[11] = {};
    seats[0] = &picture;
    KingdomsUnit attacker = living();
    attacker.seat_byte = 0;
    attacker.motion = motion;
    KingdomsUnit* gathered_store[4] = {};
    NearbyUnitList gathered{gathered_store, 0, 4};
    return orders::sim_pick_nearby_slot(
        attacker, 0u, use_range, seats, gathered, state, 0, world.hooks
    );
}

void check_pick() {
    World world;
    world.divisor = 4;
    KingdomsUnit target = living();
    KingdomsUnit* listed[1] = {&target};
    SeatPicture picture = picture_with(listed, 1, &SeatPicture::primary);
    SeatPicture* seats[11] = {&picture};
    KingdomsUnit attacker = living();
    KingdomsUnit* gathered_store[4] = {};
    NearbyUnitList gathered{gathered_store, 0, 4};
    uint32_t state = 1;
    KingdomsUnit* chosen =
        orders::sim_pick_nearby_slot(attacker, 0x100u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    OA_CHECK(state == 1u);
    OA_CHECK(gathered.count == 0);
    OA_CHECK(world.range_calls == 1);

    world.def.trait_flags = 0;
    state = 1;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 1, world.hooks);
    OA_CHECK(chosen == &target);
    world.def.trait_flags = 0x00008000u;

    world.damage = 0;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    world.def.trait_flags = 0x00008000u | 0x10000000u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    world.def.trait_flags = 0x00008000u;
    world.damage = 1;

    world.self_bits = 1u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    OA_CHECK(world.which_seen == 3);
    world.self_bits = 0;

    world.hold = 1;
    world.def.capability_flags = 0x100000u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    world.def.capability_flags = 1u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    world.hold = 0;
    world.def.capability_flags = 0;

    world.defined.flags = 4u;
    world.def.trait_flags = 0x00008000u | 0x04000000u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    world.defined.flags = 0;
    world.def.trait_flags = 0x00008000u;
    world.live.flags = 4u;
    target.activity = 0x10u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    target.activity = 0;
    world.live.flags = 0;

    world.extra = 1;
    target.flags = k_alive;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    target.flags = k_alive | 1u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    world.extra = 0;
    target.flags = k_alive;

    world.live.flags = 0x4000u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    target.flags = k_alive | 2u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    world.live.flags = 0x8000u;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    world.live.flags = 0;
    target.flags = k_alive;

    world.min_range = 1;
    attacker.motion = 0;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    world.min_range = 0;

    world.null_weapon = true;
    world.range_calls = 0;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    OA_CHECK(world.range_calls == 0);
    world.null_weapon = false;

    world.def.sight_distance = 3;
    world.ranges[0] = 10;
    world.ranges[1] = 2;
    world.range_calls = 0;
    target.pos_x = 146543;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 0, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    OA_CHECK(world.range_calls == 2);
    world.def.sight_distance = 20;
    world.ranges[0] = 2;
    world.range_calls = 0;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 0, seats, gathered, state, 0, world.hooks);
    OA_CHECK(chosen == &target);
    OA_CHECK(world.range_calls == 1);
    target.pos_x = 0;
    world.def.sight_distance = 0;

    KingdomsUnit many[60] = {};
    KingdomsUnit* many_ptr[60] = {};
    for (int i = 0; i < 60; ++i) {
        many[i] = living();
        many_ptr[i] = &many[i];
    }
    SeatPicture crowd = picture_with(many_ptr, 60, &SeatPicture::primary);
    seats[0] = &crowd;
    KingdomsUnit* big_store[60] = {};
    NearbyUnitList big{big_store, 0, 60};
    world.divisor = 0;
    world.divisor_calls = 0;
    state = 1;
    chosen = orders::sim_pick_nearby_slot(attacker, 0u, 1, seats, big, state, 0, world.hooks);
    OA_CHECK(chosen == nullptr);
    OA_CHECK(world.divisor_calls == 50);

    world.divisor = 4;
    KingdomsUnit pair[2] = {living(), living()};
    state = 1;
    seats[0] = &picture;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 0);
    OA_CHECK(chosen == &pair[1]);
    OA_CHECK(state == 16807u);

    world.def.capability_flags = 0x01000000u;
    world.divisor = 1;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 0);
    OA_CHECK(chosen == &pair[0]);
    world.def.capability_flags = 0;

    world.divisor = 1;
    world.gap_y0 = 1;
    world.gap_y1 = 2;
    world.def.turn_rate = 1;
    pair[0].pos_y = 0;
    pair[1].pos_y = 1;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[1]);

    world.gap_y0 = 29;
    world.gap_y1 = 2;
    world.min_range = 1;
    world.min_only_y = 1;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[0]);
    world.gap_y0 = 25;
    world.gap_y1 = 3;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[1]);
    world.min_range = 0;
    world.min_only_y = -1;

    world.def.turn_rate = 1000;
    world.gap_y0 = 8;
    world.gap_y1 = 16;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[1]);
    world.def.turn_rate = 999;
    world.gap_y0 = 1;
    world.gap_y1 = 8;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[0]);

    world.def.turn_rate = 0;
    world.gap_y0 = 1;
    world.gap_y1 = 2;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[1]);

    world.marks = 0x800u;
    world.def.turn_rate = 256;
    world.def.road_multiplier = 512;
    world.def.water_multiplier = 256;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[0]);
    world.marks = 0x1000u;
    world.def.water_multiplier = 512;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[0]);
    world.marks = 0x1800u;
    world.def.road_multiplier = 512;
    world.def.water_multiplier = 256;
    state = 1;
    chosen = pick_pair(world, pair[0], pair[1], state, 1, 1);
    OA_CHECK(chosen == &pair[0]);
    world.marks = 0;
}

void check_classify() {
    World world;
    auto game = std::make_unique<KingdomsGame>();
    SearchGrid grid{};
    grid.width = 16;
    grid.height = 16;
    grid.span_x = 0;
    grid.span_z = 0;
    uint32_t classes[16] = {};
    classes[0] = 1u;
    classes[9] = 1u;
    grid.classes = classes;
    CellSearch search{};
    search.grid = &grid;
    search.seat = 0;
    search.depth = 1;
    search.origin_x = 10;
    search.origin_z = 10;
    KingdomsUnit pool[2]{};
    world.sight = 0;
    OA_CHECK(orders::classify_search_cell(search, 16, 0, 0, *game, pool, pool, world.hooks) == 0);
    OA_CHECK(orders::classify_search_cell(search, -1, 0, 0, *game, pool, pool, world.hooks) == 0);
    OA_CHECK(orders::classify_search_cell(search, 8, 0, 0, *game, pool, pool, world.hooks) == 5);
    world.sight = 1;
    OA_CHECK(orders::classify_search_cell(search, 9, 0, 0, *game, pool, pool, world.hooks) == 1);

    classes[0] = 4u;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 77, *game, pool, pool, world.hooks) == 4);
    classes[8] = 6u;
    grid.width = 8;
    OA_CHECK(orders::classify_search_cell(search, 0, 8, 0, *game, pool, pool, world.hooks) == 6);
    grid.width = 16;
    classes[1] = 0x70u;
    OA_CHECK(orders::classify_search_cell(search, 1, 1, 0, *game, pool, pool, world.hooks) == 7);

    classes[0] = 3u;
    search.depth = 2;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 3);
    search.depth = 1;
    game->players[0].squad_group = 0;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 3);
    game->players[0].squad_group = 1;
    world.gate_byte = 0;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 3);
    OA_CHECK(world.gate_calls == 1);
    world.gate_byte = 1;
    grid.span_x = 2;
    grid.span_z = 1;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 3);

    grid.span_x = 2;
    grid.span_z = 2;
    world.plot = nullptr;
    world.plot_calls = 0;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 3);
    OA_CHECK(world.plot_calls == 4);
    OA_CHECK(world.plot_xs[0] == 0 && world.plot_zs[0] == 0);
    OA_CHECK(world.plot_xs[1] == 1 && world.plot_zs[1] == 1);
    OA_CHECK(world.plot_xs[2] == 1 && world.plot_zs[2] == 0);
    OA_CHECK(world.plot_xs[3] == 0 && world.plot_zs[3] == 1);

    NearbyPlot plot{};
    plot.mark_high = 0x20u;
    plot.ground_unit = 1;
    world.plot = &plot;
    pool[1].flags = k_alive;
    pool[1].seat_byte = 0;
    world.def.capability_flags = 0x40000000u;
    world.plot_calls = 0;
    OA_CHECK(
        orders::classify_search_cell(search, 0, 0, 0, *game, pool, &pool[1], world.hooks) == 4
    );
    OA_CHECK(world.plot_calls == 1);
    pool[1].seat_byte = 4;
    OA_CHECK(
        orders::classify_search_cell(search, 0, 0, 0, *game, pool, &pool[1], world.hooks) == 3
    );
    world.def.capability_flags = 0;

    uint32_t klass_two[40] = {};
    for (uint32_t& word : klass_two)
        word = 2u;
    grid.classes = klass_two;
    grid.width = 40;
    grid.height = 1;
    grid.span_x = 0;
    grid.span_z = 0;
    search.depth = 2;
    OA_CHECK(orders::classify_search_cell(search, 0, 0, 0, *game, pool, pool, world.hooks) == 2);
    search.depth = 1;
    search.origin_x = 20;
    search.origin_z = 20;
    OA_CHECK(orders::classify_search_cell(search, 11, 0, 0, *game, pool, pool, world.hooks) == 2);
    OA_CHECK(orders::classify_search_cell(search, 28, 0, 0, *game, pool, pool, world.hooks) == 2);
    ProbeCells cells{3, 4};
    int probe_token = 0;
    search.probe_cells = &cells;
    search.probe = &probe_token;
    world.occupied_calls = 0;
    OA_CHECK(orders::classify_search_cell(search, 10, 0, 0, *game, pool, pool, world.hooks) == 6);
    OA_CHECK(world.occupied_calls == 1);
    OA_CHECK(world.occupied_y == 0);
    OA_CHECK(world.occupied_probe == &probe_token);
    OA_CHECK(orders::classify_search_cell(search, 29, 0, 0, *game, pool, pool, world.hooks) == 6);

    auto wide = std::make_unique<uint32_t[]>(65536);
    wide[65535] = 2u;
    grid.classes = wide.get();
    grid.width = 65536;
    grid.height = 1;
    search.origin_x = 0;
    search.origin_z = 100;
    world.occupied_calls = 0;
    OA_CHECK(
        orders::classify_search_cell(search, 65535, 0, 0, *game, pool, pool, world.hooks) == 6
    );
    OA_CHECK(world.occupied_x == 524288);
    OA_CHECK(world.occupied_z == 2097152);
}

void check_limit_room() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(6000);
    NearbyUnitList out{storage.get(), 5000, 6000};
    SeatPicture* seats[11] = {&picture};
    WorldPoint origin{};
    orders::sim_insert_sorted(0, origin, 1, 0, out, seats);
    OA_CHECK(out.count == 5001);
    OA_CHECK(storage[5000] == &unit);
}

} // namespace

int main() {
    check_names();
    check_readers_and_anchor();
    check_radius_walks();
    check_yard_open_close();
    check_weight_draw_snap();
    check_pick();
    check_classify();
    check_limit_room();
#ifndef _WIN32
    expect_program_end("missing: seat picture\n", abort_missing_picture);
    expect_program_end("not implemented: unit_definition\n", abort_unset_definition);
    expect_program_end("list full: nearby units\n", abort_full_list);
    expect_program_end("missing: player\n", abort_player);
#endif
    return oa::test::check_exit_status();
}
