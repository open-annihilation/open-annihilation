// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plot lookup, ground height, metal nibbles, placement, area damage and the
// terrain and segment pictures, against hand-built match state.
// Expected values are literals.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsAdjust;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsShot;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::CellIndex;
using oa::kingdoms::sim::map::CellPoint;
using oa::kingdoms::sim::map::ImpactHooks;
using oa::kingdoms::sim::map::ImpactScore;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::PlotSaveHooks;
using oa::kingdoms::sim::map::SegmentEnds;
using oa::kingdoms::sim::map::SegmentHooks;
using oa::kingdoms::sim::map::SegmentMark;
using oa::kingdoms::sim::map::SettleHooks;
using oa::kingdoms::sim::map::TerrainDrawHooks;
using oa::kingdoms::sim::map::TerrainTexel;
using oa::kingdoms::sim::map::TerrainTile;
using oa::kingdoms::sim::map::TerrainVertex;
using oa::kingdoms::sim::map::TrackHooks;
using oa::kingdoms::sim::map::TrackedPoint;
using oa::kingdoms::sim::map::WaveSettings;
using oa::kingdoms::sim::map::feature_continuation;
using oa::kingdoms::sim::map::keep_passed_value;
using oa::kingdoms::sim::map::map_average_cell_bytes;
using oa::kingdoms::sim::map::map_cell_height_byte;
using oa::kingdoms::sim::map::map_clamp_xz_to_pixels;
using oa::kingdoms::sim::map::map_draw_segment_if_visible;
using oa::kingdoms::sim::map::map_draw_terrain;
using oa::kingdoms::sim::map::map_ground_height;
using oa::kingdoms::sim::map::map_load_plot_nibbles;
using oa::kingdoms::sim::map::map_pick_point_on_height;
using oa::kingdoms::sim::map::map_plot_cell;
using oa::kingdoms::sim::map::map_plot_cell_at_world;
using oa::kingdoms::sim::map::map_plot_cell_follow_feature;
using oa::kingdoms::sim::map::map_save_plot_nibbles;
using oa::kingdoms::sim::map::map_set_hover_or_ground_height;
using oa::kingdoms::sim::map::map_settle_placed_height;
using oa::kingdoms::sim::map::map_write_cell_position;
using oa::kingdoms::sim::map::sim_attribute_impact_value;
using oa::kingdoms::sim::map::sim_refresh_tracked_point;
using oa::kingdoms::sim::map::sim_resolve_area_impact;
using oa::kingdoms::sim::map::sim_scale_armor_work_by_distance;
using oa::kingdoms::sim::map::sim_scale_attack_work_by_distance;
using oa::kingdoms::sim::map::terrain_not_implemented;

std::unique_ptr<KingdomsGame> make_game(int32_t tiles_x, int32_t tiles_y) {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = tiles_x;
    game->map_tiles_y = tiles_y;
    return game;
}

void set_bits(float& slot, int32_t bits) {
    std::memcpy(&slot, &bits, sizeof bits);
}

std::vector<MapPlot> plots_of(int32_t tiles_x, int32_t tiles_y, uint8_t height) {
    std::vector<MapPlot> plots(static_cast<std::size_t>(tiles_x * tiles_y));
    for (MapPlot& plot : plots) {
        plot.height = height;
    }
    return plots;
}

MapPlot& at(std::vector<MapPlot>& plots, int32_t tiles_x, int32_t x, int32_t z) {
    return plots[static_cast<std::size_t>(tiles_x * z + x)];
}

void test_plots_and_height() {
    OA_CHECK(keep_passed_value(0x80000001u) == 0x80000001u);
    OA_CHECK(keep_passed_value(0) == 0);

    auto game = make_game(4, 4);
    auto plots = plots_of(4, 4, 0);
    OA_CHECK(map_plot_cell(*game, plots, -1, 0) == nullptr);
    OA_CHECK(map_plot_cell(*game, plots, 0, -1) == nullptr);
    OA_CHECK(map_plot_cell(*game, plots, 4, 0) == nullptr);
    at(plots, 4, 1, 0).metal = 9;
    at(plots, 4, 0, 0).metal = 1;
    CellPoint world{};
    world.x = 1 << 20;
    const MapPlot* found = map_plot_cell_at_world(*game, plots, world);
    OA_CHECK(found != nullptr && found->metal == 9);

    at(plots, 4, 1, 1).feature = feature_continuation;
    at(plots, 4, 1, 1).back_x = 1;
    at(plots, 4, 1, 1).back_z = 0;
    at(plots, 4, 0, 1).feature = feature_continuation;
    at(plots, 4, 0, 1).back_x = 1;
    at(plots, 4, 0, 1).metal = 42;
    world.x = 1 << 20;
    world.z = 1 << 20;
    const MapPlot* parent = map_plot_cell_follow_feature(*game, plots, world);
    OA_CHECK(parent != nullptr && parent->metal == 42);

    CellIndex cell{2, 3};
    at(plots, 4, 2, 3).height = 9;
    OA_CHECK(map_cell_height_byte(*game, plots, cell) == 9);
    OA_CHECK(map_cell_height_byte(*game, plots, CellIndex{-1, 0}) == 0);

    auto edge = plots_of(4, 4, 0);
    at(edge, 4, 0, 0).height = 0;
    at(edge, 4, 1, 0).height = 16;
    CellPoint mid{};
    mid.x = 8 << 16;
    OA_CHECK(map_ground_height(*game, edge, mid) == 8);
    CellPoint steep{};
    steep.x = 1 << 16;
    at(edge, 4, 0, 0).height = 15;
    at(edge, 4, 1, 0).height = 0;
    OA_CHECK(map_ground_height(*game, edge, steep) == 15);
    at(edge, 4, 0, 0).height = 0;
    at(edge, 4, 1, 0).height = 16;
    CellPoint next{};
    next.x = 16 << 16;
    OA_CHECK(map_ground_height(*game, edge, next) == 16);

    CellPoint west{};
    west.x = static_cast<int32_t>(0xffff0000u);
    at(edge, 4, 0, 0).high_height = 5;
    at(edge, 4, 0, 0).low_height = 7;
    at(edge, 4, 1, 0).high_height = 9;
    at(edge, 4, 1, 0).low_height = 1;
    OA_CHECK(map_ground_height(*game, edge, west) == -1);
    OA_CHECK(map_average_cell_bytes(*game, edge, west) == 6);
    OA_CHECK(map_average_cell_bytes(*game, edge, next) == 5);

    CellPoint wrote{7, 8, 9};
    map_write_cell_position(*game, edge, 3, 2, wrote);
    at(edge, 4, 3, 2).height = 9;
    wrote = {7, 8, 9};
    map_write_cell_position(*game, edge, 3, 2, wrote);
    OA_CHECK(wrote.x == (48 << 16));
    OA_CHECK(wrote.y == (9 << 16));
    OA_CHECK(wrote.z == (32 << 16));
    CellPoint kept{4, 5, 6};
    map_write_cell_position(*game, edge, -1, 0, kept);
    OA_CHECK(kept.x == 4 && kept.y == 5 && kept.z == 6);
}

void test_clamp_pick_place() {
    auto game = make_game(16, 16);
    game->map_pixels_x = 1;
    game->map_pixels_y = 1;
    CellPoint pos{};
    pos.x = 65536;
    pos.y = 99;
    pos.z = 1;
    map_clamp_xz_to_pixels(*game, pos);
    OA_CHECK(pos.x == 0);
    OA_CHECK(pos.z == 1);
    OA_CHECK(pos.y == 99);
    game->map_pixels_x = 2;
    game->map_pixels_y = 2;
    pos.x = 131072;
    pos.z = 131071;
    map_clamp_xz_to_pixels(*game, pos);
    OA_CHECK(pos.x == 65536);
    OA_CHECK(pos.z == 131071);
    pos.x = -4;
    map_clamp_xz_to_pixels(*game, pos);
    OA_CHECK(pos.x == 0);

    auto empty = make_game(0, 0);
    empty->map_pixels_x = 10;
    empty->map_pixels_y = 10;
    empty->sea_level = 0;
    CellPoint picked{};
    map_pick_point_on_height(*empty, {}, 0, 0, picked);
    OA_CHECK(picked.x == 0);
    OA_CHECK(picked.y == 0);
    OA_CHECK(picked.z == 0);
    map_pick_point_on_height(*empty, {}, 100, 0, picked);
    OA_CHECK(picked.x == (9 << 16));
    OA_CHECK(picked.z == 0);
    map_pick_point_on_height(*empty, {}, 0, 8, picked);
    OA_CHECK(picked.z == 0x80000);

    auto flat = make_game(16, 16);
    flat->map_pixels_x = 16;
    flat->map_pixels_y = 16;
    flat->sea_level = 0;
    auto high = plots_of(16, 16, 254);
    map_pick_point_on_height(*flat, high, 0, 3, picked);
    OA_CHECK(picked.x == 0);
    OA_CHECK(picked.y == (254 << 16));
    OA_CHECK(picked.z == 0x820000);
    auto ridge = plots_of(16, 16, 0);
    for (int32_t column = 0; column < 16; ++column) {
        ridge[static_cast<std::size_t>(16 * 7 + column)].height = 200;
    }
    map_pick_point_on_height(*flat, ridge, 0, 12, picked);
    OA_CHECK(picked.y == (200 << 16));
    OA_CHECK(picked.z == 0x700000);

    auto ground = make_game(4, 4);
    auto level = plots_of(4, 4, 5);
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    unit.pos_x = 16 << 16;
    map_set_hover_or_ground_height(*ground, level, unit, def);
    OA_CHECK(unit.pos_y == (5 << 16));
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_HOVER;
    ground->sea_level = 10;
    def.waterline = 3;
    map_set_hover_or_ground_height(*ground, level, unit, def);
    OA_CHECK(unit.pos_y == (7 << 16));
    for (MapPlot& plot : level) {
        plot.height = 9;
    }
    map_set_hover_or_ground_height(*ground, level, unit, def);
    OA_CHECK(unit.pos_y == (9 << 16));
    def.trait_flags = 0;
    unit.pos_x = static_cast<int32_t>(0xffff0000u);
    map_set_hover_or_ground_height(*ground, level, unit, def);
    OA_CHECK(unit.pos_y == -65536);

    unit = {};
    def = {};
    unit.flags = 0x4000u | 1u;
    unit.motion = 1;
    int pieces = 0;
    SettleHooks hooks{};
    hooks.context = &pieces;
    hooks.settle_pieces = [](void* context, KingdomsUnit&) { *static_cast<int*>(context) += 1; };
    map_settle_placed_height(*ground, level, unit, def, hooks);
    OA_CHECK(unit.flags == 1u);
    OA_CHECK(pieces == 1);

    unit.flags = 0x4000u;
    unit.motion = 0;
    SettleHooks quiet{};
    map_settle_placed_height(*ground, level, unit, def, quiet);
    OA_CHECK(unit.flags == 0u);

    unit = {};
    unit.flags = 1;
    unit.motion = 1;
    unit.pos_x = 16 << 16;
    def.trait_flags = OA_KINGDOMS_TRAIT_CAN_HOVER | OA_KINGDOMS_TRAIT_UPRIGHT;
    for (MapPlot& plot : level) {
        plot.height = 5;
    }
    ground->sea_level = 10;
    def.waterline = 3;
    map_settle_placed_height(*ground, level, unit, def, quiet);
    OA_CHECK(unit.pos_y == (7 << 16));

    unit.flags = 1;
    unit.motion = 1;
    def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    def.waterline = 1;
    ground->sea_level = 0;
    map_settle_placed_height(*ground, level, unit, def, quiet);
    OA_CHECK(unit.pos_y == -65536);
    def.waterline = 2;
    ground->sea_level = 3;
    map_settle_placed_height(*ground, level, unit, def, quiet);
    OA_CHECK(unit.pos_y == 65536);
}

void scale_pair(
    KingdomsUnit& source, KingdomsUnit& target, KingdomsPlayer& from, KingdomsPlayer& to
) {
    source = {};
    target = {};
    from = {};
    to = {};
    source.type_index = 1;
    target.type_index = 2;
    source.flags = 1;
    source.pos_x = 65536;
    target.armor_work = 1.5f;
    target.attack_work = 1.5f;
    to.index = 0;
    from.allied[0] = 0;
}

void test_scale() {
    KingdomsUnit source{};
    KingdomsUnit target{};
    KingdomsPlayer from{};
    KingdomsPlayer to{};
    KingdomsAdjust adjust{};
    adjust.radius = 2;
    adjust.edge_effectiveness = 0;
    adjust.adjustment = 4;
    adjust.kind = 0;
    adjust.affects_enemy = 1;
    scale_pair(source, target, from, to);
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.0f);

    scale_pair(source, target, from, to);
    adjust.kind = 1;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.75f);

    scale_pair(source, target, from, to);
    adjust.kind = 0;
    adjust.edge_effectiveness = 0.5f;
    target.armor_work = 1.0f;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.0f);
    adjust.edge_effectiveness = 0;

    scale_pair(source, target, from, to);
    source.flags = 4;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 1.5f);

    scale_pair(source, target, from, to);
    target.type_index = 1;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 1.5f);

    scale_pair(source, target, from, to);
    from.allied[0] = 1;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 1.5f);
    adjust.affects_enemy = 0;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.0f);
    adjust.affects_enemy = 1;

    scale_pair(source, target, from, to);
    target.flags = 0x01000000u;
    sim_scale_attack_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.attack_work == 3.0f);
    target.attack_work = 1.5f;
    target.flags = 0x01000000u | 0x1000u;
    sim_scale_attack_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.attack_work == 1.5f);
    target.attack_work = 1.5f;
    target.flags = 0x01000000u | 1u;
    sim_scale_attack_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.attack_work == 3.0f);
    target.attack_work = 1.5f;
    target.flags = 0;
    sim_scale_attack_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.attack_work == 1.5f);
}

struct SaveLog {
    int accounts = 0;
    int blobs = 0;
    int writes = 0;
    const char* account = nullptr;
    const char* blob = nullptr;
    int32_t account_result = 1;
    int32_t blob_result = 1;
    uint32_t size = 0;
    uint32_t read_result = 0;
    int32_t write_count = -1;
    std::vector<uint8_t> stored;
    std::vector<uint8_t> written;
};

int32_t save_account(void* context, const char* name) {
    auto* log = static_cast<SaveLog*>(context);
    ++log->accounts;
    log->account = name;
    return log->account_result;
}

int32_t save_blob(void* context, const char* name) {
    auto* log = static_cast<SaveLog*>(context);
    ++log->blobs;
    log->blob = name;
    return log->blob_result;
}

uint32_t save_size(void* context) {
    return static_cast<SaveLog*>(context)->size;
}

uint32_t save_read(void* context, uint8_t* data, uint32_t count) {
    auto* log = static_cast<SaveLog*>(context);
    if (log->read_result >= count) {
        for (uint32_t index = 0; index < count && index < log->stored.size(); ++index) {
            data[index] = log->stored[index];
        }
    }
    return log->read_result;
}

void save_write(void* context, const uint8_t* data, int32_t count) {
    auto* log = static_cast<SaveLog*>(context);
    ++log->writes;
    log->write_count = count;
    log->written.assign(data, data + count);
}

PlotSaveHooks save_hooks(SaveLog& log) {
    PlotSaveHooks hooks{};
    hooks.context = &log;
    hooks.open_account = save_account;
    hooks.open_blob = save_blob;
    hooks.blob_size = save_size;
    hooks.read_blob = save_read;
    hooks.write_blob = save_write;
    return hooks;
}

void test_nibbles() {
    auto game = make_game(2, 2);
    auto plots = plots_of(2, 2, 0);
    plots[0].metal = 0x1f;
    plots[1].metal = 0x01;
    plots[2].metal = 0x0a;
    plots[3].metal = 0x0b;
    uint8_t packed[2] = {};
    SaveLog log{};
    map_save_plot_nibbles(*game, plots, packed, save_hooks(log));
    OA_CHECK(log.accounts == 1);
    OA_CHECK(std::strcmp(log.account, "PlayerFeatures") == 0);
    OA_CHECK(log.blobs == 1);
    OA_CHECK(std::strcmp(log.blob, "Plotmap") == 0);
    OA_CHECK(packed[0] == 0xf1);
    OA_CHECK(packed[1] == 0xab);
    OA_CHECK(log.write_count == 2);

    auto loaded = plots_of(2, 2, 0);
    log = {};
    log.size = 2;
    log.read_result = 2;
    log.stored = {0xf1, 0xab};
    map_load_plot_nibbles(*game, loaded, packed, save_hooks(log));
    OA_CHECK(loaded[0].metal == 0x0f);
    OA_CHECK(loaded[1].metal == 0x01);
    OA_CHECK(loaded[2].metal == 0x0a);
    OA_CHECK(loaded[3].metal == 0x0b);

    log.read_result = 1;
    auto kept = plots_of(2, 2, 0);
    kept[0].metal = 3;
    map_load_plot_nibbles(*game, kept, packed, save_hooks(log));
    OA_CHECK(kept[0].metal == 3);

    log = {};
    log.account_result = 0;
    map_load_plot_nibbles(*game, kept, packed, save_hooks(log));
    OA_CHECK(log.blobs == 0);
    OA_CHECK(kept[0].metal == 3);

    log = {};
    log.size = 3;
    map_load_plot_nibbles(*game, kept, packed, save_hooks(log));
    OA_CHECK(kept[0].metal == 3);

    SaveLog bare{};
    bare.account_result = 1;
    PlotSaveHooks account_only{};
    account_only.context = &bare;
    account_only.open_account = save_account;
    map_save_plot_nibbles(*game, plots, {}, account_only);
    OA_CHECK(bare.accounts == 1);
    OA_CHECK(bare.blobs == 0);

    auto wide = make_game(3, 3);
    auto nine = plots_of(3, 3, 0);
    for (uint8_t metal = 1; metal <= 9; ++metal) {
        nine[metal - 1].metal = metal;
    }
    uint8_t four[4] = {};
    log = {};
    map_save_plot_nibbles(*wide, nine, four, save_hooks(log));
    OA_CHECK(log.write_count == 4);
    OA_CHECK(four[0] == 0x12 && four[1] == 0x34 && four[2] == 0x56 && four[3] == 0x78);
    auto back = plots_of(3, 3, 0);
    back[8].metal = 9;
    log = {};
    log.size = 4;
    log.read_result = 4;
    log.stored = {0x12, 0x34, 0x56, 0x78};
    map_load_plot_nibbles(*wide, back, four, save_hooks(log));
    OA_CHECK(back[7].metal == 8);
    OA_CHECK(back[8].metal == 9);
}

struct TrackLog {
    int writes = 0;
    int kinds = 0;
    int holds = 0;
    int headings = 0;
    int notices = 0;
    int emits = 0;
    int releases = 0;
    int32_t kind_result = 0;
    int32_t hold_result = 1;
    int32_t notice_result = 0;
    int32_t done_result = 1;
    uint32_t heading_result = 0x10021u;
    int32_t emit_code = -1;
    int32_t release_code = -1;
    int32_t add_x = 0;
    CellPoint from{};
};

void track_write(void* context, CellPoint& point) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->writes;
    point.x += log->add_x;
}

int32_t track_kind(void* context) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->kinds;
    return log->kind_result;
}

int32_t track_hold(void* context, uint16_t*) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->holds;
    return log->hold_result;
}

uint32_t track_heading(void* context, const CellPoint& from, const CellPoint&) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->headings;
    log->from = from;
    return log->heading_result;
}

int32_t track_notice(void* context, KingdomsUnit&) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->notices;
    return log->notice_result;
}

void track_emit(void* context, int32_t code) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->emits;
    log->emit_code = code;
}

int32_t track_done(void* context) {
    auto* log = static_cast<TrackLog*>(context);
    return log->done_result;
}

void track_release(void* context, int32_t code) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->releases;
    log->release_code = code;
}

TrackHooks track_hooks(TrackLog& log) {
    TrackHooks hooks{};
    hooks.context = &log;
    hooks.write_point = track_write;
    hooks.cruise_kind = track_kind;
    hooks.hold_heading = track_hold;
    hooks.heading_between = track_heading;
    hooks.notice = track_notice;
    hooks.emit_notice = track_emit;
    hooks.notice_done = track_done;
    hooks.release = track_release;
    return hooks;
}

void test_track() {
    auto game = make_game(1, 1);
    const int marker = 1;
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    TrackedPoint point{};
    TrackLog log{};
    sim_refresh_tracked_point(*game, unit, def, 0, nullptr, point, track_hooks(log));
    OA_CHECK(log.writes == 0);

    point.point = {1, 2, 3};
    log.add_x = 10;
    unit.pos_x = 0;
    unit.pos_y = 50;
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(point.delta_x == 10);
    OA_CHECK(point.delta_y == 0);
    OA_CHECK(point.delta_z == 0);

    auto run = [&](int32_t distance, TrackLog& current) {
        unit.pos_x = distance;
        unit.pos_z = 0;
        point.point = {};
        current.add_x = 0;
        sim_refresh_tracked_point(*game, unit, def, 4, &marker, point, track_hooks(current));
    };

    log = {};
    unit.pos_y = 12345;
    unit.pos_x = 0x300000;
    unit.pos_z = 0x400000;
    point.point = {};
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(log.kinds == 1);
    OA_CHECK(unit.pos_y == 12345);

    log = {};
    log.kind_result = 3;
    def.trait_flags = OA_KINGDOMS_TRAIT_CRUISE_SIGNED;
    def.cruise_alt = 5;
    game->sea_level = 3;
    unit.pos_x = 0x500000;
    unit.pos_z = 0;
    point.point = {};
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(log.kinds == 1);
    OA_CHECK(unit.pos_y == (8 << 16));

    log = {};
    def.cruise_alt = 5;
    game->sea_level = 3;
    unit.pos_y = 1;
    run(0xa00000, log);
    OA_CHECK(log.kinds == 1);
    log = {};
    unit.pos_y = 1;
    run(0xa00001, log);
    OA_CHECK(log.kinds == 0);
    OA_CHECK(unit.pos_y == (8 << 16));
    def.cruise_alt = -2;
    log = {};
    run(0xa00001, log);
    OA_CHECK(unit.pos_y == (1 << 16));

    def.trait_flags = 0;
    def.cruise_alt = 5;
    game->sea_level = 99;
    log = {};
    run(0xa00001, log);
    OA_CHECK(unit.pos_y == (9 << 16));

    def.trait_flags = 0;
    log = {};
    log.hold_result = 0;
    point.heading = 0x1111;
    unit.pos_y = 50;
    run(0x100001, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(log.headings == 1);
    OA_CHECK(point.heading == 0x0021);
    OA_CHECK(log.from.y == 50);

    log = {};
    log.hold_result = 0;
    point.heading = 0x1111;
    run(0x100000, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(log.headings == 0);
    OA_CHECK(point.heading == 0x1111);

    log = {};
    log.hold_result = 1;
    point.heading = 0x1111;
    run(0x1400000, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(log.headings == 0);

    log = {};
    point.heading = 0x1111;
    run(0x1400001, log);
    OA_CHECK(log.holds == 0);
    OA_CHECK(log.headings == 1);
    OA_CHECK(point.heading == 0x0021);

    log = {};
    log.notice_result = 1;
    log.done_result = 0;
    log.hold_result = 1;
    run(0x500000, log);
    OA_CHECK(log.emits == 1);
    OA_CHECK(log.emit_code == 0x100);
    OA_CHECK(log.releases == 1);
    OA_CHECK(log.release_code == 0);

    log = {};
    log.notice_result = 1;
    log.done_result = 1;
    log.hold_result = 1;
    run(0x500000, log);
    OA_CHECK(log.emits == 1);
    OA_CHECK(log.releases == 0);
}

struct ImpactLog {
    int prepares = 0;
    int sounds = 0;
    int classes = 0;
    int flashes = 0;
    int spawns = 0;
    int scatters = 0;
    int marks = 0;
    int wides = 0;
    int visibles = 0;
    int32_t visible = 1;
    int32_t shake_radius = -1;
    int32_t shake_duration = -1;
    uint16_t sound = 0;
    int32_t channel = -1;
    int32_t sound_class = -1;
    const char* body = nullptr;
    int32_t effect = -1;
    int32_t lightmap = -1;
    float scale = 0;
    oa_ref32 squad = 0;
    int32_t second = -1;
    int32_t third = -1;
    int32_t scatter_result = 0x10021;
};

ImpactLog* score_log = nullptr;

void impact_prepare(void* context, KingdomsShot&) {
    ++static_cast<ImpactLog*>(context)->prepares;
}

int32_t impact_visible(void* context, const CellPoint&) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->visibles;
    return log->visible;
}

void impact_shake(void* context, int32_t radius, int32_t duration) {
    auto* log = static_cast<ImpactLog*>(context);
    log->shake_radius = radius;
    log->shake_duration = duration;
}

void impact_sound(void* context, uint16_t sound, int32_t channel, const CellPoint&) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->sounds;
    log->sound = sound;
    log->channel = channel;
}

void impact_class(
    void* context, int32_t sound_class, const char* body, int32_t channel, const CellPoint&
) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->classes;
    log->sound_class = sound_class;
    log->body = body;
    log->channel = channel;
}

void impact_flash(void* context, const CellPoint&, int32_t) {
    ++static_cast<ImpactLog*>(context)->flashes;
}

void impact_spawn(void* context, const CellPoint&, int32_t effect, int32_t lightmap) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->spawns;
    log->effect = effect;
    log->lightmap = lightmap;
}

int32_t impact_scatter(void* context, KingdomsShot&, KingdomsUnit&, float scale) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->scatters;
    log->scale = scale;
    return log->scatter_result;
}

void impact_mark(void* context, oa_ref32 squad, KingdomsShot&, int32_t second, int32_t third) {
    auto* log = static_cast<ImpactLog*>(context);
    ++log->marks;
    log->squad = squad;
    log->second = second;
    log->third = third;
}

void impact_wide(void* context, KingdomsShot&, ImpactScore) {
    ++static_cast<ImpactLog*>(context)->wides;
}

int32_t impact_score(KingdomsShot&, KingdomsUnit&, float scale) {
    score_log->scale = scale;
    return 0x10021;
}

ImpactHooks impact_hooks(ImpactLog& log) {
    ImpactHooks hooks{};
    hooks.context = &log;
    hooks.prepare = impact_prepare;
    hooks.shake_visible = impact_visible;
    hooks.shake = impact_shake;
    hooks.play_sound = impact_sound;
    hooks.play_class = impact_class;
    hooks.mark_flash = impact_flash;
    hooks.spawn_effect = impact_spawn;
    hooks.scatter = impact_scatter;
    hooks.mark = impact_mark;
    hooks.scatter_wide = impact_wide;
    return hooks;
}

void test_attribute_and_impact() {
    KingdomsShot shot{};
    KingdomsUnit unit{};
    KingdomsPlayer seat{};
    ImpactLog log{};
    shot.owner = 1;
    shot.owner_byte = 2;
    unit.seat_byte = 2;
    seat.squad_group = 0x55;
    sim_attribute_impact_value(shot, unit, &seat, nullptr, impact_hooks(log));
    OA_CHECK(log.scatters == 1);
    OA_CHECK(log.scale == 1.0f);
    OA_CHECK(log.marks == 1);
    OA_CHECK(log.squad == 0x55u);
    OA_CHECK(log.second == 0);
    OA_CHECK(log.third == 0x21);

    log = {};
    unit.seat_byte = 1;
    sim_attribute_impact_value(shot, unit, &seat, nullptr, impact_hooks(log));
    OA_CHECK(log.second == 0x21);
    OA_CHECK(log.third == 0);

    log = {};
    shot.owner = 0;
    ImpactHooks no_mark = impact_hooks(log);
    no_mark.mark = nullptr;
    sim_attribute_impact_value(shot, unit, &seat, nullptr, no_mark);
    OA_CHECK(log.scatters == 1);
    OA_CHECK(log.marks == 0);

    log = {};
    shot.owner = 1;
    unit.seat_byte = 2;
    score_log = &log;
    ImpactHooks scored = impact_hooks(log);
    scored.scatter = nullptr;
    sim_attribute_impact_value(shot, unit, &seat, impact_score, scored);
    OA_CHECK(log.scatters == 0);
    OA_CHECK(log.scale == 1.0f);
    OA_CHECK(log.third == 0x21);

    auto game = make_game(1, 1);
    auto wet = plots_of(1, 1, 200);
    wet[0].high_height = 0;
    game->sea_level = 2;
    KingdomsWeapon weapon{};
    weapon.sound_water = 44;
    weapon.water_or_lava_class = 9;
    weapon.explosion_class = 3;
    weapon.sound_hit = 12;
    weapon.sound_hit_class = 0xffffffffu;
    weapon.shake_duration = 0;
    shot = {};
    log = {};
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 1, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.sounds == 1);
    OA_CHECK(log.sound == 44);
    OA_CHECK(log.channel == 4);
    OA_CHECK(log.spawns == 1);
    OA_CHECK(log.effect == 9);

    log = {};
    game->map_tiles_x = 0;
    game->map_tiles_y = 0;
    weapon.flags = 0x80;
    ImpactHooks flashed = impact_hooks(log);
    flashed.spawn_effect = nullptr;
    flashed.play_class = nullptr;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 1, nullptr, flashed
    );
    OA_CHECK(log.flashes == 1);
    OA_CHECK(log.spawns == 0);
    OA_CHECK(log.sound == 12);

    weapon.flags = 1;
    log = {};
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 1, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.flashes == 0);
    OA_CHECK(log.spawns == 1);

    weapon.flags = 0;
    weapon.shake_duration = 6;
    weapon.shake_magnitude = 10;
    log = {};
    log.visible = 0;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.shake_radius == 5);
    OA_CHECK(log.shake_duration == 6);
    log.visible = 1;
    log.shake_radius = -1;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.shake_radius == 10);

    weapon.shake_duration = 0;
    weapon.explosion_class = 3;
    weapon.lightmap = 8;
    log = {};
    ImpactHooks no_spawn = impact_hooks(log);
    no_spawn.spawn_effect = nullptr;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 2, nullptr, no_spawn
    );
    OA_CHECK(log.spawns == 0);
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 1, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.effect == 3);
    OA_CHECK(log.lightmap == 8);

    KingdomsUnitDef def{};
    std::memcpy(def.body_type, "hull", 5);
    weapon.sound_hit_class = 6;
    unit = {};
    log = {};
    ImpactHooks classed = impact_hooks(log);
    classed.play_sound = nullptr;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, &unit, &def, nullptr, 0, 0, 0, nullptr, classed
    );
    OA_CHECK(log.classes == 1);
    OA_CHECK(log.sound_class == 6);
    OA_CHECK(log.body == def.body_type);
    OA_CHECK(log.channel == 4);

    shot.owner_byte = 10;
    log = {};
    ImpactHooks no_damage = impact_hooks(log);
    no_damage.scatter = nullptr;
    no_damage.scatter_wide = nullptr;
    weapon.sound_hit_class = 0xffffffffu;
    sim_resolve_area_impact(
        *game, {}, shot, weapon, &unit, &def, nullptr, 0, 0, 0, nullptr, no_damage
    );
    OA_CHECK(log.scatters == 0);
    OA_CHECK(log.wides == 0);

    shot.owner_byte = 9;
    game->players[9].occupied = 1;
    game->players[9].status = 3;
    log = {};
    sim_resolve_area_impact(
        *game, {}, shot, weapon, &unit, &def, nullptr, 0, 0, 0, nullptr, no_damage
    );
    OA_CHECK(log.wides == 0);
    game->players[9].status = 2;
    weapon.area_of_effect = 0x11;
    log = {};
    sim_resolve_area_impact(
        *game, {}, shot, weapon, &unit, &def, &seat, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.wides == 1);
    OA_CHECK(log.scatters == 0);
    weapon.area_of_effect = 0x10;
    shot.owner = 0;
    log = {};
    sim_resolve_area_impact(
        *game, {}, shot, weapon, &unit, &def, &seat, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.scatters == 1);
    OA_CHECK(log.wides == 0);

    game->players[9].occupied = 0;
    game->players[9].status = 3;
    log = {};
    sim_resolve_area_impact(
        *game, {}, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.wides == 1);

    game->map_tiles_x = 1;
    game->map_tiles_y = 1;
    log = {};
    ImpactHooks suppressed = impact_hooks(log);
    suppressed.shake = nullptr;
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 1, 0, 0, nullptr, suppressed
    );
    OA_CHECK(log.prepares == 0);
    log = {};
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 1, 1, 0, nullptr, suppressed
    );
    OA_CHECK(log.prepares == 2);
}

struct DrawLog {
    int begins = 0;
    int ends = 0;
    int queries = 0;
    int query = -1;
    int detail_result = 1;
    std::vector<int32_t> passes;
    std::vector<std::pair<int32_t, int32_t>> states;
    std::vector<int32_t> counts;
    std::vector<int32_t> primitives;
    std::vector<std::vector<TerrainVertex>> quads;
    std::vector<int32_t> textures;
    std::vector<std::vector<TerrainVertex>> textured;
    double ratio = 1.0;
};

void draw_begin(void* context) {
    ++static_cast<DrawLog*>(context)->begins;
}

void* draw_device(void*) {
    static int token = 1;
    return &token;
}

void draw_pass(void* context, int32_t pass) {
    static_cast<DrawLog*>(context)->passes.push_back(pass);
}

int32_t draw_ready(void* context, int32_t query) {
    auto* log = static_cast<DrawLog*>(context);
    ++log->queries;
    log->query = query;
    return log->detail_result;
}

void draw_state(void* context, int32_t state, int32_t value) {
    static_cast<DrawLog*>(context)->states.emplace_back(state, value);
}

void draw_verts(void* context, int32_t kind, const TerrainVertex* vertices, int32_t count) {
    auto* log = static_cast<DrawLog*>(context);
    log->counts.push_back(count);
    log->primitives.push_back(kind);
    log->quads.emplace_back(vertices, vertices + count);
}

void draw_tex(void* context, int32_t texture, const TerrainVertex* vertices) {
    auto* log = static_cast<DrawLog*>(context);
    log->textures.push_back(texture);
    log->textured.emplace_back(vertices, vertices + 4);
}

double draw_clock(void* context) {
    return static_cast<DrawLog*>(context)->ratio;
}

void draw_end(void* context) {
    ++static_cast<DrawLog*>(context)->ends;
}

TerrainDrawHooks draw_hooks(DrawLog& log, bool detail) {
    TerrainDrawHooks hooks{};
    hooks.context = &log;
    hooks.begin_scene = draw_begin;
    hooks.device = draw_device;
    hooks.begin_pass = draw_pass;
    hooks.end_scene = draw_end;
    if (detail) {
        hooks.detail_ready = draw_ready;
        hooks.set_state = draw_state;
        hooks.draw_vertices = draw_verts;
        hooks.clock_ratio = draw_clock;
    } else {
        hooks.draw_textured = draw_tex;
    }
    return hooks;
}

void expect_corner(
    const TerrainVertex& vertex, float x, float y, float u, float v, uint32_t colour
) {
    OA_CHECK(vertex.x == x);
    OA_CHECK(vertex.y == y);
    OA_CHECK(vertex.z == 0.0f);
    OA_CHECK(vertex.rhw == 1.0f);
    OA_CHECK(vertex.specular == 0u);
    OA_CHECK(vertex.u == u);
    OA_CHECK(vertex.v == v);
    OA_CHECK(vertex.colour == colour);
}

void test_draw_and_segment() {
    auto game = make_game(6, 5);
    game->view_x = 0;
    game->view_y = 0;
    set_bits(game->map_x, 32);
    set_bits(game->map_y, 32);
    game->sea_level = 1;
    auto plots = plots_of(6, 5, 0);
    at(plots, 6, 0, 2).height = 1;
    TerrainTexel texel{};
    texel.tile = 0;
    texel.u = 3;
    texel.v = 4;
    TerrainTile tile{};
    tile.u_period = 32;
    tile.v_period = 32;
    tile.texture = 42;
    std::vector<float> wave(171, 1.0f);
    WaveSettings waves{};
    waves.amplitude = 1.0;
    waves.depth_scale = 50000;
    waves.detail = 1;
    DrawLog log{};
    map_draw_terrain(
        *game,
        plots,
        std::span<const TerrainTexel>(&texel, 1),
        std::span<const TerrainTile>(&tile, 1),
        wave,
        wave,
        waves,
        100,
        100,
        draw_hooks(log, true)
    );
    OA_CHECK(log.begins == 2);
    OA_CHECK(log.ends == 1);
    OA_CHECK(log.passes.size() == 1 && log.passes[0] == 7);
    OA_CHECK(log.queries == 1 && log.query == 4);
    OA_CHECK(log.quads.size() == 2);
    OA_CHECK(log.counts.size() == 2 && log.counts[0] == 4 && log.counts[1] == 4);
    const std::pair<int32_t, int32_t> states[] = {
        {0x15, 2},
        {0x13, 2},
        {0x1b, 1},
        {1, 42},
        {0x14, 1},
        {0x14, 2},
        {0x13, 5},
        {0x14, 6},
        {0x1b, 0},
    };
    OA_CHECK(log.states.size() == 9);
    for (std::size_t index = 0; index < 9; ++index) {
        OA_CHECK(log.states[index] == states[index]);
    }
    OA_CHECK(log.primitives.size() == 2);
    for (int32_t kind : log.primitives) {
        OA_CHECK(kind == 6);
    }
    for (int corner = 0; corner < 4; ++corner) {
        OA_CHECK(log.quads[0][static_cast<std::size_t>(corner)].colour == 0xffc0c0c0u);
    }
    expect_corner(log.quads[1][0], 100, 100, 3, 4, 0xff000000u);
    expect_corner(log.quads[1][1], 132, 100, 4, 4, 0xff171717u);
    expect_corner(log.quads[1][2], 132, 132, 4, 5, 0xff8e8e8eu);
    expect_corner(log.quads[1][3], 100, 132, 3, 5, 0xff404040u);

    auto wide = make_game(342, 5);
    wide->view_x = 0;
    wide->view_y = 32;
    set_bits(wide->map_x, 32);
    set_bits(wide->map_y, 1);
    wide->sea_level = 1;
    auto field = plots_of(342, 5, 1);
    at(field, 342, 0, 2).height = 0;
    std::vector<TerrainTexel> texels(172);
    texels[171].tile = 1;
    TerrainTile tiles[2]{};
    tiles[1].u_period = 32;
    tiles[1].v_period = 32;
    tiles[1].texture = 7;
    std::vector<float> wave_a(171, 0.0f);
    std::vector<float> wave_b(171, 0.0f);
    wave_a[0] = -170.0f;
    wave_b[0] = 171.0f;
    DrawLog mod{};
    map_draw_terrain(
        *wide, field, texels, tiles, wave_a, wave_b, waves, 100, 100, draw_hooks(mod, true)
    );
    OA_CHECK(mod.quads.size() == 2);
    OA_CHECK(mod.quads[1][0].colour == 0xff9f9f9fu);
    OA_CHECK(mod.quads[1][1].colour == 0xff404040u);
    OA_CHECK(mod.quads[1][2].colour == 0xff404040u);
    OA_CHECK(mod.quads[1][3].colour == 0xff404040u);

    auto merged = make_game(2, 2);
    merged->view_x = 0;
    merged->view_y = 0;
    set_bits(merged->map_x, 64);
    set_bits(merged->map_y, 32);
    TerrainTexel pair[2]{};
    pair[0].tile = 0;
    pair[0].u = 3;
    pair[0].v = 4;
    pair[1].tile = 0;
    pair[1].u = 4;
    pair[1].v = 4;
    WaveSettings plain{};
    DrawLog run{};
    map_draw_terrain(
        *merged,
        {},
        pair,
        std::span<const TerrainTile>(&tile, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(run, false)
    );
    OA_CHECK(run.textured.size() == 1);
    OA_CHECK(run.textures.size() == 1 && run.textures[0] == 42);
    OA_CHECK(run.passes.size() == 1 && run.passes[0] == 7);
    expect_corner(run.textured[0][0], 100, 100, 3, 4, 0xffffffffu);
    expect_corner(run.textured[0][1], 164, 100, 5, 4, 0xffffffffu);
    expect_corner(run.textured[0][2], 164, 132, 5, 5, 0xffffffffu);
    expect_corner(run.textured[0][3], 100, 132, 3, 5, 0xffffffffu);

    pair[1].v = 5;
    DrawLog split{};
    map_draw_terrain(
        *merged,
        {},
        pair,
        std::span<const TerrainTile>(&tile, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(split, false)
    );
    OA_CHECK(split.textured.size() == 2);
    OA_CHECK(split.textured[0][0].x == 100.0f && split.textured[0][1].x == 132.0f);
    OA_CHECK(split.textured[1][0].x == 132.0f && split.textured[1][1].x == 164.0f);

    auto edge = make_game(2, 2);
    edge->view_y = 0;
    set_bits(edge->map_y, 32);
    TerrainTexel column[2]{};
    column[1].tile = 1;
    column[1].u = 1;
    column[1].v = 2;
    TerrainTile bad[2]{};
    bad[1].u_period = 32;
    bad[1].v_period = 32;
    bad[1].texture = 8;
    edge->view_x = 40;
    set_bits(edge->map_x, 0);
    DrawLog forty{};
    map_draw_terrain(*edge, {}, column, bad, {}, {}, plain, 100, 100, draw_hooks(forty, false));
    OA_CHECK(forty.textured.size() == 1);
    OA_CHECK(forty.textured[0][0].x == 92.0f);
    OA_CHECK(forty.textures[0] == 8);

    edge->view_x = -10;
    set_bits(edge->map_x, 32);
    TerrainTexel one{};
    one.u = 1;
    one.v = 2;
    TerrainTile good{};
    good.u_period = 32;
    good.v_period = 32;
    good.texture = 8;
    DrawLog neg{};
    map_draw_terrain(
        *edge,
        {},
        std::span<const TerrainTexel>(&one, 1),
        std::span<const TerrainTile>(&good, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(neg, false)
    );
    OA_CHECK(neg.textured[0][0].x == 110.0f);

    edge->view_x = -31;
    DrawLog bias{};
    map_draw_terrain(
        *edge,
        {},
        std::span<const TerrainTexel>(&one, 1),
        std::span<const TerrainTile>(&good, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(bias, false)
    );
    OA_CHECK(bias.textured[0][0].x == 131.0f);

    edge->view_x = -1;
    DrawLog fill{};
    map_draw_terrain(
        *edge,
        {},
        std::span<const TerrainTexel>(&one, 1),
        std::span<const TerrainTile>(&good, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(fill, false)
    );
    OA_CHECK(fill.textured[0][0].x == 101.0f);

    struct SegmentLog {
        int ends_seen = 0;
        int seats = 0;
        int begins = 0;
        int ends = 0;
        int objects = 0;
        int first_result = 0;
        int second_result = 0;
        int seat_result = 1;
        std::vector<int32_t> passes;
        int32_t key = -1;
        int32_t dx = -1;
        int32_t dy = -1;
        int32_t a = -1;
        int32_t b = -1;
        int32_t c = -1;
    };

    SegmentLog seg{};
    auto visible = [](void* context, const CellPoint&) {
        auto* log = static_cast<SegmentLog*>(context);
        const int seen = log->ends_seen;
        ++log->ends_seen;
        return seen == 0 ? log->first_result : log->second_result;
    };
    auto sees = [](void* context, const KingdomsPlayer&, const CellPoint&) {
        auto* log = static_cast<SegmentLog*>(context);
        ++log->seats;
        return log->seat_result;
    };
    auto begin = [](void* context) { ++static_cast<SegmentLog*>(context)->begins; };
    auto device = [](void*) -> void* {
        static int token = 1;
        return &token;
    };
    auto pass = [](void* context, int32_t value) {
        static_cast<SegmentLog*>(context)->passes.push_back(value);
    };
    auto object = [](void* context) { ++static_cast<SegmentLog*>(context)->objects; };
    auto end = [](void* context) { ++static_cast<SegmentLog*>(context)->ends; };
    auto key = [](void*, const SegmentMark* mark) { return mark->key; };
    auto hud =
        [](
            void* context, int32_t hud_key, int32_t dx, int32_t dy, int32_t a, int32_t b, int32_t c
        ) {
            auto* log = static_cast<SegmentLog*>(context);
            log->key = hud_key;
            log->dx = dx;
            log->dy = dy;
            log->a = a;
            log->b = b;
            log->c = c;
        };
    SegmentHooks hooks{};
    hooks.context = &seg;
    hooks.endpoint_visible = visible;
    hooks.begin_scene = begin;
    hooks.device = device;
    hooks.begin_pass = pass;
    hooks.draw_object = object;
    hooks.end_scene = end;
    hooks.seat_sees = sees;
    hooks.hud_key = key;
    hooks.draw_hud = hud;
    SegmentEnds ends{};
    map_draw_segment_if_visible(*game, ends, {}, 0, 0, nullptr, hooks);
    OA_CHECK(seg.ends_seen == 2);
    OA_CHECK(seg.seats == 0);
    OA_CHECK(seg.objects == 0);

    seg = {};
    seg.first_result = 1;
    seg.seat_result = 1;
    ends.hud.x = 10 << 16;
    ends.hud.y = 4 << 16;
    ends.hud.z = 20 << 16;
    game->view_x = 3;
    game->view_y = 1;
    game->periodic_seat = 0;
    SegmentMark mark{};
    mark.key = 99;
    map_draw_segment_if_visible(*game, ends, {}, 0, 1, &mark, hooks);
    OA_CHECK(seg.ends_seen == 1);
    OA_CHECK(seg.key == 99);
    OA_CHECK(seg.dx == 7);
    OA_CHECK(seg.dy == 17);
    OA_CHECK(seg.a == 0 && seg.b == 0 && seg.c == 0);
    OA_CHECK(seg.passes.size() == 1 && seg.passes[0] == 5);
    OA_CHECK(seg.begins == 2 && seg.ends == 1 && seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    game->players[0].los_pitch = 4;
    game->players[0].los_rows = 4;
    ends.first.x = 32 << 16;
    ends.first.y = 0;
    ends.first.z = 32 << 16;
    uint8_t sight[8] = {};
    sight[5] = 1;
    hooks.seat_sees = nullptr;
    map_draw_segment_if_visible(*game, ends, sight, 1, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    ends.first.x = static_cast<int32_t>(0xffe00000u);
    ends.second = ends.first;
    hooks.draw_object = nullptr;
    map_draw_segment_if_visible(*game, ends, sight, 1, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 0);
}

#ifndef _WIN32
std::unique_ptr<KingdomsGame> death_game;

void expect_named_end(std::string_view name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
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
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_empty_plot() {
    death_game->map_tiles_x = 2;
    death_game->map_tiles_y = 2;
    (void)map_plot_cell(*death_game, {}, 0, 0);
}

void call_unset_account() {
    death_game->map_tiles_x = 2;
    death_game->map_tiles_y = 2;
    uint8_t byte = 0;
    map_save_plot_nibbles(*death_game, {}, std::span<uint8_t>(&byte, 1), {});
}

void death_begin(void*) {
}

void* death_device(void*) {
    static int token = 1;
    return &token;
}

void death_pass(void*, int32_t) {
}

void call_negative_column() {
    death_game->view_x = -32;
    death_game->view_y = 0;
    set_bits(death_game->map_x, 32);
    set_bits(death_game->map_y, 32);
    death_game->map_tiles_x = 2;
    TerrainTexel texel{};
    TerrainTile tile{};
    tile.u_period = 32;
    tile.v_period = 32;
    tile.texture = 1;
    TerrainDrawHooks hooks{};
    hooks.begin_scene = death_begin;
    hooks.device = death_device;
    hooks.begin_pass = death_pass;
    map_draw_terrain(
        *death_game,
        {},
        std::span<const TerrainTexel>(&texel, 1),
        std::span<const TerrainTile>(&tile, 1),
        {},
        {},
        {},
        100,
        100,
        hooks
    );
}

int32_t death_visible(void*, const CellPoint&) {
    return 1;
}

void call_short_sight() {
    death_game->periodic_seat = 0;
    death_game->players[0].los_pitch = 4;
    death_game->players[0].los_rows = 4;
    SegmentEnds ends{};
    ends.first.x = 32 << 16;
    ends.first.z = 32 << 16;
    SegmentHooks hooks{};
    hooks.endpoint_visible = death_visible;
    uint8_t sight[1] = {};
    map_draw_segment_if_visible(*death_game, ends, sight, 1, 0, nullptr, hooks);
}
#endif

} // namespace

int main() {
    test_plots_and_height();
    test_clamp_pick_place();
    test_scale();
    test_nibbles();
    test_track();
    test_attribute_and_impact();
    test_draw_and_segment();
#ifndef _WIN32
    death_game = std::make_unique<KingdomsGame>();
    expect_named_end("plot", call_empty_plot);
    expect_named_end("open_account", call_unset_account);
    expect_named_end("texel", call_negative_column);
    expect_named_end("sight", call_short_sight);
#endif
    OA_CHECK(terrain_not_implemented().empty());
    return oa::test::check_exit_status();
}
