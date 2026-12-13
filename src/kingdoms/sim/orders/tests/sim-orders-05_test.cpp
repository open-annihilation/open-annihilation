// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad, rolling its budgets, and ticking one builder.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::orders::BuildSite;
using oa::kingdoms::sim::orders::BuildSiteSpan;
using oa::kingdoms::sim::orders::BuildSiteTables;
using oa::kingdoms::sim::orders::BuilderSquad;
using oa::kingdoms::sim::orders::BuilderState;
using oa::kingdoms::sim::orders::BuilderTickHooks;
using oa::kingdoms::sim::orders::MotionSiteLists;
using oa::kingdoms::sim::orders::SortedInsert;
using oa::kingdoms::sim::orders::SquadGroup;
using oa::kingdoms::sim::orders::SquadHelper;
using oa::kingdoms::sim::orders::sim_claim_alt_build_site;
using oa::kingdoms::sim::orders::sim_claim_build_site;
using oa::kingdoms::sim::orders::sim_gather_build_candidates;
using oa::kingdoms::sim::orders::sim_init_builder_squad;
using oa::kingdoms::sim::orders::sim_load_build_site;
using oa::kingdoms::sim::orders::sim_nearest_squad_slot;
using oa::kingdoms::sim::orders::sim_nearest_under_quota_cat2;
using oa::kingdoms::sim::orders::sim_nearest_under_quota_cat4;
using oa::kingdoms::sim::orders::sim_roll_cat4_budget;
using oa::kingdoms::sim::orders::sim_roll_cat5_budget;
using oa::kingdoms::sim::orders::sim_roll_cat6_budget;
using oa::kingdoms::sim::orders::sim_squad_anchor_position;
using oa::kingdoms::sim::orders::sim_stage_squad_units;
using oa::kingdoms::sim::orders::sim_take_squad_units;
using oa::kingdoms::sim::orders::sim_tick_builder;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_ready = 0x20u;
constexpr uint32_t k_structure = 0x02000000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr int32_t k_slots = 21;

struct Placed {
    BuilderState state{};
    BuilderSquad builder{};
    KingdomsUnit* storage[8]{};
    int32_t at[3]{};
    uint8_t anchor_byte = 1;
};

struct World {
    BuilderTickHooks hooks{};
    KingdomsUnitDef definition{};
    KingdomsPlayer player{};
    SquadGroup group{};
    Placed placed[k_slots]{};
    int32_t point[3]{};
    int32_t radius_value = 0;
    uint8_t radius_byte = 1;
    uint8_t inside_byte = 1;
    int32_t build_count = 0;
    int32_t seek_count = 0;
    int32_t issue_count = 0;
    int32_t gate_count = 0;
    int32_t drop_count = 0;
    int32_t drop_which = -1;
    int32_t assign_count = 0;
    int32_t assign_slots[8]{};
    KingdomsUnit* assign_units[8]{};
    int32_t mark_byte = 0;
    int32_t mark_calls = 0;
    int32_t spacing = 5;
    int32_t inserted = 0;
    uint8_t insert_seat = 0xff;
    int32_t insert_spacing = -1;
    int32_t insert_zero = -1;
    uint8_t insert_mark = 0;
    const int32_t* insert_position = nullptr;
    KingdomsUnit* accepted[4]{};
    int32_t accepted_count = 0;
    MotionSiteLists lists{};
    const MotionSiteLists* lists_out = nullptr;
    const void* primary_ptrs[4]{};
    const void* alt_ptrs[4]{};
    int32_t opened = 0;
    int32_t high_slot = 0;
    int32_t order_slot = 0;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

const KingdomsUnitDef* def_of(void*, const KingdomsUnit&) {
    return &active->definition;
}

uint8_t anchor_of(void*, SquadHelper& squad, int32_t position[3]) {
    const int32_t index = squad.squad == nullptr ? 0 : squad.squad->index;
    const Placed& placed = active->placed[index];
    position[0] = placed.at[0];
    position[1] = placed.at[1];
    position[2] = placed.at[2];
    return placed.anchor_byte;
}

uint8_t radius_of(void*, SquadHelper&, int32_t, int32_t* out) {
    *out = active->radius_value;
    return active->radius_byte;
}

int32_t spacing_of(void*, int32_t) {
    return active->spacing;
}

int32_t builds_of(void*, uint8_t) {
    return active->build_count;
}

uint8_t inside_of(void*, uint8_t, const int32_t*, int32_t) {
    return active->inside_byte;
}

uint8_t mark_of(void*, const KingdomsUnit&) {
    ++active->mark_calls;
    return static_cast<uint8_t>(active->mark_byte);
}

void drop_of(void*, KingdomsUnit&, int32_t which) {
    ++active->drop_count;
    active->drop_which = which;
}

int32_t* dword_of(void*, SquadHelper& squad, int32_t) {
    return &oa::kingdoms::sim::orders::builder_state(squad).site_id;
}

void issue_of(void*, BuilderSquad&, KingdomsUnit&, uint8_t) {
    ++active->issue_count;
}

void seek_of(void*, BuilderSquad&, KingdomsUnit&, uint8_t) {
    ++active->seek_count;
}

void gate_of(void*, BuilderSquad&, KingdomsUnit&) {
    ++active->gate_count;
}

int32_t open_of(void*, const SquadGroup&) {
    return active->opened;
}

int32_t high_of(void*, const SquadGroup&) {
    return active->high_slot;
}

int32_t order_of(void*, const SquadGroup&) {
    return active->order_slot;
}

const MotionSiteLists* motion_of(void*, const KingdomsUnit&) {
    return active->lists_out;
}

void assign_of(void*, KingdomsUnit& unit, int32_t slot) {
    if (active->assign_count < 8) {
        active->assign_units[active->assign_count] = &unit;
        active->assign_slots[active->assign_count] = slot;
    }
    ++active->assign_count;
}

void insert_of(
    void*, uint8_t seat, const int32_t position[3], int32_t spacing, int32_t zero, SortedInsert& out
) {
    active->insert_seat = seat;
    active->insert_position = position;
    active->insert_spacing = spacing;
    active->insert_zero = zero;
    active->insert_mark = out.mark;
    out.begin = active->accepted;
    out.end = active->accepted + active->accepted_count;
    out.cap = out.end;
}

void bind(World& world) {
    active = &world;
    world.hooks.squad.context = &world;
    world.hooks.squad.unit_definition = def_of;
    world.hooks.squad.assign_squad = assign_of;
    world.hooks.squad_anchor = anchor_of;
    world.hooks.build_search_radius = radius_of;
    world.hooks.build_spacing_scaled = spacing_of;
    world.hooks.player_build_count = builds_of;
    world.hooks.unit_inside_radius = inside_of;
    world.hooks.named_record_mark = mark_of;
    world.hooks.drop_order_pieces = drop_of;
    world.hooks.order_dword_slot = dword_of;
    world.hooks.issue_building_build = issue_of;
    world.hooks.seek_build_site = seek_of;
    world.hooks.gate_building_build = gate_of;
    world.hooks.open_builder_slot = open_of;
    world.hooks.find_empty_high_slot = high_of;
    world.hooks.find_empty_order_slot = order_of;
    world.hooks.motion_site_lists = motion_of;
    world.hooks.insert_sorted = insert_of;
    for (int32_t slot = 0; slot < k_slots; ++slot) {
        Placed& placed = world.placed[slot];
        placed.state.squad.player = &world.player;
        placed.state.squad.index = slot;
        placed.builder.helper.group = &world.group;
        placed.builder.helper.squad = &placed.state.squad;
        world.group.slots[slot] = &placed.builder.helper;
        placed.anchor_byte = 1;
    }
}

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive | k_ready;
    unit.health = 3;
    unit.motion = 1;
    return unit;
}

void qualify(KingdomsPlayer& seat, uint16_t limit) {
    seat.occupied = 1;
    seat.status = 1;
    seat.index = 9;
    seat.unit_limit = limit;
}

BuildSite site_at(uint8_t live, int16_t cell_x, int16_t cell_z) {
    BuildSite site{};
    site.live = live;
    const uint32_t packed = static_cast<uint16_t>(cell_x) |
                            (static_cast<uint32_t>(static_cast<uint16_t>(cell_z)) << 16);
    std::memcpy(site.cell, &packed, sizeof packed);
    return site;
}

void check_sites() {
    OA_CHECK(sizeof(BuildSite) == 101);
    Placed& self = active->placed[1];
    BuildSite primary[2] = {site_at(1, 1, 2), site_at(0, 3, 4)};
    BuildSite alternate[3] = {site_at(1, -1, 0), site_at(1, 5, 6), site_at(0, 7, 8)};
    const BuildSiteSpan primary_span{primary, primary + 2};
    const BuildSiteSpan alt_span{alternate, alternate + 3};
    const BuildSiteTables tables{primary_span, alt_span};
    const int32_t kept = self.state.site_id;
    OA_CHECK(sim_claim_build_site(self.builder, primary_span, -1) == 0);
    OA_CHECK(self.state.site_id == kept);
    OA_CHECK(sim_claim_build_site(self.builder, primary_span, 2) == 0);
    OA_CHECK(sim_claim_build_site(self.builder, primary_span, 1) == 0);
    OA_CHECK(self.state.site_id == kept);
    const BuildSiteSpan empty{};
    OA_CHECK(sim_claim_build_site(self.builder, empty, 0) == 0);
    OA_CHECK(sim_claim_build_site(self.builder, primary_span, 0) == 1);
    OA_CHECK(self.state.site_id == 1);
    OA_CHECK(sim_claim_alt_build_site(self.builder, alt_span, 0) == 1);
    OA_CHECK(self.state.site_id == -1);
    OA_CHECK(sim_claim_alt_build_site(self.builder, alt_span, 2) == 0);
    OA_CHECK(sim_claim_alt_build_site(self.builder, alt_span, 1) == 1);
    OA_CHECK(self.state.site_id == -2);

    self.state.site_id = 0;
    int32_t cell = 99;
    OA_CHECK(sim_load_build_site(self.builder, tables, &cell) == 0);
    OA_CHECK(cell == 99);
    self.state.site_id = 1;
    OA_CHECK(sim_load_build_site(self.builder, tables, &cell) == 1);
    OA_CHECK(cell == 0x00020001);
    self.state.site_id = 2;
    OA_CHECK(sim_load_build_site(self.builder, tables, &cell) == 0);
    self.state.site_id = -1;
    OA_CHECK(sim_load_build_site(self.builder, tables, &cell) == 1);
    OA_CHECK(static_cast<int16_t>(cell) == -1);

    self.state.site_id = 1;
    int32_t position[3] = {7, 8, 9};
    OA_CHECK(sim_squad_anchor_position(self.builder, position, tables, active->hooks.squad) == 1);
    OA_CHECK(position[0] == 1572864);
    OA_CHECK(position[1] == 8);
    OA_CHECK(position[2] == 2621440);
    self.state.site_id = -1;
    OA_CHECK(sim_squad_anchor_position(self.builder, position, tables, active->hooks.squad) == 1);
    OA_CHECK(position[0] == -524288);

    self.state.site_id = 0;
    KingdomsUnit unit = living();
    unit.pos_x = 0x00050000;
    unit.pos_z = 0x00030000;
    self.storage[0] = &unit;
    self.state.squad.units.units = self.storage;
    self.state.squad.units.count = 1;
    position[0] = 1;
    position[1] = 2;
    position[2] = 3;
    OA_CHECK(sim_squad_anchor_position(self.builder, position, tables, active->hooks.squad) == 1);
    OA_CHECK(position[0] == 0x00050000);
    OA_CHECK(position[2] == 0x00030000);
    self.state.squad.units.count = 0;
}

void roll_cat4(uint32_t seed, int32_t quota, uint16_t limit, bool occupy) {
    Placed& self = active->placed[1];
    self.state.quota_cat4 = quota;
    self.state.budget_cat4 = 0;
    self.state.squad.player = &active->player;
    active->player = {};
    active->player.index = 0;
    for (int32_t seat = 0; seat < 10; ++seat) {
        game->players[seat] = {};
    }
    if (occupy) {
        qualify(game->players[9], limit);
    }
    game->players[0].occupied = 1;
    game->players[0].status = 4;
    game->players[0].index = 0;
    game->players[0].unit_limit = 500;
    uint32_t state = seed;
    sim_roll_cat4_budget(self.builder, *game, state);
}

void check_budgets() {
    roll_cat4(1, 2, 0, false);
    OA_CHECK(active->placed[1].state.budget_cat4 == -15);
    roll_cat4(1, 5, 0, false);
    OA_CHECK(active->placed[1].state.budget_cat4 == -20);
    roll_cat4(1, 2, 50, true);
    OA_CHECK(active->placed[1].state.budget_cat4 == -25);
    roll_cat4(1, 2, 70, true);
    OA_CHECK(active->placed[1].state.budget_cat4 == -50);
    roll_cat4(1, 2, 100, true);
    OA_CHECK(active->placed[1].state.budget_cat4 == 49);
    roll_cat4(37, 2, 200, true);
    OA_CHECK(active->placed[1].state.budget_cat4 == 47);
    roll_cat4(19, 2, 100, true);
    OA_CHECK(active->placed[1].state.budget_cat4 == -47);
    game->players[9].status = 4;
    game->players[9].unit_limit = 400;
    {
        uint32_t state = 1;
        active->placed[1].state.quota_cat4 = 2;
        sim_roll_cat4_budget(active->placed[1].builder, *game, state);
    }
    OA_CHECK(active->placed[1].state.budget_cat4 == -15);

    Placed& self = active->placed[1];
    uint32_t state = 1;
    self.state.quota_cat5 = 2;
    sim_roll_cat5_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat5 == -15);
    state = 1;
    self.state.quota_cat5 = 5;
    sim_roll_cat5_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat5 == -30);
    state = 2;
    self.state.quota_cat5 = 2;
    sim_roll_cat5_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat5 == 4);
    state = 97;
    self.state.quota_cat5 = 2;
    sim_roll_cat5_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat5 == -2);

    state = 1;
    self.state.quota_cat6 = 2;
    sim_roll_cat6_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat6 == -3);
    state = 1;
    self.state.quota_cat6 = 5;
    sim_roll_cat6_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat6 == -6);
    state = 5;
    self.state.quota_cat6 = 2;
    sim_roll_cat6_budget(self.builder, state);
    OA_CHECK(self.state.budget_cat6 == 4);
}

void check_init(
    int32_t mode, int32_t q2, int32_t q4, int32_t q5, int32_t q6, int32_t b4, int32_t b5, int32_t b6
) {
    Placed fresh{};
    fresh.state.mode = mode;
    fresh.state.squad.player = &active->player;
    active->player = {};
    for (int32_t seat = 0; seat < 10; ++seat) {
        game->players[seat].occupied = 0;
    }
    uint32_t state = 1;
    BuilderSquad& built =
        sim_init_builder_squad(fresh.builder, active->group, fresh.state, *game, state);
    OA_CHECK(&built == &fresh.builder);
    OA_CHECK(fresh.builder.next_wake == 0);
    OA_CHECK(fresh.builder.helper.group == &active->group);
    OA_CHECK(fresh.builder.helper.squad == &fresh.state.squad);
    OA_CHECK(fresh.state.quota_cat2 == q2);
    OA_CHECK(fresh.state.quota_cat4 == q4);
    OA_CHECK(fresh.state.quota_cat5 == q5);
    OA_CHECK(fresh.state.quota_cat6 == q6);
    OA_CHECK(fresh.state.budget_cat4 == b4);
    OA_CHECK(fresh.state.budget_cat5 == b5);
    OA_CHECK(fresh.state.budget_cat6 == b6);
}

void check_nearest() {
    for (int32_t slot = 1; slot <= 20; ++slot) {
        active->placed[slot].state.squad.units.count = 0;
        active->placed[slot].anchor_byte = 1;
    }
    KingdomsUnit near = living();
    KingdomsUnit far = living();
    active->placed[1].storage[0] = &far;
    active->placed[1].state.squad.units.units = active->placed[1].storage;
    active->placed[1].state.squad.units.count = 1;
    active->placed[1].at[0] = 131072;
    active->placed[20].storage[0] = &near;
    active->placed[20].state.squad.units.units = active->placed[20].storage;
    active->placed[20].state.squad.units.count = 1;
    active->placed[20].at[0] = 65536;
    int32_t point[3] = {};
    OA_CHECK(sim_nearest_squad_slot(active->group, point, 0, active->hooks) == 20);
    OA_CHECK(sim_nearest_squad_slot(active->group, point, 1, active->hooks) == 0);
    active->placed[1].at[0] = 65537;
    active->placed[2].storage[0] = &near;
    active->placed[2].state.squad.units.units = active->placed[2].storage;
    active->placed[2].state.squad.units.count = 1;
    active->placed[2].at[0] = 65536;
    active->placed[20].state.squad.units.count = 0;
    OA_CHECK(sim_nearest_squad_slot(active->group, point, 0, active->hooks) == 1);
    active->placed[1].anchor_byte = 0;
    OA_CHECK(sim_nearest_squad_slot(active->group, point, 0, active->hooks) == 2);
}

void check_under() {
    for (int32_t slot = 1; slot <= 20; ++slot) {
        active->placed[slot].state.squad.units.count = 0;
        active->placed[slot].at[0] = 0;
        active->placed[slot].anchor_byte = 1;
    }
    active->definition = {};
    active->definition.max_damage = 0;
    KingdomsUnit armed = living();
    armed.flags = k_alive | k_ready | k_armed;
    armed.motion = 0;
    armed.build_remaining = 0.f;
    active->placed[1].at[0] = 0;
    active->placed[2].storage[0] = &armed;
    active->placed[2].state.squad.units.units = active->placed[2].storage;
    active->placed[2].state.squad.units.count = 1;
    active->placed[2].at[0] = 65536;
    active->placed[2].state.quota_cat2 = 5;
    active->placed[2].state.quota_cat4 = 1;
    active->placed[3].storage[0] = &armed;
    active->placed[3].state.squad.units.units = active->placed[3].storage;
    active->placed[3].state.squad.units.count = 1;
    active->placed[3].at[0] = 131072;
    active->placed[3].state.quota_cat4 = 2;
    active->placed[3].state.quota_cat2 = 0;
    OA_CHECK(sim_nearest_under_quota_cat4(active->placed[1].builder, active->hooks) == 3);
    OA_CHECK(sim_nearest_under_quota_cat2(active->placed[1].builder, active->hooks) == 2);
    active->placed[1].anchor_byte = 0;
    OA_CHECK(sim_nearest_under_quota_cat4(active->placed[1].builder, active->hooks) == 0);
    active->placed[1].anchor_byte = 1;
}

void check_take() {
    active->definition.max_damage = 4;
    KingdomsUnit low = living();
    KingdomsUnit high = living();
    KingdomsUnit negative = living();
    low.health = 2;
    high.health = 3;
    negative.health = -1;
    low.flags = k_alive;
    high.flags = k_alive;
    negative.flags = k_alive;
    Placed& self = active->placed[1];
    self.storage[0] = &low;
    self.storage[1] = &high;
    self.storage[2] = &negative;
    self.state.squad.units.units = self.storage;
    self.state.squad.units.count = 3;
    active->assign_count = 0;
    active->drop_count = 0;
    uint32_t state = 1;
    sim_take_squad_units(self.builder, 4, 2, 0, 1, state, active->hooks);
    OA_CHECK(active->assign_count == 2);
    OA_CHECK(active->drop_count == 2);
    OA_CHECK(active->drop_which == 0);
    OA_CHECK(active->assign_units[0] == &negative);
    OA_CHECK(active->assign_units[1] == &high);
    OA_CHECK(active->assign_slots[0] == 4);
    active->assign_count = 0;
    state = 1;
    sim_take_squad_units(self.builder, 4, 2, 0, 0, state, active->hooks);
    OA_CHECK(active->drop_count == 2);
}

void check_stage() {
    active->definition.max_damage = 0;
    KingdomsUnit unit = living();
    unit.flags = k_alive;
    unit.health = 0;
    unit.motion = 1;
    Placed& self = active->placed[1];
    Placed& dest = active->placed[4];
    self.storage[0] = &unit;
    self.state.squad.units.units = self.storage;
    self.state.squad.units.count = 1;
    self.state.site_id = 1;
    dest.state.site_id = 1;
    const void* shared = &active->definition;
    active->primary_ptrs[0] = shared;
    active->alt_ptrs[0] = shared;
    active->lists.primary_begin = active->primary_ptrs;
    active->lists.primary_end = active->primary_ptrs + 1;
    active->lists.alternate_begin = active->alt_ptrs;
    active->lists.alternate_end = active->alt_ptrs + 1;
    active->lists_out = &active->lists;
    BuildSite one = site_at(1, 0, 0);
    const BuildSiteTables tables{{&one, &one + 1}, {&one, &one + 1}};
    active->assign_count = 0;
    uint32_t state = 1;
    self.state.site_id = 0;
    sim_stage_squad_units(self.builder, 4, 1, 0, 0, state, tables, active->hooks);
    OA_CHECK(active->assign_count == 0);
    self.state.site_id = 1;
    dest.state.site_id = 0;
    sim_stage_squad_units(self.builder, 4, 1, 0, 0, state, tables, active->hooks);
    OA_CHECK(active->assign_count == 0);
    dest.state.site_id = 1;
    sim_stage_squad_units(self.builder, 4, 1, 0, 1, state, tables, active->hooks);
    OA_CHECK(active->assign_count == 1);
    OA_CHECK(active->assign_slots[0] == 4);
    OA_CHECK(active->drop_which == 0);
    active->assign_count = 0;
    active->primary_ptrs[0] = &active->player;
    sim_stage_squad_units(self.builder, 4, 1, 0, 0, state, tables, active->hooks);
    OA_CHECK(active->assign_count == 0);
    active->lists.primary_end = active->primary_ptrs + 2;
    active->assign_count = 0;
    sim_stage_squad_units(self.builder, 4, 1, 0, 0, state, tables, active->hooks);
    OA_CHECK(active->assign_count == 0);
}

void check_tick() {
    Placed& self = active->placed[1];
    self.state.squad.units.count = 0;
    self.state.site_id = 7;
    game->sim_tick = 100;
    uint32_t state = 1;
    const BuildSiteTables none{};
    sim_tick_builder(self.builder, *game, state, none, active->hooks);
    OA_CHECK(self.builder.next_wake == 122);
    OA_CHECK(self.state.site_id == 0);

    KingdomsUnit quiet = living();
    quiet.flags = 0;
    self.storage[0] = &quiet;
    self.state.squad.units.units = self.storage;
    self.state.squad.units.count = 1;
    self.state.mode = 1;
    self.state.quota_cat2 = 4;
    self.state.quota_cat4 = 4;
    self.state.quota_cat5 = 4;
    self.state.quota_cat6 = 4;
    self.state.budget_cat4 = 100;
    self.state.budget_cat5 = 100;
    self.state.budget_cat6 = 100;
    active->build_count = 100;
    active->player.index = 3;
    state = 1;
    game->sim_tick = 0;
    sim_tick_builder(self.builder, *game, state, none, active->hooks);
    OA_CHECK(self.state.quota_cat2 == 6);
    OA_CHECK(self.state.quota_cat4 == 6);
    OA_CHECK(self.state.quota_cat5 == 5);
    OA_CHECK(self.state.quota_cat6 == 5);
    self.state.quota_cat2 = 4;
    self.state.quota_cat4 = 4;
    self.state.quota_cat5 = 4;
    self.state.quota_cat6 = 4;
    self.state.mode = 0;
    state = 1;
    sim_tick_builder(self.builder, *game, state, none, active->hooks);
    OA_CHECK(self.state.quota_cat2 == 4);

    KingdomsUnit nan_unit = living();
    nan_unit.build_remaining = std::nanf("");
    nan_unit.motion = 1;
    self.storage[0] = &nan_unit;
    active->seek_count = 0;
    active->definition.build_list_a = 0;
    state = 1;
    sim_tick_builder(self.builder, *game, state, none, active->hooks);
    OA_CHECK(active->seek_count == 1);
}

void check_gather() {
    for (int32_t slot = 1; slot <= 20; ++slot) {
        active->placed[slot].state.squad.units.count = 0;
        active->placed[slot].state.site_id = 0;
        active->placed[slot].anchor_byte = 1;
    }
    active->definition = {};
    active->definition.max_damage = 4;
    active->definition.build_list_a = 1;
    KingdomsUnit unit = living();
    unit.health = 3;
    unit.seat_byte = 4;
    unit.node_list = 0;
    Placed& self = active->placed[1];
    self.storage[0] = &unit;
    self.state.squad.units.units = self.storage;
    self.state.squad.units.count = 1;
    self.state.site_id = 0;
    self.at[0] = 0x80000;
    self.at[2] = 0x80000;
    active->lists_out = nullptr;
    active->radius_byte = 0;
    active->accepted_count = 1;
    active->accepted[0] = &unit;
    active->spacing = 5;
    BuildSite sites[2] = {site_at(1, 0, 0), site_at(1, 0, 0)};
    const BuildSiteTables tables{{}, {sites, sites + 2}};
    active->assign_count = 0;
    uint32_t state = 1;
    OA_CHECK(
        sim_gather_build_candidates(self.builder, 6, 0x01000006, state, tables, active->hooks) == 1
    );
    OA_CHECK(active->insert_mark == 1);
    OA_CHECK(active->insert_seat == 4);
    OA_CHECK(active->insert_spacing == 5);
    OA_CHECK(active->insert_zero == 0);
    OA_CHECK(active->assign_count == 1);
    OA_CHECK(active->assign_slots[0] == 6);
    OA_CHECK(active->placed[6].state.site_id == -2);
    OA_CHECK(self.state.site_id == 0);

    active->assign_count = 0;
    active->accepted_count = 2;
    state = 1;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 5, state, tables, active->hooks) == 0);
    OA_CHECK(active->assign_count == 0);
    state = 1;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 6, state, tables, active->hooks) == 1);

    const BuildSiteTables one{{}, {sites, sites + 1}};
    active->placed[6].state.site_id = 0;
    KingdomsUnit blocker = living();
    active->placed[20].storage[0] = &blocker;
    active->placed[20].state.squad.units.units = active->placed[20].storage;
    active->placed[20].state.squad.units.count = 1;
    active->placed[20].state.site_id = -1;
    active->assign_count = 0;
    state = 1;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 6, state, one, active->hooks) == 0);
    active->placed[20].state.site_id = -2;
    state = 1;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 6, state, one, active->hooks) == 1);
    OA_CHECK(active->placed[6].state.site_id == -1);

    unit.health = 2;
    state = 1;
    active->assign_count = 0;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 6, state, one, active->hooks) == 0);
    unit.health = -1;
    state = 1;
    OA_CHECK(sim_gather_build_candidates(self.builder, 6, 6, state, one, active->hooks) == 1);
}

#ifndef _WIN32
void expect_abort(void (*call)()) {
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
        _exit(1);
    }
    close(pipe_fds[1]);
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, "list full: builder_units\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void overflow_take() {
    static KingdomsUnit* storage[5001];
    static KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.health = 0;
    for (int32_t index = 0; index < 5001; ++index) {
        storage[index] = &unit;
    }
    active->definition.max_damage = 0;
    Placed& self = active->placed[1];
    self.state.squad.units.units = storage;
    self.state.squad.units.count = 5001;
    uint32_t state = 1;
    sim_take_squad_units(self.builder, 1, 1, 0, 0, state, active->hooks);
}
#endif

} // namespace

int main() {
    static KingdomsGame match{};
    game = &match;
    World world{};
    bind(world);
    std::printf("builder tick\n");
    OA_CHECK(oa::kingdoms::sim::orders::builder_tick_not_implemented.empty());
    check_sites();
    check_budgets();
    check_init(1, 2, 3, 1, 2, 2, 1, 2);
    check_init(0, 2, 2, 1, 0, 1, 1, 2);
    check_nearest();
    check_under();
    check_take();
    check_stage();
    check_tick();
    check_gather();
#ifndef _WIN32
    expect_abort(overflow_take);
#endif
    return oa::test::check_exit_status();
}
