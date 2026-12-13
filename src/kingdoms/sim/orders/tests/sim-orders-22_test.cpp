// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Activity bits, the drag rectangle, and the build or move issued from it.

#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::orders::ActivityNotice;
using oa::kingdoms::sim::orders::BuildNode;
using oa::kingdoms::sim::orders::IssueOrderHooks;
using oa::kingdoms::sim::orders::IssueTables;
using oa::kingdoms::sim::orders::OrderGesture;
using oa::kingdoms::sim::orders::OrderScript;
using oa::kingdoms::sim::orders::PlotMark;
using oa::kingdoms::sim::orders::ScriptMachineMarks;
using oa::kingdoms::sim::orders::UnitList;

constexpr uint32_t k_base = 0x1000u;
constexpr uint32_t k_stride = 0x138u;
constexpr uint32_t k_alive = 0x01000000u;
constexpr int k_log = 12;

struct IssueRec {
    uint32_t script{};
    int32_t group{};
    int32_t shift{};
    KingdomsUnit* unit{};
    KingdomsUnit* target{};
    int32_t point[3]{};
    bool has_point{};
    int32_t* point_ptr{};
    int32_t param_5{};
    int32_t param_6{};
    int32_t tail_a{};
    int32_t tail_b{};
};

struct MarkRec {
    KingdomsUnit* unit{};
    uint32_t mask{};
    int32_t a{};
    int32_t b{};
};

struct World {
    KingdomsGame game{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[2]{};
    ScriptMachineMarks machines[2]{};
    BuildNode nodes[2]{};
    PlotMark plots[4]{};
    uint16_t hot[4]{};
    KingdomsPlayer seats[2]{};
    IssueTables tables{};
    IssueOrderHooks hooks{};
    KingdomsUnit* pointers[8]{};
    KingdomsUnit* local_store[4]{};
    UnitList collected{};
    UnitList local{};
    OrderScript record{};
    OrderGesture gesture{};
    uint8_t chosen{};
    const char* names[k_log]{};
    int name_n{};
    const char* starts[k_log]{};
    oa_ref32 start_script[k_log]{};
    int32_t start_a[k_log]{};
    int32_t start_b[k_log]{};
    int start_n{};
    int callback_n{};
    int32_t callback_code{};
    int send_n{};
    ActivityNotice notice{};
    uint32_t send_dest{};
    int sight_n{};
    int32_t sight_answer{1};
    int choose_n{};
    uint32_t choose_command{};
    KingdomsUnit* choose_target{};
    int32_t* choose_point{};
    int32_t choose_trailing{};
    IssueRec issues[k_log]{};
    int issue_n{};
    int area_n{};
    int32_t area_group{};
    int32_t area_shift{};
    int32_t area_one{};
    int32_t* area_c0{};
    int32_t* area_c1{};
    MarkRec marks[k_log]{};
    int mark_n{};
    int show_n{};
    int32_t show_value{};
    int result_n{};
    uint32_t result_command{};
    int32_t result_flag{};
    int footprint_n{};
    int probe_n{};
    int32_t probe_x{};
    int32_t probe_y{};
    void* probe_grid{};
    int drag_answer{1};
    int mode{};
    int inside{1};
    int hits{1};
    int allowed{1};
    int mark_answer{};
    int rand_draw{};
    uint32_t battle{};
    KingdomsUnit* hover{};
    KingdomsUnit* apply_unit{};
    int apply_n{};
    uint32_t apply_code{};
    int cursor_at_n{};
    int32_t cursor_at_x{};
    int32_t cursor_at_y{};
};

World* g = nullptr;

uint32_t slot_address(int slot) {
    return k_base + static_cast<uint32_t>(slot) * k_stride;
}

void remember(const char* name) {
    if (g->name_n < k_log)
        g->names[g->name_n++] = name;
}

void on_start(void*, oa_ref32 script, const char* name, int32_t zero, int32_t one) {
    if (g->start_n < k_log) {
        g->starts[g->start_n] = name;
        g->start_script[g->start_n] = script;
        g->start_a[g->start_n] = zero;
        g->start_b[g->start_n] = one;
        ++g->start_n;
    }
}

void on_walk(void*, KingdomsUnit&, int32_t code) {
    ++g->callback_n;
    g->callback_code = code;
}

void on_send(void*, uint32_t destination, const ActivityNotice& notice) {
    ++g->send_n;
    g->send_dest = destination;
    g->notice = notice;
}

void on_script_id(void*, uint8_t* out_id, const char* name) {
    remember(name);
    *out_id = 0;
    if (std::strcmp(name, "VTOL_Move") == 0)
        *out_id = 9;
    else if (std::strcmp(name, "Move_Ground") == 0)
        *out_id = 8;
    else if (std::strcmp(name, "QMove") == 0)
        *out_id = 7;
    else if (std::strcmp(name, "Standing_FireOrder") == 0)
        *out_id = 4;
    else if (std::strcmp(name, "Standing_MoveOrder") == 0)
        *out_id = 5;
    else if (std::strcmp(name, "Standing_UnitOrder") == 0)
        *out_id = 6;
    else if (std::strcmp(name, "MOBILEBUILD") == 0)
        *out_id = 3;
    else if (std::strcmp(name, "HelpBuild") == 0)
        *out_id = 2;
}

OrderScript* on_record(void*, uint8_t*) {
    return &g->record;
}

int32_t on_mark(void*, uint32_t command) {
    g->mark_answer = static_cast<int32_t>(command);
    return g->mark_answer == 0 ? 0 : 1;
}

int32_t on_allowed(void*, uint32_t) {
    return g->allowed;
}

KingdomsPlayer* on_player(void*, oa_ref32 ref) {
    if (ref == 1)
        return &g->seats[0];
    if (ref == 2)
        return &g->seats[1];
    return nullptr;
}

KingdomsUnit* on_hover(void*, KingdomsGame&) {
    return g->hover;
}

uint8_t* on_choose(
    void*,
    uint8_t* out_id,
    uint32_t command,
    KingdomsUnit*,
    KingdomsUnit* target,
    int32_t* point,
    int32_t trailing
) {
    ++g->choose_n;
    g->choose_command = command;
    g->choose_target = target;
    g->choose_point = point;
    g->choose_trailing = trailing;
    *out_id = g->chosen;
    return &g->chosen;
}

void on_issue(
    void*,
    uint32_t script_id,
    int32_t group_bits,
    int32_t shift_bit,
    KingdomsUnit* selected,
    KingdomsUnit* target,
    int32_t* point,
    int32_t param_5,
    int32_t param_6,
    int32_t tail_a,
    int32_t tail_b
) {
    if (g->issue_n >= k_log)
        return;
    IssueRec& rec = g->issues[g->issue_n++];
    rec.script = script_id;
    rec.group = group_bits;
    rec.shift = shift_bit;
    rec.unit = selected;
    rec.target = target;
    rec.point_ptr = point;
    rec.has_point = point != nullptr;
    if (point != nullptr) {
        rec.point[0] = point[0];
        rec.point[1] = point[1];
        rec.point[2] = point[2];
    }
    rec.param_5 = param_5;
    rec.param_6 = param_6;
    rec.tail_a = tail_a;
    rec.tail_b = tail_b;
}

void on_area(
    void*,
    uint32_t,
    int32_t group_bits,
    KingdomsUnit*,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t shift_bit,
    int32_t one,
    int32_t* corner_0,
    int32_t* corner_1
) {
    ++g->area_n;
    g->area_group = group_bits;
    g->area_shift = shift_bit;
    g->area_one = one;
    g->area_c0 = corner_0;
    g->area_c1 = corner_1;
}

void on_apply(void*, KingdomsUnit* unit, uint32_t code) {
    ++g->apply_n;
    g->apply_unit = unit;
    g->apply_code = code;
}

int32_t on_sight(void*, const KingdomsPlayer*, KingdomsUnit*) {
    ++g->sight_n;
    return g->sight_answer;
}

uint32_t on_battle(void*) {
    return g->battle;
}

void on_order(void*, KingdomsUnit* unit, uint32_t mask, KingdomsUnit**, int32_t a, int32_t b) {
    if (g->mark_n >= k_log)
        return;
    MarkRec& rec = g->marks[g->mark_n++];
    rec.unit = unit;
    rec.mask = mask;
    rec.a = a;
    rec.b = b;
}

int32_t on_probe(void*, void* grid, int32_t x, int32_t y) {
    ++g->probe_n;
    g->probe_grid = grid;
    g->probe_x = x;
    g->probe_y = y;
    return 1;
}

uint8_t on_mode(void*) {
    return static_cast<uint8_t>(g->mode);
}

void* on_cursor_at(void*, int32_t x, int32_t y) {
    ++g->cursor_at_n;
    g->cursor_at_x = x;
    g->cursor_at_y = y;
    return &g->mode;
}

int32_t on_inside(void*, void*) {
    return g->inside;
}

int32_t on_hits(void*, KingdomsUnit*, const int32_t*) {
    return g->hits;
}

void on_footprint(void*) {
    ++g->footprint_n;
}

int32_t on_drag(void*, KingdomsGame&) {
    return g->drag_answer;
}

int32_t on_result(void*, uint32_t command, int32_t flag) {
    ++g->result_n;
    g->result_command = command;
    g->result_flag = flag;
    return 40 + static_cast<int32_t>(command);
}

void on_show(void*, int32_t value) {
    ++g->show_n;
    g->show_value = value;
}

int32_t on_rand(void*) {
    return g->rand_draw;
}

void bind(World& world) {
    g = &world;
    world.game.local_seat = 0;
    world.game.unit_array_begin = slot_address(0);
    world.game.unit_array_end = slot_address(3);
    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(2);
    world.tables.units = world.units;
    world.tables.unit_count = 4;
    world.tables.definitions = world.defs;
    world.tables.definition_count = 2;
    world.tables.plots = world.plots;
    world.tables.plot_capacity = 4;
    world.tables.hot_ids = world.hot;
    world.tables.hot_capacity = 4;
    world.tables.nodes = world.nodes;
    world.tables.node_count = 2;
    world.tables.machines = world.machines;
    world.tables.machine_count = 2;
    world.collected.units = world.pointers;
    world.collected.capacity = 8;
    world.local.units = world.local_store;
    world.local.capacity = 4;
    for (int i = 0; i < 4; ++i) {
        world.units[i].slot_index = static_cast<uint16_t>(i);
        world.units[i].seat = 1;
        world.units[i].def = 0;
        world.units[i].script = 0x44;
    }
    world.seats[0].occupied = 1;
    world.seats[0].status = 1;
    world.seats[0].index = 0;
    world.seats[0].directplay_id = 0x11223344u;
    world.seats[1].index = 1;
    world.hooks.start_script = on_start;
    world.hooks.walk_callbacks = on_walk;
    world.hooks.send_notice = on_send;
    world.hooks.script_id = on_script_id;
    world.hooks.script_record = on_record;
    world.hooks.command_mark = on_mark;
    world.hooks.command_allowed = on_allowed;
    world.hooks.player_from_ref = on_player;
    world.hooks.hover_unit = on_hover;
    world.hooks.choose_script = on_choose;
    world.hooks.issue_script = on_issue;
    world.hooks.issue_area = on_area;
    world.hooks.apply_script_code = on_apply;
    world.hooks.unit_in_sight = on_sight;
    world.hooks.battle_slot = on_battle;
    world.hooks.mark_order = on_order;
    world.hooks.cursor_probe = on_probe;
    world.hooks.cursor_mode = on_mode;
    world.hooks.cursor_at = on_cursor_at;
    world.hooks.inside_command_rect = on_inside;
    world.hooks.cursor_hits_unit = on_hits;
    world.hooks.probe_footprint = on_footprint;
    world.hooks.drag_held = on_drag;
    world.hooks.command_result = on_result;
    world.hooks.show_command = on_show;
    world.hooks.runtime_rand = on_rand;
    world.chosen = 9;
}

void live(KingdomsUnit& unit, uint32_t flags) {
    unit.flags = flags;
}

void check_drag() {
    World world;
    bind(world);
    world.game.view_x = 10;
    world.game.view_y = 20;
    world.game.drag_x0 = 30 << 16;
    world.game.drag_x1 = 5 << 16;
    world.game.drag_y0 = 40 << 16;
    world.game.drag_z0 = 8 << 16;
    world.game.drag_y1 = 10 << 16;
    world.game.drag_z1 = 2 << 16;
    int32_t left = 0;
    int32_t right = 0;
    int32_t top = 0;
    int32_t bottom = 0;
    oa::kingdoms::sim::orders::order_drag_rectangle(world.game, left, right, top, bottom);
    OA_CHECK(left == -5);
    OA_CHECK(right == 20);
    OA_CHECK(top == -11);
    OA_CHECK(bottom == 16);

    world.game.view_x = 0;
    world.game.view_y = 0;
    world.game.drag_x0 = -2 << 16;
    world.game.drag_x1 = -2 << 16;
    world.game.drag_y0 = 0;
    world.game.drag_z0 = -3 << 16;
    world.game.drag_y1 = 0;
    world.game.drag_z1 = -3 << 16;
    oa::kingdoms::sim::orders::order_drag_rectangle(world.game, left, right, top, bottom);
    OA_CHECK(left == -2);
    OA_CHECK(right == -2);
    OA_CHECK(top == 2);
    OA_CHECK(bottom == 2);
}

void check_selection() {
    World world;
    bind(world);
    world.game.players[0].units_begin = slot_address(2);
    world.game.players[0].units_end = slot_address(0);
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 0);
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(world.game, world.tables) == 0
    );
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 0) == 0
    );

    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(2);
    live(world.units[0], k_alive | 0x1000u | 0x10u);
    world.defs[0].capability_flags = 0x20u;
    world.units[0].def = 0;
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 0);
    live(world.units[0], k_alive);
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 0);
    live(world.units[0], 0x10u);
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 0);

    live(world.units[0], k_alive | 0x10u);
    world.defs[0].capability_flags = 1u;
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 0);
    world.defs[0].capability_flags = 0x20u;
    OA_CHECK(oa::kingdoms::sim::orders::selection_has_weapon(world.game, world.tables) == 1);

    world.defs[0].capability_flags = 1u;
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(world.game, world.tables) == 0
    );
    world.defs[0].capability_flags = 0x800u;
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(world.game, world.tables) == 1
    );
    world.defs[0].capability_flags = 0x1000u;
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(world.game, world.tables) == 1
    );
    world.defs[0].capability_flags = 0x20000000u;
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_has_reclaim_or_animate(world.game, world.tables) == 1
    );

    world.defs[0].capability_flags = 0x200u;
    world.units[1].def = 0;
    world.defs[0].capability_flags = 1u;
    live(world.units[1], k_alive | 0x10u);
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 0) == 0
    );
    world.defs[0].capability_flags = 0x200u;
    live(world.units[0], 0);
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 0) == 1
    );
    live(world.units[0], k_alive | 0x10u);
    world.units[0].def = 0;
    world.units[2].def = 0;
    live(world.units[2], k_alive | 0x10u);
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 0) == 0
    );
    world.defs[0].capability_flags = 0x220u;
    world.units[2].def = 1;
    world.defs[1].capability_flags = 0x200u;
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 1) == 1
    );
    OA_CHECK(
        oa::kingdoms::sim::orders::selection_is_single_transport(world.game, world.tables, 0) == 0
    );
}

void check_append_and_collect() {
    World world;
    bind(world);
    world.game.view_x = 0;
    world.game.view_y = 0;
    world.units[0].pos_x = 5 << 16;
    world.units[0].pos_z = 6 << 16;
    world.units[1].pos_x = 5 << 16;
    world.units[1].pos_z = 6 << 16;
    world.units[2].pos_x = 50 << 16;
    world.units[2].pos_z = 6 << 16;
    live(world.units[0], k_alive);
    live(world.units[1], k_alive | 0x1000u);
    live(world.units[2], k_alive | 0x10u);
    oa::kingdoms::sim::orders::append_units_in_drag(
        world.game, world.tables, world.local, 0, 10, 0, 10
    );
    OA_CHECK(world.local.count == 1);
    OA_CHECK(world.local.units[0] == &world.units[0]);

    world.game.players[0].allied[0] = 0;
    world.game.players[0].allied[1] = 1;
    world.units[1].seat = 2;
    world.units[2].seat = 1;
    world.units[1].pos_x = 5 << 16;
    live(world.units[1], k_alive);
    world.units[2].flags = 0;
    world.seats[1].index = 1;
    oa::kingdoms::sim::orders::sim_collect_units(
        world.game, world.tables, world.hooks, world.collected, 0, 10, 0, 10
    );
    OA_CHECK(world.collected.count == 0);
    OA_CHECK(world.sight_n == 0);
    world.units[1].seat = 1;
    world.seats[0].index = 0;
    world.sight_answer = 0;
    oa::kingdoms::sim::orders::sim_collect_units(
        world.game, world.tables, world.hooks, world.collected, 0, 10, 0, 10
    );
    OA_CHECK(world.sight_n == 1);
    OA_CHECK(world.collected.count == 0);
    world.sight_answer = 1;
    oa::kingdoms::sim::orders::sim_collect_units(
        world.game, world.tables, world.hooks, world.collected, 0, 10, 0, 10
    );
    OA_CHECK(world.collected.count == 1);
    OA_CHECK(world.collected.units[0] == &world.units[1]);
}

void check_activity() {
    World world;
    bind(world);
    world.units[0].activity = 1;
    world.units[0].script = 0x44;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 1u, 1u, world.hooks);
    OA_CHECK(world.units[0].activity == 1);
    OA_CHECK(world.start_n == 0);
    OA_CHECK(world.send_n == 0);

    world.units[0].activity = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 0x101u, 1u, world.hooks);
    OA_CHECK(world.units[0].activity == 1);
    OA_CHECK(world.start_n == 1);
    OA_CHECK(std::strcmp(world.starts[0], "Activate") == 0);
    OA_CHECK(world.start_script[0] == 0x44);
    OA_CHECK(world.start_a[0] == 0);
    OA_CHECK(world.start_b[0] == 1);
    OA_CHECK(world.send_n == 1);
    OA_CHECK(world.notice.kind == 0x11);
    OA_CHECK(world.notice.slot == 0);
    OA_CHECK(world.notice.activity == 1);
    OA_CHECK(world.send_dest == 0x11223344u);

    world.units[0].activity = 1;
    world.start_n = 0;
    world.send_n = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 1u, 0u, world.hooks);
    OA_CHECK(world.units[0].activity == 0);
    OA_CHECK(std::strcmp(world.starts[0], "Deactivate") == 0);

    world.units[0].activity = 0x08;
    world.start_n = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 0x08u, 0u, world.hooks);
    OA_CHECK(world.units[0].activity == 0);
    OA_CHECK(std::strcmp(world.starts[0], "StopBuilding") == 0);

    world.units[0].activity = 0;
    world.start_n = 0;
    world.callback_n = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 0x04u, 1u, world.hooks);
    OA_CHECK(world.callback_n == 1);
    OA_CHECK(world.callback_code == 0x20);
    OA_CHECK(world.start_n == 0);

    world.units[0].activity = 0;
    world.send_n = 0;
    world.seats[0].status = 3;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 1u, 1u, world.hooks);
    OA_CHECK(world.send_n == 0);
    world.units[0].activity = 0;
    world.seats[0].status = 2;
    world.seats[0].occupied = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 1u, 1u, world.hooks);
    OA_CHECK(world.send_n == 0);
    world.seats[0].occupied = 1;
    world.units[0].activity = 0;
    oa::kingdoms::sim::orders::net_send_unit_activity(world.units[0], 1u, 1u, world.hooks);
    OA_CHECK(world.send_n == 1);
}

void check_marks() {
    World world;
    bind(world);
    live(world.units[0], k_alive);
    live(world.units[1], k_alive | 0x10u);
    live(world.units[2], k_alive);
    world.units[0].def = 0;
    world.units[1].def = 0;
    world.units[2].def = 0;
    world.units[2].script_machine = 1;
    world.machines[1].first = 5;
    world.machines[1].second = 6;
    KingdomsUnit* cursor = &world.units[0];
    world.battle = 0;
    world.hover = nullptr;
    oa::kingdoms::sim::orders::refresh_selected_order_marks(
        world.game, world.tables, &cursor, world.hooks
    );
    OA_CHECK(world.mark_n == 2);
    OA_CHECK(world.marks[0].unit == &world.units[0]);
    OA_CHECK(world.marks[0].mask == 0x3fu);
    OA_CHECK(world.marks[0].a == 1);
    OA_CHECK(world.marks[0].b == 1);
    OA_CHECK(world.marks[1].unit == &world.units[1]);
    OA_CHECK(world.marks[1].mask == 0x3fu);
    OA_CHECK(world.marks[1].a == 0);
    OA_CHECK(world.marks[1].b == 1);
    OA_CHECK(world.machines[1].first == 0);
    OA_CHECK(world.machines[1].second == 0);

    world.battle = 1;
    world.mark_n = 0;
    oa::kingdoms::sim::orders::refresh_selected_order_marks(
        world.game, world.tables, &cursor, world.hooks
    );
    OA_CHECK(world.mark_n == 2);
    OA_CHECK(world.marks[1].unit == &world.units[1]);
    OA_CHECK(world.marks[1].a == 1);
    OA_CHECK(world.marks[1].b == 1);
    world.battle = 0;

    world.mark_n = 0;
    world.defs[0].build_list_b = 1;
    world.defs[0].capability_flags = 0x800u;
    world.machines[1].first = 5;
    oa::kingdoms::sim::orders::refresh_selected_order_marks(
        world.game, world.tables, &cursor, world.hooks
    );
    OA_CHECK(world.mark_n == 3);
    OA_CHECK(world.marks[2].unit == &world.units[2]);
    OA_CHECK(world.marks[2].mask == 0x21u);
    OA_CHECK(world.marks[2].a == 1);
    OA_CHECK(world.marks[2].b == 0);
    OA_CHECK(world.machines[1].first == 5);
}

void check_cursor() {
    World world;
    bind(world);
    int marker = 0;
    world.game.mouse_x = 3;
    world.game.mouse_y = 4;
    world.game.hot_ids = 1;
    world.game.hot_index = 1;
    world.hot[0] = 1;
    live(world.units[1], k_alive);
    world.units[1].slot_index = 1;
    world.units[1].def = 0;
    world.defs[0].extent_width_y = 0;
    world.defs[0].extent_width_z = static_cast<int32_t>(0x7fff0000u);
    world.defs[0].extent_width_x = 0x10000;
    uint16_t slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 0);
    OA_CHECK(world.probe_n == 1);
    OA_CHECK(world.probe_grid == &marker);
    OA_CHECK(world.probe_x == 3);
    OA_CHECK(world.probe_y == 4);

    world.defs[0].extent_width_z = 0;
    world.defs[0].extent_width_x = 1;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 1);

    world.game.hot_index = 2;
    world.hot[0] = 1;
    world.hot[1] = 2;
    world.units[1].def = 0;
    world.units[2].def = 1;
    live(world.units[2], k_alive);
    world.units[2].slot_index = 2;
    world.defs[0].extent_width_y = 0;
    world.defs[0].extent_width_z = 0x10000;
    world.defs[0].extent_width_x = 1;
    world.defs[1].extent_width_y = 0;
    world.defs[1].extent_width_z = 0;
    world.defs[1].extent_width_x = 1;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 2);

    world.game.hot_index = 1;
    world.defs[0].extent_width_y = 0x10000;
    world.defs[0].extent_width_z = static_cast<int32_t>(0x7ff77fffu);
    world.defs[0].extent_width_x = 0x10000;
    world.units[1].def = 0;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 1);

    world.units[1].flags = k_alive | 0x1u;
    world.units[1].carrier = slot_address(2);
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 1);
    world.units[1].flags = k_alive;
    world.units[1].carrier = 0;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 0);
    live(world.units[2], k_alive);
    world.units[2].slot_index = 2;
    world.units[1].carrier = slot_address(2);
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 2);

    world.mode = 1;
    world.game.hot_ids = 0;
    world.inside = 0;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 0);
    world.inside = 1;
    world.game.plot_count = 2;
    world.game.mouse_x = 10;
    world.game.mouse_y = 10;
    world.plots[0].id = 1;
    world.plots[0].x = 12;
    world.plots[0].z = 10;
    world.plots[1].id = 2;
    world.plots[1].x = 10;
    world.plots[1].z = 11;
    world.units[1].flags = k_alive | 0x1u;
    world.units[1].carrier = 0;
    world.units[2].flags = k_alive | 0x1u;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 2);
    world.plots[0].x = 12;
    world.plots[0].z = 10;
    world.plots[1].x = 14;
    world.plots[1].z = 10;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 0);
    world.plots[0].id = 1;
    world.plots[0].x = 11;
    world.plots[0].z = 11;
    world.plots[1].x = 12;
    world.plots[1].z = 10;
    slot = oa::kingdoms::sim::orders::unit_under_cursor(
        world.game, world.tables, &marker, world.hooks
    );
    OA_CHECK(slot == 1);
}

void check_dispatch() {
    World world;
    bind(world);
    int32_t point[2] = {8, 9};
    int marker = 0;
    world.game.command_flags = 0;
    world.game.order_mode = 1;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.show_n == 1);
    OA_CHECK(world.show_value == 0x13);
    OA_CHECK(world.footprint_n == 0);

    world.show_n = 0;
    world.game.command_flags = 1u;
    world.game.order_mode = 0x0e;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.footprint_n == 0);
    world.game.command_flags = 2u;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.footprint_n == 1);
    OA_CHECK(world.show_value == 0x13);

    world.game.order_mode = 1;
    world.game.command_flags = 4u;
    world.drag_answer = 0;
    world.mode = 0;
    world.game.hot_ids = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_n == 1);
    OA_CHECK(world.result_command == 1u);
    OA_CHECK(world.result_flag == 0);
    OA_CHECK(world.show_value == 41);

    world.drag_answer = 1;
    world.game.players[0].units_begin = slot_address(1);
    world.game.players[0].units_end = slot_address(0);
    world.show_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.show_value == 0x13);

    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(0);
    live(world.units[0], k_alive | 0x10u);
    world.defs[0].capability_flags = 0x20u;
    world.result_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_command == 3u);
    OA_CHECK(world.result_flag == 1);

    world.defs[0].capability_flags = 0x820u;
    world.game.view_x = 0;
    world.game.view_y = 0;
    world.game.drag_x0 = 0;
    world.game.drag_x1 = 0;
    world.game.drag_y0 = 0;
    world.game.drag_z0 = 0;
    world.game.drag_y1 = 0;
    world.game.drag_z1 = 0;
    world.units[1].pos_x = 100 << 16;
    live(world.units[1], 0);
    world.result_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_command == 0x0cu);

    world.units[1].pos_x = 0;
    live(world.units[1], k_alive);
    world.units[1].seat = 1;
    world.result_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_command == 3u);

    world.defs[0].capability_flags = 0x800u;
    world.result_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_command == 0x0cu);

    world.defs[0].capability_flags = 0x200u;
    world.result_n = 0;
    world.show_n = 0;
    oa::kingdoms::sim::orders::issue_command_at_point(
        world.game, world.tables, point, &marker, world.collected, world.hooks
    );
    OA_CHECK(world.result_command == 6u);
    OA_CHECK(world.result_flag == 1);
}

void issue_at(
    World& world,
    uint32_t command,
    uint32_t& script_id,
    int32_t* point,
    int32_t param_7,
    int32_t& param_6
) {
    oa::kingdoms::sim::orders::sim_issue_build_or_move(
        world.game,
        world.tables,
        world.gesture,
        command,
        script_id,
        point,
        5,
        param_6,
        param_7,
        world.collected,
        world.local,
        world.game.click_clock,
        world.hooks
    );
}

void check_issue() {
    World world;
    bind(world);
    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(1);
    live(world.units[0], k_alive | 0x10u);
    live(world.units[1], k_alive | 0x10u);
    world.units[0].pos_x = 0;
    world.units[1].pos_x = 2 << 16;
    world.units[0].pos_z = 0;
    world.units[1].pos_z = 0;
    world.gesture.flags = 0x8u;
    world.record.marks = 2u;
    world.record.code = 0x2a;
    world.rand_draw = 0x4000;
    int32_t point[3] = {100, 200, 300};
    uint32_t script_id = 9u;
    int32_t param_6 = 5;
    world.game.command_flags = 0x400u;
    world.game.order_mode = 2;
    issue_at(world, 0u, script_id, point, 0, param_6);
    OA_CHECK(world.issue_n == 2);
    OA_CHECK(world.issues[0].has_point);
    OA_CHECK(world.issues[0].point_ptr != point);
    OA_CHECK(world.issues[0].point[0] == 100 - 65536);
    OA_CHECK(world.issues[0].point[1] == 200);
    OA_CHECK(world.issues[0].point[2] == 300);
    OA_CHECK(world.issues[0].shift == 1);
    OA_CHECK(world.issues[0].group == 1);
    OA_CHECK(world.issues[0].tail_a == 0);
    OA_CHECK(world.issues[0].tail_b == 0);
    OA_CHECK(world.issues[0].param_5 == 5);
    OA_CHECK(param_6 == -1);
    OA_CHECK(world.name_n == 2);
    OA_CHECK(std::strcmp(world.names[0], "VTOL_Move") == 0);
    OA_CHECK(std::strcmp(world.names[1], "VTOL_Move") == 0);

    world.issue_n = 0;
    world.name_n = 0;
    param_6 = 5;
    world.game.command_flags = 1u;
    world.units[0].pos_x = 34566;
    world.units[1].pos_x = 156 << 16;
    script_id = 9u;
    world.record.marks = 2u;
    issue_at(world, 0u, script_id, point, 0, param_6);
    OA_CHECK(world.issue_n == 2);
    OA_CHECK(world.issues[0].point_ptr == point);
    OA_CHECK(param_6 == 5);
    bool saw_ground = false;
    for (int i = 0; i < world.name_n; ++i) {
        if (std::strcmp(world.names[i], "Move_Ground") == 0)
            saw_ground = true;
    }
    OA_CHECK(saw_ground);

    world.issue_n = 0;
    world.name_n = 0;
    world.apply_n = 0;
    world.gesture.flags = 1u;
    world.record.marks = 0;
    world.chosen = 4;
    script_id = 0x01000001u;
    param_6 = 5;
    world.units[0].pos_x = 0;
    world.units[1].pos_x = 0;
    world.defs[0].capability_flags = 0x7u;
    issue_at(world, 5u, script_id, nullptr, 0, param_6);
    OA_CHECK(world.apply_n == 1);
    OA_CHECK(world.apply_unit == &world.units[1]);
    OA_CHECK(world.apply_code == 0x2au);
    OA_CHECK(world.issues[0].group == 0);
    OA_CHECK(world.issues[0].shift == 0);
    OA_CHECK(script_id == 0x01000004u);
    OA_CHECK(std::strcmp(world.names[0], "Standing_FireOrder") == 0);
    OA_CHECK(std::strcmp(world.names[1], "Standing_MoveOrder") == 0);
    OA_CHECK(std::strcmp(world.names[2], "Standing_UnitOrder") == 0);

    world.issue_n = 0;
    world.choose_n = 0;
    world.units[0].flags = k_alive | 0x10u;
    world.units[1].flags = k_alive;
    world.gesture.flags = 0x4u;
    world.units[0].def = 0;
    world.defs[0].trait_flags = 0x100u;
    world.units[0].node_list = 1;
    world.nodes[1].script_id = 3;
    world.nodes[1].progress = 10000000;
    world.nodes[1].next = 0;
    world.rand_draw = 0;
    script_id = 9u;
    issue_at(world, 0u, script_id, nullptr, 0, param_6);
    OA_CHECK(world.issue_n == 0);
    OA_CHECK(world.choose_n == 0);

    world.nodes[1].progress = 9999999;
    world.issue_n = 0;
    issue_at(world, 0u, script_id, nullptr, 0, param_6);
    OA_CHECK(world.issue_n == 1);

    world.units[0].node_list = 0;
    world.units[0].flags = k_alive | 0x10u;
    world.units[1].flags = k_alive;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    live(world.units[2], k_alive);
    world.units[2].pos_x = 0;
    world.units[2].pos_z = 0;
    world.units[2].seat = 1;
    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(0);
    world.game.unit_array_begin = slot_address(0);
    world.game.unit_array_end = slot_address(2);
    world.game.players[0].allied[0] = 0;
    world.game.view_x = 0;
    world.game.view_y = 0;
    world.game.drag_x0 = 0;
    world.game.drag_x1 = 20 << 16;
    world.game.drag_y0 = 0;
    world.game.drag_z0 = 0;
    world.game.drag_y1 = 0;
    world.game.drag_z1 = 0;
    world.gesture.flags = 0x1u;
    world.sight_answer = 1;
    world.issue_n = 0;
    world.choose_n = 0;
    world.collected.count = 0;
    world.chosen = 4;
    param_6 = 5;
    script_id = 0;
    world.allowed = 1;
    world.game.click_clock = 0;
    issue_at(world, 4u, script_id, nullptr, 1, param_6);
    OA_CHECK(world.issue_n == 6);
    OA_CHECK(world.issues[0].group == 0);
    OA_CHECK(world.issues[1].group == 1);
    OA_CHECK(world.issues[0].param_6 == 5);
    OA_CHECK(world.issues[5].param_6 == 5);
    OA_CHECK(world.issues[0].tail_a == 1);
    OA_CHECK(world.issues[0].tail_b == 0);
    OA_CHECK(world.choose_n == 6);
    OA_CHECK(world.choose_command == 3u);

    world.game.unit_array_end = slot_address(1);
    world.issue_n = 0;
    world.choose_n = 0;
    world.collected.count = 0;
    live(world.units[1], k_alive);
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    param_6 = 5;
    world.chosen = 4;
    world.game.click_clock = 0;
    issue_at(world, 4u, script_id, nullptr, 1, param_6);
    OA_CHECK(world.issue_n == 1);
    OA_CHECK(world.issues[0].param_6 == 0);
    OA_CHECK(world.issues[0].target == &world.units[1]);
    OA_CHECK(world.issues[0].group == 0);
}

#ifndef _WIN32
void expect_end(const char* expected, void (*call)()) {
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

std::unique_ptr<World> held;

void call_full_local() {
    held->local.capacity = 0;
    held->units[0].flags = k_alive;
    held->units[0].pos_x = 0;
    held->game.view_x = 0;
    held->game.view_y = 0;
    oa::kingdoms::sim::orders::append_units_in_drag(
        held->game, held->tables, held->local, 0, 10, 0, 10
    );
}

void call_full_drag() {
    held->collected.capacity = 0;
    held->units[1].flags = k_alive;
    held->units[1].pos_x = 0;
    held->units[1].seat = 1;
    held->game.view_x = 0;
    held->game.view_y = 0;
    oa::kingdoms::sim::orders::sim_collect_units(
        held->game, held->tables, held->hooks, held->collected, 0, 10, 0, 10
    );
}

void call_unset_player() {
    held->hooks.player_from_ref = nullptr;
    held->units[1].flags = k_alive;
    held->units[1].pos_x = 0;
    held->game.view_x = 0;
    held->game.view_y = 0;
    oa::kingdoms::sim::orders::sim_collect_units(
        held->game, held->tables, held->hooks, held->collected, 0, 10, 0, 10
    );
}

void check_ends() {
    held = std::make_unique<World>();
    bind(*held);
    expect_end("list full: local_units\n", call_full_local);
    expect_end("list full: drag_units\n", call_full_drag);
    expect_end("not implemented: player_from_ref\n", call_unset_player);
    held.reset();
    g = nullptr;
}
#endif

void check_armed_move() {
    World world;
    bind(world);
    world.game.order_mode = 2;
    world.game.players[0].units_begin = slot_address(0);
    world.game.players[0].units_end = slot_address(0);
    live(world.units[0], k_alive | 0x10u);
    uint32_t state = 1u;
    oa::kingdoms::sim::orders::issue_move_when_command_armed(
        world.game, world.tables, world.gesture, world.collected, world.local, state, world.hooks
    );
    OA_CHECK(world.choose_n == 0);
    world.game.order_mode = 1;
    world.allowed = 0;
    oa::kingdoms::sim::orders::issue_move_when_command_armed(
        world.game, world.tables, world.gesture, world.collected, world.local, state, world.hooks
    );
    OA_CHECK(world.choose_n == 0);
    world.allowed = 1;
    world.defs[0].capability_flags = 0;
    world.chosen = 0;
    oa::kingdoms::sim::orders::issue_move_when_command_armed(
        world.game, world.tables, world.gesture, world.collected, world.local, state, world.hooks
    );
    OA_CHECK(world.choose_n == 1);
    OA_CHECK(world.choose_command == 1u);
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::sim::orders::issue_orders_not_implemented.size() == 0u);
    check_drag();
    check_selection();
    check_append_and_collect();
    check_activity();
    check_marks();
    check_cursor();
    check_dispatch();
    check_issue();
    check_armed_move();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
