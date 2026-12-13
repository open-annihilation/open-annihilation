// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The script chosen for an order.

#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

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
using oa::kingdoms::sim::orders::order_choice_not_implemented;
using oa::kingdoms::sim::orders::sim_choose_order_script;
using oa::kingdoms::sim::orders::unit_occupy_follow;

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
    const MapPlot* plot{};
    const char* asked{};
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

const MapPlot* plot_at(void* context, const OrderPoint&) {
    return self(context)->plot;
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
    world.hooks.plot_at = plot_at;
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
    const OrderChoiceView view{world.sight, features};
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
    world.plots[0].marks = static_cast<uint16_t>(0x20u << 8);
    world.plot = &world.plots[0];
    const OrderPoint point{};
    expect_script(world, choose(world, 1, &world.target, &point), "MOVE_GROUND");
    world.plots[0].marks = 0;
    expect_script(world, choose(world, 1, &world.target, &point), "FOLLOW_GROUND");
    world.plots[0].marks = static_cast<uint16_t>(0x1u << 8);
    expect_script(world, choose(world, 1, &world.target, &point), "FOLLOW_GROUND");

    world.seat.allied[1] = 0;
    expect_script(world, choose(world, 1, &world.target), "MOVE_GROUND");
    world.seat.allied[1] = 1;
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
    unit_occupy_follow(world.target) = 1;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    unit_occupy_follow(world.target) = 0;
    world.target.carrier = 9;
    world.carrier.flags = 0;
    expect_script(world, choose(world, 1, &world.target, nullptr, 0, 1), "MOVE_GROUND");
    world.carrier.flags = k_airbase;
    expect_none(world, choose(world, 1, &world.target, nullptr, 0, 1));
    world.target.carrier = 0;
    expect_none(world, choose(world, 1, &world.target, nullptr, 0, 1));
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
    world.plots[0].feature = 1;
    world.features[1].flags = k_blocking | k_decays;
    world.plot = &world.plots[0];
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
    world.plots[1].feature = 2;
    world.features[2].flags = k_blocking | k_decays;
    world.plot = &world.plots[4];
    expect_script(world, choose(world, 3, nullptr, &point), "SUPPRESS");
    world.plots[1].feature = 0xfffa;
    expect_none(world, choose(world, 3, nullptr, &point));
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

#ifndef _WIN32
    arm(world);
    world.slot = 3;
    int pipe_fds[2] = {};
    OA_CHECK(pipe(pipe_fds) == 0);
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        close(pipe_fds[0]);
        dup2(pipe_fds[1], STDERR_FILENO);
        choose(world, 3, &world.target);
        _exit(0);
    }
    if (child > 0) {
        close(pipe_fds[1]);
        char text[128] = {};
        const ssize_t got = read(pipe_fds[0], text, sizeof(text) - 1);
        close(pipe_fds[0]);
        int status = 0;
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        OA_CHECK(got > 0 && std::string_view(text).find("selected_slot") != std::string_view::npos);
    }
#endif
}

} // namespace

int main() {
    OA_CHECK(order_choice_not_implemented.empty());
    check_orders();
    check_relation();
    check_pickup_and_assist();
    check_sight_and_features();
    check_suppress();
    check_attack();
    return oa::test::check_exit_status();
}
