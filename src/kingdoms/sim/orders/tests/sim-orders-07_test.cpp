// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Factory build queue. Expected results are literals.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::ActivateReadiness;
using oa::kingdoms::sim::orders::SquadBuildOrder;
using oa::kingdoms::sim::orders::BuildQueueHelper;
using oa::kingdoms::sim::orders::BuildQueueHooks;
using oa::kingdoms::sim::orders::BuilderSquadHooks;
using oa::kingdoms::sim::orders::OrderNode;
using oa::kingdoms::sim::orders::OrderRoster;
using oa::kingdoms::sim::orders::Squad;
using oa::kingdoms::sim::orders::SquadGroup;
using oa::kingdoms::sim::orders::SquadHelper;
using oa::kingdoms::sim::orders::SquadKind;
using oa::kingdoms::sim::orders::UnitRange;
using oa::kingdoms::sim::orders::k_high_slot_first;
using oa::kingdoms::sim::orders::k_order_slot_count;
using oa::kingdoms::sim::orders::sim_aim_builder_weapon;
using oa::kingdoms::sim::orders::sim_assign_opening_squads;
using oa::kingdoms::sim::orders::sim_first_empty_high_slot;
using oa::kingdoms::sim::orders::sim_make_backup_squad;
using oa::kingdoms::sim::orders::sim_make_strike_squad;
using oa::kingdoms::sim::orders::sim_make_vtol_squad;
using oa::kingdoms::sim::orders::sim_retarget_finished_units;
using oa::kingdoms::sim::orders::sim_strike_builder_slot;
using oa::kingdoms::sim::orders::sim_tick_backup_squad;
using oa::kingdoms::sim::orders::sim_tick_build_queue;
using oa::kingdoms::sim::orders::sim_tick_vtol_squad;
using oa::kingdoms::sim::orders::sim_vtol_builder_slot;
using oa::kingdoms::sim::orders::unit_occupy_follow;
using oa::kingdoms::sim::orders::unit_squad_index;

namespace {

constexpr uint32_t k_alive = OA_KINGDOMS_UNIT_ALIVE;
constexpr uint32_t k_armed = OA_KINGDOMS_UNIT_ARMED;
constexpr uint32_t k_fire = 0x00080000u;
constexpr int32_t k_log = 8;

struct World {
    BuildQueueHooks hooks{};
    BuilderSquadHooks squads{};
    KingdomsGame game{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    KingdomsWeapon weapon_b{};
    KingdomsPlayer player{};
    KingdomsPlayer owner{};
    KingdomsUnit* carrier = nullptr;
    OrderNode node{};
    KingdomsUnit* memory = nullptr;
    Squad* watched[4]{};
    int32_t weapon_reads = 0;
    int32_t weapon_slots = 1;
    bool flip_weapon = false;
    int32_t nearest_calls = 0;
    int32_t nearest_min[k_log]{};
    int32_t nearest_value[k_log]{};
    int32_t assign_calls = 0;
    int32_t assign_index[k_log]{};
    int32_t clear_calls = 0;
    int32_t issue_calls = 0;
    int32_t issue_command[k_log]{};
    int32_t issue_last[k_log]{};
    int32_t issue_radius[k_log]{};
    int32_t issue_seventh[k_log]{};
    int32_t issue_point[k_log][3]{};
    int32_t changed_calls = 0;
    int32_t changed_value[k_log]{};
    int32_t remember_writes = 0;
    int32_t script_calls = 0;
    int32_t script_command[k_log]{};
    uint8_t script_byte = 0;
    uint8_t anchor_byte = 1;
    int32_t anchor_point[3]{};
    uint8_t search_byte = 1;
    int32_t search_spacing = -1;
    int32_t search_radius = 0;
    int32_t occupied_calls = 0;
    int32_t occupied_radius[k_log]{};
    uint8_t occupied_byte = 0;
    int32_t paired = 1;
    int32_t probe_calls = 0;
    int32_t probe_pair[k_log]{};
    uint8_t probe_byte = 1;
    int32_t motion = 0;
    int32_t phase_calls = 0;
    int32_t phase_mark[k_log]{};
    int32_t pick_calls = 0;
    int32_t mana_calls = 0;
    float mana_value = 0.0f;
    int32_t gather_calls = 0;
    int32_t third_calls = 0;
    int32_t gather_count = 0;
    int32_t third_count = 0;
    int32_t switch_calls = 0;
    int32_t switch_index[k_log]{};
    uint8_t behavior = 0;
    int32_t behavior_query[k_log]{};
    int32_t behavior_calls = 0;
    int32_t stage = 0;
    int32_t stage_calls = 0;
    int32_t claim_calls = 0;
    int32_t standing_calls = 0;
    int32_t standing_mode[k_log]{};
    KingdomsUnit* target = nullptr;

    void bind() {
        hooks.context = this;
        squads.context = this;
        hooks.squads = &squads;
        hooks.unit_definition = &World::unit_definition;
        squads.unit_definition = &World::unit_definition;
        hooks.slot_weapon = &World::slot_weapon;
        squads.slot_weapon = &World::slot_weapon;
        hooks.unit_owner = &World::unit_owner;
        squads.unit_owner = &World::unit_owner;
        hooks.unit_carrier = &World::unit_carrier;
        hooks.order_node = &World::order_node;
        hooks.order_stage = &World::order_stage;
        hooks.motion_gate = &World::motion_gate;
        hooks.helper_anchor = &World::helper_anchor;
        hooks.slot_anchor = &World::slot_anchor;
        hooks.nearest_slot = &World::nearest_slot;
        hooks.search_radius = &World::search_radius_of;
        hooks.choose_script = &World::choose_script;
        hooks.issue_built = &World::issue_built;
        hooks.issue_matching = &World::issue_matching;
        hooks.set_slot_changed = &World::set_changed;
        hooks.assign_squad = &World::assign_squad;
        hooks.clear_order = &World::clear_order;
        hooks.standing_fire = &World::standing_fire;
        hooks.remember_build_unit = &World::remember;
        hooks.remembered_build_unit = &World::remembered;
        hooks.paired_squad_count = &World::paired_count;
        hooks.point_occupied = &World::point_occupied;
        hooks.probe_placement = &World::probe_placement;
        hooks.claim_build_site = &World::claim_build_site;
        hooks.phase_sample = &World::phase_sample;
        hooks.gather_sorted = &World::gather_sorted;
        hooks.gather_third = &World::gather_third;
        hooks.current_target = &World::current_target;
        hooks.mana_cost = &World::mana_cost;
        hooks.behavior_byte = &World::behavior_byte;
        hooks.bad_target = &World::bad_target;
        hooks.pick_nearby = &World::pick_nearby;
        hooks.store_target = &World::store_target;
        hooks.clear_target = &World::clear_target;
        hooks.switch_weapon = &World::switch_weapon;
        game.sim_tick = 100;
        owner.occupied = 1;
        owner.status = 2;
        owner.index = 0;
    }

    void take(KingdomsUnit* unit) {
        for (Squad* squad : watched) {
            if (squad == nullptr || squad->units.units == nullptr) {
                continue;
            }
            int32_t write = 0;
            for (int32_t index = 0; index < squad->units.count; ++index) {
                if (squad->units.units[index] != unit) {
                    squad->units.units[write++] = squad->units.units[index];
                }
            }
            squad->units.count = write;
        }
    }

    static World* self(void* context) { return static_cast<World*>(context); }

    static const KingdomsUnitDef* unit_definition(void* context, const KingdomsUnit&) {
        return &self(context)->definition;
    }

    static const KingdomsWeapon* slot_weapon(void* context, const KingdomsUnit&, int32_t slot) {
        World* world = self(context);
        ++world->weapon_reads;
        if (slot < 0 || slot >= world->weapon_slots) {
            return nullptr;
        }
        if (world->flip_weapon && world->weapon_reads > 1) {
            return &world->weapon_b;
        }
        return &world->weapon;
    }

    static KingdomsPlayer* unit_owner(void* context, const KingdomsUnit&) {
        return &self(context)->owner;
    }

    static KingdomsUnit* unit_carrier(void* context, const KingdomsUnit&) {
        return self(context)->carrier;
    }

    static const OrderNode* order_node(void* context, const KingdomsUnit&) {
        return &self(context)->node;
    }

    static uint8_t order_stage(void* context, const KingdomsUnit&) {
        World* world = self(context);
        ++world->stage_calls;
        return static_cast<uint8_t>(world->stage);
    }

    static int32_t motion_gate(void* context, const KingdomsUnit&) { return self(context)->motion; }

    static uint8_t helper_anchor(void* context, BuildQueueHelper&, int32_t out[3]) {
        World* world = self(context);
        out[0] = world->anchor_point[0];
        out[1] = world->anchor_point[1];
        out[2] = world->anchor_point[2];
        return world->anchor_byte;
    }

    static uint8_t slot_anchor(void* context, Squad&, int32_t out[3]) {
        World* world = self(context);
        out[0] = world->anchor_point[0];
        out[1] = world->anchor_point[1];
        out[2] = world->anchor_point[2];
        return world->anchor_byte;
    }

    static int32_t
    nearest_slot(void* context, const OrderRoster&, const int32_t*, int32_t minimum) {
        World* world = self(context);
        const int32_t preset =
            world->nearest_calls < k_log ? world->nearest_value[world->nearest_calls] : 0;
        if (world->nearest_calls < k_log) {
            world->nearest_min[world->nearest_calls] = minimum;
        }
        ++world->nearest_calls;
        return preset;
    }

    static uint8_t search_radius_of(void* context, Squad&, int32_t spacing, int32_t* radius) {
        World* world = self(context);
        world->search_spacing = spacing;
        if (radius != nullptr) {
            *radius = world->search_radius;
        }
        return world->search_byte;
    }

    static uint8_t choose_script(
        void* context,
        uint8_t* script_out,
        int32_t command,
        KingdomsUnit&,
        int32_t,
        const int32_t*,
        int32_t
    ) {
        World* world = self(context);
        if (world->script_calls < k_log) {
            world->script_command[world->script_calls] = command;
        }
        ++world->script_calls;
        if (script_out != nullptr) {
            *script_out = world->script_byte;
        }
        return world->script_byte;
    }

    static void issue_built(
        void* context,
        uint8_t script,
        int32_t,
        KingdomsUnit&,
        int32_t,
        const int32_t* point,
        int32_t radius,
        int32_t seventh,
        int32_t,
        int32_t,
        int32_t,
        int32_t
    ) {
        World* world = self(context);
        if (world->issue_calls < k_log) {
            world->issue_command[world->issue_calls] = script;
            world->issue_radius[world->issue_calls] = radius;
            world->issue_seventh[world->issue_calls] = seventh;
            if (point != nullptr) {
                world->issue_point[world->issue_calls][0] = point[0];
                world->issue_point[world->issue_calls][1] = point[1];
                world->issue_point[world->issue_calls][2] = point[2];
            }
        }
        ++world->issue_calls;
    }

    static void issue_matching(
        void* context,
        KingdomsPlayer&,
        int32_t,
        int32_t command,
        int32_t,
        int32_t,
        const int32_t point[3],
        int32_t,
        int32_t last
    ) {
        World* world = self(context);
        if (world->issue_calls < k_log) {
            world->issue_command[world->issue_calls] = command;
            world->issue_last[world->issue_calls] = last;
            world->issue_point[world->issue_calls][0] = point[0];
            world->issue_point[world->issue_calls][1] = point[1];
            world->issue_point[world->issue_calls][2] = point[2];
        }
        ++world->issue_calls;
    }

    static void set_changed(void* context, KingdomsPlayer*, int32_t, int32_t changed) {
        World* world = self(context);
        if (world->changed_calls < k_log) {
            world->changed_value[world->changed_calls] = changed;
        }
        ++world->changed_calls;
    }

    static void assign_squad(void* context, KingdomsUnit& unit, int32_t squad_index) {
        World* world = self(context);
        if (world->assign_calls < k_log) {
            world->assign_index[world->assign_calls] = squad_index;
        }
        ++world->assign_calls;
        unit_squad_index(unit) = static_cast<uint32_t>(squad_index);
        world->take(&unit);
    }

    static void clear_order(void* context, KingdomsUnit&, int32_t) { ++self(context)->clear_calls; }

    static void standing_fire(void* context, KingdomsUnit&, int32_t mode) {
        World* world = self(context);
        if (world->standing_calls < k_log) {
            world->standing_mode[world->standing_calls] = mode;
        }
        ++world->standing_calls;
    }

    static void remember(void* context, BuildQueueHelper&, KingdomsUnit* unit) {
        World* world = self(context);
        world->memory = unit;
        ++world->remember_writes;
    }

    static KingdomsUnit* remembered(void* context, BuildQueueHelper&) {
        return self(context)->memory;
    }

    static int32_t paired_count(void* context, BuildQueueHelper&) { return self(context)->paired; }

    static uint8_t point_occupied(void* context, uint8_t, const int32_t*, int32_t radius) {
        World* world = self(context);
        if (world->occupied_calls < k_log) {
            world->occupied_radius[world->occupied_calls] = radius;
        }
        ++world->occupied_calls;
        return world->occupied_byte;
    }

    static uint8_t probe_placement(
        void* context,
        const KingdomsUnit&,
        int32_t,
        int32_t,
        int32_t,
        int32_t pair,
        int32_t,
        int32_t
    ) {
        World* world = self(context);
        if (world->probe_calls < k_log) {
            world->probe_pair[world->probe_calls] = pair;
        }
        ++world->probe_calls;
        return world->probe_byte;
    }

    static void claim_build_site(void* context, Squad&, int32_t) { ++self(context)->claim_calls; }

    static void phase_sample(void* context, KingdomsGame&, int32_t mark) {
        World* world = self(context);
        if (world->phase_calls < k_log) {
            world->phase_mark[world->phase_calls] = mark;
        }
        ++world->phase_calls;
    }

    static int32_t gather_sorted(
        void* context, uint8_t, const int32_t*, uint16_t, int32_t, uint8_t, KingdomsUnit**, int32_t
    ) {
        World* world = self(context);
        ++world->gather_calls;
        return world->gather_count;
    }

    static int32_t gather_third(
        void* context, uint8_t, const int32_t*, uint16_t, int32_t, uint8_t, KingdomsUnit**, int32_t
    ) {
        World* world = self(context);
        ++world->third_calls;
        return world->third_count;
    }

    static KingdomsUnit* current_target(void* context, KingdomsUnit&, int32_t) {
        return self(context)->target;
    }

    static float mana_cost(void* context, const KingdomsWeapon&, const KingdomsUnit&) {
        World* world = self(context);
        ++world->mana_calls;
        return world->mana_value;
    }

    static uint8_t behavior_byte(void* context, const KingdomsWeapon&, int32_t query) {
        World* world = self(context);
        if (world->behavior_calls < k_log) {
            world->behavior_query[world->behavior_calls] = query;
        }
        ++world->behavior_calls;
        return world->behavior;
    }

    static bool bad_target(void*, const KingdomsUnitDef&, int32_t, uint16_t) { return false; }

    static KingdomsUnit* pick_nearby(void* context, KingdomsUnit&, int32_t) {
        ++self(context)->pick_calls;
        return nullptr;
    }

    static void store_target(void*, KingdomsUnit&, KingdomsUnit&, int32_t) {}

    static void clear_target(void*, KingdomsUnit&, int32_t) {}

    static void switch_weapon(void* context, KingdomsUnit&, int32_t index) {
        World* world = self(context);
        if (world->switch_calls < k_log) {
            world->switch_index[world->switch_calls] = index;
        }
        ++world->switch_calls;
    }
};

void fill_low(SquadGroup& group, SquadHelper* helpers, Squad* squads) {
    for (int32_t slot = 0; slot < 21; ++slot) {
        helpers[slot].squad = &squads[slot];
        squads[slot].units.count = 0;
        squads[slot].index = slot;
        group.slots[slot] = &helpers[slot];
    }
}

Squad occupied_squad(KingdomsUnit** unit) {
    Squad squad{};
    squad.units.units = unit;
    squad.units.count = 1;
    return squad;
}

void test_high_slots() {
    OrderRoster roster{};
    OA_CHECK(sim_first_empty_high_slot(roster) == 0x51);
    KingdomsUnit unit{};
    KingdomsUnit* pointer = &unit;
    Squad full = occupied_squad(&pointer);
    for (int32_t slot = k_high_slot_first; slot < 0x5f; ++slot) {
        roster.slots[slot] = &full;
    }
    OA_CHECK(sim_first_empty_high_slot(roster) == 0x5f);
    roster.slots[0x5f] = &full;
    OA_CHECK(sim_first_empty_high_slot(roster) == 0);
}

void test_builder_slot() {
    World world;
    world.bind();
    SquadGroup group{};
    Squad squad{};
    KingdomsUnit unit{};
    KingdomsUnit* pointer = &unit;
    unit.flags = k_alive | k_armed;
    squad.units.units = &pointer;
    squad.units.count = 1;
    BuildQueueHelper helper{};
    OrderRoster roster{};
    SquadBuildOrder order{};
    sim_make_vtol_squad(helper, group, squad, roster, order);
    world.weapon.damage_default = 99;
    const int32_t point[3]{};
    world.nearest_value[0] = 5;
    OA_CHECK(sim_strike_builder_slot(helper, point, world.hooks) == 5);
    OA_CHECK(world.weapon_reads == 1);
    OA_CHECK(world.nearest_calls == 1);
    OA_CHECK(world.nearest_min[0] == 100);

    world.weapon_reads = 0;
    world.nearest_calls = 0;
    world.weapon.damage_default = 100;
    world.weapon_b.damage_default = 40;
    world.flip_weapon = true;
    world.nearest_value[0] = 4;
    OA_CHECK(sim_vtol_builder_slot(helper, point, world.hooks) == 4);
    OA_CHECK(world.weapon_reads == 2);
    OA_CHECK(world.nearest_min[0] == 40);

    world.nearest_calls = 0;
    world.nearest_value[0] = 0;
    world.nearest_value[1] = 7;
    world.flip_weapon = false;
    world.weapon.damage_default = 0;
    OA_CHECK(sim_strike_builder_slot(helper, point, world.hooks) == 7);
    OA_CHECK(world.nearest_calls == 2);
    OA_CHECK(world.nearest_min[1] == 0);

    world.nearest_calls = 0;
    world.nearest_value[0] = 0;
    world.nearest_value[1] = 0;
    OA_CHECK(sim_strike_builder_slot(helper, point, world.hooks) == 2);
}

void test_constructors() {
    World world;
    world.bind();
    SquadGroup group{};
    group.table.seat_index = 3;
    Squad squad{};
    OrderRoster roster{};
    SquadBuildOrder order{};
    BuildQueueHelper helper{};
    sim_make_strike_squad(helper, group, squad, roster, order, 4, 9, world.hooks);
    OA_CHECK(helper.kind == SquadKind::strike);
    OA_CHECK(helper.next_tick == 0);
    OA_CHECK(helper.roster == &roster);
    OA_CHECK(order.squad == &squad);
    OA_CHECK(order.command == 6);
    OA_CHECK(order.state == 0);
    OA_CHECK(order.progress == 0);
    OA_CHECK(order.slot == 4);
    OA_CHECK(order.stored == 9);
    OA_CHECK(world.remember_writes == 1);
    OA_CHECK(world.memory == nullptr);
    OA_CHECK(helper.base.squad == &squad);
    OA_CHECK(helper.base.helper.seat_index == 3);

    BuildQueueHelper backup{};
    SquadBuildOrder backup_order{};
    sim_make_backup_squad(backup, group, squad, roster, backup_order, 6);
    OA_CHECK(backup.kind == SquadKind::backup);
    OA_CHECK(backup.next_tick == 0);
    OA_CHECK(backup_order.slot == 6);
    OA_CHECK(world.remember_writes == 1);

    BuildQueueHelper vtol{};
    SquadBuildOrder vtol_order{};
    sim_make_vtol_squad(vtol, group, squad, roster, vtol_order);
    OA_CHECK(vtol.kind == SquadKind::vtol);
    OA_CHECK(vtol_order.squad == &squad);
}

void arm(KingdomsUnit& unit, uint32_t extra = 0) {
    unit.flags = k_alive | k_armed | extra;
    unit.health = 30000;
    unit.motion = 1;
}

void test_backup() {
    World world;
    world.bind();
    SquadGroup group{};
    Squad squad{};
    KingdomsUnit unit{};
    KingdomsUnit* pointer = &unit;
    squad.units.units = &pointer;
    squad.units.count = 1;
    Squad tied = occupied_squad(&pointer);
    OrderRoster roster{};
    roster.slots[3] = &tied;
    SquadBuildOrder order{};
    order.issuer = &world.player;
    order.issuer_word = 8;
    BuildQueueHelper helper{};
    sim_make_backup_squad(helper, group, squad, roster, order, 3);
    world.anchor_point[0] = 11;
    world.anchor_point[1] = 12;
    world.anchor_point[2] = 13;
    sim_tick_backup_squad(helper, world.game, world.hooks);
    OA_CHECK(helper.next_tick == 250);
    OA_CHECK(world.issue_calls == 1);
    OA_CHECK(world.issue_command[0] == 2);
    OA_CHECK(world.issue_last[0] == -1);
    OA_CHECK(world.issue_point[0][0] == 11);
    OA_CHECK(world.issue_point[0][2] == 13);

    world.issue_calls = 0;
    world.anchor_byte = 0;
    squad.units.count = 1;
    squad.units.units = &pointer;
    sim_tick_backup_squad(helper, world.game, world.hooks);
    OA_CHECK(world.issue_calls == 0);
    OA_CHECK(helper.next_tick == 250);
}

struct StrikeRig {
    World world;
    SquadGroup group{};
    Squad squad{};
    Squad tied{};
    OrderRoster roster{};
    SquadBuildOrder order{};
    BuildQueueHelper helper{};
    KingdomsUnit unit{};
    KingdomsUnit* pointer = nullptr;
    SquadHelper low_helpers[21]{};
    Squad low_squads[21]{};

    explicit StrikeRig(uint32_t seed_slot) {
        (void)seed_slot;
        world.bind();
        pointer = &unit;
        squad.units.units = &pointer;
        squad.units.count = 1;
        world.watched[0] = &squad;
        roster.player = &world.player;
        roster.slots[2] = &tied;
        tied.units.count = 0;
        order.issuer = &world.player;
        sim_make_strike_squad(helper, group, squad, roster, order, 2, 0, world.hooks);
        world.remember_writes = 0;
        world.memory = &unit;
        order.state = 1;
        world.paired = 1;
        order.progress = 0;
        fill_low(group, low_helpers, low_squads);
        group.slots[2] = nullptr;
    }
};

void test_strike_paths() {
    {
        StrikeRig rig(1);
        arm(rig.unit);
        rig.world.game.sim_tick = 100;
        uint32_t state = 1;
        rig.squad.units.count = 0;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.helper.next_tick == 122);
        OA_CHECK(rig.order.state == 0);
        OA_CHECK(rig.world.changed_value[0] == 0);
    }
    {
        StrikeRig rig(1);
        arm(rig.unit);
        rig.unit.node_list = 1;
        rig.world.node.script = 1;
        rig.world.node.flags = 0x400;
        rig.world.node.plan_z = 3276145;
        rig.world.script_byte = 1;
        rig.world.definition.max_damage = 100;
        uint32_t state = 1;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.helper.next_tick == 122);
        OA_CHECK(rig.world.occupied_calls == 1);
        OA_CHECK(rig.world.occupied_radius[0] == 15);
        OA_CHECK(rig.world.issue_calls == 0);
        OA_CHECK(rig.order.state == 2);
        OA_CHECK(rig.world.changed_value[0] == 1);
        OA_CHECK(rig.world.stage_calls == 2);
    }
    {
        StrikeRig rig(1);
        arm(rig.unit);
        rig.unit.node_list = 1;
        rig.world.node.script = 1;
        rig.world.node.flags = 0x400;
        rig.world.node.plan_z = 3276800;
        rig.world.script_byte = 1;
        rig.world.definition.max_damage = 100;
        uint32_t state = 1;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.issue_calls == 1);
        OA_CHECK(rig.world.issue_seventh[0] == -1);
        OA_CHECK(rig.world.issue_radius[0] == 0);
        OA_CHECK(rig.world.script_command[0] == 2);
    }
    {
        StrikeRig rig(14);
        arm(rig.unit);
        rig.unit.node_list = 1;
        rig.world.node.script = 1;
        rig.world.node.flags = 0x400;
        rig.world.node.plan_z = 3276145;
        rig.world.script_byte = 1;
        rig.world.definition.max_damage = 100;
        uint32_t state = 14;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.issue_calls == 1);
    }
    {
        StrikeRig rig(48);
        arm(rig.unit);
        rig.unit.node_list = 1;
        rig.world.node.script = 1;
        rig.world.node.flags = 0x400u | 0x10000u;
        rig.world.node.plan_z = 3276145;
        rig.world.script_byte = 1;
        rig.world.definition.max_damage = 3;
        uint32_t state = 48;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.issue_calls == 1);
    }
    {
        StrikeRig rig(1);
        arm(rig.unit);
        rig.unit.node_list = 1;
        rig.world.node.script = 1;
        rig.world.node.flags = 0x400u | 0x10000u;
        rig.world.node.plan_z = 3276145;
        rig.world.script_byte = 1;
        rig.world.definition.max_damage = 100;
        uint32_t state = 1;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.issue_calls == 1);
    }
    {
        StrikeRig rig(163);
        rig.unit.flags = k_alive;
        uint32_t state = 163;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.remember_writes == 1);
        OA_CHECK(rig.world.memory == nullptr);
    }
    {
        StrikeRig rig(1);
        rig.order.state = 0;
        rig.unit.flags = k_alive;
        rig.world.memory = nullptr;
        uint32_t state = 1;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.helper.next_tick == 599);
        OA_CHECK(rig.world.remember_writes == 1);
    }
    {
        StrikeRig rig(28);
        arm(rig.unit);
        rig.world.motion = 1;
        rig.world.definition.max_damage = 100;
        rig.world.weapon.range = 32;
        rig.world.game.phase_timer.phase_marks = 1;
        rig.world.script_byte = 0;
        uint32_t state = 28;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.probe_calls == 1);
        OA_CHECK(rig.world.probe_pair[0] == 0x00020002);
        OA_CHECK(rig.world.phase_mark[0] == 0x21);
        OA_CHECK(rig.world.phase_mark[1] == 0x22);
    }
    {
        StrikeRig rig(28);
        arm(rig.unit);
        rig.world.motion = 1;
        rig.world.definition.max_damage = 100;
        rig.world.weapon.range = 31;
        rig.world.script_byte = 0;
        uint32_t state = 28;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.probe_pair[0] == 0x00010001);
    }
    {
        StrikeRig rig(28);
        arm(rig.unit);
        rig.world.motion = 1;
        rig.world.definition.max_damage = 100;
        rig.world.weapon.range = 0;
        rig.world.script_byte = 0;
        uint32_t state = 28;
        sim_tick_build_queue(rig.helper, rig.world.game, state, rig.world.hooks);
        OA_CHECK(rig.world.probe_pair[0] == 0x00010001);
    }
}

void test_vtol() {
    World world;
    world.bind();
    SquadGroup group{};
    Squad squad{};
    KingdomsUnit unit{};
    KingdomsUnit* pointer = &unit;
    unit.flags = k_alive;
    unit.health = 30000;
    squad.units.units = &pointer;
    squad.units.count = 1;
    world.watched[0] = &squad;
    OrderRoster roster{};
    roster.player = &world.player;
    SquadBuildOrder order{};
    order.issuer = &world.player;
    BuildQueueHelper helper{};
    sim_make_vtol_squad(helper, group, squad, roster, order);
    world.game.map_pixels_x = 5;
    world.game.map_pixels_y = 2;
    world.definition.max_damage = 10;
    uint32_t state = 1;
    sim_tick_vtol_squad(helper, world.game, state, world.hooks);
    OA_CHECK(helper.next_tick == 122);
    OA_CHECK(world.issue_calls == 1);
    OA_CHECK(world.issue_command[0] == 9);
    OA_CHECK(world.issue_last[0] == 0);
    OA_CHECK(world.issue_point[0][0] == 0);
    OA_CHECK(world.issue_point[0][1] == 0);
    OA_CHECK(world.issue_point[0][2] == 65536);

    World hurt;
    hurt.bind();
    KingdomsUnit wounded{};
    wounded.flags = k_alive;
    wounded.health = 2;
    KingdomsUnit* wounded_pointer = &wounded;
    Squad hurt_squad{};
    hurt_squad.units.units = &wounded_pointer;
    hurt_squad.units.count = 1;
    hurt.watched[0] = &hurt_squad;
    hurt.definition.max_damage = 10;
    hurt.nearest_value[0] = 2;
    Squad slot_squad{};
    OrderRoster hurt_roster{};
    hurt_roster.player = &hurt.player;
    hurt_roster.slots[2] = &slot_squad;
    SquadBuildOrder hurt_order{};
    hurt_order.issuer = &hurt.player;
    BuildQueueHelper hurt_helper{};
    sim_make_vtol_squad(hurt_helper, group, hurt_squad, hurt_roster, hurt_order);
    uint32_t hurt_state = 3;
    sim_tick_vtol_squad(hurt_helper, hurt.game, hurt_state, hurt.hooks);
    OA_CHECK(hurt.assign_calls == 1);
    OA_CHECK(hurt.issue_calls == 0);

    World stay;
    stay.bind();
    KingdomsUnit healthy{};
    healthy.flags = k_alive;
    healthy.health = 3;
    KingdomsUnit* healthy_pointer = &healthy;
    Squad stay_squad{};
    stay_squad.units.units = &healthy_pointer;
    stay_squad.units.count = 1;
    stay.watched[0] = &stay_squad;
    stay.definition.max_damage = 10;
    stay.nearest_value[0] = 2;
    OrderRoster stay_roster{};
    stay_roster.player = &stay.player;
    SquadBuildOrder stay_order{};
    stay_order.issuer = &stay.player;
    BuildQueueHelper stay_helper{};
    stay.game.map_pixels_x = 5;
    stay.game.map_pixels_y = 2;
    sim_make_vtol_squad(stay_helper, group, stay_squad, stay_roster, stay_order);
    uint32_t stay_state = 3;
    sim_tick_vtol_squad(stay_helper, stay.game, stay_state, stay.hooks);
    OA_CHECK(stay.assign_calls == 0);
    OA_CHECK(stay.issue_calls == 1);

    World busy;
    busy.bind();
    KingdomsUnit building{};
    building.flags = k_alive;
    building.health = 30000;
    building.node_list = 1;
    KingdomsUnit* building_pointer = &building;
    Squad busy_squad{};
    busy_squad.units.units = &building_pointer;
    busy_squad.units.count = 1;
    busy.watched[0] = &busy_squad;
    busy.definition.max_damage = 10;
    busy.node.flags = 0;
    busy.game.map_pixels_x = 5;
    busy.game.map_pixels_y = 2;
    OrderRoster busy_roster{};
    busy_roster.player = &busy.player;
    SquadBuildOrder busy_order{};
    busy_order.issuer = &busy.player;
    BuildQueueHelper busy_helper{};
    sim_make_vtol_squad(busy_helper, group, busy_squad, busy_roster, busy_order);
    uint32_t busy_state = 1;
    sim_tick_vtol_squad(busy_helper, busy.game, busy_state, busy.hooks);
    OA_CHECK(busy.issue_calls == 0);

    World built;
    built.bind();
    KingdomsUnit finished_air{};
    finished_air.flags = k_alive;
    finished_air.health = 30000;
    finished_air.node_list = 1;
    KingdomsUnit* finished_pointer = &finished_air;
    Squad built_squad{};
    built_squad.units.units = &finished_pointer;
    built_squad.units.count = 1;
    built.watched[0] = &built_squad;
    built.definition.max_damage = 10;
    built.node.flags = 0x2000;
    built.game.map_pixels_x = 5;
    built.game.map_pixels_y = 2;
    OrderRoster built_roster{};
    built_roster.player = &built.player;
    SquadBuildOrder built_order{};
    built_order.issuer = &built.player;
    BuildQueueHelper built_helper{};
    sim_make_vtol_squad(built_helper, group, built_squad, built_roster, built_order);
    uint32_t built_state = 1;
    sim_tick_vtol_squad(built_helper, built.game, built_state, built.hooks);
    OA_CHECK(built.issue_calls == 1);
}

void test_aim() {
    World world;
    world.bind();
    KingdomsUnit unit{};
    unit.flags = k_fire;
    sim_aim_builder_weapon(unit, 1, world.hooks);
    OA_CHECK(world.pick_calls == 1);
    unit.flags = 0;
    sim_aim_builder_weapon(unit, 1, world.hooks);
    OA_CHECK(world.pick_calls == 1);
}

void test_opening() {
    World world;
    world.bind();
    SquadGroup group{};
    SquadHelper helpers[21]{};
    Squad low[21]{};
    fill_low(group, helpers, low);
    Squad slots[k_order_slot_count]{};
    OrderRoster roster{};
    roster.group = &group;
    roster.player = &world.player;
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        roster.slots[slot] = &slots[slot];
    }
    slots[1].units.count = 1;
    KingdomsUnit unit{};
    unit.flags = k_alive;
    world.definition.capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    world.game.sim_tick = 30;
    UnitRange window{&unit, &unit};
    sim_assign_opening_squads(roster, world.game, window, 0, 0, world.hooks);
    OA_CHECK(roster.opening_done == 1);
    OA_CHECK(world.assign_index[0] == 1);
    OA_CHECK(world.claim_calls == 1);

    World late;
    late.bind();
    OrderRoster late_roster{};
    late_roster.player = &late.player;
    KingdomsUnit late_unit{};
    late_unit.flags = k_alive;
    late.definition.capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    late.game.sim_tick = 31;
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        late_roster.slots[slot] = &slots[slot];
    }
    sim_assign_opening_squads(
        late_roster, late.game, UnitRange{&late_unit, &late_unit}, 1, 0, late.hooks
    );
    OA_CHECK(late_roster.opening_done == 1);
    OA_CHECK(late.assign_calls == 0);

    World yard;
    yard.bind();
    OrderRoster yard_roster{};
    yard_roster.group = &group;
    yard_roster.player = &yard.player;
    Squad yard_slots[k_order_slot_count]{};
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        yard_roster.slots[slot] = &yard_slots[slot];
    }
    KingdomsUnit yard_occupant{};
    KingdomsUnit* yard_occupant_ptr = &yard_occupant;
    yard_slots[1].units.units = &yard_occupant_ptr;
    yard_slots[1].units.count = 1;
    KingdomsUnit yard_unit{};
    yard_unit.flags = k_alive;
    yard.definition.capability_flags = OA_KINGDOMS_CAP_YARD_SOLID;
    yard.nearest_value[0] = 5;
    yard.search_radius = 0;
    yard.anchor_byte = 1;
    yard.game.sim_tick = 0;
    sim_assign_opening_squads(
        yard_roster, yard.game, UnitRange{&yard_unit, &yard_unit}, 1, 0, yard.hooks
    );
    OA_CHECK(yard.assign_index[0] == 5);
    OA_CHECK(yard.search_spacing == 1);

    World negative;
    negative.bind();
    OrderRoster negative_roster{};
    negative_roster.group = &group;
    negative_roster.player = &negative.player;
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        negative_roster.slots[slot] = &yard_slots[slot];
    }
    KingdomsUnit far_unit{};
    far_unit.flags = k_alive;
    negative.definition.capability_flags = OA_KINGDOMS_CAP_YARD_SOLID;
    negative.nearest_value[0] = 5;
    negative.search_radius = -1;
    negative.game.sim_tick = 0;
    sim_assign_opening_squads(
        negative_roster, negative.game, UnitRange{&far_unit, &far_unit}, 1, 0, negative.hooks
    );
    OA_CHECK(negative.assign_index[0] == 2);

    World dump_keep;
    dump_keep.bind();
    OrderRoster keep_roster{};
    keep_roster.player = &dump_keep.player;
    Squad keep_slots[k_order_slot_count]{};
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        keep_roster.slots[slot] = &keep_slots[slot];
    }
    KingdomsUnit keep_occupant{};
    KingdomsUnit* keep_occupant_ptr = &keep_occupant;
    keep_slots[20].units.units = &keep_occupant_ptr;
    keep_slots[20].units.count = 1;
    KingdomsUnit plain{};
    plain.flags = k_alive;
    dump_keep.game.sim_tick = 0;
    sim_assign_opening_squads(
        keep_roster, dump_keep.game, UnitRange{&plain, &plain}, 1, 0, dump_keep.hooks
    );
    OA_CHECK(dump_keep.assign_calls == 0);

    World dump;
    dump.bind();
    OrderRoster dump_roster{};
    dump_roster.player = &dump.player;
    Squad dump_slots[k_order_slot_count]{};
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        dump_roster.slots[slot] = &dump_slots[slot];
    }
    KingdomsUnit dump_occupant{};
    KingdomsUnit* dump_occupant_ptr = &dump_occupant;
    dump_slots[21].units.units = &dump_occupant_ptr;
    dump_slots[21].units.count = 1;
    KingdomsUnit dumped{};
    dumped.flags = k_alive;
    dump.game.sim_tick = 0;
    sim_assign_opening_squads(
        dump_roster, dump.game, UnitRange{&dumped, &dumped}, 1, 0, dump.hooks
    );
    OA_CHECK(dump.assign_calls == 1);
    OA_CHECK(dump.assign_index[0] == 0x60);

    World first_kept;
    first_kept.bind();
    OrderRoster first_roster{};
    Squad first_slots[k_order_slot_count]{};
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        first_roster.slots[slot] = &first_slots[slot];
    }
    KingdomsUnit first_occupant{};
    KingdomsUnit* first_occupant_ptr = &first_occupant;
    first_slots[1].units.units = &first_occupant_ptr;
    first_slots[1].units.count = 1;
    KingdomsUnit first_unit{};
    first_unit.flags = k_alive;
    first_kept.game.sim_tick = 0;
    sim_assign_opening_squads(
        first_roster, first_kept.game, UnitRange{&first_unit, &first_unit}, 1, 0, first_kept.hooks
    );
    OA_CHECK(first_kept.assign_calls == 0);

    World before_first;
    before_first.bind();
    OrderRoster before_roster{};
    Squad before_slots[k_order_slot_count]{};
    for (int32_t slot = 0; slot < k_order_slot_count; ++slot) {
        before_roster.slots[slot] = &before_slots[slot];
    }
    KingdomsUnit before_occupant{};
    KingdomsUnit* before_occupant_ptr = &before_occupant;
    before_slots[0].units.units = &before_occupant_ptr;
    before_slots[0].units.count = 1;
    KingdomsUnit before_unit{};
    before_unit.flags = k_alive;
    before_first.game.sim_tick = 0;
    sim_assign_opening_squads(
        before_roster,
        before_first.game,
        UnitRange{&before_unit, &before_unit},
        1,
        0,
        before_first.hooks
    );
    OA_CHECK(before_first.assign_calls == 1);
    OA_CHECK(before_first.assign_index[0] == 0x60);

    World formed;
    formed.bind();
    OrderRoster formed_roster{};
    formed_roster.opening_done = 1;
    formed_roster.player = &formed.player;
    KingdomsUnit ready{};
    ready.flags = k_alive | k_armed;
    ready.motion = 1;
    formed.game.sim_tick = 50;
    sim_assign_opening_squads(
        formed_roster, formed.game, UnitRange{&ready, &ready}, 1, 50, formed.hooks
    );
    OA_CHECK(formed.assign_index[0] == 0x62);
    OA_CHECK(formed.standing_mode[0] == 2);
    OA_CHECK(formed.clear_calls == 1);

    World skipped;
    skipped.bind();
    OrderRoster skipped_roster{};
    skipped_roster.opening_done = 1;
    skipped_roster.player = &skipped.player;
    KingdomsUnit already{};
    already.flags = k_alive | k_armed;
    already.motion = 1;
    unit_squad_index(already) = 0x61;
    skipped.game.sim_tick = 50;
    sim_assign_opening_squads(
        skipped_roster, skipped.game, UnitRange{&already, &already}, 1, 50, skipped.hooks
    );
    OA_CHECK(skipped.assign_calls == 0);

    World pad;
    pad.bind();
    OrderRoster pad_roster{};
    pad_roster.opening_done = 1;
    pad_roster.player = &pad.player;
    KingdomsUnit parked{};
    parked.flags = k_alive | 0x20u;
    parked.build_remaining = 0.0f;
    pad.nearest_value[0] = 0;
    sim_assign_opening_squads(pad_roster, pad.game, UnitRange{&parked, &parked}, 1, 0, pad.hooks);
    OA_CHECK(pad.assign_index[0] == 2);
    OA_CHECK(pad.standing_mode[0] == 2);

    pad.nearest_value[0] = 4;
    pad.nearest_calls = 0;
    pad.assign_calls = 0;
    unit_squad_index(parked) = 0;
    sim_assign_opening_squads(pad_roster, pad.game, UnitRange{&parked, &parked}, 1, 0, pad.hooks);
    OA_CHECK(pad.assign_index[0] == 4);
}

void finish(KingdomsUnit& unit) {
    unit.flags = k_alive | k_armed | k_fire | OA_KINGDOMS_UNIT_WEAPON_SELECT;
    unit.build_remaining = 0.0f;
    unit.weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
}

/// One finished unit, so a quota of zero stops after that unit.
int32_t score_switch(uint16_t area, int32_t sorted, int32_t third) {
    World world;
    world.bind();
    world.weapon_slots = 3;
    world.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    world.weapon.area_of_effect = area;
    world.mana_value = 0.0f;
    world.gather_count = sorted;
    world.third_count = third;
    KingdomsUnit row[2]{};
    row[1].flags = k_alive | k_armed;
    row[1].build_remaining = 0.0f;
    KingdomsUnit foe{};
    foe.flags = k_alive;
    foe.health = 2;
    world.target = &foe;
    OrderRoster roster{};
    roster.player = &world.player;
    roster.cursor = &row[0];
    ActivateReadiness ready{};
    uint32_t state = 1;
    sim_retarget_finished_units(
        roster, world.game, UnitRange{&row[0], &row[1]}, 29, 0, ready, state, world.hooks
    );
    if (world.switch_calls == 0) {
        return -1;
    }
    return world.switch_index[0];
}

void test_retarget() {
    World world;
    world.bind();
    world.weapon_slots = 1;
    KingdomsUnit units[3]{};
    finish(units[1]);
    finish(units[2]);
    OrderRoster roster{};
    roster.player = &world.player;
    roster.cursor = &units[0];
    ActivateReadiness ready{};
    uint32_t state = 10;
    const uintptr_t stopped = sim_retarget_finished_units(
        roster, world.game, UnitRange{&units[0], &units[2]}, 30, 1, ready, state, world.hooks
    );
    OA_CHECK(stopped == 14);
    OA_CHECK(world.pick_calls == 2);

    World fewer;
    fewer.bind();
    fewer.weapon_slots = 1;
    KingdomsUnit fewer_units[3]{};
    finish(fewer_units[1]);
    finish(fewer_units[2]);
    OrderRoster fewer_roster{};
    fewer_roster.player = &fewer.player;
    fewer_roster.cursor = &fewer_units[0];
    uint32_t fewer_state = 1;
    sim_retarget_finished_units(
        fewer_roster,
        fewer.game,
        UnitRange{&fewer_units[0], &fewer_units[2]},
        29,
        1,
        ready,
        fewer_state,
        fewer.hooks
    );
    OA_CHECK(fewer.pick_calls == 1);

    World negative;
    negative.bind();
    KingdomsUnit one{};
    OrderRoster negative_roster{};
    negative_roster.cursor = &one;
    uint32_t negative_state = 1;
    const uintptr_t early = sim_retarget_finished_units(
        negative_roster,
        negative.game,
        UnitRange{&one, &one},
        -30,
        0,
        ready,
        negative_state,
        negative.hooks
    );
    OA_CHECK(early == 1);
    OA_CHECK(negative_roster.cursor == &one);

    World wrapped;
    wrapped.bind();
    KingdomsUnit pair[2]{};
    OrderRoster wrapped_roster{};
    wrapped_roster.cursor = &pair[0];
    uint32_t wrapped_state = 1;
    const uintptr_t back = sim_retarget_finished_units(
        wrapped_roster,
        wrapped.game,
        UnitRange{&pair[0], &pair[1]},
        30,
        0,
        ready,
        wrapped_state,
        wrapped.hooks
    );
    OA_CHECK(back == reinterpret_cast<uintptr_t>(&pair[0]));

    World slots;
    slots.bind();
    slots.weapon_slots = 3;
    KingdomsUnit slot_row[2]{};
    finish(slot_row[1]);
    slot_row[1].weapons[1].flags = OA_KINGDOMS_SLOT_ATTACHED;
    slot_row[1].weapons[2].flags = OA_KINGDOMS_SLOT_ATTACHED;
    OrderRoster slot_roster{};
    slot_roster.player = &slots.player;
    slot_roster.cursor = &slot_row[0];
    uint32_t slot_state = 1;
    sim_retarget_finished_units(
        slot_roster,
        slots.game,
        UnitRange{&slot_row[0], &slot_row[1]},
        29,
        1,
        ready,
        slot_state,
        slots.hooks
    );
    OA_CHECK(slots.pick_calls == 3);

    KingdomsUnit foe{};
    foe.flags = k_alive;
    foe.health = 2;

    World area;
    area.bind();
    area.weapon_slots = 3;
    area.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    area.weapon.area_of_effect = 50;
    area.mana_value = 0.0f;
    area.target = &foe;
    KingdomsUnit area_row[2]{};
    area_row[1].flags = k_alive | k_armed;
    area_row[1].build_remaining = 0.0f;
    OrderRoster area_roster{};
    area_roster.player = &area.player;
    area_roster.cursor = &area_row[0];
    uint32_t area_state = 1;
    sim_retarget_finished_units(
        area_roster,
        area.game,
        UnitRange{&area_row[0], &area_row[1]},
        29,
        0,
        ready,
        area_state,
        area.hooks
    );
    OA_CHECK(area.gather_calls == 0);
    OA_CHECK(area.switch_index[0] == 2);
    OA_CHECK(area.mana_calls == 1);

    World wide;
    wide.bind();
    wide.weapon_slots = 3;
    wide.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    wide.weapon.area_of_effect = 51;
    wide.mana_value = 0.0f;
    wide.gather_count = 1;
    wide.target = &foe;
    KingdomsUnit wide_row[2]{};
    wide_row[1].flags = k_alive | k_armed;
    wide_row[1].build_remaining = 0.0f;
    OrderRoster wide_roster{};
    wide_roster.player = &wide.player;
    wide_roster.cursor = &wide_row[0];
    uint32_t wide_state = 1;
    sim_retarget_finished_units(
        wide_roster,
        wide.game,
        UnitRange{&wide_row[0], &wide_row[1]},
        29,
        0,
        ready,
        wide_state,
        wide.hooks
    );
    OA_CHECK(wide.gather_calls == 1);
    OA_CHECK(wide.third_calls == 1);

    World costly;
    costly.bind();
    costly.weapon_slots = 3;
    costly.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    costly.weapon.area_of_effect = 50;
    costly.mana_value = 0.02f;
    costly.target = &foe;
    KingdomsUnit costly_row[2]{};
    costly_row[1].flags = k_alive | k_armed;
    costly_row[1].build_remaining = 0.0f;
    costly_row[1].mana_current = 1.0f;
    OrderRoster costly_roster{};
    costly_roster.player = &costly.player;
    costly_roster.cursor = &costly_row[0];
    uint32_t costly_state = 1;
    sim_retarget_finished_units(
        costly_roster,
        costly.game,
        UnitRange{&costly_row[0], &costly_row[1]},
        29,
        0,
        ready,
        costly_state,
        costly.hooks
    );
    OA_CHECK(costly.mana_calls == 2);

    World lost;
    lost.bind();
    lost.weapon_slots = 3;
    lost.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    lost.weapon.area_of_effect = 51;
    lost.mana_value = 11.0f;
    KingdomsUnit lost_row[2]{};
    lost_row[1].flags = k_alive | k_armed | 0x40000000u;
    lost_row[1].build_remaining = 0.0f;
    lost_row[1].mana_max = 100.0f;
    lost.target = nullptr;
    OrderRoster lost_roster{};
    lost_roster.player = &lost.player;
    lost_roster.cursor = &lost_row[0];
    uint32_t lost_state = 10;
    sim_retarget_finished_units(
        lost_roster,
        lost.game,
        UnitRange{&lost_row[0], &lost_row[1]},
        29,
        0,
        ready,
        lost_state,
        lost.hooks
    );
    OA_CHECK(lost.switch_calls == 1);
    OA_CHECK(lost.switch_index[0] == 0);

    World equal;
    equal.bind();
    equal.weapon_slots = 3;
    equal.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    equal.weapon.area_of_effect = 51;
    equal.mana_value = 10.0f;
    KingdomsUnit equal_row[2]{};
    equal_row[1].flags = k_alive | k_armed | 0x40000000u;
    equal_row[1].build_remaining = 0.0f;
    equal_row[1].mana_max = 100.0f;
    equal.target = nullptr;
    OrderRoster equal_roster{};
    equal_roster.player = &equal.player;
    equal_roster.cursor = &equal_row[0];
    uint32_t equal_state = 10;
    sim_retarget_finished_units(
        equal_roster,
        equal.game,
        UnitRange{&equal_row[0], &equal_row[1]},
        29,
        0,
        ready,
        equal_state,
        equal.hooks
    );
    OA_CHECK(equal.switch_calls == 0);

    World commander;
    commander.bind();
    commander.weapon_slots = 3;
    commander.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    commander.definition.capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    commander.definition.max_damage = 90;
    commander.weapon.area_of_effect = 199;
    commander.mana_value = 0.0f;
    commander.behavior = 1;
    commander.gather_count = 0;
    commander.third_count = 0;
    commander.target = &foe;
    KingdomsUnit commander_row[2]{};
    commander_row[1].flags = k_alive | k_armed;
    commander_row[1].build_remaining = 0.0f;
    commander_row[1].health = 29;
    OrderRoster commander_roster{};
    commander_roster.player = &commander.player;
    commander_roster.cursor = &commander_row[0];
    uint32_t commander_state = 1;
    sim_retarget_finished_units(
        commander_roster,
        commander.game,
        UnitRange{&commander_row[0], &commander_row[1]},
        29,
        0,
        ready,
        commander_state,
        commander.hooks
    );
    OA_CHECK(commander.switch_calls == 1);
    OA_CHECK(commander.switch_index[0] == 2);

    World healthy;
    healthy.bind();
    healthy.weapon_slots = 3;
    healthy.definition.trait_flags = OA_KINGDOMS_TRAIT_HAS_WEAPONS;
    healthy.definition.capability_flags = OA_KINGDOMS_CAP_COMMANDER;
    healthy.definition.max_damage = 90;
    healthy.weapon.area_of_effect = 199;
    healthy.mana_value = 0.0f;
    healthy.behavior = 1;
    healthy.target = &foe;
    KingdomsUnit healthy_row[2]{};
    healthy_row[1].flags = k_alive | k_armed;
    healthy_row[1].build_remaining = 0.0f;
    healthy_row[1].health = 30;
    OrderRoster healthy_roster{};
    healthy_roster.player = &healthy.player;
    healthy_roster.cursor = &healthy_row[0];
    uint32_t healthy_state = 1;
    sim_retarget_finished_units(
        healthy_roster,
        healthy.game,
        UnitRange{&healthy_row[0], &healthy_row[1]},
        29,
        0,
        ready,
        healthy_state,
        healthy.hooks
    );
    OA_CHECK(healthy.switch_calls == 0);

    OA_CHECK(score_switch(200, 2, 0) == -1);
    OA_CHECK(score_switch(200, 3, 0) == 2);
    OA_CHECK(score_switch(200, 7, 2) == 2);
    OA_CHECK(score_switch(199, 7, 2) == -1);
    OA_CHECK(score_switch(199, 9, 2) == -1);
    OA_CHECK(score_switch(199, 11, 2) == 2);
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::sim::orders::build_queue_not_implemented.empty());
    test_high_slots();
    test_builder_slot();
    test_constructors();
    test_backup();
    test_vtol();
    test_aim();
    test_opening();
    test_strike_paths();
    test_retarget();
    std::printf("build queue checks done\n");
    return oa::test::check_exit_status();
}
