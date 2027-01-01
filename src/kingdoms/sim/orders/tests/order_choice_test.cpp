// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script chosen for an order.

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::OrderChoiceHooks;
using oa::kingdoms::sim::orders::OrderChoiceView;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::OrderPoint;
using oa::kingdoms::sim::orders::sim_choose_order_script;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr uint32_t k_structure = 0x02000000u;
constexpr uint32_t k_airbase = 0x04000000u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_hover = 0x1000u;
constexpr uint32_t k_hover_attack = 0x08000000u;
constexpr uint32_t k_kamikaze = 0x10000000u;
constexpr uint32_t k_weapon_cap = 0x20u;
constexpr uint32_t k_guard = 0x40u;
constexpr uint32_t k_patrol = 0x80u;
constexpr uint32_t k_move = 0x100u;
constexpr uint32_t k_transport = 0x200u;
constexpr uint32_t k_reclaim = 0x800u;
constexpr uint32_t k_resurrect = 0x1000u;
constexpr uint32_t k_dgun = 0x4000u;
constexpr uint32_t k_animate = 0x20000000u;
constexpr uint32_t k_to_air = 0x4000u;
constexpr uint32_t k_no_air = 0x8000u;
constexpr uint32_t k_water = 0x2000u;
constexpr uint32_t k_dropped = 0x20u;
constexpr uint32_t k_blocking = 0x20u;
constexpr uint32_t k_decays = 0x20000u;
constexpr uint8_t k_index = 0x2a;

struct World {
    OrderChoiceHooks hooks{};
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnit carrier{};
    KingdomsUnitDef def{};
    KingdomsUnitDef target_def{};
    KingdomsPlayer seat{};
    KingdomsPlayer target_seat{};
    KingdomsWeapon slot_weapon[3]{};
    KingdomsWeapon defined[3]{};
    uint32_t excluded[8]{};
    uint16_t sight[32]{};
    KingdomsFeature features[8]{};
    const KingdomsFeature* feature_view{};
    MapPlot plots[8]{};
    const char* asked{};
    /// 1 sets the held bit on the target after the opening alive test.
    /// 2 clears the alive bit then. Both leave a target the opening test accepted.
    int spoil = 0;
    uint8_t index = k_index;
    int32_t help = 0;
    int32_t repair = 0;
    int32_t load = 0;
    int32_t builders = 0;
    int32_t accept_mode = 1;
    int32_t builder_mode = -1;
    int32_t engage = 1;
    uint32_t slot = 0;
    uint32_t hold = 0;
    uint32_t stone = 0;
    uint32_t freeze = 0;
    uint32_t resurrect = 0;
    uint32_t animate = 0;
    uint32_t reclaim_gate = 0;
};

World* self(void* context) {
    return static_cast<World*>(context);
}

uint8_t script_index(void* context, const char* name) {
    self(context)->asked = name;
    return self(context)->index;
}

uint32_t feature_resurrect(void* context, const MapPlot*) {
    return self(context)->resurrect;
}

uint32_t feature_animate(void* context, const MapPlot*) {
    return self(context)->animate;
}

uint32_t feature_reclaim(void* context, const MapPlot*) {
    return self(context)->reclaim_gate;
}

const KingdomsUnitDef* definition_of(void* context, const KingdomsUnit& unit) {
    World* world = self(context);
    if (world->spoil == 1)
        world->target.flags |= k_held;
    else if (world->spoil == 2)
        world->target.flags &= ~k_alive;
    if (&unit == &world->unit)
        return &world->def;
    if (&unit == &world->target)
        return &world->target_def;
    return nullptr;
}

KingdomsPlayer* seat_of(void* context, const KingdomsUnit& unit) {
    World* world = self(context);
    if (&unit == &world->unit)
        return &world->seat;
    if (&unit == &world->target)
        return &world->target_seat;
    return nullptr;
}

const KingdomsWeapon* weapon_of(void* context, oa::kingdoms::oa_ref32 weapon) {
    World* world = self(context);
    if (weapon >= 1 && weapon <= 3)
        return &world->slot_weapon[weapon - 1];
    if (weapon >= 4 && weapon <= 6)
        return &world->defined[weapon - 4];
    return nullptr;
}

const uint32_t* excluded_types(void* context, const KingdomsUnitDef&) {
    return self(context)->excluded;
}

uint32_t selected_slot(void* context, const KingdomsUnit&) {
    return self(context)->slot;
}

int32_t weapon_engages(void* context, const KingdomsWeapon&, const KingdomsUnit&) {
    return self(context)->engage;
}

uint32_t behavior_hold(void* context, oa::kingdoms::oa_ref32) {
    return self(context)->hold;
}

uint32_t behavior_stone(void* context, oa::kingdoms::oa_ref32) {
    return self(context)->stone;
}

uint32_t behavior_freeze(void* context, oa::kingdoms::oa_ref32) {
    return self(context)->freeze;
}

int32_t can_help_build(void* context, const KingdomsUnit&, const KingdomsUnit&) {
    return self(context)->help;
}

int32_t can_repair(void* context, const KingdomsUnit&, const KingdomsUnit&) {
    return self(context)->repair;
}

int32_t can_load(void* context, const KingdomsUnit&, const KingdomsUnit&) {
    return self(context)->load;
}

int32_t local_builders(void* context, int32_t mode) {
    World* world = self(context);
    world->builder_mode = mode;
    if (mode != world->accept_mode)
        return 0;
    return world->builders;
}

const KingdomsUnit* unit_at(void* context, oa::kingdoms::oa_ref32) {
    return &self(context)->carrier;
}

void bind(World& world) {
    world.hooks.context = &world;
    world.hooks.script_index = script_index;
    world.hooks.feature_can_resurrect = feature_resurrect;
    world.hooks.feature_can_animate = feature_animate;
    world.hooks.feature_can_reclaim = feature_reclaim;
    world.hooks.definition_of = definition_of;
    world.hooks.seat_of = seat_of;
    world.hooks.weapon_of = weapon_of;
    world.hooks.excluded_types = excluded_types;
    world.hooks.selected_slot = selected_slot;
    world.hooks.weapon_engages = weapon_engages;
    world.hooks.behavior_hold = behavior_hold;
    world.hooks.behavior_stone = behavior_stone;
    world.hooks.behavior_freeze = behavior_freeze;
    world.hooks.can_help_build = can_help_build;
    world.hooks.can_repair = can_repair;
    world.hooks.can_load = can_load;
    world.hooks.local_builders = local_builders;
    world.hooks.unit_at = unit_at;
}

World& fresh() {
    static World world;
    world = World{};
    bind(world);
    world.unit.flags = k_alive;
    world.target.flags = k_alive;
    world.unit.weapons[0].weapon = 1;
    world.unit.weapons[1].weapon = 2;
    world.unit.weapons[2].weapon = 3;
    world.def.weapon_1 = 4;
    world.def.weapon_2 = 5;
    world.def.weapon_3 = 6;
    world.index = k_index;
    world.engage = 1;
    world.accept_mode = 1;
    return world;
}

void computer(World& world) {
    world.seat.occupied = 1;
    world.seat.status = 2;
    world.seat.units_live = 1;
    world.target_seat.units_live = 1;
    world.target_seat.index = 1;
}

void ally(World& world) {
    world.seat.occupied = 0;
    world.seat.status = 2;
    world.seat.units_live = 1;
    world.target_seat.units_live = 1;
    world.target_seat.index = 1;
    world.seat.allied[1] = 1;
    world.seat.block_after_allied[1] = 1;
}

void arm(World& world) {
    computer(world);
    world.unit.flags = k_alive | k_armed;
    world.target.flags = k_alive;
    world.def.capability_flags = k_weapon_cap;
    world.def.trait_flags = 0;
    world.def.special_flags = 0;
    world.target_def.trait_flags = 0;
    world.target_def.special_flags = 0;
    world.target_def.extent_or_model = 0;
    world.target.pos_y = 0;
    world.target.type_index = 0;
    world.unit.motion = 1;
    world.engage = 1;
    world.hold = 0;
    world.stone = 0;
    world.freeze = 0;
    world.slot = 0;
    world.game.sea_level = 0;
    for (uint32_t word = 0; word < 8; ++word)
        world.excluded[word] = 0;
    for (int slot = 0; slot < 3; ++slot) {
        world.slot_weapon[slot].flags = 0;
        world.defined[slot].flags = 0;
    }
}

uint8_t choose(
    World& world,
    uint32_t command,
    KingdomsUnit* target = nullptr,
    const OrderPoint* point = nullptr,
    uint32_t skip = 0,
    uint8_t assist = 0
) {
    world.asked = nullptr;
    const KingdomsFeature* features =
        world.feature_view != nullptr ? world.feature_view : world.features;
    const OrderChoiceView view{world.sight, features, std::span<const MapPlot>(world.plots, 8)};
    return sim_choose_order_script(
        world.hooks, world.game, view, assist, command, world.unit, target, point, skip
    );
}

void expect_script(World& world, uint8_t got, const char* name) {
    OA_CHECK(got == k_index);
    OA_CHECK(world.asked != nullptr && std::string_view(world.asked) == name);
}

void expect_none(World& world, uint8_t got) {
    OA_CHECK(got == 0);
    OA_CHECK(world.asked == nullptr);
}

void check_orders() {
    World& world = fresh();
    expect_script(world, choose(world, 10), "STOP");
    world.index = 7;
    OA_CHECK(choose(world, 10) == 7);
    OA_CHECK(std::string_view(world.asked) == "STOP");

    world = fresh();
    world.unit.flags = 0;
    expect_none(world, choose(world, 10));
    world.unit.flags = k_alive | k_held;
    expect_none(world, choose(world, 10));
    world.unit.flags = k_alive | 0x1u;
    expect_script(world, choose(world, 10), "STOP");
    world.unit.flags = k_alive;
    world.target.flags = 0;
    expect_none(world, choose(world, 10, &world.target));

    world = fresh();
    expect_script(world, choose(world, 0x10a), "STOP");
    expect_none(world, choose(world, 0));
    expect_none(world, choose(world, 11));
    expect_none(world, choose(world, 13));
    expect_none(world, choose(world, 15));

    world.def.capability_flags = k_dgun;
    expect_script(world, choose(world, 4), "ATTACKSPECIAL");
    world.def.capability_flags = 0;
    expect_none(world, choose(world, 4));

    world.def.capability_flags = k_transport;
    expect_script(world, choose(world, 5), "GROUND_UNLOAD");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 5), "VTOL_UNLOAD");
    world.def.capability_flags = 0;
    expect_none(world, choose(world, 5));

    world.def.capability_flags = k_patrol;
    world.unit.motion = 0;
    expect_script(world, choose(world, 9), "QPATROL");
    world.unit.motion = 1;
    world.def.trait_flags = 0;
    expect_script(world, choose(world, 9), "PATROL");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 9), "VTOL_PATROL");
    world.def.capability_flags = 0;
    expect_none(world, choose(world, 9));

    world.def.build_list_b = 1;
    world.unit.motion = 1;
    world.def.trait_flags = 0;
    expect_script(world, choose(world, 14), "MOBILEBUILD");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 14), "VTOL_MOBILEBUILD");
    world.unit.motion = 0;
    expect_none(world, choose(world, 14));
    world.unit.motion = 1;
    world.def.build_list_b = 0;
    expect_none(world, choose(world, 14));

    world.def.capability_flags = k_move;
    world.unit.motion = 1;
    world.def.trait_flags = 0;
    expect_script(world, choose(world, 1), "MOVE_GROUND");
    expect_script(world, choose(world, 0x101), "MOVE_GROUND");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 1), "VTOL_MOVE");
    world.unit.motion = 0;
    expect_none(world, choose(world, 1));
    world.unit.motion = 0;
    world.def.capability_flags = k_move;
    expect_script(world, choose(world, 2), "QMOVE");
    world.unit.motion = 1;
    world.def.trait_flags = 0;
    expect_script(world, choose(world, 2), "MOVE_GROUND");
}

void check_relation() {
    World& world = fresh();
    ally(world);
    world.help = 0x100;
    expect_script(world, choose(world, 8, &world.target), "HELPBUILD");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 8, &world.target), "VTOL_HELPBUILD");
    world.def.trait_flags = 0;
    world.help = 0;
    world.repair = 0x100;
    expect_script(world, choose(world, 8, &world.target), "REPAIRUNIT");
    world.repair = 0;
    expect_none(world, choose(world, 8, &world.target));

    world.def.capability_flags = k_guard;
    expect_script(world, choose(world, 7, &world.target), "FOLLOW_GROUND");
    world.seat.occupied = 1;
    world.seat.status = 2;
    expect_script(world, choose(world, 7, &world.target), "FOLLOW_GROUND");
    world.help = 0x100;
    expect_script(world, choose(world, 8, &world.target), "HELPBUILD");
    world.help = 0;
    world.def.capability_flags = k_guard | k_move;
    world.unit.motion = 1;
    expect_script(world, choose(world, 1, &world.target), "MOVE_GROUND");

    world = fresh();
    ally(world);
    world.def.capability_flags = k_guard | k_move;
    world.unit.motion = 1;
    world.game.map_tiles_x = 1;
    world.game.map_tiles_y = 1;
    world.plots[0].marks = static_cast<uint16_t>(0x20u << 8);
    const OrderPoint point{};
    expect_script(world, choose(world, 1, &world.target, &point), "MOVE_GROUND");
    world.plots[0].marks = 0;
    expect_script(world, choose(world, 1, &world.target, &point), "FOLLOW_GROUND");
    world.plots[0].marks = static_cast<uint16_t>(0x1u << 8);
    expect_script(world, choose(world, 1, &world.target, &point), "FOLLOW_GROUND");

    world.seat.allied[1] = 0;
    world.seat.block_after_allied[1] = 0;
    expect_script(world, choose(world, 1, &world.target), "MOVE_GROUND");
    // Allied one way, with the second row unmarked, the seat is still an enemy's.
    world.seat.allied[1] = 1;
    expect_script(world, choose(world, 1, &world.target), "MOVE_GROUND");
    world.seat.block_after_allied[1] = 1;
    world.seat.units_live = 0;
    expect_script(world, choose(world, 1, &world.target), "MOVE_GROUND");
}

void check_pickup_and_assist() {
    World& world = fresh();
    world.def.capability_flags = k_transport;
    world.accept_mode = 0;
    world.builders = 0x100;
    expect_script(world, choose(world, 6), "GROUND_PICKUP");
    OA_CHECK(world.builder_mode == 0);
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 6), "VTOL_PICKUP");
    const OrderPoint point{};
    expect_none(world, choose(world, 6, nullptr, &point));

    world.def.trait_flags = 0;
    world.load = 0x100;
    expect_script(world, choose(world, 6, &world.target), "GROUND_PICKUP");
    world.accept_mode = 1;
    expect_none(world, choose(world, 6, &world.target));

    world = fresh();
    world.load = 0x100;
    world.accept_mode = 1;
    world.builders = 0x100;
    expect_script(world, choose(world, 1, &world.target), "GROUND_PICKUP");
    OA_CHECK(world.builder_mode == 1);

    world = fresh();
    world.def.capability_flags = k_move;
    world.unit.motion = 1;
    world.target.seat_byte = 4;
    world.game.local_seat = 4;
    world.game.periodic_seat = 0;
    world.target.flags = k_alive | 0x20u;
    world.target.build_remaining = 0.f;
    expect_none(world, choose(world, 1, &world.target, nullptr, 0, 1));
    world.target.flags = k_alive | 0x1u;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.target.flags = k_alive | 0x20u;
    world.target.build_remaining = 1.f;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.target.build_remaining = 0.f;
    world.target.flags = k_alive;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.target.flags = k_alive | 0x20u;
    world.target.seat_byte = 5;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.target.seat_byte = 4;
    world.target.occupy_follow = 1;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.target.occupy_follow = 0;
    world.target.carrier = 9;
    world.carrier.flags = 0;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.carrier.flags = k_airbase;
    expect_none(world, choose(world, 1, &world.target, nullptr, 0, 1));
    world.target.carrier = 0;
    expect_none(world, choose(world, 1, &world.target, nullptr, 0, 1));

    // The opening alive test and the assist test read the same bits. A read
    // between them can change the target, which is the only way the two
    // comparisons can disagree.
    world = fresh();
    world.def.capability_flags = k_move;
    world.unit.motion = 1;
    world.target.seat_byte = 4;
    world.game.local_seat = 4;
    world.target.flags = k_alive | 0x20u;
    world.target.build_remaining = 0.f;
    world.spoil = 1;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world = fresh();
    world.def.capability_flags = k_move;
    world.unit.motion = 1;
    world.target.seat_byte = 4;
    world.game.local_seat = 4;
    world.target.flags = k_alive | 0x20u;
    world.target.build_remaining = 0.f;
    world.spoil = 2;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
}

void check_sight_and_features() {
    World& world = fresh();
    world.def.capability_flags = k_reclaim;
    world.reclaim_gate = 1;
    world.seat.los_pitch = 4;
    world.seat.los_rows = 4;
    world.sight[1] = 1;
    const OrderPoint seen{32 << 16, 0, 0};
    expect_script(world, choose(world, 12, nullptr, &seen), "RECLAIM");
    const OrderPoint far{256 << 16, 0, 0};
    expect_none(world, choose(world, 12, nullptr, &far));
    const OrderPoint negative{32 << 16, 64 << 16, 0};
    expect_none(world, choose(world, 12, nullptr, &negative));
    world.game.periodic_seat = 37;
    world.sight[1] = static_cast<uint16_t>(1u << 5);
    expect_script(world, choose(world, 12, nullptr, &seen), "RECLAIM");
    world.sight[1] = 0;
    expect_script(world, choose(world, 12, nullptr, &far, 1), "RECLAIM");

    world = fresh();
    world.def.capability_flags = k_reclaim;
    world.seat.los_pitch = 4;
    world.seat.los_rows = 4;
    world.sight[0] = 1;
    const OrderPoint row{0, 64 << 16, 32 << 16};
    world.reclaim_gate = 1;
    expect_script(world, choose(world, 12, nullptr, &row), "RECLAIM");

    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 12, nullptr, &row), "VTOL_RECLAIM");
    world.def.trait_flags = 0;
    world.reclaim_gate = 0x100;
    expect_none(world, choose(world, 12, nullptr, &row));
    expect_script(world, choose(world, 12), "RECLAIMAREA");
    world.def.trait_flags = k_fly;
    expect_script(world, choose(world, 12), "VTOL_RECLAIMAREA");

    world = fresh();
    world.def.capability_flags = k_reclaim | k_resurrect | k_move;
    world.unit.motion = 1;
    world.seat.los_pitch = 4;
    world.seat.los_rows = 4;
    world.resurrect = 1;
    expect_script(world, choose(world, 1, nullptr, &far), "MOVE_GROUND");
    world.sight[1] = 1;
    expect_script(world, choose(world, 1, nullptr, &seen), "RESURRECT");
    world.resurrect = 0x100;
    expect_script(world, choose(world, 1, nullptr, &seen), "MOVE_GROUND");
    world.def.capability_flags = k_reclaim | k_animate;
    world.animate = 1;
    world.def.trait_flags = 0;
    expect_script(world, choose(world, 12, nullptr, &seen), "RESURRECT");
}

void check_suppress() {
    World& world = fresh();
    world.unit.flags |= k_armed;
    world.def.capability_flags = k_weapon_cap;
    world.hold = 0;
    expect_script(world, choose(world, 3), "SUPPRESS");
    world.hold = 1;
    world.game.feature_def_count = 4;
    world.game.map_tiles_x = 1;
    world.game.map_tiles_y = 1;
    world.plots[0].feature = 1;
    world.features[1].flags = k_blocking | k_decays;
    const OrderPoint point{};
    expect_script(world, choose(world, 3, nullptr, &point), "SUPPRESS");
    world.features[1].flags = k_blocking;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.features[1].flags = k_decays;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.plots[0].feature = 0xffff;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.plots[0].feature = 0xfffa;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.plots[0].feature = 0xfff9;
    world.game.feature_def_count = 0xfff9;
    expect_none(world, choose(world, 3, nullptr, &point));
    // Words just below and at the feature-index limit. The small table cannot
    // hold those indexes, so this case uses its own definition array.
    static KingdomsFeature wide[0x10000];
    wide[0xfff9].flags = k_blocking | k_decays;
    wide[0xfffa].flags = k_blocking | k_decays;
    world.feature_view = wide;
    world.game.feature_def_count = 0xfffa;
    expect_script(world, choose(world, 3, nullptr, &point), "SUPPRESS");
    world.plots[0].feature = 0xfffa;
    world.game.feature_def_count = 0x10000;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.feature_view = nullptr;
    world.plots[0].feature = 1;
    world.game.feature_def_count = 1;
    expect_none(world, choose(world, 3, nullptr, &point));
    world.game.feature_def_count = 2;
    world.features[1].flags = k_blocking | k_decays;
    expect_script(world, choose(world, 3, nullptr, &point), "SUPPRESS");

    world.plots[4].feature = 0xfffe;
    world.plots[4].back_z = 1;
    world.plots[4].back_x = 0;
    world.game.map_tiles_x = 3;
    world.game.map_tiles_y = 2;
    world.plots[1].feature = 2;
    world.features[2].flags = k_blocking | k_decays;
    const OrderPoint continued{1 << 20, 0, 1 << 20};
    expect_script(world, choose(world, 3, nullptr, &continued), "SUPPRESS");
    world.plots[1].feature = 0xfffa;
    expect_none(world, choose(world, 3, nullptr, &continued));
}

void check_attack() {
    World& world = fresh();
    computer(world);
    world.def.capability_flags = k_weapon_cap;
    world.def.trait_flags = k_kamikaze;
    expect_script(world, choose(world, 1, &world.target), "ATTACK_KAMIKAZE");
    expect_script(world, choose(world, 3, &world.target), "ATTACK_KAMIKAZE");
    world.def.capability_flags = 0;
    expect_none(world, choose(world, 3, &world.target));

    arm(world);
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.hold = 1;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_MELEE");
    world.hold = 0;
    world.engage = -1;
    expect_none(world, choose(world, 3, &world.target));
    world.engage = 0;
    expect_none(world, choose(world, 3, &world.target));
    world.engage = 1;
    world.unit.motion = 0;
    world.unit.flags |= k_structure;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_NOMOVE");
    world.unit.flags = k_alive | k_armed;
    world.def.trait_flags = k_kamikaze;
    world.engage = 0;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_KAMIKAZE");

    arm(world);
    world.def.trait_flags = k_fly | k_kamikaze;
    world.engage = 0;
    expect_none(world, choose(world, 3, &world.target));
    world.engage = -1;
    expect_script(world, choose(world, 3, &world.target), "AIRTOGROUND");
    world.target_def.trait_flags = k_fly;
    expect_script(world, choose(world, 3, &world.target), "AIRTOAIR");
    world.defined[0].flags = k_dropped;
    expect_none(world, choose(world, 3, &world.target));
    world.target_def.trait_flags = 0;
    expect_script(world, choose(world, 3, &world.target), "AIRSTRIKE");
    world.defined[0].flags = 0;
    world.def.trait_flags = k_fly | k_hover_attack;
    expect_script(world, choose(world, 3, &world.target), "AIRTOGROUNDHOVER");

    arm(world);
    world.def.trait_flags = k_fly;
    world.target.type_index = 37;
    world.excluded[1] = 1u << 5;
    expect_none(world, choose(world, 3, &world.target));
    world.excluded[1] = 0;
    world.stone = 1;
    world.target_def.special_flags = 2;
    expect_none(world, choose(world, 3, &world.target));
    world.stone = 0x100;
    expect_script(world, choose(world, 3, &world.target), "AIRTOGROUND");
    world.stone = 0;
    world.freeze = 0x101;
    world.target_def.special_flags = 4;
    expect_none(world, choose(world, 3, &world.target));

    arm(world);
    world.slot = 0x100;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.slot = 0x101;
    world.slot_weapon[0].flags = k_to_air;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.slot = 0;
    expect_none(world, choose(world, 3, &world.target));
    world.slot_weapon[0].flags = 0;
    world.target.flags = k_alive | 2u;
    world.slot_weapon[0].flags = k_no_air;
    expect_none(world, choose(world, 3, &world.target));
    world.target.flags = k_alive | 3u;
    world.slot_weapon[0].flags = k_to_air;
    expect_none(world, choose(world, 3, &world.target));
    world.target.flags = k_alive | 2u;
    world.slot_weapon[0].flags = k_to_air;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");

    arm(world);
    world.def.trait_flags = k_fly;
    world.slot = 2;
    world.defined[2].flags = k_dropped;
    expect_script(world, choose(world, 3), "AIRSTRIKE");
    world.defined[2].flags = 0;
    world.def.trait_flags = k_fly | k_hover_attack;
    expect_script(world, choose(world, 3), "AIRTOGROUNDHOVER");
    world.slot_weapon[0].flags = k_to_air;
    world.slot = 0;
    expect_none(world, choose(world, 3));

    arm(world);
    world.game.sea_level = 5;
    world.target_def.extent_or_model = 3 << 16;
    world.target.pos_y = 1 << 16;
    expect_none(world, choose(world, 3, &world.target));
    world.slot_weapon[1].flags = k_water;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.slot_weapon[1].flags = 0;
    world.slot_weapon[0].flags = k_water;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.game.sea_level = 4;
    world.slot_weapon[0].flags = 0;
    expect_script(world, choose(world, 3, &world.target), "ATTACK_CHASE");
    world.def.trait_flags = k_hover;
    world.slot_weapon[0].flags = k_water;
    expect_none(world, choose(world, 3, &world.target));
    world.slot_weapon[0].flags = 0;
    world.slot_weapon[1].flags = k_water;
    expect_none(world, choose(world, 3, &world.target));

    arm(world);
    world.slot = 3;
    oa::test::expect_abort_with("selected_slot", [&] { choose(world, 3, &world.target); });
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/order_choice_test.txt"
};

enum ChooseOrderBuffer : int8_t {
    choose_order_out,
    choose_order_unit,
    choose_order_target,
    choose_order_carrier,
    choose_order_def,
    choose_order_target_def,
    choose_order_seat,
    choose_order_target_seat,
    choose_order_weapons,
    choose_order_behavior,
    choose_order_methods,
    choose_order_assist_page,
    choose_order_assist_byte,
    choose_order_game,
    choose_order_point,
    choose_order_sight,
    choose_order_features,
    choose_order_excluded,
    choose_order_plots
};

struct ChooseOrderCase {
    const char* name{};
    oa::test::Ref out_arg{};
    uint32_t command{};
    oa::test::Ref unit_arg{};
    oa::test::Ref target_arg{};
    oa::test::Ref point_arg{};
    uint32_t skip{};
    uint8_t out_byte{};
    uint16_t unit_type_index{};
    uint32_t unit_motion{};
    oa::test::Ref unit_weapon0{};
    oa::test::Ref unit_weapon1{};
    oa::test::Ref unit_weapon2{};
    int32_t unit_pos_y{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_def{};
    oa::test::Ref unit_seat{};
    uint8_t unit_seat_byte{};
    uint32_t unit_occupy_follow{};
    /// Bit pattern.
    uint32_t unit_build_remaining{};
    uint32_t unit_flags{};
    uint16_t target_type_index{};
    uint32_t target_motion{};
    int32_t target_pos_y{};
    oa::test::Ref target_carrier{};
    oa::test::Ref target_def{};
    oa::test::Ref target_seat{};
    uint8_t target_seat_byte{};
    uint32_t target_occupy_follow{};
    /// Bit pattern.
    uint32_t target_build_remaining{};
    uint32_t target_flags{};
    uint32_t carrier_flags{};
    oa::test::Ref def_no_target{};
    uint32_t def_build_list_b{};
    int32_t def_extent{};
    oa::test::Ref def_weapon_1{};
    oa::test::Ref def_weapon_2{};
    oa::test::Ref def_weapon_3{};
    uint32_t def_trait{};
    uint32_t def_cap{};
    uint32_t def_special{};
    oa::test::Ref target_def_no_target{};
    int32_t target_def_extent{};
    uint32_t target_def_trait{};
    uint32_t target_def_cap{};
    uint32_t target_def_special{};
    uint32_t seat_occupied{};
    uint32_t seat_los_pitch{};
    uint32_t seat_los_rows{};
    uint8_t seat_allied[11]{};
    uint8_t seat_units_live{};
    uint8_t seat_status{};
    uint8_t seat_index{};
    uint32_t target_seat_occupied{};
    uint32_t target_seat_los_pitch{};
    uint32_t target_seat_los_rows{};
    uint8_t target_seat_allied[11]{};
    uint8_t target_seat_units_live{};
    uint8_t target_seat_status{};
    uint8_t target_seat_index{};
    oa::test::Ref weapons_w0_behavior{};
    uint32_t weapons_w0_flags{};
    oa::test::Ref weapons_w1_behavior{};
    uint32_t weapons_w1_flags{};
    oa::test::Ref weapons_w2_behavior{};
    uint32_t weapons_w2_flags{};
    oa::test::Ref weapons_w3_behavior{};
    uint32_t weapons_w3_flags{};
    oa::test::Ref weapons_w4_behavior{};
    uint32_t weapons_w4_flags{};
    oa::test::Ref weapons_w5_behavior{};
    uint32_t weapons_w5_flags{};
    oa::test::Ref behavior_table{};
    uint32_t methods_hold{};
    uint32_t methods_stone{};
    uint32_t methods_freeze{};
    oa::test::Ref assist_page_inner{};
    uint8_t assist_byte_mode{};
    uint8_t game_local_seat{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_feature_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_sight_grid{};
    uint8_t game_sea{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t sight_w0{};
    uint16_t sight_w1{};
    uint16_t sight_w2{};
    uint16_t sight_w3{};
    uint16_t sight_w4{};
    uint16_t sight_w5{};
    uint16_t sight_w6{};
    uint16_t sight_w7{};
    uint32_t features_f0_flags{};
    uint32_t features_f1_flags{};
    uint32_t features_f2_flags{};
    uint32_t features_f3_flags{};
    uint32_t excluded_words[8]{};
    uint16_t plots_c0_feature{};
    uint8_t plots_c0_back_z{};
    uint8_t plots_c0_back_x{};
    uint16_t plots_c0_marks{};
    uint16_t plots_c1_feature{};
    uint8_t plots_c1_back_z{};
    uint8_t plots_c1_back_x{};
    uint16_t plots_c1_marks{};
    uint16_t plots_c2_feature{};
    uint8_t plots_c2_back_z{};
    uint8_t plots_c2_back_x{};
    uint16_t plots_c2_marks{};
    uint16_t plots_c3_feature{};
    uint8_t plots_c3_back_z{};
    uint8_t plots_c3_back_x{};
    uint16_t plots_c3_marks{};
    uint16_t plots_c4_feature{};
    uint8_t plots_c4_back_z{};
    uint8_t plots_c4_back_x{};
    uint16_t plots_c4_marks{};
    uint16_t plots_c5_feature{};
    uint8_t plots_c5_back_z{};
    uint8_t plots_c5_back_x{};
    uint16_t plots_c5_marks{};
    uint16_t plots_c6_feature{};
    uint8_t plots_c6_back_z{};
    uint8_t plots_c6_back_x{};
    uint16_t plots_c6_marks{};
    uint16_t plots_c7_feature{};
    uint8_t plots_c7_back_z{};
    uint8_t plots_c7_back_x{};
    uint16_t plots_c7_marks{};
    oa::test::Ref match{};
    oa::test::Ref assist_root{};
    oa::test::Ref result{};
    /// Index into choose_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChooseOrderCalled : uint8_t {
    choose_order_calls_script,
    choose_order_calls_plot,
    choose_order_calls_resurrect,
    choose_order_calls_animate,
    choose_order_calls_reclaim,
    choose_order_calls_builders,
    choose_order_calls_slot,
    choose_order_calls_engage,
    choose_order_calls_help,
    choose_order_calls_repair,
    choose_order_calls_load,
    choose_order_calls_hold,
    choose_order_calls_stone,
    choose_order_calls_freeze
};

using ChooseOrderCall = oa::test::Call<ChooseOrderCalled, 2>;

inline const auto& choose_order_cases = reference_file.cases<ChooseOrderCase, 109>("choose_order");
inline const auto& choose_order_changes = reference_file.changes<109>("choose_order");
inline const auto& choose_order_calls =
    reference_file.calls<ChooseOrderCalled, 2, 237>("choose_order");

// The cases list the byte the choice stored and every call it made. Map cells
// come from the case itself.

constexpr int k_weapon_stride = 0xd8;
constexpr int k_plot_stride = 14;

struct Replay {
    const ChooseOrderCase* current = nullptr;
    uint32_t cursor = 0;
    const char* asked = nullptr;
    KingdomsGame game{};
    KingdomsUnit unit{};
    KingdomsUnit target{};
    KingdomsUnit carrier{};
    KingdomsUnitDef def{};
    KingdomsUnitDef target_def{};
    KingdomsPlayer seat{};
    KingdomsPlayer target_seat{};
    KingdomsWeapon weapons[6]{};
    uint32_t excluded[8]{};
    uint16_t sight[8]{};
    KingdomsFeature features[4]{};
    MapPlot plots[8]{};
    OrderPoint point{};
    OrderChoiceHooks hooks{};
};

Replay* playing = nullptr;

void require_case(bool ok, const char* what) {
    if (!ok && playing != nullptr && playing->current != nullptr) {
        std::printf("case '%s': %s\n", playing->current->name, what);
        std::fflush(stdout);
    }
    OA_CHECK(ok);
}

oa::kingdoms::oa_ref32 weapon_ref(const oa::test::Ref& ref) {
    if (ref.buffer != choose_order_weapons)
        return 0;
    return static_cast<oa::kingdoms::oa_ref32>(ref.offset / k_weapon_stride + 1);
}

void set_weapon(KingdomsWeapon& weapon, const oa::test::Ref& behavior, uint32_t flags) {
    weapon.behavior = behavior.buffer == choose_order_behavior ? 1 : 0;
    weapon.flags = flags;
}

void set_plot(MapPlot& plot, uint16_t feature, uint8_t back_z, uint8_t back_x, uint16_t marks) {
    plot.feature = feature;
    plot.back_z = back_z;
    plot.back_x = back_x;
    plot.marks = marks;
}

bool plot_matches(const Replay& replay, const MapPlot* plot, const oa::test::Ref& ref) {
    if (plot == nullptr)
        return ref.buffer < 0;
    const int64_t index = static_cast<int64_t>(plot - replay.plots) * k_plot_stride;
    return ref.buffer == choose_order_plots && ref.offset == index;
}

bool cell_matches(const Replay& replay, const ChooseOrderCall& call) {
    const MapPlot* got = oa::kingdoms::sim::map::map_plot_cell_at_world(
        replay.game, std::span<const MapPlot>(replay.plots, 8), replay.point
    );
    const bool point =
        call.arguments[0].buffer == choose_order_point && call.arguments[0].offset == 0;
    return point && plot_matches(replay, got, call.result);
}

const ChooseOrderCall* take(ChooseOrderCalled want) {
    Replay& replay = *playing;
    const ChooseOrderCase& item = *replay.current;
    while (replay.cursor < item.call_count) {
        const ChooseOrderCall& call = choose_order_calls[item.first_call + replay.cursor];
        if (call.called == choose_order_calls_plot) {
            require_case(cell_matches(replay, call), "map cell differs");
            ++replay.cursor;
            continue;
        }
        if (call.called != want) {
            require_case(false, "a call differs");
            ++replay.cursor;
            return &call;
        }
        ++replay.cursor;
        return &call;
    }
    require_case(false, "an unexpected call");
    static const ChooseOrderCall empty{};
    return &empty;
}

void finish_calls() {
    Replay& replay = *playing;
    const ChooseOrderCase& item = *replay.current;
    while (replay.cursor < item.call_count) {
        const ChooseOrderCall& call = choose_order_calls[item.first_call + replay.cursor];
        if (call.called != choose_order_calls_plot)
            break;
        require_case(cell_matches(replay, call), "map cell differs");
        ++replay.cursor;
    }
    require_case(replay.cursor == item.call_count, "calls left");
}

int32_t number_result(const ChooseOrderCall& call) {
    return static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
}

bool same_number(const oa::test::Ref& ref, int32_t value) {
    return ref.buffer < 0 && static_cast<int32_t>(ref.offset) == value;
}

bool unit_arg(const oa::test::Ref& ref, const KingdomsUnit& unit) {
    if (&unit == &playing->unit)
        return ref.buffer == choose_order_unit && ref.offset == 0;
    if (&unit == &playing->target)
        return ref.buffer == choose_order_target && ref.offset == 0;
    return false;
}

bool weapon_arg(const oa::test::Ref& ref, const KingdomsWeapon& weapon) {
    if (ref.buffer != choose_order_weapons)
        return false;
    const int64_t index = ref.offset / k_weapon_stride;
    return index >= 0 && index < 6 && &weapon == &playing->weapons[index];
}

uint8_t recorded_script(void*, const char* name) {
    const ChooseOrderCall* call = take(choose_order_calls_script);
    require_case(call->argument_count == 2, "script arguments");
    playing->asked = name;
    return 0x2a;
}

uint32_t recorded_gate(ChooseOrderCalled want, const MapPlot* plot) {
    const ChooseOrderCall* call = take(want);
    require_case(call->argument_count == 1, "gate arguments");
    require_case(plot_matches(*playing, plot, call->arguments[0]), "gate cell");
    return static_cast<uint32_t>(call->result.offset);
}

uint32_t recorded_resurrect(void*, const MapPlot* plot) {
    return recorded_gate(choose_order_calls_resurrect, plot);
}

uint32_t recorded_animate(void*, const MapPlot* plot) {
    return recorded_gate(choose_order_calls_animate, plot);
}

uint32_t recorded_reclaim(void*, const MapPlot* plot) {
    return recorded_gate(choose_order_calls_reclaim, plot);
}

const KingdomsUnitDef* recorded_definition(void*, const KingdomsUnit& unit) {
    if (&unit == &playing->unit)
        return &playing->def;
    if (&unit == &playing->target)
        return &playing->target_def;
    return nullptr;
}

KingdomsPlayer* recorded_seat(void*, const KingdomsUnit& unit) {
    if (&unit == &playing->unit)
        return &playing->seat;
    if (&unit == &playing->target)
        return &playing->target_seat;
    return nullptr;
}

const KingdomsWeapon* recorded_weapon(void*, oa::kingdoms::oa_ref32 ref) {
    if (ref >= 1 && ref <= 6)
        return &playing->weapons[ref - 1];
    return nullptr;
}

const uint32_t* recorded_excluded(void*, const KingdomsUnitDef&) {
    return playing->excluded;
}

uint32_t recorded_slot(void*, const KingdomsUnit& unit) {
    const ChooseOrderCall* call = take(choose_order_calls_slot);
    require_case(call->argument_count == 1 && unit_arg(call->arguments[0], unit), "slot arguments");
    return static_cast<uint32_t>(call->result.offset);
}

int32_t recorded_engages(void*, const KingdomsWeapon& weapon, const KingdomsUnit& target) {
    const ChooseOrderCall* call = take(choose_order_calls_engage);
    require_case(
        call->argument_count == 2 && weapon_arg(call->arguments[0], weapon) &&
            unit_arg(call->arguments[1], target),
        "engage arguments"
    );
    return number_result(*call);
}

uint32_t recorded_behavior(ChooseOrderCalled want, oa::kingdoms::oa_ref32 behavior) {
    const ChooseOrderCall* call = take(want);
    require_case(
        call->argument_count == 1 && call->arguments[0].buffer == choose_order_behavior &&
            behavior == 1,
        "behavior arguments"
    );
    return static_cast<uint32_t>(call->result.offset);
}

uint32_t recorded_hold(void*, oa::kingdoms::oa_ref32 behavior) {
    return recorded_behavior(choose_order_calls_hold, behavior);
}

uint32_t recorded_stone(void*, oa::kingdoms::oa_ref32 behavior) {
    return recorded_behavior(choose_order_calls_stone, behavior);
}

uint32_t recorded_freeze(void*, oa::kingdoms::oa_ref32 behavior) {
    return recorded_behavior(choose_order_calls_freeze, behavior);
}

int32_t
recorded_pair(ChooseOrderCalled want, const KingdomsUnit& orderer, const KingdomsUnit& target) {
    const ChooseOrderCall* call = take(want);
    require_case(
        call->argument_count == 2 && unit_arg(call->arguments[0], orderer) &&
            unit_arg(call->arguments[1], target),
        "pair arguments"
    );
    return number_result(*call);
}

int32_t recorded_help(void*, const KingdomsUnit& orderer, const KingdomsUnit& target) {
    return recorded_pair(choose_order_calls_help, orderer, target);
}

int32_t recorded_repair(void*, const KingdomsUnit& orderer, const KingdomsUnit& target) {
    return recorded_pair(choose_order_calls_repair, orderer, target);
}

int32_t recorded_load(void*, const KingdomsUnit& orderer, const KingdomsUnit& target) {
    return recorded_pair(choose_order_calls_load, orderer, target);
}

int32_t recorded_builders(void*, int32_t mode) {
    const ChooseOrderCall* call = take(choose_order_calls_builders);
    require_case(
        call->argument_count == 1 && same_number(call->arguments[0], mode), "builder arguments"
    );
    return number_result(*call);
}

const KingdomsUnit* recorded_unit(void*, oa::kingdoms::oa_ref32 ref) {
    if (ref == 1)
        return &playing->carrier;
    return nullptr;
}

void copy_seat(
    KingdomsPlayer& seat,
    uint32_t occupied,
    uint32_t pitch,
    uint32_t rows,
    const uint8_t allied[11],
    uint8_t live,
    uint8_t status,
    uint8_t index
) {
    seat.occupied = occupied;
    seat.los_pitch = pitch;
    seat.los_rows = rows;
    seat.units_live = live;
    seat.status = status;
    seat.index = index;
    for (int entry = 0; entry < 11; ++entry) {
        seat.allied[entry] = allied[entry];
        seat.block_after_allied[entry] = allied[entry];
    }
}

void fill_replay(Replay& replay, const ChooseOrderCase& item) {
    replay.unit.flags = item.unit_flags;
    replay.unit.motion = item.unit_motion;
    replay.unit.type_index = item.unit_type_index;
    replay.unit.pos_y = item.unit_pos_y;
    replay.unit.carrier = item.unit_carrier.buffer == choose_order_carrier ? 1 : 0;
    replay.unit.seat_byte = item.unit_seat_byte;
    replay.unit.occupy_follow = item.unit_occupy_follow;
    replay.unit.build_remaining = std::bit_cast<float>(item.unit_build_remaining);
    replay.unit.weapons[0].weapon = weapon_ref(item.unit_weapon0);
    replay.unit.weapons[1].weapon = weapon_ref(item.unit_weapon1);
    replay.unit.weapons[2].weapon = weapon_ref(item.unit_weapon2);

    replay.target.flags = item.target_flags;
    replay.target.motion = item.target_motion;
    replay.target.type_index = item.target_type_index;
    replay.target.pos_y = item.target_pos_y;
    replay.target.carrier = item.target_carrier.buffer == choose_order_carrier ? 1 : 0;
    replay.target.seat_byte = item.target_seat_byte;
    replay.target.occupy_follow = item.target_occupy_follow;
    replay.target.build_remaining = std::bit_cast<float>(item.target_build_remaining);

    replay.carrier.flags = item.carrier_flags;

    replay.def.weapon_1 = weapon_ref(item.def_weapon_1);
    replay.def.weapon_2 = weapon_ref(item.def_weapon_2);
    replay.def.weapon_3 = weapon_ref(item.def_weapon_3);
    replay.def.trait_flags = item.def_trait;
    replay.def.capability_flags = item.def_cap;
    replay.def.special_flags = item.def_special;
    replay.def.extent_or_model = item.def_extent;
    replay.def.build_list_b = item.def_build_list_b;

    replay.target_def.trait_flags = item.target_def_trait;
    replay.target_def.capability_flags = item.target_def_cap;
    replay.target_def.special_flags = item.target_def_special;
    replay.target_def.extent_or_model = item.target_def_extent;

    set_weapon(replay.weapons[0], item.weapons_w0_behavior, item.weapons_w0_flags);
    set_weapon(replay.weapons[1], item.weapons_w1_behavior, item.weapons_w1_flags);
    set_weapon(replay.weapons[2], item.weapons_w2_behavior, item.weapons_w2_flags);
    set_weapon(replay.weapons[3], item.weapons_w3_behavior, item.weapons_w3_flags);
    set_weapon(replay.weapons[4], item.weapons_w4_behavior, item.weapons_w4_flags);
    set_weapon(replay.weapons[5], item.weapons_w5_behavior, item.weapons_w5_flags);

    copy_seat(
        replay.seat,
        item.seat_occupied,
        item.seat_los_pitch,
        item.seat_los_rows,
        item.seat_allied,
        item.seat_units_live,
        item.seat_status,
        item.seat_index
    );
    copy_seat(
        replay.target_seat,
        item.target_seat_occupied,
        item.target_seat_los_pitch,
        item.target_seat_los_rows,
        item.target_seat_allied,
        item.target_seat_units_live,
        item.target_seat_status,
        item.target_seat_index
    );

    replay.game.local_seat = item.game_local_seat;
    replay.game.periodic_seat = item.game_periodic;
    replay.game.map_tiles_x = item.game_tiles_x;
    replay.game.map_tiles_y = item.game_tiles_y;
    replay.game.feature_def_count = item.game_feature_count;
    replay.game.sea_level = item.game_sea;
    replay.point = OrderPoint{item.point_x, item.point_y, item.point_z};

    replay.sight[0] = item.sight_w0;
    replay.sight[1] = item.sight_w1;
    replay.sight[2] = item.sight_w2;
    replay.sight[3] = item.sight_w3;
    replay.sight[4] = item.sight_w4;
    replay.sight[5] = item.sight_w5;
    replay.sight[6] = item.sight_w6;
    replay.sight[7] = item.sight_w7;
    replay.features[0].flags = item.features_f0_flags;
    replay.features[1].flags = item.features_f1_flags;
    replay.features[2].flags = item.features_f2_flags;
    replay.features[3].flags = item.features_f3_flags;
    for (int word = 0; word < 8; ++word)
        replay.excluded[word] = item.excluded_words[word];

    set_plot(
        replay.plots[0],
        item.plots_c0_feature,
        item.plots_c0_back_z,
        item.plots_c0_back_x,
        item.plots_c0_marks
    );
    set_plot(
        replay.plots[1],
        item.plots_c1_feature,
        item.plots_c1_back_z,
        item.plots_c1_back_x,
        item.plots_c1_marks
    );
    set_plot(
        replay.plots[2],
        item.plots_c2_feature,
        item.plots_c2_back_z,
        item.plots_c2_back_x,
        item.plots_c2_marks
    );
    set_plot(
        replay.plots[3],
        item.plots_c3_feature,
        item.plots_c3_back_z,
        item.plots_c3_back_x,
        item.plots_c3_marks
    );
    set_plot(
        replay.plots[4],
        item.plots_c4_feature,
        item.plots_c4_back_z,
        item.plots_c4_back_x,
        item.plots_c4_marks
    );
    set_plot(
        replay.plots[5],
        item.plots_c5_feature,
        item.plots_c5_back_z,
        item.plots_c5_back_x,
        item.plots_c5_marks
    );
    set_plot(
        replay.plots[6],
        item.plots_c6_feature,
        item.plots_c6_back_z,
        item.plots_c6_back_x,
        item.plots_c6_marks
    );
    set_plot(
        replay.plots[7],
        item.plots_c7_feature,
        item.plots_c7_back_z,
        item.plots_c7_back_x,
        item.plots_c7_marks
    );
}

void bind_replay(Replay& replay) {
    replay.hooks.context = &replay;
    replay.hooks.script_index = recorded_script;
    replay.hooks.feature_can_resurrect = recorded_resurrect;
    replay.hooks.feature_can_animate = recorded_animate;
    replay.hooks.feature_can_reclaim = recorded_reclaim;
    replay.hooks.definition_of = recorded_definition;
    replay.hooks.seat_of = recorded_seat;
    replay.hooks.weapon_of = recorded_weapon;
    replay.hooks.excluded_types = recorded_excluded;
    replay.hooks.selected_slot = recorded_slot;
    replay.hooks.weapon_engages = recorded_engages;
    replay.hooks.behavior_hold = recorded_hold;
    replay.hooks.behavior_stone = recorded_stone;
    replay.hooks.behavior_freeze = recorded_freeze;
    replay.hooks.can_help_build = recorded_help;
    replay.hooks.can_repair = recorded_repair;
    replay.hooks.can_load = recorded_load;
    replay.hooks.local_builders = recorded_builders;
    replay.hooks.unit_at = recorded_unit;
}

uint8_t changed_byte(const ChooseOrderCase& item) {
    require_case(item.change_count == 1, "one stored byte");
    const oa::test::Change& change = choose_order_changes[item.first_change];
    require_case(change.buffer == choose_order_out && change.offset == 0, "stored byte");
    return change.value;
}

void check_asked(const ChooseOrderCase& item, uint8_t got) {
    const uint8_t expect = changed_byte(item);
    if (got != expect)
        std::printf("case '%s': byte %u\n", item.name, got);
    OA_CHECK(got == expect);
    const bool none = std::string_view(item.name).starts_with("nothing:");
    if (none) {
        if (playing->asked != nullptr)
            std::printf("case '%s': asked %s\n", item.name, playing->asked);
        OA_CHECK(playing->asked == nullptr);
        return;
    }
    const bool named = playing->asked != nullptr && std::string_view(playing->asked) == item.name;
    if (!named)
        std::printf(
            "case '%s': asked %s\n",
            item.name,
            playing->asked == nullptr ? "(none)" : playing->asked
        );
    OA_CHECK(named);
}

void check_recorded() {
    static Replay replay;
    constexpr auto case_count = sizeof(choose_order_cases) / sizeof(choose_order_cases[0]);
    OA_CHECK(case_count >= 35);
    for (const ChooseOrderCase& item : choose_order_cases) {
        replay = Replay{};
        playing = &replay;
        fill_replay(replay, item);
        bind_replay(replay);
        replay.current = &item;
        KingdomsUnit* target = item.target_arg.buffer < 0 ? nullptr : &replay.target;
        const OrderPoint* point = item.point_arg.buffer < 0 ? nullptr : &replay.point;
        const OrderChoiceView view{
            replay.sight, replay.features, std::span<const MapPlot>(replay.plots, 8)
        };
        const uint8_t got = sim_choose_order_script(
            replay.hooks,
            replay.game,
            view,
            item.assist_byte_mode,
            item.command,
            replay.unit,
            target,
            point,
            item.skip
        );
        finish_calls();
        check_asked(item, got);
    }
    playing = nullptr;
}

/// Ground Units Guard Aircraft: a move or a click on a friendly flyer moves a unit on foot there
/// instead of guarding the flyer. The Guard command guards it, and other units are guarded as before.
void check_moves_to_flyers() {
    World& world = fresh();
    ally(world);
    world.unit.motion = 1;
    oa::data::match_rules::MatchRules rules{};
    world.hooks.rules.match = &rules;
    world.def.capability_flags = OA_KINGDOMS_CAP_CAN_GUARD | OA_KINGDOMS_CAP_CAN_MOVE;
    constexpr uint32_t click = 1, move = 2, guard = 7;
    for (const bool on : {false, true}) {
        rules.orders.ground_guards_aircraft.enabled = on;
        const char* over_flyer = on ? "MOVE_GROUND" : "FOLLOW_GROUND";
        world.target_def.trait_flags = k_fly;
        expect_script(world, choose(world, click, &world.target), over_flyer);
        expect_script(world, choose(world, move, &world.target), over_flyer);
        expect_script(world, choose(world, guard, &world.target), "FOLLOW_GROUND");
        world.target_def.trait_flags = 0;
        expect_script(world, choose(world, move, &world.target), "FOLLOW_GROUND");
    }
    world.hooks.rules = {};
}

} // namespace

int main() {
    check_moves_to_flyers();
    check_recorded();
    check_orders();
    check_relation();
    check_pickup_and_assist();
    check_sight_and_features();
    check_suppress();
    check_attack();
    return oa::test::check_exit_status();
}
