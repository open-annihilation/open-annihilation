// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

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
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::OrderCommandHooks;
using oa::kingdoms::sim::orders::OrderCommandWorld;
using oa::kingdoms::sim::orders::OrderPoint;
using oa::kingdoms::sim::orders::order_command_allowed_without_target;
using oa::kingdoms::sim::orders::order_commands_not_implemented;
using oa::kingdoms::sim::orders::sim_resolve_order_command;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_finished = 0x20u;
constexpr uint32_t k_airbase = 0x04000000u;
constexpr uint32_t k_weapon = 0x20u;
constexpr uint32_t k_guard = 0x40u;
constexpr uint32_t k_patrol = 0x80u;
constexpr uint32_t k_move = 0x100u;
constexpr uint32_t k_transport = 0x200u;
constexpr uint32_t k_reclaim = 0x800u;
constexpr uint32_t k_resurrect = 0x1000u;
constexpr uint32_t k_dgun = 0x4000u;
constexpr uint32_t k_animate = 0x20000000u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_dropped = 0x20u;
constexpr uint32_t k_to_air = 0x4000u;
constexpr uint32_t k_no_air = 0x8000u;
constexpr uint32_t k_blocking = 0x20u;
constexpr uint32_t k_frozen = 0x20000u;
constexpr uint32_t k_mark = 0x2000u;

struct Stage {
    KingdomsGame game{};
    KingdomsUnit units[4]{};
    KingdomsUnitDef defs[4]{};
    KingdomsPlayer players[4]{};
    KingdomsWeapon weapons[4]{};
    KingdomsFeature feature_defs[8]{};
    MapPlot cells[4]{};
    uint16_t sight[32]{};
    uint32_t type_bits[4]{};
    OrderCommandWorld world{};
    OrderCommandHooks hooks{};
    char log[80]{};
    int log_n = 0;
    int32_t attack = 0;
    int32_t reclaim = 0;
    int32_t load = 0;
    int32_t load_arg = -1;
    uint32_t selected = 0;
    int selected_n = 0;
    uint32_t selected_seen[4]{};
    int32_t accepts = 1;
    float mana = 0.f;
    int32_t reach_point_v = 1;
    int32_t reach_again_v = 0;
    int32_t reach_target_v = 0;
    int32_t reach_last_v = 1;
    uint32_t reach_index = 0;
    int32_t repair = 0;
    int32_t reclaim_unit = 0;
    int32_t load_unit = 0;
    uint8_t ground = 0;
    uint8_t stone = 0;
    uint8_t freeze = 0;
    uint8_t resurrect = 0;
    uint8_t animate = 0;
    uint8_t reclaim_feature = 0;
    const MapPlot* cell = nullptr;
    int feature_n = 0;
};

Stage* active = nullptr;

void note(char mark) {
    if (active->log_n < static_cast<int>(sizeof active->log) - 1)
        active->log[active->log_n++] = mark;
}

int32_t plain_attack() {
    note('A');
    return active->attack;
}

int32_t plain_reclaim() {
    note('R');
    return active->reclaim;
}

int32_t plain_load(int32_t which) {
    note('L');
    active->load_arg = which;
    return active->load;
}

const MapPlot* feature_under(const OrderPoint&) {
    note('F');
    ++active->feature_n;
    return active->cell;
}

uint8_t feature_resurrectable(const MapPlot*) {
    note('s');
    return active->resurrect;
}

uint8_t feature_animatable(const MapPlot*) {
    note('a');
    return active->animate;
}

uint8_t feature_reclaimable(const MapPlot*) {
    note('c');
    return active->reclaim_feature;
}

uint32_t selected_weapon(const KingdomsUnit&) {
    note('W');
    if (active->selected_n < 4)
        active->selected_seen[active->selected_n++] = active->selected;
    return active->selected;
}

uint8_t behavior_ground(const KingdomsWeapon&) {
    note('g');
    return active->ground;
}

uint8_t behavior_stone(const KingdomsWeapon&) {
    note('t');
    return active->stone;
}

uint8_t behavior_freeze(const KingdomsWeapon&) {
    note('z');
    return active->freeze;
}

int32_t weapon_accepts(const KingdomsWeapon&, const KingdomsUnit&) {
    note('p');
    return active->accepts;
}

float special_mana(const KingdomsWeapon&, const KingdomsUnit&) {
    note('m');
    return active->mana;
}

int32_t reach_point(const KingdomsUnit&, const OrderPoint*, uint32_t index) {
    note('1');
    active->reach_index = index;
    return active->reach_point_v;
}

int32_t reach_point_again(const KingdomsUnit&, const OrderPoint*, uint32_t index) {
    note('2');
    active->reach_index = index;
    return active->reach_again_v;
}

int32_t reach_target(const KingdomsUnit&, const KingdomsUnit&, uint32_t index) {
    note('3');
    active->reach_index = index;
    return active->reach_target_v;
}

int32_t reach_target_last(const KingdomsUnit&, const KingdomsUnit&, uint32_t index) {
    note('4');
    active->reach_index = index;
    return active->reach_last_v;
}

int32_t can_repair(const KingdomsUnit&, const KingdomsUnit&) {
    note('r');
    return active->repair;
}

int32_t can_reclaim_unit(const KingdomsUnit&, const KingdomsUnit&) {
    note('u');
    return active->reclaim_unit;
}

int32_t can_load(const KingdomsUnit&, const KingdomsUnit&) {
    note('l');
    return active->load_unit;
}

void bind(Stage& stage) {
    OrderCommandHooks& hooks = stage.hooks;
    hooks.plain_attack_unit = plain_attack;
    hooks.plain_reclaim_unit = plain_reclaim;
    hooks.plain_load_unit = plain_load;
    hooks.feature_under = feature_under;
    hooks.feature_resurrectable = feature_resurrectable;
    hooks.feature_animatable = feature_animatable;
    hooks.feature_reclaimable = feature_reclaimable;
    hooks.selected_weapon = selected_weapon;
    hooks.behavior_ground = behavior_ground;
    hooks.behavior_stone = behavior_stone;
    hooks.behavior_freeze = behavior_freeze;
    hooks.weapon_accepts = weapon_accepts;
    hooks.special_mana_cost = special_mana;
    hooks.reach_point = reach_point;
    hooks.reach_point_again = reach_point_again;
    hooks.reach_target = reach_target;
    hooks.reach_target_last = reach_target_last;
    hooks.can_repair = can_repair;
    hooks.can_reclaim_unit = can_reclaim_unit;
    hooks.can_load = can_load;
}

void ready(Stage& stage) {
    active = &stage;
    stage.units[1].flags = k_alive;
    stage.units[1].def = 1;
    stage.units[1].seat = 1;
    stage.units[1].motion = 1;
    stage.units[1].weapons[0].weapon = 1;
    stage.units[1].weapons[1].weapon = 1;
    stage.units[1].weapons[2].weapon = 1;
    stage.defs[1].no_target = 1;
    stage.players[1].index = 0;
    stage.players[1].units_live = 1;
    stage.players[1].los_pitch = 8;
    stage.players[1].los_rows = 8;
    stage.weapons[1].behavior = 1;
    stage.world.units = stage.units;
    stage.world.unit_count = 4;
    stage.world.definitions = stage.defs;
    stage.world.definition_count = 4;
    stage.world.players = stage.players;
    stage.world.player_count = 4;
    stage.world.weapons = stage.weapons;
    stage.world.weapon_count = 4;
    stage.world.feature_defs = stage.feature_defs;
    stage.world.feature_def_limit = 8;
    stage.world.type_bits = stage.type_bits;
    stage.world.type_bit_words = 4;
    stage.world.sight_words = stage.sight;
    stage.world.sight_word_count = 32;
    stage.world.features = stage.cells;
    stage.world.feature_count = 4;
    bind(stage);
}

KingdomsUnit& actor(Stage& stage) {
    return stage.units[1];
}

KingdomsUnit& foe(Stage& stage) {
    stage.units[2].flags = k_alive;
    stage.units[2].def = 1;
    stage.units[2].seat = 1;
    return stage.units[2];
}

void hostile(Stage& stage) {
    stage.players[1].allied[0] = 0;
    stage.players[1].units_live = 1;
}

void ally(Stage& stage) {
    stage.players[1].allied[0] = 1;
    stage.players[1].units_live = 1;
}

int32_t resolve(Stage& stage, uint32_t command, KingdomsUnit* target, const OrderPoint* point) {
    stage.log_n = 0;
    stage.log[0] = 0;
    stage.feature_n = 0;
    stage.selected_n = 0;
    stage.load_arg = -1;
    return sim_resolve_order_command(
        command, actor(stage), target, point, stage.game, stage.world, stage.hooks
    );
}

int32_t allowed(Stage& stage, uint32_t command) {
    stage.log_n = 0;
    stage.log[0] = 0;
    stage.load_arg = -1;
    return order_command_allowed_without_target(command, stage.game, stage.world, stage.hooks);
}

OrderPoint point_at(int32_t x, int32_t y, int32_t z) {
    OrderPoint point{};
    point.x = x;
    point.y = y;
    point.z = z;
    return point;
}

#ifndef _WIN32
void expect_abort(const char* name) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            Stage stage;
            ready(stage);
            stage.hooks.selected_weapon = nullptr;
            stage.defs[1].capability_flags = k_weapon;
            stage.attack = 1;
            resolve(stage, 3, nullptr, nullptr);
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void test_names() {
    std::printf("not implemented %zu\n", order_commands_not_implemented.size());
    OA_CHECK(order_commands_not_implemented.size() == 0);
}

void test_refused_early() {
    Stage stage;
    ready(stage);
    actor(stage).flags = 0;
    OA_CHECK(resolve(stage, 1, nullptr, nullptr) == 0x13);
    OA_CHECK(stage.log_n == 0);
    actor(stage).flags = k_alive | k_held;
    OA_CHECK(resolve(stage, 1, nullptr, nullptr) == 0x13);
    OA_CHECK(resolve(stage, 0, nullptr, nullptr) == 0x13);
    OA_CHECK(resolve(stage, 10, nullptr, nullptr) == 0x13);
    OA_CHECK(resolve(stage, 11, nullptr, nullptr) == 0x13);
    OA_CHECK(resolve(stage, 13, nullptr, nullptr) == 0x13);
    OA_CHECK(resolve(stage, 15, nullptr, nullptr) == 0x13);
    actor(stage).flags = k_alive;
    actor(stage).def = 0;
    const OrderPoint point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 10, nullptr, &point) == 0x13);
}

void test_plain_search() {
    Stage stage;
    ready(stage);
    OA_CHECK(allowed(stage, 2) == 0);
    OA_CHECK(stage.log_n == 0);
    stage.world.plain_stays_move = 1;
    OA_CHECK(allowed(stage, 1) == 0);
    OA_CHECK(stage.log_n == 0);
    stage.world.plain_stays_move = 0x80;
    OA_CHECK(allowed(stage, 1) == 0);
    stage.world.plain_stays_move = 0;
    stage.game.command_flags = 8;
    OA_CHECK(allowed(stage, 1) == 0);
    stage.game.command_flags = 0x10;
    OA_CHECK(allowed(stage, 1) == 0);
    stage.game.command_flags = 0x18;
    stage.attack = 7;
    OA_CHECK(allowed(stage, 1) == 1);
    OA_CHECK(std::strcmp(stage.log, "A") == 0);
    stage.attack = 0;
    stage.reclaim = 4;
    OA_CHECK(allowed(stage, 1) == 1);
    OA_CHECK(std::strcmp(stage.log, "AR") == 0);
    stage.reclaim = 0;
    stage.load = 0;
    OA_CHECK(allowed(stage, 1) == 0);
    OA_CHECK(stage.load_arg == 1);
    stage.load = -1;
    OA_CHECK(allowed(stage, 1) == 1);
    stage.attack = 0;
    OA_CHECK(allowed(stage, 3) == 0);
    stage.attack = 2;
    OA_CHECK(allowed(stage, 3) == 1);
    stage.load = 0;
    OA_CHECK(allowed(stage, 6) == 0);
    OA_CHECK(stage.load_arg == 0);
    stage.load = 5;
    OA_CHECK(allowed(stage, 6) == 1);
    stage.reclaim = 0;
    OA_CHECK(allowed(stage, 0x0c) == 0);
    stage.reclaim = 9;
    OA_CHECK(allowed(stage, 0x0c) == 1);
    OA_CHECK(allowed(stage, 0x0d) == 0);
}

void test_both_null_orders() {
    Stage stage;
    ready(stage);
    stage.game.command_flags = 0x18;
    stage.attack = 1;
    OA_CHECK(resolve(stage, 1, nullptr, nullptr) == 0x13);
    OA_CHECK(std::strcmp(stage.log, "A") == 0);
    stage.load = 0;
    OA_CHECK(resolve(stage, 6, nullptr, nullptr) == 0x13);
    stage.load = 1;
    OA_CHECK(resolve(stage, 6, nullptr, nullptr) == 0x0c);
    OA_CHECK(stage.load_arg == 0);
    stage.reclaim = 1;
    OA_CHECK(resolve(stage, 0x0c, nullptr, nullptr) == 0x0b);
    stage.defs[1].capability_flags = k_weapon;
    stage.attack = 1;
    OA_CHECK(resolve(stage, 3, nullptr, nullptr) == 1);
    OA_CHECK(stage.log[0] == 'A');
    stage.weapons[1].flags = k_dropped;
    OA_CHECK(resolve(stage, 3, nullptr, nullptr) == 2);
    KingdomsUnit& target = foe(stage);
    hostile(stage);
    stage.weapons[1].flags = 0;
    OA_CHECK(resolve(stage, 0x101, &target, nullptr) == 0x11);
}

void test_move_patrol_transport_build() {
    Stage stage;
    ready(stage);
    const OrderPoint point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 2, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = k_move;
    OA_CHECK(resolve(stage, 2, nullptr, &point) == 0x0e);
    stage.defs[1].capability_flags = k_patrol;
    OA_CHECK(resolve(stage, 9, nullptr, &point) == 7);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 9, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = k_transport;
    OA_CHECK(resolve(stage, 5, nullptr, &point) == 0x0d);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 5, nullptr, &point) == 0x13);
    stage.defs[1].build_list_b = 1;
    OA_CHECK(resolve(stage, 14, nullptr, &point) == 0x10);
    actor(stage).motion = 0;
    OA_CHECK(resolve(stage, 14, nullptr, &point) == 0x13);
    actor(stage).motion = 1;
    stage.defs[1].build_list_b = 0;
    OA_CHECK(resolve(stage, 14, nullptr, &point) == 0x13);
    OA_CHECK(resolve(stage, 14, nullptr, nullptr) == 0x13);
}

void test_guard_repair_load() {
    Stage stage;
    ready(stage);
    KingdomsUnit& target = foe(stage);
    const OrderPoint point = point_at(0, 0, 0);
    stage.defs[1].capability_flags = k_guard;
    hostile(stage);
    OA_CHECK(resolve(stage, 7, &target, nullptr) == 0x13);
    ally(stage);
    OA_CHECK(resolve(stage, 7, &target, nullptr) == 5);
    stage.defs[2] = stage.defs[1];
    target.def = 2;
    stage.defs[2].trait_flags = k_fly;
    OA_CHECK(resolve(stage, 7, &target, nullptr) == 0x13);
    stage.defs[1].trait_flags = k_fly;
    OA_CHECK(resolve(stage, 7, &target, nullptr) == 5);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 7, &target, &point) == 0x13);

    stage.repair = 1;
    OA_CHECK(resolve(stage, 8, &target, nullptr) == 6);
    OA_CHECK(std::strcmp(stage.log, "r") == 0);
    stage.repair = 0;
    stage.reclaim_unit = 1;
    OA_CHECK(resolve(stage, 8, &target, nullptr) == 6);
    OA_CHECK(std::strcmp(stage.log, "ru") == 0);
    stage.reclaim_unit = 0;
    OA_CHECK(resolve(stage, 8, &target, nullptr) == 0x13);
    hostile(stage);
    stage.repair = 1;
    OA_CHECK(resolve(stage, 8, &target, nullptr) == 0x13);

    ally(stage);
    stage.load_unit = 0;
    OA_CHECK(resolve(stage, 6, &target, nullptr) == 0x13);
    stage.load_unit = 1;
    stage.load = 0;
    OA_CHECK(resolve(stage, 6, &target, nullptr) == 0x13);
    OA_CHECK(stage.load_arg == 0);
    stage.load = 1;
    OA_CHECK(resolve(stage, 6, &target, nullptr) == 0x0c);
    OA_CHECK(resolve(stage, 6, nullptr, &point) == 0x13);
}

void test_command_two_branches() {
    Stage stage;
    ready(stage);
    KingdomsUnit& target = foe(stage);
    const OrderPoint point = point_at(0, 0, 0);
    stage.defs[1].capability_flags = k_move | k_resurrect;
    stage.sight[0] = 1;
    stage.game.periodic_seat = 0;
    stage.resurrect = 1;
    stage.cell = &stage.cells[0];
    OA_CHECK(resolve(stage, 2, nullptr, &point) == 0x0a);
    OA_CHECK(std::strcmp(stage.log, "Fs") == 0);
    stage.resurrect = 0;
    stage.defs[1].capability_flags = k_move | k_animate;
    stage.animate = 1;
    OA_CHECK(resolve(stage, 2, nullptr, &point) == 0x0a);
    ally(stage);
    stage.defs[1].capability_flags = k_move;
    stage.repair = 1;
    OA_CHECK(resolve(stage, 2, &target, nullptr) == 6);
    stage.repair = 0;
    stage.load_unit = 1;
    stage.load = 1;
    OA_CHECK(resolve(stage, 2, &target, nullptr) == 0x0c);
    OA_CHECK(stage.load_arg == 1);
    stage.load = 0;
    stage.defs[1].capability_flags = k_move | k_guard;
    OA_CHECK(resolve(stage, 2, &target, nullptr) == 5);
    stage.cells[0].marks = k_mark;
    stage.cell = &stage.cells[0];
    const OrderPoint marked = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 2, &target, &marked) == 0x0e);
    actor(stage).motion = 0;
    OA_CHECK(resolve(stage, 2, &target, nullptr) == 0x0e);
}

void test_plain_command_branches() {
    Stage stage;
    ready(stage);
    KingdomsUnit& target = foe(stage);
    stage.game.local_seat = 3;
    target.seat_byte = 3;
    target.flags = k_alive | k_finished;
    hostile(stage);
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x0f);
    target.build_remaining = 1.f;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x11);
    target.build_remaining = -0.f;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x0f);
    target.build_remaining = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x0f);
    target.build_remaining = 0.f;
    target.occupy_follow = 0x01000000u;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x11);
    target.occupy_follow = 0;
    target.carrier = 3;
    stage.units[3].flags = k_alive;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x11);
    stage.units[3].flags = k_airbase;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x0f);
    target.carrier = 0;
    target.flags = k_alive;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x11);
    ally(stage);
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x12);
    stage.players[1].units_live = 0;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x11);
    stage.players[1].units_live = 1;
    target.flags = k_alive | k_held;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x13);

    const OrderPoint point = point_at(0, 0, 0);
    stage.sight[0] = 1;
    stage.defs[1].capability_flags = k_resurrect;
    stage.resurrect = 1;
    stage.cell = &stage.cells[0];
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x12);
    stage.resurrect = 0;
    stage.defs[1].capability_flags = k_animate;
    stage.animate = 1;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x12);
    stage.animate = 0;
    stage.defs[1].capability_flags = k_reclaim;
    stage.reclaim_feature = 1;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x12);
    stage.reclaim_feature = 0;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x13);

    stage.world.plain_stays_move = 1;
    hostile(stage);
    target.flags = k_alive;
    stage.defs[1].capability_flags = k_weapon;
    stage.weapons[1].flags = k_dropped;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 2);
    stage.weapons[1].flags = 0;
    stage.defs[1].capability_flags = 0;
    stage.repair = 1;
    ally(stage);
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 6);
    stage.repair = 0;
    target.flags = k_alive | k_finished;
    target.seat_byte = 3;
    OA_CHECK(resolve(stage, 1, &target, nullptr) == 0x0f);
    target.flags = k_alive;
    stage.defs[1].capability_flags = k_resurrect;
    stage.resurrect = 1;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x0a);
    stage.defs[1].capability_flags = k_reclaim;
    stage.reclaim_feature = 1;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x0b);
    stage.reclaim_feature = 0;
    stage.defs[1].capability_flags = k_move;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x0e);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 1, nullptr, &point) == 0x13);
}

void test_special_mana() {
    Stage stage;
    ready(stage);
    const OrderPoint point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 4, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = k_dgun;
    actor(stage).mana_current = 1.f;
    stage.mana = 2.f;
    OA_CHECK(resolve(stage, 4, nullptr, &point) == 3);
    stage.mana = 1.f;
    OA_CHECK(resolve(stage, 4, nullptr, &point) == 1);
    actor(stage).mana_current = 2.f;
    stage.mana = 1.f;
    OA_CHECK(resolve(stage, 4, nullptr, &point) == 1);
    stage.mana = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(resolve(stage, 4, nullptr, &point) == 1);
}

void test_attack_paths() {
    Stage stage;
    ready(stage);
    const OrderPoint point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = k_weapon;
    stage.selected = 0x102;
    stage.weapons[1].flags = 0;
    stage.units[1].weapons[2].weapon = 2;
    stage.weapons[2].flags = k_dropped;
    stage.weapons[2].behavior = 1;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 2);

    stage.selected = 0;
    stage.weapons[1].flags = k_dropped;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 2);
    stage.weapons[1].flags = 0;
    actor(stage).motion = 0;
    stage.reach_point_v = 0;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    OA_CHECK(std::strcmp(stage.log, "WW1") == 0);
    stage.reach_point_v = 1;
    stage.weapons[1].flags = k_to_air;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    OA_CHECK(std::strchr(stage.log, '2') == nullptr);
    stage.weapons[1].flags = 0;
    stage.reach_again_v = 0;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 1);
    stage.reach_again_v = 1;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    OA_CHECK(stage.reach_index == 0);

    KingdomsUnit& target = foe(stage);
    hostile(stage);
    stage.reach_target_v = 1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.reach_target_v = 0;
    stage.reach_last_v = 0;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.reach_last_v = 1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 1);
    stage.selected = 0x100;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 1);
    OA_CHECK(stage.reach_index == 0x100);
    stage.type_bits[0] = 1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.type_bits[0] = 0;
    target.type_index = 32;
    stage.type_bits[1] = 1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.type_bits[1] = 0;
    target.type_index = 31;
    stage.type_bits[0] = 0x80000000u;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.type_bits[0] = 0;
    target.type_index = 0;
    stage.stone = 1;
    stage.defs[1].special_flags = 2;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.stone = 0;
    stage.freeze = 1;
    stage.defs[1].special_flags = 4;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.freeze = 0;
    ally(stage);
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);

    actor(stage).motion = 1;
    hostile(stage);
    stage.accepts = 0;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.accepts = -1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.accepts = 1;
    stage.weapons[1].flags = 0;
    target.flags = k_alive | 1u;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 1);
    stage.weapons[1].flags = k_to_air;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    target.flags = k_alive | 2u;
    stage.weapons[1].flags = k_no_air;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    stage.weapons[1].flags = 0;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 1);
    stage.type_bits[0] = 1;
    OA_CHECK(resolve(stage, 3, &target, nullptr) == 3);
    OA_CHECK(std::strchr(stage.log, 't') == nullptr);

    stage.type_bits[0] = 0;
    ally(stage);
    stage.ground = 0;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 1);
    stage.ground = 1;
    stage.cell = nullptr;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.cells[0].feature = 0xffff;
    stage.cell = &stage.cells[0];
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.cells[0].feature = 0xfffa;
    stage.game.feature_def_count = 0x10000;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.cells[0].feature = 4;
    stage.game.feature_def_count = 4;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.cells[0].feature = 3;
    stage.feature_defs[3].flags = k_blocking;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.feature_defs[3].flags = k_frozen;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.feature_defs[3].flags = k_blocking | k_frozen;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 1);
    stage.cells[1].feature = 0xfffe;
    stage.cells[1].back_x = 1;
    stage.game.map_tiles_x = 1;
    stage.game.feature_def_count = 0;
    stage.cells[0].feature = 0;
    stage.feature_defs[0].flags = k_blocking | k_frozen;
    stage.cell = &stage.cells[1];
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 1);
    stage.cells[0].feature = 0xfffa;
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 3);
    stage.cells[2].feature = 0xfffe;
    stage.cells[2].back_z = 1;
    stage.cells[0].feature = 0;
    stage.cells[1].feature = 1;
    stage.feature_defs[1].flags = 0;
    stage.game.map_tiles_x = 2;
    stage.cell = &stage.cells[2];
    OA_CHECK(resolve(stage, 3, nullptr, &point) == 1);
}

void test_sight_math() {
    Stage stage;
    ready(stage);
    stage.defs[1].capability_flags = k_reclaim;
    stage.reclaim_feature = 1;
    stage.cell = &stage.cells[0];
    stage.players[1].los_pitch = 8;
    stage.players[1].los_rows = 8;
    stage.sight[0] = 1;
    OrderPoint point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x0b);

    point = point_at(static_cast<int32_t>(0xffe00000u), 0, 0);
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x13);
    OA_CHECK(stage.feature_n == 0);

    point = point_at(32 << 16, 0, 0);
    stage.sight[0] = 0;
    stage.sight[1] = 1;
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x0b);

    point = point_at(0, 128 << 16, 64 << 16);
    stage.sight[1] = 0;
    stage.sight[0] = 1;
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x0b);

    stage.game.periodic_seat = 1;
    stage.sight[0] = 2;
    point = point_at(0, 0, 0);
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x0b);
    stage.game.periodic_seat = 31;
    stage.sight[0] = 1;
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x13);

    stage.game.periodic_seat = 0;
    stage.sight[0] = 0;
    stage.defs[1].capability_flags = k_reclaim;
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x13);
    stage.defs[1].capability_flags = 0;
    OA_CHECK(resolve(stage, 0x0c, nullptr, &point) == 0x13);
}

} // namespace

int main() {
    test_names();
    test_refused_early();
    test_plain_search();
    test_both_null_orders();
    test_move_patrol_transport_build();
    test_guard_repair_load();
    test_command_two_branches();
    test_plain_command_branches();
    test_special_mana();
    test_attack_paths();
    test_sight_math();
#ifndef _WIN32
    expect_abort("selected weapon");
#endif
    return oa::test::check_exit_status();
}
