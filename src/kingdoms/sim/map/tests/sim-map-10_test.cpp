// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plot lookup, ground height, metal nibbles, placement, area damage and the
// terrain and segment pictures, against hand-built match state.
// Expected values are the recorded literals below, plus the cases beside them.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/sim/unit_movement/terrain.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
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
using oa::kingdoms::KingdomsMatchSettings;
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
using oa::kingdoms::sim::movement::sim_heading_between_points;

struct BankHold {
    oa::data::save_bank::Bank bank{};

    BankHold() {
        oa::data::save_bank::bank_init(&bank);
        oa::data::save_bank::bank_reset(&bank);
    }

    ~BankHold() { oa::data::save_bank::bank_destroy(&bank); }

    BankHold(const BankHold&) = delete;
    BankHold& operator=(const BankHold&) = delete;
};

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

    std::vector<MapPlot> extra(static_cast<std::size_t>(4 * 5));
    OA_CHECK(map_plot_cell(*game, extra, 0, 4) == nullptr);
    OA_CHECK(map_plot_cell(*game, extra, 0, 3) == &extra[12]);

    at(plots, 4, 1, 0).metal = 7;
    at(plots, 4, 1, 1).feature = feature_continuation;
    at(plots, 4, 1, 1).back_x = 0;
    at(plots, 4, 1, 1).back_z = 1;
    at(plots, 4, 1, 1).metal = 1;
    world.x = 1 << 20;
    world.z = 1 << 20;
    const MapPlot* stepped = map_plot_cell_follow_feature(*game, plots, world);
    OA_CHECK(stepped != nullptr && stepped->metal == 7);

    auto wide_plots = plots_of(2, 2, 3);
    auto narrow = make_game(2, 2);
    CellPoint east_edge{};
    east_edge.x = 16 << 16;
    OA_CHECK(map_ground_height(*narrow, wide_plots, east_edge) == -1);
    std::vector<MapPlot> east_extra(6, MapPlot{});
    for (MapPlot& plot : east_extra) {
        plot.height = 99;
    }
    OA_CHECK(map_ground_height(*narrow, east_extra, east_edge) == -1);
    CellPoint south_edge{};
    south_edge.z = 16 << 16;
    OA_CHECK(map_ground_height(*narrow, east_extra, south_edge) == -1);

    at(edge, 4, 0, 0).height = 0;
    at(edge, 4, 1, 0).height = 0;
    at(edge, 4, 0, 1).height = 0;
    at(edge, 4, 1, 1).height = 16;
    CellPoint south_sample{};
    south_sample.x = 8 << 16;
    south_sample.z = 8 << 16;
    OA_CHECK(map_ground_height(*game, edge, south_sample) == 4);

    CellPoint neg_z{};
    neg_z.z = -1;
    at(edge, 4, 0, 0).height = 3;
    at(edge, 4, 1, 0).height = 3;
    at(edge, 4, 0, 1).height = 3;
    at(edge, 4, 1, 1).height = 3;
    OA_CHECK(map_ground_height(*game, edge, neg_z) == -1);

    CellPoint odd_avg{};
    odd_avg.x = 16 << 16;
    at(edge, 4, 1, 0).high_height = 1;
    at(edge, 4, 1, 0).low_height = 0;
    OA_CHECK(map_average_cell_bytes(*game, edge, odd_avg) == 0);
    CellPoint neg_avg{};
    neg_avg.x = 16 << 16;
    neg_avg.z = -1;
    at(edge, 4, 1, 0).high_height = 4;
    at(edge, 4, 1, 0).low_height = 14;
    OA_CHECK(map_average_cell_bytes(*game, edge, neg_avg) == 9);
    CellPoint off_avg{};
    off_avg.x = 100 << 16;
    OA_CHECK(map_average_cell_bytes(*game, edge, off_avg) == -1);

    CellPoint dirty{0x11110007, 0x22220008, 0x33330009};
    map_write_cell_position(*game, edge, 3, 2, dirty);
    OA_CHECK(dirty.x == (48 << 16));
    OA_CHECK(dirty.y == (9 << 16));
    OA_CHECK(dirty.z == (32 << 16));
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

    auto rect = make_game(1, 1);
    rect->map_pixels_x = 2;
    rect->map_pixels_y = 5;
    CellPoint tall{};
    tall.x = 0;
    tall.z = 5 << 16;
    map_clamp_xz_to_pixels(*rect, tall);
    OA_CHECK(tall.x == 0);
    OA_CHECK(tall.z == static_cast<int32_t>((5u + 0xffffu) << 16));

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

    auto deep = make_game(0, 0);
    deep->map_pixels_x = 5;
    deep->map_pixels_y = 30;
    deep->sea_level = 0;
    map_pick_point_on_height(*deep, {}, 0, 10, picked);
    OA_CHECK(picked.z == 0xA0000);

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

    int idle_pieces = 0;
    SettleHooks counting{};
    counting.context = &idle_pieces;
    counting.settle_pieces = [](void* context, KingdomsUnit&) { *static_cast<int*>(context) += 1; };
    unit.flags = 1;
    unit.motion = 1;
    unit.pos_y = 123;
    def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    def.waterline = 1;
    ground->sea_level = 0;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.pos_y == 123);
    OA_CHECK(unit.flags == 1u);
    OA_CHECK(idle_pieces == 0);

    unit.flags = 0x4000u | 1u;
    unit.motion = 1;
    unit.pos_y = 0;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.flags == 1u);
    OA_CHECK(unit.pos_y == -65536);
    OA_CHECK(idle_pieces == 0);
    unit.flags = 0x4000u | 1u;
    unit.motion = 1;
    def.waterline = 2;
    ground->sea_level = 3;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.pos_y == 65536);

    unit.flags = 0x4000u | 1u;
    unit.motion = 0;
    unit.pos_y = 77;
    def.trait_flags = 0;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.flags == 1u);
    OA_CHECK(unit.pos_y == 77);
    OA_CHECK(idle_pieces == 0);

    unit.flags = 0x4000u | 2u;
    unit.motion = 1;
    unit.pos_y = 40;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.flags == 2u);
    OA_CHECK(unit.pos_y == 40);
    OA_CHECK(idle_pieces == 0);
    unit.flags = 0x4000u | 3u;
    unit.motion = 1;
    unit.pos_y = 41;
    map_settle_placed_height(*ground, level, unit, def, counting);
    OA_CHECK(unit.flags == 3u);
    OA_CHECK(unit.pos_y == 41);
    OA_CHECK(idle_pieces == 0);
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

    scale_pair(source, target, from, to);
    source.flags = 2;
    adjust.kind = 0;
    adjust.edge_effectiveness = 0;
    adjust.adjustment = 4;
    adjust.radius = 2;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.0f);

    scale_pair(source, target, from, to);
    source.pos_x = 0;
    source.pos_y = 0;
    source.pos_z = 2 * 65536;
    target.pos_x = 0;
    target.pos_y = 0;
    target.pos_z = 0;
    target.armor_work = 1.0f;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 4.0f);

    scale_pair(source, target, from, to);
    source.pos_x = 3 * 65536;
    source.pos_z = 4 * 65536;
    target.pos_x = 65536;
    target.pos_z = 65536;
    adjust.radius = 1;
    adjust.adjustment = 1;
    target.armor_work = 1.0f;
    sim_scale_armor_work_by_distance(source, target, adjust, from, to);
    OA_CHECK(target.armor_work == 3.605551242828369f);
}

void test_nibbles() {
    auto game = make_game(2, 2);
    auto plots = plots_of(2, 2, 0);
    plots[0].metal = 0x1f;
    plots[1].metal = 0x01;
    plots[2].metal = 0x0a;
    plots[3].metal = 0x0b;
    uint8_t packed[2] = {};
    BankHold saved;
    map_save_plot_nibbles(*game, plots, packed, &saved.bank);
    OA_CHECK(packed[0] == 0xf1);
    OA_CHECK(packed[1] == 0xab);
    OA_CHECK(saved.bank.accounts != nullptr && saved.bank.accounts->count == 1);
    OA_CHECK(oa::data::save_bank::bank_open_account(&saved.bank, "PlayerFeatures"));
    OA_CHECK(oa::data::save_bank::bank_open_blob_name(&saved.bank, "Plotmap"));
    OA_CHECK(oa::data::save_bank::bank_blob_size(&saved.bank) == 2);
    oa::data::save_bank::bank_blob_seek(&saved.bank, 0);
    uint8_t stored[2] = {};
    OA_CHECK(oa::data::save_bank::bank_blob_read(&saved.bank, stored, 2) == 2u);
    OA_CHECK(stored[0] == 0xf1 && stored[1] == 0xab);

    oa::data::save_bank::bank_blob_seek(&saved.bank, 0);
    auto loaded = plots_of(2, 2, 0);
    uint8_t load_buf[2] = {};
    map_load_plot_nibbles(*game, loaded, load_buf, &saved.bank);
    OA_CHECK(loaded[0].metal == 0x0f);
    OA_CHECK(loaded[1].metal == 0x01);
    OA_CHECK(loaded[2].metal == 0x0a);
    OA_CHECK(loaded[3].metal == 0x0b);

    oa::data::save_bank::bank_blob_seek(&saved.bank, 1);
    auto kept = plots_of(2, 2, 0);
    kept[0].metal = 3;
    map_load_plot_nibbles(*game, kept, load_buf, &saved.bank);
    OA_CHECK(kept[0].metal == 3);

    BankHold empty_blob;
    map_save_plot_nibbles(*game, plots, {}, &empty_blob.bank);
    OA_CHECK(empty_blob.bank.accounts != nullptr && empty_blob.bank.accounts->count == 1);
    OA_CHECK(empty_blob.bank.accounts->items[0].blob_count == 0);
    map_load_plot_nibbles(*game, kept, load_buf, &empty_blob.bank);
    OA_CHECK(kept[0].metal == 3);

    BankHold mismatch;
    OA_CHECK(!oa::data::save_bank::bank_open_account(&mismatch.bank, "PlayerFeatures"));
    OA_CHECK(!oa::data::save_bank::bank_open_blob_name(&mismatch.bank, "Plotmap"));
    const uint8_t extra[4] = {0xf1, 0xab, 0, 0};
    OA_CHECK(oa::data::save_bank::bank_blob_write(&mismatch.bank, extra, 4) == 4u);
    oa::data::save_bank::bank_blob_seek(&mismatch.bank, 0);
    map_load_plot_nibbles(*game, kept, load_buf, &mismatch.bank);
    OA_CHECK(kept[0].metal == 3);

    auto spill = make_game(2, 1);
    auto pair = plots_of(2, 1, 0);
    pair[0].metal = 0;
    pair[1].metal = 0x10;
    uint8_t one = 0;
    BankHold spilled;
    map_save_plot_nibbles(*spill, pair, std::span<uint8_t>(&one, 1), &spilled.bank);
    OA_CHECK(one == 0x10);

    auto wide = make_game(3, 3);
    auto nine = plots_of(3, 3, 0);
    for (uint8_t metal = 1; metal <= 9; ++metal) {
        nine[metal - 1].metal = metal;
    }
    uint8_t four[4] = {};
    BankHold wide_bank;
    map_save_plot_nibbles(*wide, nine, four, &wide_bank.bank);
    OA_CHECK(four[0] == 0x12 && four[1] == 0x34 && four[2] == 0x56 && four[3] == 0x78);
    oa::data::save_bank::bank_open_account(&wide_bank.bank, "PlayerFeatures");
    oa::data::save_bank::bank_open_blob_name(&wide_bank.bank, "Plotmap");
    oa::data::save_bank::bank_blob_seek(&wide_bank.bank, 0);
    auto back = plots_of(3, 3, 0);
    back[8].metal = 9;
    uint8_t back_buf[4] = {};
    map_load_plot_nibbles(*wide, back, back_buf, &wide_bank.bank);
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
    int32_t emit_code = -1;
    int32_t release_code = -1;
    int32_t add_x = 0;
    int32_t add_y = 0;
    int32_t add_z = 0;
};

void track_write(void* context, CellPoint& point) {
    auto* log = static_cast<TrackLog*>(context);
    ++log->writes;
    point.x += log->add_x;
    point.y += log->add_y;
    point.z += log->add_z;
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

int32_t track_notice(void* context, const KingdomsUnit&) {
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
    log.add_y = 6;
    unit.pos_x = 0;
    unit.pos_y = 50;
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(point.delta_x == 10);
    OA_CHECK(point.delta_y == 6);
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
    log.kind_result = 1;
    unit.pos_y = 12345;
    unit.pos_x = 0x1000;
    unit.pos_z = 0;
    point.point = {0, 77, 0};
    sim_refresh_tracked_point(*game, unit, def, 4, &marker, point, track_hooks(log));
    OA_CHECK(log.kinds == 1);
    OA_CHECK(point.point.y == 77);
    OA_CHECK(unit.pos_y == 12345);

    log = {};
    log.kind_result = 3;
    def.trait_flags = OA_KINGDOMS_TRAIT_CRUISE_SIGNED;
    def.cruise_alt = 5;
    game->sea_level = 3;
    unit.pos_y = 12345;
    unit.pos_x = 0x500000;
    unit.pos_z = 0;
    point.point = {};
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(log.kinds == 1);
    OA_CHECK(point.point.y == (8 << 16));
    OA_CHECK(unit.pos_y == 12345);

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
    OA_CHECK(point.point.y == (8 << 16));
    OA_CHECK(unit.pos_y == 1);
    def.cruise_alt = -2;
    log = {};
    unit.pos_y = 1;
    run(0xa00001, log);
    OA_CHECK(point.point.y == (1 << 16));
    OA_CHECK(unit.pos_y == 1);

    def.trait_flags = 0;
    def.cruise_alt = 5;
    game->sea_level = 99;
    log = {};
    unit.pos_y = 1;
    run(0xa00001, log);
    OA_CHECK(point.point.y == (9 << 16));
    OA_CHECK(unit.pos_y == 1);

    def.trait_flags = 0;
    log = {};
    log.hold_result = 0;
    point.heading = 0x1111;
    unit.pos_y = 50;
    run(0x100001, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(unit.pos_y == 50);
    OA_CHECK(point.point.y == 0);
    const CellPoint held_from{unit.pos_x, unit.pos_y, unit.pos_z};
    OA_CHECK(
        point.heading == static_cast<uint16_t>(sim_heading_between_points(held_from, point.point))
    );

    log = {};
    log.hold_result = 0;
    point.heading = 0x1111;
    run(0x100000, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(point.heading == 0x1111);

    log = {};
    log.hold_result = 1;
    point.heading = 0x1111;
    run(0x1400000, log);
    OA_CHECK(log.holds == 1);
    OA_CHECK(point.heading == 0x1111);

    log = {};
    point.heading = 0x1111;
    unit.pos_y = 50;
    run(0x1400001, log);
    OA_CHECK(log.holds == 0);
    OA_CHECK(unit.pos_y == 50);
    const CellPoint far_from{unit.pos_x, unit.pos_y, unit.pos_z};
    OA_CHECK(
        point.heading == static_cast<uint16_t>(sim_heading_between_points(far_from, point.point))
    );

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

    log = {};
    point = {};
    point.point.z = 10;
    log.add_z = 7;
    unit.pos_x = 0;
    unit.pos_z = 0;
    def.trait_flags = 0;
    def.cruise_alt = 0;
    sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    OA_CHECK(point.delta_z == 7);

    auto cruise_from = [&](int32_t unit_x, int32_t unit_z, int32_t point_x, int32_t point_z) {
        log = {};
        log.kind_result = 0;
        point = {};
        point.point.x = point_x;
        point.point.z = point_z;
        unit.pos_x = unit_x;
        unit.pos_y = 12345;
        unit.pos_z = unit_z;
        def.trait_flags = 0;
        def.cruise_alt = 5;
        sim_refresh_tracked_point(*game, unit, def, 0, &marker, point, track_hooks(log));
    };
    cruise_from(0x700000, 0, -0x400000, 0);
    OA_CHECK(log.kinds == 0);
    OA_CHECK(point.point.y == (5 << 16));
    OA_CHECK(unit.pos_y == 12345);
    cruise_from(0, 0x700000, 0, -0x400000);
    OA_CHECK(log.kinds == 0);
    OA_CHECK(point.point.y == (5 << 16));
    cruise_from(0x800000, 0x800000, 0, 0);
    OA_CHECK(log.kinds == 0);
    OA_CHECK(point.point.y == (5 << 16));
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

void impact_wide(const ImpactHooks& hooks, KingdomsShot&, ImpactScore) {
    ++static_cast<ImpactLog*>(hooks.context)->wides;
}

int32_t impact_score(void* context, KingdomsShot&, KingdomsUnit&, float scale) {
    static_cast<ImpactLog*>(context)->scale = scale;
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

    wet[0].high_height = 2;
    game->sea_level = 2;
    weapon.shake_duration = 0;
    weapon.flags = 0;
    weapon.sound_hit_class = 0xffffffffu;
    shot = {};
    log = {};
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 0, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.sounds == 1);
    OA_CHECK(log.sound == 12);

    wet[0].high_height = 0;
    game->sea_level = 2;
    weapon.shake_duration = 4;
    weapon.shake_magnitude = 8;
    unit = {};
    log = {};
    sim_resolve_area_impact(
        *game, wet, shot, weapon, &unit, &def, nullptr, 1, 0, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.shake_duration == 4);
    OA_CHECK(log.visibles == 1);

    weapon.shake_duration = 0;
    wet[0].high_height = 5;
    game->sea_level = 1;
    log = {};
    // Only the low byte of each flag reaches the routine: 256 arrives as 0.
    uint8_t flag = static_cast<uint8_t>(256 & 0xff);
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 0, flag, 0, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.prepares == 0);
    OA_CHECK(log.sounds == 1);

    weapon.explosion_class = 3;
    weapon.flags = 0;
    log = {};
    // 0x101 arrives as 1.
    flag = static_cast<uint8_t>(0x101 & 0xff);
    sim_resolve_area_impact(
        *game, wet, shot, weapon, nullptr, nullptr, nullptr, 0, 0, flag, nullptr, impact_hooks(log)
    );
    OA_CHECK(log.spawns == 1);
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

    auto third = make_game(2, 2);
    third->view_x = 0;
    third->view_y = 0;
    set_bits(third->map_x, 32);
    set_bits(third->map_y, 32);
    TerrainTexel coarse{};
    coarse.u = 224;
    coarse.v = 224;
    TerrainTile period{};
    period.u_period = 96;
    period.v_period = 96;
    period.texture = 3;
    DrawLog once{};
    map_draw_terrain(
        *third,
        {},
        std::span<const TerrainTexel>(&coarse, 1),
        std::span<const TerrainTile>(&period, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(once, false)
    );
    OA_CHECK(once.textured.size() == 1);
    int32_t u_bits = 0;
    int32_t v_bits = 0;
    std::memcpy(&u_bits, &once.textured[0][0].u, sizeof u_bits);
    std::memcpy(&v_bits, &once.textured[0][0].v, sizeof v_bits);
    OA_CHECK(u_bits == 0x42955556);
    OA_CHECK(v_bits == 0x42955556);
    OA_CHECK(once.textured[0][1].u == 75.0f);
    OA_CHECK(once.textured[0][2].v == 75.0f);

    auto down = make_game(2, 2);
    down->view_x = 32;
    down->view_y = -33;
    set_bits(down->map_x, 32);
    set_bits(down->map_y, 2);
    TerrainTexel sample{};
    TerrainTile scale32{};
    scale32.u_period = 32;
    scale32.v_period = 32;
    scale32.texture = 4;
    DrawLog low{};
    map_draw_terrain(
        *down,
        {},
        std::span<const TerrainTexel>(&sample, 1),
        std::span<const TerrainTile>(&scale32, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(low, false)
    );
    OA_CHECK(low.textured.size() == 1);
    OA_CHECK(low.textured[0][0].y == 101.0f);

    auto wrap = make_game(2, 2);
    wrap->view_x = 0;
    wrap->view_y = 0;
    set_bits(wrap->map_x, 64);
    set_bits(wrap->map_y, 32);
    TerrainTexel seam[2]{};
    seam[0].u = 255;
    seam[0].v = 4;
    seam[1].u = 0;
    seam[1].v = 4;
    DrawLog seam_log{};
    map_draw_terrain(
        *wrap,
        {},
        seam,
        std::span<const TerrainTile>(&scale32, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(seam_log, false)
    );
    OA_CHECK(seam_log.textured.size() == 2);

    set_bits(wrap->map_x, 96);
    TerrainTexel steps[3]{};
    steps[0].u = 0;
    steps[0].v = 1;
    steps[1].u = 5;
    steps[1].v = 1;
    steps[2].u = 9;
    steps[2].v = 1;
    DrawLog steps_log{};
    map_draw_terrain(
        *wrap,
        {},
        steps,
        std::span<const TerrainTile>(&scale32, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(steps_log, false)
    );
    OA_CHECK(steps_log.textured.size() == 3);
    OA_CHECK(steps_log.textured[0][0].x == 100.0f);
    OA_CHECK(steps_log.textured[1][0].x == 132.0f);
    OA_CHECK(steps_log.textured[2][0].x == 164.0f);

    TerrainTexel joined[3]{};
    joined[0].u = 0;
    joined[0].v = 1;
    joined[1].u = 1;
    joined[1].v = 1;
    joined[2].u = 9;
    joined[2].v = 1;
    DrawLog joined_log{};
    map_draw_terrain(
        *wrap,
        {},
        joined,
        std::span<const TerrainTile>(&scale32, 1),
        {},
        {},
        plain,
        100,
        100,
        draw_hooks(joined_log, false)
    );
    OA_CHECK(joined_log.textured.size() == 2);
    OA_CHECK(joined_log.textured[1][0].x == 164.0f);

    set_bits(wrap->map_x, 64);
    TerrainTile two_tiles[2]{};
    two_tiles[0].u_period = 32;
    two_tiles[0].v_period = 32;
    two_tiles[0].texture = 1;
    two_tiles[1].u_period = 64;
    two_tiles[1].v_period = 64;
    two_tiles[1].texture = 2;
    TerrainTexel mixed[2]{};
    mixed[1].tile = 1;
    DrawLog mixed_log{};
    map_draw_terrain(
        *wrap, {}, mixed, two_tiles, {}, {}, plain, 100, 100, draw_hooks(mixed_log, false)
    );
    OA_CHECK(mixed_log.textured.size() == 2);
    OA_CHECK(mixed_log.textured[1][1].u == 1.0f);

    auto odd = make_game(5, 2);
    odd->view_x = 96;
    odd->view_y = -32;
    set_bits(odd->map_x, 32);
    set_bits(odd->map_y, 1);
    TerrainTexel row_tex[2]{};
    row_tex[1].tile = 1;
    TerrainTile row_tiles[2]{};
    row_tiles[0].u_period = 32;
    row_tiles[0].v_period = 32;
    row_tiles[0].texture = 8;
    row_tiles[1].u_period = 32;
    row_tiles[1].v_period = 32;
    row_tiles[1].texture = 9;
    DrawLog shifted{};
    map_draw_terrain(
        *odd, {}, row_tex, row_tiles, {}, {}, plain, 100, 100, draw_hooks(shifted, false)
    );
    OA_CHECK(shifted.textured.size() == 1);
    OA_CHECK(shifted.textures[0] == 9);

    auto clocked = make_game(2, 4);
    clocked->view_x = 0;
    clocked->view_y = 0;
    set_bits(clocked->map_x, 32);
    set_bits(clocked->map_y, 32);
    clocked->sea_level = 1;
    auto water = plots_of(2, 4, 1);
    water[2].height = 0;
    TerrainTexel drop{};
    TerrainTile clock_tile{};
    clock_tile.u_period = 32;
    clock_tile.v_period = 32;
    clock_tile.texture = 1;
    std::vector<float> clock_a(171, 0.0f);
    std::vector<float> clock_b(171, 0.0f);
    clock_a[1] = 1.0f;
    WaveSettings clock_waves{};
    clock_waves.amplitude = 10.0;
    clock_waves.depth_scale = 40;
    clock_waves.detail = 1;
    DrawLog clock_log{};
    clock_log.ratio = 1.0006;
    map_draw_terrain(
        *clocked,
        water,
        std::span<const TerrainTexel>(&drop, 1),
        std::span<const TerrainTile>(&clock_tile, 1),
        clock_a,
        clock_b,
        clock_waves,
        100,
        100,
        draw_hooks(clock_log, true)
    );
    OA_CHECK(clock_log.quads.size() == 2);
    OA_CHECK(clock_log.quads[1][1].colour == 0xff2b2b2bu);

    auto last = make_game(4, 4);
    last->view_x = 32;
    last->view_y = 0;
    set_bits(last->map_x, 32);
    set_bits(last->map_y, 32);
    last->sea_level = 2;
    auto last_plots = plots_of(4, 4, 2);
    last_plots[4].height = 0;
    TerrainTexel last_tex[2]{};
    std::vector<float> east_a(171, 0.0f);
    std::vector<float> east_b(171, 0.0f);
    east_b[2] = 1.5707964f;
    WaveSettings east_waves{};
    east_waves.amplitude = 0.0;
    east_waves.depth_scale = 2;
    east_waves.detail = 1;
    DrawLog east{};
    map_draw_terrain(
        *last,
        last_plots,
        last_tex,
        std::span<const TerrainTile>(&clock_tile, 1),
        east_a,
        east_b,
        east_waves,
        100,
        100,
        draw_hooks(east, true)
    );
    OA_CHECK(east.quads.size() == 2);
    OA_CHECK(east.quads[1][0].colour == 0xff404040u);
    OA_CHECK(east.quads[1][1].colour == 0xff414141u);
    OA_CHECK(east.quads[1][2].colour == 0xff404040u);
    OA_CHECK(east.quads[1][3].colour == 0xff404040u);

    auto corners = make_game(4, 4);
    corners->view_x = 0;
    corners->view_y = 0;
    set_bits(corners->map_x, 32);
    set_bits(corners->map_y, 32);
    corners->sea_level = 2;
    auto corner_plots = plots_of(4, 4, 2);
    corner_plots[2].height = 0;
    corner_plots[8].height = 0;
    TerrainTexel corner_tex[8]{};
    std::vector<float> corner_a(171, 0.0f);
    std::vector<float> corner_b(171, 0.0f);
    corner_a[0] = 1.0f;
    corner_b[1] = 1.5707964f;
    corner_b[2] = 1.5707964f;
    corner_b[3] = 1.5707964f;
    WaveSettings corner_waves{};
    corner_waves.amplitude = 10.0;
    corner_waves.depth_scale = 64;
    corner_waves.detail = 1;
    DrawLog corner_log{};
    map_draw_terrain(
        *corners,
        corner_plots,
        corner_tex,
        std::span<const TerrainTile>(&clock_tile, 1),
        corner_a,
        corner_b,
        corner_waves,
        100,
        100,
        draw_hooks(corner_log, true)
    );
    OA_CHECK(corner_log.quads.size() == 2);
    OA_CHECK(corner_log.quads[1][0].colour == 0xff404040u);
    OA_CHECK(corner_log.quads[1][1].colour == 0xff6d6d6du);
    OA_CHECK(corner_log.quads[1][2].colour == 0xff404040u);
    OA_CHECK(corner_log.quads[1][3].colour == 0xff747474u);

    auto swapped = make_game(4, 10);
    swapped->view_x = 0;
    swapped->view_y = 96;
    set_bits(swapped->map_x, 32);
    set_bits(swapped->map_y, 32);
    swapped->sea_level = 0;
    auto swapped_plots = plots_of(4, 10, 0);
    TerrainTexel swapped_tex[8]{};
    DrawLog swapped_log{};
    map_draw_terrain(
        *swapped,
        swapped_plots,
        swapped_tex,
        std::span<const TerrainTile>(&clock_tile, 1),
        {},
        {},
        corner_waves,
        100,
        100,
        draw_hooks(swapped_log, true)
    );
    OA_CHECK(swapped_log.quads.size() == 1);
    OA_CHECK(swapped_log.quads[0][0].colour == 0xffffffffu);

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
    hooks.hud_key = key;
    hooks.draw_hud = hud;
    KingdomsMatchSettings settings{};
    SegmentEnds ends{};
    map_draw_segment_if_visible(*game, ends, settings, {}, {}, 0, nullptr, hooks);
    OA_CHECK(seg.ends_seen == 2);
    OA_CHECK(seg.objects == 0);

    seg = {};
    seg.first_result = 1;
    ends.hud.x = 10 << 16;
    ends.hud.y = 4 << 16;
    ends.hud.z = 20 << 16;
    game->view_x = 3;
    game->view_y = 1;
    game->periodic_seat = 0;
    game->players[0].los_pitch = 4;
    game->players[0].los_rows = 4;
    uint16_t words[16] = {};
    words[0] = 1;
    SegmentMark mark{};
    mark.key = 99;
    map_draw_segment_if_visible(*game, ends, settings, words, {}, 1, &mark, hooks);
    OA_CHECK(seg.ends_seen == 1);
    OA_CHECK(seg.key == 99);
    OA_CHECK(seg.dx == 7);
    OA_CHECK(seg.dy == 17);
    OA_CHECK(seg.a == 0 && seg.b == 0 && seg.c == 0);
    OA_CHECK(seg.passes.size() == 1 && seg.passes[0] == 5);
    OA_CHECK(seg.begins == 2 && seg.ends == 1 && seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    ends.first.x = 32 << 16;
    ends.first.y = 0;
    ends.first.z = 32 << 16;
    ends.second = ends.first;
    uint8_t sight[16] = {};
    sight[5] = 1;
    settings.los_on = 1;
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    settings.los_on = 2;
    words[0] = 0;
    map_draw_segment_if_visible(*game, ends, settings, words, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    ends.first.x = 0;
    ends.first.y = 64 << 16;
    ends.first.z = 32 << 16;
    ends.second = ends.first;
    std::memset(sight, 0, sizeof sight);
    sight[0] = 1;
    settings.los_on = 1;
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    ends.first.x = 128 << 16;
    ends.first.y = 0;
    ends.first.z = 0;
    ends.second = ends.first;
    std::memset(sight, 1, sizeof sight);
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 0);

    seg = {};
    seg.first_result = 1;
    game->players[0].los_pitch = 4;
    game->players[0].los_rows = 2;
    ends.first.x = 32 << 16;
    ends.first.y = 0;
    ends.first.z = 32 << 16;
    ends.second = ends.first;
    std::memset(sight, 0, sizeof sight);
    sight[5] = 1;
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    seg.first_result = 1;
    seg.second_result = 1;
    ends.first.x = static_cast<int32_t>(0xffe00000u);
    ends.first.y = 0;
    ends.first.z = 0;
    ends.second.x = 0;
    ends.second.y = 0;
    ends.second.z = 0;
    game->players[0].los_pitch = 4;
    game->players[0].los_rows = 4;
    std::memset(sight, 0, sizeof sight);
    sight[0] = 1;
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 1);

    seg = {};
    ends.first.x = static_cast<int32_t>(0xffe00000u);
    ends.second = ends.first;
    hooks.draw_object = nullptr;
    map_draw_segment_if_visible(*game, ends, settings, {}, sight, 0, nullptr, hooks);
    OA_CHECK(seg.objects == 0);
}

// Reference cases recorded for this unit. The blocks are generated; the checks read them.

// clang-format off
// Reference cases, generated: set jpwssshtyy, 2 cases. Do not edit by hand.
struct KeepPassedValueCase {
    const char* name{};
    uint32_t value{};
    uint32_t result{};
};
inline constexpr KeepPassedValueCase keep_passed_value_cases[] = {
    {"high", 2147483649u, 2147483649u},
    {"zero", 0u, 0u},
};
// End of reference cases jpwssshtyy.

// Reference cases, generated: set skzpjskrpt, 3 cases. Do not edit by hand.
enum MapPlotCellBuffer : int8_t { map_plot_cell_game, map_plot_cell_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapPlotCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapPlotCellCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    MapPlotCellRef game_plots{};
    uint8_t plots_metal0{};
    MapPlotCellRef game_ptr{};
    MapPlotCellRef result{};
};
inline constexpr MapPlotCellCase map_plot_cell_cases[] = {
    {"inside", 1, 0, 4, 4, {map_plot_cell_plots, 0}, 9u, {map_plot_cell_game, 0}, {map_plot_cell_plots, 14}},
    {"row_past", 0, 4, 4, 4, {map_plot_cell_plots, 0}, 0u, {map_plot_cell_game, 0}, {-1, 0}},
    {"negative", -1, 0, 4, 4, {map_plot_cell_plots, 0}, 0u, {map_plot_cell_game, 0}, {-1, 0}},
};
// End of reference cases skzpjskrpt.

// Reference cases, generated: set rhtqknwrqs, 2 cases. Do not edit by hand.
enum MapPlotCellAtWorldBuffer : int8_t { map_plot_cell_at_world_game, map_plot_cell_at_world_plots, map_plot_cell_at_world_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapPlotCellAtWorldRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapPlotCellAtWorldCase {
    const char* name{};
    MapPlotCellAtWorldRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapPlotCellAtWorldRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapPlotCellAtWorldRef game_mission{};
    MapPlotCellAtWorldRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_lo0{};
    uint8_t plots_m0{};
    uint8_t plots_h1{};
    uint8_t plots_m1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint16_t plots_feat5{};
    uint8_t plots_bz5{};
    uint8_t plots_bx5{};
    uint8_t plots_h11{};
    uint8_t plots_h12{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapPlotCellAtWorldRef game_ptr{};
    MapPlotCellAtWorldRef result{};
};
inline constexpr MapPlotCellAtWorldCase map_plot_cell_at_world_cases[] = {
    {"inside", {map_plot_cell_at_world_pos, 0}, 4, 4, 0, 0, 0u, {map_plot_cell_at_world_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1048576, 0, 0, {map_plot_cell_at_world_game, 0}, {map_plot_cell_at_world_plots, 14}},
    {"negative", {map_plot_cell_at_world_pos, 0}, 4, 4, 0, 0, 0u, {map_plot_cell_at_world_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, -1, 0, 0, {map_plot_cell_at_world_game, 0}, {-1, 0}},
};
// End of reference cases rhtqknwrqs.

// Reference cases, generated: set vgnqgwsstx, 2 cases. Do not edit by hand.
enum MapPlotCellFollowFeatureBuffer : int8_t { map_plot_cell_follow_feature_game, map_plot_cell_follow_feature_plots, map_plot_cell_follow_feature_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapPlotCellFollowFeatureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapPlotCellFollowFeatureCase {
    const char* name{};
    MapPlotCellFollowFeatureRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapPlotCellFollowFeatureRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapPlotCellFollowFeatureRef game_mission{};
    MapPlotCellFollowFeatureRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_lo0{};
    uint8_t plots_m0{};
    uint8_t plots_h1{};
    uint8_t plots_m1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint16_t plots_feat5{};
    uint8_t plots_bz5{};
    uint8_t plots_bx5{};
    uint8_t plots_h11{};
    uint8_t plots_h12{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapPlotCellFollowFeatureRef game_ptr{};
    MapPlotCellFollowFeatureRef result{};
};
inline constexpr MapPlotCellFollowFeatureCase map_plot_cell_follow_feature_cases[] = {
    {"step_back", {map_plot_cell_follow_feature_pos, 0}, 4, 4, 0, 0, 0u, {map_plot_cell_follow_feature_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 7u, 0u, 0u, 65534u, 1u, 0u, 0u, 0u, 1048576, 0, 1048576, {map_plot_cell_follow_feature_game, 0}, {map_plot_cell_follow_feature_plots, 14}},
    {"stay", {map_plot_cell_follow_feature_pos, 0}, 4, 4, 0, 0, 0u, {map_plot_cell_follow_feature_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1048576, 0, 1048576, {map_plot_cell_follow_feature_game, 0}, {map_plot_cell_follow_feature_plots, 70}},
};
// End of reference cases vgnqgwsstx.

// Reference cases, generated: set zgznqymkjh, 3 cases. Do not edit by hand.
enum MapCellHeightByteBuffer : int8_t { map_cell_height_byte_game, map_cell_height_byte_plots, map_cell_height_byte_cell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapCellHeightByteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapCellHeightByteCase {
    const char* name{};
    MapCellHeightByteRef cell_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapCellHeightByteRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapCellHeightByteRef game_mission{};
    MapCellHeightByteRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_lo0{};
    uint8_t plots_m0{};
    uint8_t plots_h1{};
    uint8_t plots_m1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint16_t plots_feat5{};
    uint8_t plots_bz5{};
    uint8_t plots_bx5{};
    uint8_t plots_h11{};
    uint8_t plots_h12{};
    int16_t cell_x{};
    int16_t cell_z{};
    MapCellHeightByteRef game_ptr{};
    uint8_t result{};
};
inline constexpr MapCellHeightByteCase map_cell_height_byte_cases[] = {
    {"on", {map_cell_height_byte_cell, 0}, 4, 4, 0, 0, 0u, {map_cell_height_byte_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1, 0, {map_cell_height_byte_game, 0}, 9u},
    {"row_eq", {map_cell_height_byte_cell, 0}, 4, 4, 0, 0, 0u, {map_cell_height_byte_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 4, {map_cell_height_byte_game, 0}, 0u},
    {"row_last", {map_cell_height_byte_cell, 0}, 4, 4, 0, 0, 0u, {map_cell_height_byte_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 0, 3, {map_cell_height_byte_game, 0}, 6u},
};
// End of reference cases zgznqymkjh.

// Reference cases, generated: set vztqmzwjqh, 4 cases. Do not edit by hand.
enum MapGroundHeightBuffer : int8_t { map_ground_height_game, map_ground_height_plots, map_ground_height_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapGroundHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapGroundHeightCase {
    const char* name{};
    MapGroundHeightRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapGroundHeightRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapGroundHeightRef game_mission{};
    MapGroundHeightRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_lo0{};
    uint8_t plots_m0{};
    uint8_t plots_h1{};
    uint8_t plots_m1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint16_t plots_feat5{};
    uint8_t plots_bz5{};
    uint8_t plots_bx5{};
    uint8_t plots_h11{};
    uint8_t plots_h12{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapGroundHeightRef game_ptr{};
    int32_t result{};
};
inline constexpr MapGroundHeightCase map_ground_height_cases[] = {
    {"blend", {map_ground_height_pos, 0}, 2, 2, 0, 0, 0u, {map_ground_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 0u, 0u, 0u, 0u, 0u, 524288, 0, 524288, {map_ground_height_game, 0}, 4},
    {"east", {map_ground_height_pos, 0}, 2, 2, 0, 0, 0u, {map_ground_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1048576, 0, 0, {map_ground_height_game, 0}, -1},
    {"south", {map_ground_height_pos, 0}, 2, 2, 0, 0, 0u, {map_ground_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 1048576, {map_ground_height_game, 0}, -1},
    {"neg_z", {map_ground_height_pos, 0}, 4, 4, 0, 0, 0u, {map_ground_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 3u, 0u, 0u, 0u, 3u, 0u, 3u, 3u, 0u, 0u, 0u, 0u, 0u, 0, 0, -1, {map_ground_height_game, 0}, -1},
};
// End of reference cases vztqmzwjqh.

// Reference cases, generated: set zjhgkpwsyq, 3 cases. Do not edit by hand.
enum MapAverageCellBytesBuffer : int8_t { map_average_cell_bytes_game, map_average_cell_bytes_plots, map_average_cell_bytes_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapAverageCellBytesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapAverageCellBytesCase {
    const char* name{};
    MapAverageCellBytesRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapAverageCellBytesRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapAverageCellBytesRef game_mission{};
    MapAverageCellBytesRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_lo0{};
    uint8_t plots_m0{};
    uint8_t plots_h1{};
    uint8_t plots_hi1{};
    uint8_t plots_lo1{};
    uint8_t plots_m1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint16_t plots_feat5{};
    uint8_t plots_bz5{};
    uint8_t plots_bx5{};
    uint8_t plots_h11{};
    uint8_t plots_h12{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapAverageCellBytesRef game_ptr{};
    int32_t result{};
};
inline constexpr MapAverageCellBytesCase map_average_cell_bytes_cases[] = {
    {"neg_z", {map_average_cell_bytes_pos, 0}, 4, 4, 0, 0, 0u, {map_average_cell_bytes_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 14u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1048576, 0, -1, {map_average_cell_bytes_game, 0}, 9},
    {"off", {map_average_cell_bytes_pos, 0}, 4, 4, 0, 0, 0u, {map_average_cell_bytes_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6553600, 0, 0, {map_average_cell_bytes_game, 0}, -1},
    {"odd", {map_average_cell_bytes_pos, 0}, 4, 4, 0, 0, 0u, {map_average_cell_bytes_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, {map_average_cell_bytes_game, 0}, 0},
};
// End of reference cases zjhgkpwsyq.

// Reference cases, generated: set phjmtrprmq, 1 case. Do not edit by hand.
enum MapWriteCellPositionBuffer : int8_t { map_write_cell_position_game, map_write_cell_position_plots, map_write_cell_position_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapWriteCellPositionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapWriteCellPositionCase {
    const char* name{};
    int32_t x{};
    int32_t z{};
    MapWriteCellPositionRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapWriteCellPositionRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapWriteCellPositionRef game_mission{};
    MapWriteCellPositionRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    uint8_t plots_h11{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapWriteCellPositionRef game_ptr{};
    /// Index into map_write_cell_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MapWriteCellPositionCase map_write_cell_position_cases[] = {
    {"dirty", 3, 2, {map_write_cell_position_pos, 0}, 4, 4, 0, 0, 0u, {map_write_cell_position_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 286326791, 572653576, 858980361, {map_write_cell_position_game, 0}, 0, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapWriteCellPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapWriteCellPositionChange map_write_cell_position_changes[] = {
    {map_write_cell_position_pos, 0, 0x00},
    {map_write_cell_position_pos, 2, 0x30},
    {map_write_cell_position_pos, 3, 0x00},
    {map_write_cell_position_pos, 4, 0x00},
    {map_write_cell_position_pos, 6, 0x09},
    {map_write_cell_position_pos, 7, 0x00},
    {map_write_cell_position_pos, 8, 0x00},
    {map_write_cell_position_pos, 10, 0x20},
    {map_write_cell_position_pos, 11, 0x00},
};
// End of reference cases phjmtrprmq.

// Reference cases, generated: set hhvhjppysm, 1 case. Do not edit by hand.
enum MapClampXzToPixelsBuffer : int8_t { map_clamp_xz_to_pixels_game, map_clamp_xz_to_pixels_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapClampXzToPixelsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapClampXzToPixelsCase {
    const char* name{};
    MapClampXzToPixelsRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapClampXzToPixelsRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapClampXzToPixelsRef game_mission{};
    MapClampXzToPixelsRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapClampXzToPixelsRef game_ptr{};
    /// Index into map_clamp_xz_to_pixels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MapClampXzToPixelsCase map_clamp_xz_to_pixels_cases[] = {
    {"tall", {map_clamp_xz_to_pixels_pos, 0}, 0, 0, 2, 5, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 327680, {map_clamp_xz_to_pixels_game, 0}, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapClampXzToPixelsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapClampXzToPixelsChange map_clamp_xz_to_pixels_changes[] = {
    {map_clamp_xz_to_pixels_pos, 10, 0x04},
};
// End of reference cases hhvhjppysm.

// Reference cases, generated: set tvxptnvwzn, 1 case. Do not edit by hand.
enum MapPickPointOnHeightBuffer : int8_t { map_pick_point_on_height_game, map_pick_point_on_height_plots, map_pick_point_on_height_pos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapPickPointOnHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapPickPointOnHeightCase {
    const char* name{};
    int32_t pixel_x{};
    int32_t pixel_z{};
    MapPickPointOnHeightRef pos_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapPickPointOnHeightRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapPickPointOnHeightRef game_mission{};
    MapPickPointOnHeightRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    uint8_t plots_h11{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    MapPickPointOnHeightRef game_ptr{};
    /// Index into map_pick_point_on_height_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MapPickPointOnHeightCase map_pick_point_on_height_cases[] = {
    {"nonsquare", 0, 10, {map_pick_point_on_height_pos, 0}, 0, 0, 5, 30, 0u, {map_pick_point_on_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, {map_pick_point_on_height_game, 0}, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapPickPointOnHeightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapPickPointOnHeightChange map_pick_point_on_height_changes[] = {
    {map_pick_point_on_height_pos, 10, 0x0a},
};
// End of reference cases tvxptnvwzn.

// Reference cases, generated: set vmsysjxkjm, 1 case. Do not edit by hand.
enum MapSetHoverOrGroundHeightBuffer : int8_t { map_set_hover_or_ground_height_game, map_set_hover_or_ground_height_plots, map_set_hover_or_ground_height_unit, map_set_hover_or_ground_height_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapSetHoverOrGroundHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapSetHoverOrGroundHeightCase {
    const char* name{};
    MapSetHoverOrGroundHeightRef unit_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapSetHoverOrGroundHeightRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapSetHoverOrGroundHeightRef game_mission{};
    MapSetHoverOrGroundHeightRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    int16_t unit_type_index{};
    int32_t unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    MapSetHoverOrGroundHeightRef unit_def{};
    MapSetHoverOrGroundHeightRef unit_seat{};
    /// Bit pattern.
    uint32_t unit_attack{};
    /// Bit pattern.
    uint32_t unit_armor{};
    uint8_t unit_seat_byte{};
    uint32_t unit_flags{};
    int16_t defn_cruise_alt{};
    uint8_t defn_waterline{};
    uint32_t defn_traits{};
    MapSetHoverOrGroundHeightRef game_ptr{};
    /// Index into map_set_hover_or_ground_height_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MapSetHoverOrGroundHeightCase map_set_hover_or_ground_height_cases[] = {
    {"ground", {map_set_hover_or_ground_height_unit, 0}, 4, 4, 0, 0, 0u, {map_set_hover_or_ground_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 5u, 0u, 5u, 0u, 0u, 0, 0, 1048576, 1, 0, {map_set_hover_or_ground_height_defn, 0}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 0u, 0, 0u, 0u, {map_set_hover_or_ground_height_game, 0}, 0, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapSetHoverOrGroundHeightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapSetHoverOrGroundHeightChange map_set_hover_or_ground_height_changes[] = {
    {map_set_hover_or_ground_height_unit, 108, 0x00},
    {map_set_hover_or_ground_height_unit, 110, 0x05},
};
// End of reference cases vmsysjxkjm.

// Reference cases, generated: set hzgkxqxwhs, 2 cases. Do not edit by hand.
enum MapSettlePlacedHeightBuffer : int8_t { map_settle_placed_height_game, map_settle_placed_height_plots, map_settle_placed_height_unit, map_settle_placed_height_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapSettlePlacedHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapSettlePlacedHeightCase {
    const char* name{};
    MapSettlePlacedHeightRef unit_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapSettlePlacedHeightRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapSettlePlacedHeightRef game_mission{};
    MapSettlePlacedHeightRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    int16_t unit_type_index{};
    int32_t unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    MapSettlePlacedHeightRef unit_def{};
    MapSettlePlacedHeightRef unit_seat{};
    /// Bit pattern.
    uint32_t unit_attack{};
    /// Bit pattern.
    uint32_t unit_armor{};
    uint8_t unit_seat_byte{};
    uint32_t unit_flags{};
    int16_t defn_cruise_alt{};
    uint8_t defn_waterline{};
    uint32_t defn_traits{};
    MapSettlePlacedHeightRef game_ptr{};
    /// Index into map_settle_placed_height_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MapSettlePlacedHeightCase map_settle_placed_height_cases[] = {
    {"leave", {map_settle_placed_height_unit, 0}, 4, 4, 0, 0, 0u, {map_settle_placed_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 1, 0, 123, 0, {map_settle_placed_height_defn, 0}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 1u, 0, 0u, 0u, {map_settle_placed_height_game, 0}, 0, 0},
    {"floater", {map_settle_placed_height_unit, 0}, 4, 4, 0, 0, 0u, {map_settle_placed_height_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 1, 0, 50, 0, {map_settle_placed_height_defn, 0}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 16385u, 0, 1u, 524288u, {map_settle_placed_height_game, 0}, 0, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapSettlePlacedHeightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapSettlePlacedHeightChange map_settle_placed_height_changes[] = {
    {map_settle_placed_height_unit, 108, 0x00},
    {map_settle_placed_height_unit, 110, 0xff},
    {map_settle_placed_height_unit, 111, 0xff},
    {map_settle_placed_height_unit, 305, 0x00},
};
// End of reference cases hzgkxqxwhs.

// Reference cases, generated: set wpjthgyxvg, 1 case. Do not edit by hand.
enum SimScaleArmorWorkByDistanceBuffer : int8_t { sim_scale_armor_work_by_distance_holder, sim_scale_armor_work_by_distance_source, sim_scale_armor_work_by_distance_target, sim_scale_armor_work_by_distance_adjust, sim_scale_armor_work_by_distance_source_seat, sim_scale_armor_work_by_distance_target_seat };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimScaleArmorWorkByDistanceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimScaleArmorWorkByDistanceCase {
    const char* name{};
    SimScaleArmorWorkByDistanceRef holder_arg{};
    SimScaleArmorWorkByDistanceRef target_arg{};
    SimScaleArmorWorkByDistanceRef holder_source{};
    SimScaleArmorWorkByDistanceRef holder_adjust{};
    int16_t source_type_index{};
    int32_t source_motion{};
    int32_t source_pos_x{};
    int32_t source_pos_y{};
    int32_t source_pos_z{};
    SimScaleArmorWorkByDistanceRef source_def{};
    SimScaleArmorWorkByDistanceRef source_seat{};
    /// Bit pattern.
    uint32_t source_attack{};
    /// Bit pattern.
    uint32_t source_armor{};
    uint8_t source_seat_byte{};
    uint32_t source_flags{};
    int16_t target_type_index{};
    int32_t target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    SimScaleArmorWorkByDistanceRef target_def{};
    SimScaleArmorWorkByDistanceRef target_seat{};
    /// Bit pattern.
    uint32_t target_attack{};
    /// Bit pattern.
    uint32_t target_armor{};
    uint8_t target_seat_byte{};
    uint32_t target_flags{};
    /// Bit pattern.
    uint32_t adjust_adjustment{};
    int32_t adjust_radius{};
    /// Bit pattern.
    uint32_t adjust_edge{};
    uint8_t adjust_affects{};
    uint8_t adjust_kind{};
    uint8_t source_seat_allied1{};
    uint8_t source_seat_index{};
    uint8_t target_seat_allied1{};
    uint8_t target_seat_index{};
    /// Index into sim_scale_armor_work_by_distance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SimScaleArmorWorkByDistanceCase sim_scale_armor_work_by_distance_cases[] = {
    {"gap", {sim_scale_armor_work_by_distance_holder, 0}, {sim_scale_armor_work_by_distance_target, 0}, {sim_scale_armor_work_by_distance_source, 0}, {sim_scale_armor_work_by_distance_adjust, 0}, 1, 0, 0, 0, 0, {-1, 0}, {sim_scale_armor_work_by_distance_source_seat, 0}, 0x00000000u, 0x00000000u, 0u, 2u, 2, 0, 0, 0, 131072, {-1, 0}, {sim_scale_armor_work_by_distance_target_seat, 0}, 0x3f800000u, 0x3f800000u, 0u, 16777216u, 0x40800000u, 2, 0x00000000u, 1u, 0u, 0u, 0u, 0u, 1u, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimScaleArmorWorkByDistanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimScaleArmorWorkByDistanceChange sim_scale_armor_work_by_distance_changes[] = {
    {sim_scale_armor_work_by_distance_target, 231, 0x40},
};
// End of reference cases wpjthgyxvg.

// Reference cases, generated: set ppswgpvwhx, 1 case. Do not edit by hand.
enum SimScaleAttackWorkByDistanceBuffer : int8_t { sim_scale_attack_work_by_distance_holder, sim_scale_attack_work_by_distance_source, sim_scale_attack_work_by_distance_target, sim_scale_attack_work_by_distance_adjust, sim_scale_attack_work_by_distance_source_seat, sim_scale_attack_work_by_distance_target_seat };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimScaleAttackWorkByDistanceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimScaleAttackWorkByDistanceCase {
    const char* name{};
    SimScaleAttackWorkByDistanceRef holder_arg{};
    SimScaleAttackWorkByDistanceRef target_arg{};
    SimScaleAttackWorkByDistanceRef holder_source{};
    SimScaleAttackWorkByDistanceRef holder_adjust{};
    int16_t source_type_index{};
    int32_t source_motion{};
    int32_t source_pos_x{};
    int32_t source_pos_y{};
    int32_t source_pos_z{};
    SimScaleAttackWorkByDistanceRef source_def{};
    SimScaleAttackWorkByDistanceRef source_seat{};
    /// Bit pattern.
    uint32_t source_attack{};
    /// Bit pattern.
    uint32_t source_armor{};
    uint8_t source_seat_byte{};
    uint32_t source_flags{};
    int16_t target_type_index{};
    int32_t target_motion{};
    int32_t target_pos_x{};
    int32_t target_pos_y{};
    int32_t target_pos_z{};
    SimScaleAttackWorkByDistanceRef target_def{};
    SimScaleAttackWorkByDistanceRef target_seat{};
    /// Bit pattern.
    uint32_t target_attack{};
    /// Bit pattern.
    uint32_t target_armor{};
    uint8_t target_seat_byte{};
    uint32_t target_flags{};
    /// Bit pattern.
    uint32_t adjust_adjustment{};
    int32_t adjust_radius{};
    /// Bit pattern.
    uint32_t adjust_edge{};
    uint8_t adjust_affects{};
    uint8_t adjust_kind{};
    uint8_t source_seat_allied1{};
    uint8_t source_seat_index{};
    uint8_t target_seat_allied1{};
    uint8_t target_seat_index{};
    /// Index into sim_scale_attack_work_by_distance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SimScaleAttackWorkByDistanceCase sim_scale_attack_work_by_distance_cases[] = {
    {"gap", {sim_scale_attack_work_by_distance_holder, 0}, {sim_scale_attack_work_by_distance_target, 0}, {sim_scale_attack_work_by_distance_source, 0}, {sim_scale_attack_work_by_distance_adjust, 0}, 1, 0, 0, 0, 0, {-1, 0}, {sim_scale_attack_work_by_distance_source_seat, 0}, 0x00000000u, 0x00000000u, 0u, 2u, 2, 0, 0, 0, 131072, {-1, 0}, {sim_scale_attack_work_by_distance_target_seat, 0}, 0x3f800000u, 0x3f800000u, 0u, 16777216u, 0x40800000u, 2, 0x00000000u, 1u, 0u, 0u, 0u, 0u, 1u, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SimScaleAttackWorkByDistanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SimScaleAttackWorkByDistanceChange sim_scale_attack_work_by_distance_changes[] = {
    {sim_scale_attack_work_by_distance_target, 227, 0x40},
};
// End of reference cases ppswgpvwhx.

// Reference cases, generated: set ppvnyzsnym, 1 case. Do not edit by hand.
enum SimRefreshTrackedPointBuffer : int8_t { sim_refresh_tracked_point_game, sim_refresh_tracked_point_tracker, sim_refresh_tracked_point_unit, sim_refresh_tracked_point_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimRefreshTrackedPointRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimRefreshTrackedPointCase {
    const char* name{};
    SimRefreshTrackedPointRef tracker_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    SimRefreshTrackedPointRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    SimRefreshTrackedPointRef game_mission{};
    SimRefreshTrackedPointRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    SimRefreshTrackedPointRef tracker_object{};
    int32_t tracker_point_x{};
    int32_t tracker_point_y{};
    int32_t tracker_point_z{};
    uint16_t tracker_heading{};
    int16_t unit_type_index{};
    int32_t unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    SimRefreshTrackedPointRef unit_def{};
    SimRefreshTrackedPointRef unit_seat{};
    /// Bit pattern.
    uint32_t unit_attack{};
    /// Bit pattern.
    uint32_t unit_armor{};
    uint8_t unit_seat_byte{};
    uint32_t unit_flags{};
    int16_t defn_cruise_alt{};
    uint8_t defn_waterline{};
    uint32_t defn_traits{};
    SimRefreshTrackedPointRef game_ptr{};
};
inline constexpr SimRefreshTrackedPointCase sim_refresh_tracked_point_cases[] = {
    {"absent", {sim_refresh_tracked_point_tracker, 0}, 0, 0, 0, 0, 3u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, 0, 77, 0, 0u, 0, 0, 0, 12345, 0, {sim_refresh_tracked_point_defn, 0}, {-1, 0}, 0x00000000u, 0x00000000u, 0u, 0u, 0, 0u, 0u, {sim_refresh_tracked_point_game, 0}},
};
// End of reference cases ppvnyzsnym.

// Reference cases, generated: set wwzgtmtgmj, 2 cases. Do not edit by hand.
enum MapSavePlotNibblesBuffer : int8_t { map_save_plot_nibbles_game, map_save_plot_nibbles_plots, map_save_plot_nibbles_packed };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapSavePlotNibblesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapSavePlotNibblesCase {
    const char* name{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapSavePlotNibblesRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapSavePlotNibblesRef game_mission{};
    MapSavePlotNibblesRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    uint8_t packed_b0{};
    MapSavePlotNibblesRef game_ptr{};
    /// Index into map_save_plot_nibbles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_save_plot_nibbles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MapSavePlotNibblesCase map_save_plot_nibbles_cases[] = {
    {"high_first", 2, 1, 0, 0, 0u, {map_save_plot_nibbles_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 31u, 1u, 0u, {map_save_plot_nibbles_game, 0}, 0, 1, 0, 5},
    {"spill", 2, 1, 0, 0, 0u, {map_save_plot_nibbles_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 0u, {map_save_plot_nibbles_game, 0}, 1, 1, 5, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapSavePlotNibblesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapSavePlotNibblesChange map_save_plot_nibbles_changes[] = {
    {map_save_plot_nibbles_packed, 0, 0xf1},
    {map_save_plot_nibbles_packed, 0, 0x10},
};
enum MapSavePlotNibblesCalled : uint8_t { map_save_plot_nibbles_calls_account, map_save_plot_nibbles_calls_alloc, map_save_plot_nibbles_calls_blob, map_save_plot_nibbles_calls_write, map_save_plot_nibbles_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapSavePlotNibblesCall {
    MapSavePlotNibblesCalled called{};
    uint8_t argument_count{};
    MapSavePlotNibblesRef arguments[3]{};
    MapSavePlotNibblesRef result{};
};
inline constexpr MapSavePlotNibblesCall map_save_plot_nibbles_calls[] = {
    {map_save_plot_nibbles_calls_account, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {map_save_plot_nibbles_calls_alloc, 1, {{-1, 1}}, {map_save_plot_nibbles_packed, 0}},
    {map_save_plot_nibbles_calls_blob, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {map_save_plot_nibbles_calls_write, 3, {{-1, 0}, {map_save_plot_nibbles_packed, 0}, {-1, 1}}, {-1, 0}},
    {map_save_plot_nibbles_calls_free, 1, {{map_save_plot_nibbles_packed, 0}}, {-1, 0}},
    {map_save_plot_nibbles_calls_account, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {map_save_plot_nibbles_calls_alloc, 1, {{-1, 1}}, {map_save_plot_nibbles_packed, 0}},
    {map_save_plot_nibbles_calls_blob, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {map_save_plot_nibbles_calls_write, 3, {{-1, 0}, {map_save_plot_nibbles_packed, 0}, {-1, 1}}, {-1, 0}},
    {map_save_plot_nibbles_calls_free, 1, {{map_save_plot_nibbles_packed, 0}}, {-1, 0}},
};
// End of reference cases wwzgtmtgmj.

// Reference cases, generated: set zwyjykmsjz, 3 cases. Do not edit by hand.
enum MapLoadPlotNibblesBuffer : int8_t { map_load_plot_nibbles_game, map_load_plot_nibbles_plots, map_load_plot_nibbles_packed };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapLoadPlotNibblesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapLoadPlotNibblesCase {
    const char* name{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapLoadPlotNibblesRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapLoadPlotNibblesRef game_mission{};
    MapLoadPlotNibblesRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    uint8_t packed_b0{};
    MapLoadPlotNibblesRef game_ptr{};
    /// Index into map_load_plot_nibbles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_load_plot_nibbles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MapLoadPlotNibblesCase map_load_plot_nibbles_cases[] = {
    {"round", 2, 1, 0, 0, 0u, {map_load_plot_nibbles_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 3u, 3u, 0u, {map_load_plot_nibbles_game, 0}, 0, 3, 0, 6},
    {"size_miss", 2, 1, 0, 0, 0u, {map_load_plot_nibbles_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 3u, 3u, 0u, {map_load_plot_nibbles_game, 0}, 3, 0, 6, 3},
    {"closed", 2, 1, 0, 0, 0u, {map_load_plot_nibbles_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 3u, 3u, 0u, {map_load_plot_nibbles_game, 0}, 3, 0, 9, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MapLoadPlotNibblesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MapLoadPlotNibblesChange map_load_plot_nibbles_changes[] = {
    {map_load_plot_nibbles_plots, 7, 0x0f},
    {map_load_plot_nibbles_plots, 21, 0x01},
    {map_load_plot_nibbles_packed, 0, 0xf1},
};
enum MapLoadPlotNibblesCalled : uint8_t { map_load_plot_nibbles_calls_account, map_load_plot_nibbles_calls_blob, map_load_plot_nibbles_calls_size, map_load_plot_nibbles_calls_alloc, map_load_plot_nibbles_calls_read, map_load_plot_nibbles_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapLoadPlotNibblesCall {
    MapLoadPlotNibblesCalled called{};
    uint8_t argument_count{};
    MapLoadPlotNibblesRef arguments[3]{};
    MapLoadPlotNibblesRef result{};
};
inline constexpr MapLoadPlotNibblesCall map_load_plot_nibbles_calls[] = {
    {map_load_plot_nibbles_calls_account, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_blob, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_size, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_alloc, 1, {{-1, 1}}, {map_load_plot_nibbles_packed, 0}},
    {map_load_plot_nibbles_calls_read, 3, {{-1, 0}, {map_load_plot_nibbles_packed, 0}, {-1, 1}}, {-1, 1}},
    {map_load_plot_nibbles_calls_free, 1, {{map_load_plot_nibbles_packed, 0}}, {-1, 0}},
    {map_load_plot_nibbles_calls_account, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_blob, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_size, 2, {{-1, 0}, {-1, 0}}, {-1, 4}},
    {map_load_plot_nibbles_calls_account, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {map_load_plot_nibbles_calls_blob, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases zwyjykmsjz.

// Reference cases, generated: set zrsjtjyjqw, 1 case. Do not edit by hand.
enum SimAttributeImpactValueBuffer : int8_t { sim_attribute_impact_value_shot, sim_attribute_impact_value_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimAttributeImpactValueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimAttributeImpactValueCase {
    const char* name{};
    SimAttributeImpactValueRef shot_arg{};
    SimAttributeImpactValueRef unit_arg{};
    int32_t score{};
    int32_t shot_owner{};
    uint8_t shot_owner_byte{};
    int16_t unit_type_index{};
    int32_t unit_motion{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    SimAttributeImpactValueRef unit_def{};
    SimAttributeImpactValueRef unit_seat{};
    /// Bit pattern.
    uint32_t unit_attack{};
    /// Bit pattern.
    uint32_t unit_armor{};
    uint8_t unit_seat_byte{};
    uint32_t unit_flags{};
    /// Index into sim_attribute_impact_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimAttributeImpactValueCase sim_attribute_impact_value_cases[] = {
    {"scatter_only", {sim_attribute_impact_value_shot, 0}, {sim_attribute_impact_value_unit, 0}, 0, 0, 1u, 0, 0, 0, 0, 0, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, 1u, 0u, 0, 1},
};
enum SimAttributeImpactValueCalled : uint8_t { sim_attribute_impact_value_calls_scatter, sim_attribute_impact_value_calls_mark };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimAttributeImpactValueCall {
    SimAttributeImpactValueCalled called{};
    uint8_t argument_count{};
    SimAttributeImpactValueRef arguments[3]{};
    SimAttributeImpactValueRef result{};
};
inline constexpr SimAttributeImpactValueCall sim_attribute_impact_value_calls[] = {
    {sim_attribute_impact_value_calls_scatter, 3, {{sim_attribute_impact_value_shot, 0}, {sim_attribute_impact_value_unit, 0}, {-1, 1065353216}}, {-1, 4660}},
};
// End of reference cases zrsjtjyjqw.

// Reference cases, generated: set gkzyyrkpmp, 1 case. Do not edit by hand.
enum SimResolveAreaImpactBuffer : int8_t { sim_resolve_area_impact_game, sim_resolve_area_impact_plots, sim_resolve_area_impact_shot, sim_resolve_area_impact_weapon, sim_resolve_area_impact_mission };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimResolveAreaImpactRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimResolveAreaImpactCase {
    const char* name{};
    SimResolveAreaImpactRef shot_arg{};
    int32_t unit{};
    int32_t prepare{};
    int32_t spawn{};
    int32_t score{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    SimResolveAreaImpactRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    SimResolveAreaImpactRef game_mission{};
    SimResolveAreaImpactRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    uint8_t plots_h0{};
    uint8_t plots_hi0{};
    uint8_t plots_h1{};
    uint8_t plots_m0{};
    uint8_t plots_m1{};
    SimResolveAreaImpactRef shot_weapon{};
    int32_t shot_live_x{};
    int32_t shot_live_y{};
    int32_t shot_live_z{};
    uint8_t shot_owner_byte{};
    int32_t weapon_effect{};
    int32_t weapon_shake{};
    int32_t weapon_hit_class{};
    uint32_t weapon_flags{};
    int32_t mission_suppress{};
    SimResolveAreaImpactRef game_ptr{};
    /// Index into sim_resolve_area_impact_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimResolveAreaImpactCase sim_resolve_area_impact_cases[] = {
    {"dry", {sim_resolve_area_impact_shot, 0}, 0, 256, 257, 0, 0, 0, 0, 0, 0u, {sim_resolve_area_impact_plots, 0}, 0, 0, 0, 0, 0, 0, 0u, {sim_resolve_area_impact_mission, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {sim_resolve_area_impact_weapon, 0}, 0, 0, 0, 10u, -1, 0, -1, 0u, 0, {sim_resolve_area_impact_game, 0}, 0, 1},
};
enum SimResolveAreaImpactCalled : uint8_t { sim_resolve_area_impact_calls_hit_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimResolveAreaImpactCall {
    SimResolveAreaImpactCalled called{};
    uint8_t argument_count{};
    SimResolveAreaImpactRef arguments[3]{};
    SimResolveAreaImpactRef result{};
};
inline constexpr SimResolveAreaImpactCall sim_resolve_area_impact_calls[] = {
    {sim_resolve_area_impact_calls_hit_sound, 3, {{-1, 0}, {-1, 4}, {sim_resolve_area_impact_shot, 4}}, {-1, 0}},
};
// End of reference cases gkzyyrkpmp.

// Reference cases, generated: set ryynmjqqkn, 1 case. Do not edit by hand.
enum MapDrawTerrainBuffer : int8_t { map_draw_terrain_game, map_draw_terrain_device, map_draw_terrain_words };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapDrawTerrainRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapDrawTerrainCase {
    const char* name{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapDrawTerrainRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapDrawTerrainRef game_mission{};
    MapDrawTerrainRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    MapDrawTerrainRef device_table{};
    uint32_t words_idle{};
    uint32_t words_entry{};
    MapDrawTerrainRef game_ptr{};
    uint8_t detail{};
    bool detail_written{};
    uint8_t detail_after{};
    /// Index into map_draw_terrain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MapDrawTerrainCase map_draw_terrain_cases[] = {
    {"empty", 2, 2, 0, 0, 0u, {-1, 0}, 0, 0, -100, -100, 100, 100, 0u, {-1, 0}, {-1, 0}, 0u, 0u, {map_draw_terrain_words, 0}, 0u, 12366352u, {map_draw_terrain_game, 0}, 0u, false, 0, 0, 5},
};
enum MapDrawTerrainCalled : uint8_t { map_draw_terrain_calls_begin, map_draw_terrain_calls_device, map_draw_terrain_calls_method, map_draw_terrain_calls_pass7 };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapDrawTerrainCall {
    MapDrawTerrainCalled called{};
    uint8_t argument_count{};
    MapDrawTerrainRef arguments[2]{};
    MapDrawTerrainRef result{};
};
inline constexpr MapDrawTerrainCall map_draw_terrain_calls[] = {
    {map_draw_terrain_calls_begin, 0, {}, {-1, 0}},
    {map_draw_terrain_calls_device, 2, {{-1, 0}, {-1, 31}}, {map_draw_terrain_device, 0}},
    {map_draw_terrain_calls_pass7, 2, {{map_draw_terrain_device, 0}, {-1, 7}}, {-1, 0}},
    {map_draw_terrain_calls_begin, 0, {}, {-1, 0}},
    {map_draw_terrain_calls_method, 2, {{-1, 0}, {map_draw_terrain_words, 0}}, {-1, 0}},
};
// End of reference cases ryynmjqqkn.

// Reference cases, generated: set jrykykwstr, 1 case. Do not edit by hand.
enum MapDrawSegmentIfVisibleBuffer : int8_t { map_draw_segment_if_visible_game, map_draw_segment_if_visible_segment, map_draw_segment_if_visible_sight, map_draw_segment_if_visible_settings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapDrawSegmentIfVisibleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MapDrawSegmentIfVisibleCase {
    const char* name{};
    MapDrawSegmentIfVisibleRef segment_arg{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_pixels_x{};
    int32_t game_pixels_y{};
    uint8_t game_sea{};
    MapDrawSegmentIfVisibleRef game_plots{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_map_x{};
    int32_t game_map_y{};
    int32_t game_screen_w{};
    int32_t game_screen_h{};
    uint8_t game_periodic{};
    MapDrawSegmentIfVisibleRef game_mission{};
    MapDrawSegmentIfVisibleRef game_seat_bytes{};
    uint32_t game_seat_pitch{};
    uint32_t game_seat_rows{};
    int32_t segment_end0_x{};
    int32_t segment_end0_y{};
    int32_t segment_end0_z{};
    int32_t segment_end1_x{};
    uint8_t sight_b0{};
    uint8_t settings_los_on{};
    MapDrawSegmentIfVisibleRef game_ptr{};
    MapDrawSegmentIfVisibleRef settings_ptr{};
    /// Index into map_draw_segment_if_visible_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MapDrawSegmentIfVisibleCase map_draw_segment_if_visible_cases[] = {
    {"both_hidden", {map_draw_segment_if_visible_segment, 0}, 0, 0, 0, 0, 0u, {-1, 0}, 0, 0, 0, 0, 0, 0, 0u, {-1, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 0u, 0u, {map_draw_segment_if_visible_game, 0}, {map_draw_segment_if_visible_settings, 0}, 0, 2},
};
enum MapDrawSegmentIfVisibleCalled : uint8_t { map_draw_segment_if_visible_calls_endpoint };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapDrawSegmentIfVisibleCall {
    MapDrawSegmentIfVisibleCalled called{};
    uint8_t argument_count{};
    MapDrawSegmentIfVisibleRef arguments[1]{};
    MapDrawSegmentIfVisibleRef result{};
};
inline constexpr MapDrawSegmentIfVisibleCall map_draw_segment_if_visible_calls[] = {
    {map_draw_segment_if_visible_calls_endpoint, 1, {{map_draw_segment_if_visible_segment, 16}}, {-1, 0}},
    {map_draw_segment_if_visible_calls_endpoint, 1, {{map_draw_segment_if_visible_segment, 40}}, {-1, 0}},
};
// End of reference cases jrykykwstr.
// clang-format on

// clang-format off
// Reference cases, generated: set yxmpwjhxmy, 42 cases. Do not edit by hand.
enum SettlePiecesBuffer : int8_t { settle_pieces_game, settle_pieces_unit, settle_pieces_kind, settle_pieces_motion, settle_pieces_node, settle_pieces_faces, settle_pieces_indices, settle_pieces_vertices, settle_pieces_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SettlePiecesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SettlePiecesCase {
    SettlePiecesRef actor{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_sea{};
    SettlePiecesRef game_plots{};
    uint32_t game_tick{};
    SettlePiecesRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    uint16_t unit_drawn{};
    SettlePiecesRef unit_type{};
    int32_t unit_limit{};
    uint32_t unit_flags{};
    int32_t kind_water{};
    int32_t kind_road{};
    int32_t kind_bank{};
    int32_t kind_pitch{};
    uint32_t kind_traits{};
    SettlePiecesRef kind_model{};
    int32_t motion_speed{};
    uint32_t motion_moved{};
    uint16_t motion_flags{};
    int32_t node_face{};
    SettlePiecesRef node_vertices{};
    SettlePiecesRef node_faces{};
    SettlePiecesRef faces_indices{};
    uint16_t indices_i0{};
    uint16_t indices_i1{};
    uint16_t indices_i2{};
    uint16_t indices_i3{};
    int32_t vertices_x0{};
    int32_t vertices_z0{};
    int32_t vertices_x1{};
    int32_t vertices_z1{};
    int32_t vertices_x2{};
    int32_t vertices_z2{};
    int32_t vertices_x3{};
    int32_t vertices_z3{};
    uint8_t plots_h0{};
    uint8_t plots_h1{};
    uint8_t plots_h2{};
    uint8_t plots_h3{};
    uint8_t plots_h4{};
    uint8_t plots_h5{};
    uint8_t plots_h6{};
    uint8_t plots_h7{};
    uint8_t plots_h8{};
    SettlePiecesRef match{};
    /// Index into settle_pieces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settle_pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SettlePiecesCase settle_pieces_cases[] = {
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 0, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, -1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 6, 0, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 1u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 6, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 8192u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 12, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 16384u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 18, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 32768u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 24, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 49152u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 30, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 65535u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 36, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 458753, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 42, 0, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 393218, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 42, 0, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1572865, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 42, 0, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1638402, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 42, 0, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 524289, 305419896, 458754, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 42, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1507329, 305419896, 1572866, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 48, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 40001, 100001, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 54, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 0, 0, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 60, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 0u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, {settle_pieces_game, 0}, 66, 4, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 1u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 70, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16781313u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 76, 6, 0, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 82, 6, 0, 4},
    {{settle_pieces_unit, 0}, 3, 3, 32u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 88, 6, 4, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 18432u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 94, 6, 8, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 34816u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 100, 6, 12, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 1000u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 106, 6, 16, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1638401, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 112, 0, 20, 1},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 393218, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 112, 0, 21, 2},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1638402, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 112, 0, 23, 0},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 149u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 112, 6, 23, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 120u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 118, 6, 27, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 91u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 124, 6, 31, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 90u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 130, 4, 35, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 89u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 134, 4, 39, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 151u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 138, 4, 43, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 131071, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 142, 6, 47, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 131072, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 148, 6, 51, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 262144, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 154, 4, 55, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 312345, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 158, 4, 59, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 150000, 150u, 2048u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 162, 6, 63, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 150000, 150u, 4096u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 168, 4, 67, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 150000, 150u, 6144u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 172, 6, 71, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 0, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, 0, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 178, 6, 75, 4},
    {{settle_pieces_unit, 0}, 3, 3, 81u, {settle_pieces_plots, 0}, 150u, {settle_pieces_motion, 0}, 1048577, 305419896, 1048578, 113u, 0u, 112u, 2048u, {settle_pieces_kind, 0}, 524288, 16777217u, 32768, 131072, 65536, 65536, 4096u, {settle_pieces_node, 0}, -32768, 150u, 0u, 1, {settle_pieces_vertices, 0}, {settle_pieces_faces, 0}, {settle_pieces_indices, 0}, 2u, 1u, 3u, 0u, -524288, 458752, 524288, -458752, -524288, -458752, 524288, 458752, 6u, 50u, 140u, 30u, 41u, 80u, 29u, 15u, 60u, {settle_pieces_game, 0}, 184, 6, 79, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SettlePiecesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SettlePiecesChange settle_pieces_changes[] = {
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x7e},
    {settle_pieces_unit, 125, 0xdb},
    {settle_pieces_unit, 128, 0x7e},
    {settle_pieces_unit, 129, 0x1e},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x9f},
    {settle_pieces_unit, 125, 0xd9},
    {settle_pieces_unit, 128, 0x22},
    {settle_pieces_unit, 129, 0x1b},
    {settle_pieces_unit, 110, 0x2b},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x84},
    {settle_pieces_unit, 125, 0xce},
    {settle_pieces_unit, 128, 0x81},
    {settle_pieces_unit, 129, 0xef},
    {settle_pieces_unit, 110, 0x2d},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x27},
    {settle_pieces_unit, 125, 0xd5},
    {settle_pieces_unit, 128, 0x53},
    {settle_pieces_unit, 129, 0xd2},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x15},
    {settle_pieces_unit, 125, 0x32},
    {settle_pieces_unit, 128, 0x82},
    {settle_pieces_unit, 129, 0xe1},
    {settle_pieces_unit, 110, 0x2d},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0xfb},
    {settle_pieces_unit, 125, 0x09},
    {settle_pieces_unit, 128, 0xad},
    {settle_pieces_unit, 129, 0x2d},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x9b},
    {settle_pieces_unit, 125, 0xdd},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 129, 0x20},
    {settle_pieces_unit, 110, 0x1f},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 125, 0xe0},
    {settle_pieces_unit, 128, 0x1c},
    {settle_pieces_unit, 129, 0xed},
    {settle_pieces_unit, 110, 0x2f},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x29},
    {settle_pieces_unit, 125, 0xcf},
    {settle_pieces_unit, 128, 0x20},
    {settle_pieces_unit, 129, 0x26},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x3b},
    {settle_pieces_unit, 125, 0xd1},
    {settle_pieces_unit, 128, 0x96},
    {settle_pieces_unit, 129, 0x16},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 125, 0xc0},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 129, 0x40},
    {settle_pieces_unit, 110, 0xff},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x7e},
    {settle_pieces_unit, 125, 0xdb},
    {settle_pieces_unit, 128, 0x7e},
    {settle_pieces_unit, 129, 0x1e},
    {settle_pieces_unit, 110, 0x2e},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x7e},
    {settle_pieces_unit, 125, 0xdb},
    {settle_pieces_unit, 128, 0x7e},
    {settle_pieces_unit, 129, 0x1e},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x2f},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 125, 0xe0},
    {settle_pieces_unit, 128, 0x22},
    {settle_pieces_unit, 129, 0x1b},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0xc8},
    {settle_pieces_unit, 129, 0x05},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0xef},
    {settle_pieces_unit, 125, 0xfa},
    {settle_pieces_unit, 128, 0xc8},
    {settle_pieces_unit, 129, 0x05},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x50},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x8b},
    {settle_pieces_unit, 125, 0x02},
    {settle_pieces_unit, 128, 0x18},
    {settle_pieces_unit, 129, 0xfd},
    {settle_pieces_unit, 110, 0x50},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x8b},
    {settle_pieces_unit, 125, 0x02},
    {settle_pieces_unit, 128, 0x18},
    {settle_pieces_unit, 129, 0xfd},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x50},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x8b},
    {settle_pieces_unit, 125, 0x02},
    {settle_pieces_unit, 128, 0x18},
    {settle_pieces_unit, 129, 0xfd},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x00},
    {settle_pieces_unit, 128, 0x00},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x51},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x11},
    {settle_pieces_unit, 125, 0x05},
    {settle_pieces_unit, 128, 0x38},
    {settle_pieces_unit, 129, 0xfa},
    {settle_pieces_unit, 110, 0x50},
    {settle_pieces_unit, 111, 0x00},
    {settle_pieces_unit, 124, 0x8d},
    {settle_pieces_unit, 125, 0x07},
    {settle_pieces_unit, 128, 0x66},
    {settle_pieces_unit, 129, 0xf7},
};
enum SettlePiecesCalled : uint8_t { settle_pieces_calls_clock };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SettlePiecesCall {
    SettlePiecesCalled called{};
    uint8_t argument_count{};
    SettlePiecesRef arguments[1]{};
    SettlePiecesRef result{};
};
inline constexpr SettlePiecesCall settle_pieces_calls[] = {
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
    {settle_pieces_calls_clock, 0, {}, {-1, 31}},
};
// End of reference cases yxmpwjhxmy.

// clang-format on

template <typename Change>
void expect_buffer(
    const void* before,
    const void* after,
    std::size_t size,
    int8_t buffer,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    std::vector<unsigned char> expected(size);
    std::memcpy(expected.data(), before, size);
    for (uint32_t index = first; index < first + count; ++index) {
        if (changes[index].buffer != buffer) {
            continue;
        }
        OA_CHECK(changes[index].offset < size);
        expected[changes[index].offset] = changes[index].value;
    }
    OA_CHECK(std::memcmp(expected.data(), after, size) == 0);
}

template <typename Case>
std::unique_ptr<KingdomsGame> recorded_game(const Case& c) {
    auto game = make_game(c.game_tiles_x, c.game_tiles_y);
    game->map_pixels_x = c.game_pixels_x;
    game->map_pixels_y = c.game_pixels_y;
    game->sea_level = c.game_sea;
    game->view_x = c.game_view_x;
    game->view_y = c.game_view_y;
    set_bits(game->map_x, c.game_map_x);
    set_bits(game->map_y, c.game_map_y);
    game->periodic_seat = c.game_periodic;
    return game;
}

template <typename Case>
void fill_wide_plots(std::vector<MapPlot>& plots, const Case& c) {
    const int32_t count = c.game_tiles_x * c.game_tiles_y;
    plots.assign(count > 0 ? static_cast<std::size_t>(count) : 0, {});
    if (plots.empty()) {
        return;
    }
    plots[0].height = c.plots_h0;
    plots[0].high_height = c.plots_hi0;
    plots[0].low_height = c.plots_lo0;
    plots[0].metal = c.plots_m0;
    if (plots.size() > 1) {
        plots[1].height = c.plots_h1;
        plots[1].metal = c.plots_m1;
    }
    if (plots.size() > 2) {
        plots[2].height = c.plots_h2;
    }
    if (plots.size() > 3) {
        plots[3].height = c.plots_h3;
    }
    if (plots.size() > 5) {
        plots[5].feature = c.plots_feat5;
        plots[5].back_z = c.plots_bz5;
        plots[5].back_x = c.plots_bx5;
    }
    if (plots.size() > 11) {
        plots[11].height = c.plots_h11;
    }
    if (plots.size() > 12) {
        plots[12].height = c.plots_h12;
    }
}

const MapPlot* recorded_plot(const std::vector<MapPlot>& plots, int8_t buffer, int64_t offset) {
    if (buffer < 0) {
        return nullptr;
    }
    OA_CHECK(offset >= 0);
    OA_CHECK(static_cast<std::size_t>(offset) % sizeof(MapPlot) == 0);
    const auto index = static_cast<std::size_t>(offset) / sizeof(MapPlot);
    OA_CHECK(index < plots.size());
    return &plots[index];
}

float float_bits(uint32_t bits) {
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

uint8_t low_byte(int32_t value) {
    return static_cast<uint8_t>(static_cast<uint32_t>(value));
}

void fill_unit_fields(
    KingdomsUnit& unit,
    int16_t type_index,
    int32_t motion,
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    uint32_t attack,
    uint32_t armor,
    uint8_t seat_byte,
    uint32_t flags
) {
    unit.type_index = static_cast<uint16_t>(type_index);
    unit.motion = motion;
    unit.pos_x = pos_x;
    unit.pos_y = pos_y;
    unit.pos_z = pos_z;
    unit.attack_work = float_bits(attack);
    unit.armor_work = float_bits(armor);
    unit.seat_byte = seat_byte;
    unit.flags = flags;
}

struct Seen {
    int ends = 0;
    int pass = -1;
    int channel = -1;
    int sound = -1;
    float scale = 0.0f;
    int scatter = 0;
    int prepare = 0;
    int pieces = 0;
};

void seen_begin(void*) {
}

void* seen_device(void*) {
    static int token = 1;
    return &token;
}

void seen_pass(void* context, int32_t pass) {
    static_cast<Seen*>(context)->pass = pass;
}

void seen_end(void*) {
}

int32_t seen_hidden(void* context, const CellPoint&) {
    static_cast<Seen*>(context)->ends += 1;
    return 0;
}

int32_t seen_scatter(void* context, KingdomsShot&, KingdomsUnit&, float scale) {
    auto* seen = static_cast<Seen*>(context);
    seen->scale = scale;
    seen->scatter += 1;
    return 4660;
}

void seen_prepare(void* context, KingdomsShot&) {
    static_cast<Seen*>(context)->prepare += 1;
}

void seen_sound(void* context, uint16_t sound, int32_t channel, const CellPoint&) {
    auto* seen = static_cast<Seen*>(context);
    seen->sound = sound;
    seen->channel = channel;
}

void seen_pieces(void* context, KingdomsUnit&) {
    static_cast<Seen*>(context)->pieces += 1;
}

template <typename Call>
void touch_calls(const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t index = first; index < first + count; ++index) {
        OA_CHECK(calls[index].argument_count <= 3);
    }
}

/// Compare each pose byte and every clock read, including reads before an edge exit.
void check_corner_heights() {
    using oa::kingdoms::KingdomsPoint;
    using oa::kingdoms::sim::movement::Motion;
    for (const auto& c : settle_pieces_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->map_tiles_x = c.game_width;
        game->map_tiles_y = c.game_height;
        game->sea_level = c.game_sea;
        game->sim_tick = c.game_tick;
        std::array<MapPlot, 9> plots{};
        const uint8_t heights[]{
            c.plots_h0,
            c.plots_h1,
            c.plots_h2,
            c.plots_h3,
            c.plots_h4,
            c.plots_h5,
            c.plots_h6,
            c.plots_h7,
            c.plots_h8
        };
        for (size_t i = 0; i < plots.size(); ++i)
            plots[i].height = heights[i];
        KingdomsUnit unit{};
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        unit.bank = c.unit_bank;
        unit.pitch = c.unit_pitch;
        unit.heading = c.unit_heading;
        unit.drawn_word = c.unit_drawn;
        unit.speed_limit = c.unit_limit;
        unit.flags = c.unit_flags;
        KingdomsUnitDef def{};
        def.water_multiplier = c.kind_water;
        def.road_multiplier = c.kind_road;
        def.bank_scale = c.kind_bank;
        def.pitch_scale = c.kind_pitch;
        def.trait_flags = c.kind_traits;
        Motion motion{};
        motion.speed = c.motion_speed;
        motion.moved_tick = c.motion_moved;
        motion.flags = c.motion_flags;
        const KingdomsPoint vertices[] = {
            {c.vertices_x0, 0, c.vertices_z0},
            {c.vertices_x1, 0, c.vertices_z1},
            {c.vertices_x2, 0, c.vertices_z2},
            {c.vertices_x3, 0, c.vertices_z3}
        };
        const KingdomsPoint corners[] = {
            vertices[c.indices_i0],
            vertices[c.indices_i1],
            vertices[c.indices_i2],
            vertices[c.indices_i3]
        };
        const std::span<const KingdomsPoint> selected =
            c.node_face < 0 ? std::span<const KingdomsPoint>{}
                            : std::span<const KingdomsPoint>{corners};

        struct Reads {
            uint32_t next;
            uint32_t end;
        };

        Reads reads{c.first_call, c.first_call + c.call_count};
        const auto before = unit;
        oa::kingdoms::sim::map::map_settle_pieces(
            *game, plots, unit, def, selected, &motion, &reads, [](void* ctx) -> uint32_t {
                auto& r = *static_cast<Reads*>(ctx);
                OA_CHECK(r.next < r.end);
                if (r.next >= r.end)
                    return 0;
                const auto& call = settle_pieces_calls[r.next++];
                OA_CHECK(call.called == settle_pieces_calls_clock && call.argument_count == 0);
                return static_cast<uint32_t>(call.result.offset);
            }
        );
        OA_CHECK(reads.next == reads.end);
        expect_buffer(
            &before,
            &unit,
            sizeof(unit),
            settle_pieces_unit,
            settle_pieces_changes,
            c.first_change,
            c.change_count
        );
    }
}

void check_recorded() {
    for (const auto& c : keep_passed_value_cases) {
        OA_CHECK(keep_passed_value(c.value) == c.result);
    }

    for (const auto& c : map_plot_cell_cases) {
        auto game = make_game(c.game_tiles_x, c.game_tiles_y);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        if (!plots.empty()) {
            plots[0].metal = c.plots_metal0;
        }
        const MapPlot* got = map_plot_cell(*game, plots, c.x, c.z);
        OA_CHECK(got == recorded_plot(plots, c.result.buffer, c.result.offset));
    }

    for (const auto& c : map_plot_cell_at_world_cases) {
        auto game = recorded_game(c);
        std::vector<MapPlot> plots;
        fill_wide_plots(plots, c);
        const CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        const MapPlot* got = map_plot_cell_at_world(*game, plots, pos);
        OA_CHECK(got == recorded_plot(plots, c.result.buffer, c.result.offset));
    }

    for (const auto& c : map_plot_cell_follow_feature_cases) {
        auto game = recorded_game(c);
        std::vector<MapPlot> plots;
        fill_wide_plots(plots, c);
        const CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        const MapPlot* got = map_plot_cell_follow_feature(*game, plots, pos);
        OA_CHECK(got == recorded_plot(plots, c.result.buffer, c.result.offset));
    }

    for (const auto& c : map_cell_height_byte_cases) {
        auto game = recorded_game(c);
        std::vector<MapPlot> plots;
        fill_wide_plots(plots, c);
        const CellIndex cell{c.cell_x, c.cell_z};
        OA_CHECK(map_cell_height_byte(*game, plots, cell) == c.result);
    }

    for (const auto& c : map_ground_height_cases) {
        auto game = recorded_game(c);
        std::vector<MapPlot> plots;
        fill_wide_plots(plots, c);
        const CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        auto world = std::make_unique<oa::World>();
        world->game.map_width = c.game_tiles_x;
        world->game.map_height = c.game_tiles_y;
        std::vector<oa::MapPlot> cells(plots.size());
        world->plots = cells.data();
        oa::formats::tnt::Map map;
        map.attribute_width = static_cast<uint32_t>(c.game_tiles_x);
        map.attribute_height = static_cast<uint32_t>(c.game_tiles_y);
        map.attributes.resize(plots.size());
        for (std::size_t i = 0; i < plots.size(); ++i) {
            cells[i].height = plots[i].height;
            map.attributes[i].height = plots[i].height;
        }
        const oa::sim::unit_movement::Terrain terrain(map);
        const auto check = [&](CellPoint point, int32_t expected) {
            OA_CHECK(map_ground_height(*game, plots, point) == expected);
            OA_CHECK(terrain.height(point.x, point.z) == expected);
            OA_CHECK(oa::sim::feature_runtime::sample_height(*world, point.x, point.z) == expected);
        };
        check(pos, c.result);
        if (pos.z < 0)
            check(CellPoint{pos.z, pos.y, pos.x}, c.result);
    }

    for (const auto& c : map_average_cell_bytes_cases) {
        auto game = recorded_game(c);
        std::vector<MapPlot> plots;
        fill_wide_plots(plots, c);
        if (plots.size() > 1) {
            plots[1].high_height = c.plots_hi1;
            plots[1].low_height = c.plots_lo1;
        }
        const CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        OA_CHECK(map_average_cell_bytes(*game, plots, pos) == c.result);
    }

    for (const auto& c : map_write_cell_position_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        if (!plots.empty()) {
            plots[0].height = c.plots_h0;
            plots[0].metal = c.plots_m0;
        }
        if (plots.size() > 1) {
            plots[1].height = c.plots_h1;
            plots[1].metal = c.plots_m1;
        }
        if (plots.size() > 11) {
            plots[11].height = c.plots_h11;
        }
        CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        unsigned char before[sizeof pos];
        std::memcpy(before, &pos, sizeof pos);
        map_write_cell_position(*game, plots, c.x, c.z, pos);
        expect_buffer(
            before,
            &pos,
            sizeof pos,
            map_write_cell_position_pos,
            map_write_cell_position_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : map_clamp_xz_to_pixels_cases) {
        auto game = recorded_game(c);
        CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        unsigned char before[sizeof pos];
        std::memcpy(before, &pos, sizeof pos);
        map_clamp_xz_to_pixels(*game, pos);
        expect_buffer(
            before,
            &pos,
            sizeof pos,
            map_clamp_xz_to_pixels_pos,
            map_clamp_xz_to_pixels_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : map_pick_point_on_height_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        CellPoint pos{c.pos_x, c.pos_y, c.pos_z};
        unsigned char before[sizeof pos];
        std::memcpy(before, &pos, sizeof pos);
        map_pick_point_on_height(*game, plots, c.pixel_x, c.pixel_z, pos);
        expect_buffer(
            before,
            &pos,
            sizeof pos,
            map_pick_point_on_height_pos,
            map_pick_point_on_height_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : map_set_hover_or_ground_height_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        if (!plots.empty()) {
            plots[0].height = c.plots_h0;
            plots[0].high_height = c.plots_hi0;
            plots[0].metal = c.plots_m0;
        }
        if (plots.size() > 1) {
            plots[1].height = c.plots_h1;
            plots[1].metal = c.plots_m1;
        }
        KingdomsUnit unit{};
        fill_unit_fields(
            unit,
            c.unit_type_index,
            c.unit_motion,
            c.unit_pos_x,
            c.unit_pos_y,
            c.unit_pos_z,
            c.unit_attack,
            c.unit_armor,
            c.unit_seat_byte,
            c.unit_flags
        );
        KingdomsUnitDef def{};
        def.cruise_alt = c.defn_cruise_alt;
        def.waterline = c.defn_waterline;
        def.trait_flags = c.defn_traits;
        unsigned char before[sizeof unit];
        std::memcpy(before, &unit, sizeof unit);
        map_set_hover_or_ground_height(*game, plots, unit, def);
        expect_buffer(
            before,
            &unit,
            sizeof unit,
            map_set_hover_or_ground_height_unit,
            map_set_hover_or_ground_height_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : map_settle_placed_height_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        KingdomsUnit unit{};
        fill_unit_fields(
            unit,
            c.unit_type_index,
            c.unit_motion,
            c.unit_pos_x,
            c.unit_pos_y,
            c.unit_pos_z,
            c.unit_attack,
            c.unit_armor,
            c.unit_seat_byte,
            c.unit_flags
        );
        KingdomsUnitDef def{};
        def.cruise_alt = c.defn_cruise_alt;
        def.waterline = c.defn_waterline;
        def.trait_flags = c.defn_traits;
        Seen seen{};
        SettleHooks hooks{};
        hooks.context = &seen;
        hooks.settle_pieces = seen_pieces;
        unsigned char before[sizeof unit];
        std::memcpy(before, &unit, sizeof unit);
        map_settle_placed_height(*game, plots, unit, def, hooks);
        expect_buffer(
            before,
            &unit,
            sizeof unit,
            map_settle_placed_height_unit,
            map_settle_placed_height_changes,
            c.first_change,
            c.change_count
        );
        OA_CHECK(seen.pieces == 0);
    }

    for (const auto& c : sim_scale_armor_work_by_distance_cases) {
        KingdomsUnit source{};
        KingdomsUnit target{};
        fill_unit_fields(
            source,
            c.source_type_index,
            c.source_motion,
            c.source_pos_x,
            c.source_pos_y,
            c.source_pos_z,
            c.source_attack,
            c.source_armor,
            c.source_seat_byte,
            c.source_flags
        );
        fill_unit_fields(
            target,
            c.target_type_index,
            c.target_motion,
            c.target_pos_x,
            c.target_pos_y,
            c.target_pos_z,
            c.target_attack,
            c.target_armor,
            c.target_seat_byte,
            c.target_flags
        );
        KingdomsAdjust adjust{};
        adjust.adjustment = float_bits(c.adjust_adjustment);
        adjust.radius = c.adjust_radius;
        adjust.edge_effectiveness = float_bits(c.adjust_edge);
        adjust.affects_enemy = c.adjust_affects;
        adjust.kind = c.adjust_kind;
        KingdomsPlayer from{};
        KingdomsPlayer to{};
        from.allied[1] = c.source_seat_allied1;
        from.index = c.source_seat_index;
        to.allied[1] = c.target_seat_allied1;
        to.index = c.target_seat_index;
        unsigned char before[sizeof target];
        std::memcpy(before, &target, sizeof target);
        sim_scale_armor_work_by_distance(source, target, adjust, from, to);
        expect_buffer(
            before,
            &target,
            sizeof target,
            sim_scale_armor_work_by_distance_target,
            sim_scale_armor_work_by_distance_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : sim_scale_attack_work_by_distance_cases) {
        KingdomsUnit source{};
        KingdomsUnit target{};
        fill_unit_fields(
            source,
            c.source_type_index,
            c.source_motion,
            c.source_pos_x,
            c.source_pos_y,
            c.source_pos_z,
            c.source_attack,
            c.source_armor,
            c.source_seat_byte,
            c.source_flags
        );
        fill_unit_fields(
            target,
            c.target_type_index,
            c.target_motion,
            c.target_pos_x,
            c.target_pos_y,
            c.target_pos_z,
            c.target_attack,
            c.target_armor,
            c.target_seat_byte,
            c.target_flags
        );
        KingdomsAdjust adjust{};
        adjust.adjustment = float_bits(c.adjust_adjustment);
        adjust.radius = c.adjust_radius;
        adjust.edge_effectiveness = float_bits(c.adjust_edge);
        adjust.affects_enemy = c.adjust_affects;
        adjust.kind = c.adjust_kind;
        KingdomsPlayer from{};
        KingdomsPlayer to{};
        from.allied[1] = c.source_seat_allied1;
        from.index = c.source_seat_index;
        to.allied[1] = c.target_seat_allied1;
        to.index = c.target_seat_index;
        unsigned char before[sizeof target];
        std::memcpy(before, &target, sizeof target);
        sim_scale_attack_work_by_distance(source, target, adjust, from, to);
        expect_buffer(
            before,
            &target,
            sizeof target,
            sim_scale_attack_work_by_distance_target,
            sim_scale_attack_work_by_distance_changes,
            c.first_change,
            c.change_count
        );
    }

    for (const auto& c : sim_refresh_tracked_point_cases) {
        auto game = recorded_game(c);
        KingdomsUnit unit{};
        fill_unit_fields(
            unit,
            c.unit_type_index,
            c.unit_motion,
            c.unit_pos_x,
            c.unit_pos_y,
            c.unit_pos_z,
            c.unit_attack,
            c.unit_armor,
            c.unit_seat_byte,
            c.unit_flags
        );
        KingdomsUnitDef def{};
        def.cruise_alt = c.defn_cruise_alt;
        def.waterline = c.defn_waterline;
        def.trait_flags = c.defn_traits;
        TrackedPoint point{};
        point.point.x = c.tracker_point_x;
        point.point.y = c.tracker_point_y;
        point.point.z = c.tracker_point_z;
        point.heading = c.tracker_heading;
        const int32_t point_y = point.point.y;
        const int32_t unit_y = unit.pos_y;
        OA_CHECK(c.tracker_object.buffer < 0);
        sim_refresh_tracked_point(*game, unit, def, 0, nullptr, point, {});
        OA_CHECK(point.point.y == point_y);
        OA_CHECK(unit.pos_y == unit_y);
        OA_CHECK(point.heading == c.tracker_heading);
    }

    for (const auto& c : map_save_plot_nibbles_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        if (!plots.empty()) {
            plots[0].height = c.plots_h0;
            plots[0].high_height = c.plots_hi0;
            plots[0].metal = c.plots_m0;
        }
        if (plots.size() > 1) {
            plots[1].height = c.plots_h1;
            plots[1].metal = c.plots_m1;
        }
        uint8_t packed[8] = {};
        packed[0] = c.packed_b0;
        unsigned char before_packed[sizeof packed];
        std::memcpy(before_packed, packed, sizeof packed);
        BankHold bank;
        map_save_plot_nibbles(*game, plots, packed, &bank.bank);
        expect_buffer(
            before_packed,
            packed,
            sizeof packed,
            map_save_plot_nibbles_packed,
            map_save_plot_nibbles_changes,
            c.first_change,
            c.change_count
        );
        touch_calls(map_save_plot_nibbles_calls, c.first_call, c.call_count);
        OA_CHECK(
            map_save_plot_nibbles_calls[c.first_call].called == map_save_plot_nibbles_calls_account
        );
    }

    for (const auto& c : map_load_plot_nibbles_cases) {
        auto game = recorded_game(c);
        auto plots = plots_of(c.game_tiles_x, c.game_tiles_y, 0);
        if (!plots.empty()) {
            plots[0].metal = c.plots_m0;
        }
        if (plots.size() > 1) {
            plots[1].metal = c.plots_m1;
        }
        uint8_t packed[8] = {};
        packed[0] = c.packed_b0;
        BankHold bank;
        oa::data::save_bank::bank_open_account(&bank.bank, "PlayerFeatures");
        if (c.change_count != 0) {
            const uint8_t byte =
                map_load_plot_nibbles_changes[c.first_change + c.change_count - 1].value;
            oa::data::save_bank::bank_open_blob_name(&bank.bank, "Plotmap");
            oa::data::save_bank::bank_blob_write(&bank.bank, &byte, 1);
            oa::data::save_bank::bank_blob_seek(&bank.bank, 0);
        } else if (c.call_count > 2) {
            const uint8_t extra[4] = {};
            oa::data::save_bank::bank_open_blob_name(&bank.bank, "Plotmap");
            oa::data::save_bank::bank_blob_write(&bank.bank, extra, 4);
            oa::data::save_bank::bank_blob_seek(&bank.bank, 0);
        }
        unsigned char before_plots[sizeof(MapPlot) * 2] = {};
        std::memcpy(before_plots, plots.data(), sizeof(MapPlot) * plots.size());
        unsigned char before_packed[sizeof packed];
        std::memcpy(before_packed, packed, sizeof packed);
        map_load_plot_nibbles(*game, plots, packed, &bank.bank);
        expect_buffer(
            before_plots,
            plots.data(),
            sizeof(MapPlot) * plots.size(),
            map_load_plot_nibbles_plots,
            map_load_plot_nibbles_changes,
            c.first_change,
            c.change_count
        );
        expect_buffer(
            before_packed,
            packed,
            sizeof packed,
            map_load_plot_nibbles_packed,
            map_load_plot_nibbles_changes,
            c.first_change,
            c.change_count
        );
        touch_calls(map_load_plot_nibbles_calls, c.first_call, c.call_count);
    }

    for (const auto& c : sim_attribute_impact_value_cases) {
        KingdomsShot shot{};
        shot.owner = static_cast<oa_ref32>(c.shot_owner);
        shot.owner_byte = c.shot_owner_byte;
        KingdomsUnit unit{};
        fill_unit_fields(
            unit,
            c.unit_type_index,
            c.unit_motion,
            c.unit_pos_x,
            c.unit_pos_y,
            c.unit_pos_z,
            c.unit_attack,
            c.unit_armor,
            c.unit_seat_byte,
            c.unit_flags
        );
        Seen seen{};
        ImpactHooks hooks{};
        hooks.context = &seen;
        hooks.scatter = seen_scatter;
        OA_CHECK(c.score == 0);
        sim_attribute_impact_value(shot, unit, nullptr, nullptr, hooks);
        touch_calls(sim_attribute_impact_value_calls, c.first_call, c.call_count);
        const auto& call = sim_attribute_impact_value_calls[c.first_call];
        OA_CHECK(call.called == sim_attribute_impact_value_calls_scatter);
        OA_CHECK(call.result.offset == 4660);
        OA_CHECK(seen.scatter == 1);
        uint32_t scale_bits = 0;
        std::memcpy(&scale_bits, &seen.scale, sizeof scale_bits);
        OA_CHECK(scale_bits == static_cast<uint32_t>(call.arguments[2].offset));
    }

    for (const auto& c : sim_resolve_area_impact_cases) {
        auto game = recorded_game(c);
        KingdomsShot shot{};
        shot.live_x = c.shot_live_x;
        shot.live_y = c.shot_live_y;
        shot.live_z = c.shot_live_z;
        shot.owner_byte = c.shot_owner_byte;
        KingdomsWeapon weapon{};
        weapon.explosion_class = c.weapon_effect;
        weapon.shake_duration = c.weapon_shake;
        weapon.sound_hit_class = static_cast<uint32_t>(c.weapon_hit_class);
        weapon.flags = c.weapon_flags;
        Seen seen{};
        ImpactHooks hooks{};
        hooks.context = &seen;
        hooks.prepare = seen_prepare;
        hooks.play_sound = seen_sound;
        OA_CHECK(c.unit == 0);
        sim_resolve_area_impact(
            *game,
            {},
            shot,
            weapon,
            nullptr,
            nullptr,
            nullptr,
            c.mission_suppress,
            low_byte(c.prepare),
            low_byte(c.spawn),
            nullptr,
            hooks
        );
        touch_calls(sim_resolve_area_impact_calls, c.first_call, c.call_count);
        const auto& call = sim_resolve_area_impact_calls[c.first_call];
        OA_CHECK(call.called == sim_resolve_area_impact_calls_hit_sound);
        OA_CHECK(call.result.offset == 0);
        OA_CHECK(seen.prepare == 0);
        OA_CHECK(seen.sound == static_cast<int>(call.arguments[0].offset));
        OA_CHECK(seen.channel == static_cast<int>(call.arguments[1].offset));
        OA_CHECK(low_byte(c.prepare) == 0);
        OA_CHECK(low_byte(c.spawn) == 1);
    }

    for (const auto& c : map_draw_terrain_cases) {
        auto game = recorded_game(c);
        WaveSettings waves{};
        waves.detail = c.detail;
        Seen seen{};
        TerrainDrawHooks hooks{};
        hooks.context = &seen;
        hooks.begin_scene = seen_begin;
        hooks.device = seen_device;
        hooks.begin_pass = seen_pass;
        hooks.end_scene = seen_end;
        map_draw_terrain(*game, {}, {}, {}, {}, {}, waves, c.game_screen_w, c.game_screen_h, hooks);
        touch_calls(map_draw_terrain_calls, c.first_call, c.call_count);
        int32_t recorded_pass = -1;
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; ++index) {
            if (map_draw_terrain_calls[index].called == map_draw_terrain_calls_pass7) {
                recorded_pass =
                    static_cast<int32_t>(map_draw_terrain_calls[index].arguments[1].offset);
            }
        }
        OA_CHECK(seen.pass == recorded_pass);
        OA_CHECK(c.detail_written == false);
    }

    for (const auto& c : map_draw_segment_if_visible_cases) {
        auto game = recorded_game(c);
        SegmentEnds ends{};
        ends.first.x = c.segment_end0_x;
        ends.first.y = c.segment_end0_y;
        ends.first.z = c.segment_end0_z;
        ends.second.x = c.segment_end1_x;
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_los_on;
        Seen seen{};
        SegmentHooks hooks{};
        hooks.context = &seen;
        hooks.endpoint_visible = seen_hidden;
        const uint8_t sight_byte = c.sight_b0;
        map_draw_segment_if_visible(
            *game, ends, settings, {}, std::span<const uint8_t>(&sight_byte, 1), 0, nullptr, hooks
        );
        touch_calls(map_draw_segment_if_visible_calls, c.first_call, c.call_count);
        OA_CHECK(seen.ends == static_cast<int>(c.call_count));
        OA_CHECK(map_draw_segment_if_visible_calls[c.first_call].arguments[0].offset == 16);
        OA_CHECK(map_draw_segment_if_visible_calls[c.first_call + 1].arguments[0].offset == 40);
    }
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

int32_t death_ready(void*, int32_t) {
    return 1;
}

void death_state(void*, int32_t, int32_t) {
}

double death_clock(void*) {
    return 0.0;
}

void death_vertices(void*, int32_t, const TerrainVertex*, int32_t) {
}

void call_plot_off_grid() {
    death_game->view_x = 128;
    death_game->view_y = 0;
    set_bits(death_game->map_x, 32);
    set_bits(death_game->map_y, 32);
    death_game->map_tiles_x = 8;
    death_game->map_tiles_y = 8;
    death_game->sea_level = 1;
    MapPlot plots[64] = {};
    TerrainTexel texels[8] = {};
    TerrainTile tile{};
    tile.u_period = 32;
    tile.v_period = 32;
    tile.texture = 1;
    std::vector<float> waves(171, 0.0f);
    WaveSettings settings{};
    settings.detail = 1;
    TerrainDrawHooks hooks{};
    hooks.begin_scene = death_begin;
    hooks.device = death_device;
    hooks.begin_pass = death_pass;
    hooks.detail_ready = death_ready;
    hooks.set_state = death_state;
    hooks.clock_ratio = death_clock;
    hooks.draw_vertices = death_vertices;
    map_draw_terrain(
        *death_game,
        plots,
        texels,
        std::span<const TerrainTile>(&tile, 1),
        waves,
        waves,
        settings,
        100,
        100,
        hooks
    );
}

void call_plot_past_store() {
    death_game->view_x = 0;
    death_game->view_y = 0;
    set_bits(death_game->map_x, 32);
    set_bits(death_game->map_y, 32);
    death_game->map_tiles_x = 4;
    death_game->map_tiles_y = 4;
    death_game->sea_level = 1;
    MapPlot plots[10] = {};
    TerrainTexel texels[4] = {};
    TerrainTile tile{};
    tile.u_period = 32;
    tile.v_period = 32;
    tile.texture = 1;
    std::vector<float> waves(171, 0.0f);
    WaveSettings settings{};
    settings.detail = 1;
    TerrainDrawHooks hooks{};
    hooks.begin_scene = death_begin;
    hooks.device = death_device;
    hooks.begin_pass = death_pass;
    hooks.detail_ready = death_ready;
    hooks.set_state = death_state;
    hooks.clock_ratio = death_clock;
    hooks.draw_vertices = death_vertices;
    map_draw_terrain(
        *death_game,
        plots,
        texels,
        std::span<const TerrainTile>(&tile, 1),
        waves,
        waves,
        settings,
        100,
        100,
        hooks
    );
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

void call_bad_seat() {
    death_game->periodic_seat = 11;
    SegmentEnds ends{};
    SegmentHooks hooks{};
    hooks.endpoint_visible = death_visible;
    KingdomsMatchSettings settings{};
    map_draw_segment_if_visible(*death_game, ends, settings, {}, {}, 0, nullptr, hooks);
}
#endif

} // namespace

int main() {
    check_corner_heights();
    check_recorded();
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
    expect_named_end("buffer", call_unset_account);
    expect_named_end("plot", call_plot_off_grid);
    expect_named_end("plot", call_plot_past_store);
    expect_named_end("texel", call_negative_column);
    expect_named_end("seat", call_bad_seat);
#endif
    OA_CHECK(terrain_not_implemented().empty());
    return oa::test::check_exit_status();
}
