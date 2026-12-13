// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, filling its slot, spawning one from a message, and removing one.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace units = oa::kingdoms::sim::core::units;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using units::UnitEnv;
using units::UnitMotion;
using units::UnitSpawnMessage;

struct Box {
    KingdomsGame game{};
    KingdomsUnit units[48]{};
    KingdomsUnitDef defs[4]{};
    KingdomsPlayerPool pools[4]{};
    UnitMotion motions[4]{};
    int32_t free_ids[4]{};
    uint32_t draw = 1;
    uint32_t slot_seed = 1;
    oa::kingdoms::sim::combat::ShotEnv shots{};
    oa::kingdoms::sim::visibility::SightHooks sight{};
    UnitEnv env{};
    char log[2048]{};
    int log_n = 0;
    char logged[256]{};
    int logged_n = 0;
    int mark_phase = -1;
    int mark_count = 0;
    int show_count = 0;
    int spawn_count = 0;
    int notify_place = 0;
    int death_count = 0;
    int death_zero = -1;
    int word_n = 0;
    int word_results[4]{3, 2, 0, 0};
    int word_three = 0;
    int word_two = 0;
    uint32_t word_three_id = 0;
    uint32_t limit_seat = 0;
    uint32_t limit_type = 0;
    int32_t limit_count = -1;
    int32_t limit_result = 1;
    int null_construct = 0;
    int activity_arg = -1;
    int owner_sight = -1;
    int other_a = -1;
    int other_b = -1;
    int carry_n = 0;
    int carry[4]{};
    int feat_n = 0;
    int feat[4][4]{};
};

Box& box() {
    static Box held;
    return held;
}

void add(const char* text) {
    Box& self = box();
    const int room = static_cast<int>(sizeof self.log) - self.log_n;
    if (room <= 1)
        return;
    const int wrote =
        std::snprintf(self.log + self.log_n, static_cast<std::size_t>(room), "%s", text);
    if (wrote > 0)
        self.log_n += wrote;
}

void on_show(void*, KingdomsUnit&) {
    ++box().show_count;
    add("show ");
}

void on_mark(void*, oa::kingdoms::KingdomsPhaseTimer&, int32_t phase) {
    box().mark_phase = phase;
    ++box().mark_count;
    add("mark ");
}

void on_clear(void*, KingdomsUnit&, int32_t slot) {
    char item[16];
    std::snprintf(item, sizeof item, "c%d ", slot);
    add(item);
}

void on_ready_slot(void*, KingdomsUnit&, int32_t slot) {
    char item[16];
    std::snprintf(item, sizeof item, "r%d ", slot);
    add(item);
}

void on_assign(void*, KingdomsUnit&, int32_t which) {
    char item[16];
    std::snprintf(item, sizeof item, "asg%d ", which);
    add(item);
}

void* on_construct(void*, void* block, KingdomsUnit&) {
    add("ctor ");
    if (box().null_construct != 0)
        return nullptr;
    return block;
}

void on_destroy(void*, void*, KingdomsUnit&) {
    add("dtor ");
}

void on_bind(void*, KingdomsUnit&) {
    add("bind ");
}

void on_ready(void*, KingdomsUnit&) {
    add("ready ");
}

int32_t on_limit(void*, uint32_t seat, uint32_t type, int32_t count) {
    Box& self = box();
    self.limit_seat = seat;
    self.limit_type = type;
    self.limit_count = count;
    add("limit ");
    return self.limit_result;
}

void on_note_motion(void*, KingdomsUnit&) {
    add("note_m ");
}

void on_note_foot(void*, KingdomsUnit&) {
    add("note_f ");
}

void on_spawn(void*, KingdomsUnit&) {
    ++box().spawn_count;
    add("spawn ");
}

void on_complete(void*, KingdomsUnit&, KingdomsUnit&) {
    add("complete ");
}

void on_activity_send(void*, KingdomsUnit&, int32_t first, int32_t second) {
    char item[24];
    std::snprintf(item, sizeof item, "actsend %d %d ", first, second);
    add(item);
}

void on_mission_place(void*, KingdomsGame&, KingdomsUnit&) {
    add("mplace ");
}

void on_mission_remove(void*, KingdomsGame&, KingdomsUnit&) {
    add("mrem ");
}

void on_notify_place(void*, KingdomsUnit&) {
    ++box().notify_place;
    add("nplace ");
}

void on_notify_remove(void*, KingdomsUnit&) {
    add("nrem ");
}

void on_log(void*, const char* bytes, int32_t length) {
    Box& self = box();
    self.logged_n = length;
    int copy = length;
    if (copy < 0)
        copy = 0;
    if (copy > 200)
        copy = 200;
    std::memcpy(self.logged, bytes, static_cast<std::size_t>(copy));
    self.logged[copy] = '\0';
    add("log ");
}

void on_death(void*, KingdomsUnit&, int32_t zero) {
    ++box().death_count;
    box().death_zero = zero;
    add("death ");
}

void on_hide_owner(void*, KingdomsUnit&, int32_t code) {
    box().owner_sight = code;
    add("hown ");
}

void on_hide_other(void*, KingdomsUnit&, int32_t zero, int32_t zero_b) {
    box().other_a = zero;
    box().other_b = zero_b;
    add("hother ");
}

void on_released(void*, KingdomsUnit&) {
    add("rel ");
}

void on_carry(void*, KingdomsUnit&, int32_t second, int32_t third, int32_t fourth, int32_t fifth) {
    Box& self = box();
    self.carry[0] = second;
    self.carry[1] = third;
    self.carry[2] = fourth;
    self.carry[3] = fifth;
    self.carry_n = 4;
    add("carry ");
}

void on_fly(void*, KingdomsUnit&) {
    add("fly ");
}

void on_feature(
    void*, KingdomsUnit&, int32_t second, int32_t third, int32_t fourth, int32_t fifth
) {
    Box& self = box();
    if (self.feat_n < 4) {
        self.feat[self.feat_n][0] = second;
        self.feat[self.feat_n][1] = third;
        self.feat[self.feat_n][2] = fourth;
        self.feat[self.feat_n][3] = fifth;
        ++self.feat_n;
    }
    add("feat ");
}

void on_activity(void*, KingdomsUnit&, int32_t high_is_five) {
    box().activity_arg = high_is_five;
    add("act ");
}

void on_heap(void*, oa::kingdoms::oa_ref32) {
    add("heap ");
}

void on_script_rel(void*, KingdomsUnit&, int32_t one) {
    char item[16];
    std::snprintf(item, sizeof item, "srel %d ", one);
    add(item);
}

void on_machine(void*, oa::kingdoms::oa_ref32) {
    add("machine ");
}

int32_t on_word(void*, KingdomsGame&) {
    Box& self = box();
    const int index = self.word_n;
    if (self.word_n < 4)
        ++self.word_n;
    add("word ");
    return self.word_results[index];
}

void on_word_three(void*, uint32_t directplay_id) {
    ++box().word_three;
    box().word_three_id = directplay_id;
    add("word3 ");
}

void on_word_two(void*, KingdomsPlayer&) {
    ++box().word_two;
    add("word2 ");
}

void on_run_script(
    void*,
    oa::kingdoms::oa_ref32,
    const char*,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    int32_t
) {
    add("script ");
}

void bind(Box& self) {
    self.env.game = &self.game;
    self.env.units = self.units;
    self.env.unit_count = 8;
    self.env.defs = self.defs;
    self.env.def_count = 4;
    self.env.pools = self.pools;
    self.env.pool_count = 4;
    self.env.draw_state = &self.draw;
    self.env.slot_seed = &self.slot_seed;
    self.env.motion.blocks = self.motions;
    self.env.motion.free_ids = self.free_ids;
    self.env.motion.capacity = 4;
    self.env.motion.free_count = 1;
    self.free_ids[0] = 1;
    self.env.shots = &self.shots;
    self.env.sight = &self.sight;
    self.shots.definitions.items = self.defs;
    self.shots.definitions.count = 4;
    self.shots.calls.context = &self;
    self.shots.calls.run_script = on_run_script;
    units::UnitCalls& calls = self.env.calls;
    calls.context = &self;
    calls.show_finished_unit = on_show;
    calls.mark_phase = on_mark;
    calls.clear_weapon_words = on_clear;
    calls.ready_weapon_slot = on_ready_slot;
    calls.assign_squad = on_assign;
    calls.construct_motion = on_construct;
    calls.destroy_motion = on_destroy;
    calls.bind_script = on_bind;
    calls.note_unit_ready = on_ready;
    calls.seat_type_limit = on_limit;
    calls.note_unit_motion = on_note_motion;
    calls.note_unit_footprint = on_note_foot;
    calls.send_unit_spawn = on_spawn;
    calls.send_build_complete = on_complete;
    calls.send_unit_activity = on_activity_send;
    calls.mission_placed = on_mission_place;
    calls.mission_removed = on_mission_remove;
    calls.notify_placed = on_notify_place;
    calls.notify_removed = on_notify_remove;
    calls.write_log = nullptr;
    calls.send_unit_death = on_death;
    calls.hide_owner_sight = on_hide_owner;
    calls.hide_other_sight = on_hide_other;
    calls.note_unit_released = on_released;
    calls.send_carry_link = on_carry;
    calls.note_flying_release = on_fly;
    calls.place_feature = on_feature;
    calls.notify_activity = on_activity;
    calls.release_heap = on_heap;
    calls.release_script = on_script_rel;
    calls.release_script_machine = on_machine;
    calls.mission_word = on_word;
    calls.mission_word_three = on_word_three;
    calls.mission_word_two = on_word_two;
}

Box& fresh() {
    Box& self = box();
    self = Box{};
    bind(self);
    self.game.local_seat = 0;
    self.game.periodic_seat = 4;
    self.game.unit_def_count = 4;
    self.game.units_per_player = 100;
    self.defs[1].trait_flags = 0x00800000u;
    self.defs[1].bmcode = 1;
    self.defs[1].build_angle = 100;
    self.defs[1].orientation = 0x1000;
    self.defs[1].sight_distance = 77;
    self.defs[1].total_allowed = 0xffffffffu;
    std::memcpy(self.defs[1].unitname, "archer", 6);
    KingdomsPlayer& player = self.game.players[0];
    player.occupied = 1;
    player.status = 1;
    player.index = 0;
    player.units_live = 1;
    player.units_begin = 1;
    player.units_end = 1;
    self.units[1].seat = 1;
    self.units[1].seat_byte = 0;
    self.draw = 1;
    self.slot_seed = 1;
    return self;
}

void check_scale() {
    std::printf("scale\n");
    OA_CHECK(units::scale_spread(0) == 58982);
    OA_CHECK(units::scale_spread(1) == 59047);
    OA_CHECK(units::scale_spread(-1) == 58916);
    OA_CHECK(units::scale_spread(200) == 72089);
    OA_CHECK(units::scale_spread(900) == 117964);
    OA_CHECK(units::scale_spread(1100) == 131072);
    OA_CHECK(units::scale_spread(-900) == 0);
    OA_CHECK(units::scale_spread(32767) == -2088566);
    OA_CHECK(units::scale_spread(-32768) == -2088501);
    OA_CHECK(units::scale_spread(2147483647) == 58916);
    OA_CHECK(units::unscale_spread(0) == -900);
    OA_CHECK(units::unscale_spread(1) == -900);
    OA_CHECK(units::unscale_spread(-1) == -900);
    OA_CHECK(units::unscale_spread(200) == -897);
    OA_CHECK(units::unscale_spread(900) == -886);
    OA_CHECK(units::unscale_spread(1100) == -883);
    OA_CHECK(units::unscale_spread(899) == -886);
    OA_CHECK(units::unscale_spread(901) == -886);
    OA_CHECK(units::unscale_spread(1099) == -883);
    OA_CHECK(units::unscale_spread(1101) == -883);
    OA_CHECK(units::unscale_spread(-900) == -914);
    OA_CHECK(units::unscale_spread(32767) == -400);
    OA_CHECK(units::unscale_spread(-32768) == -1400);
    OA_CHECK(units::unscale_spread(58982) == 0);
    OA_CHECK(units::unscale_spread(72089) == 200);
    OA_CHECK(units::unscale_spread(2147483647) == -900);
    uint32_t state = 1;
    OA_CHECK(units::draw_scaled_spread(state) == 67108);
    OA_CHECK(state == 0x41a7u);
    state = 0x12345678u;
    OA_CHECK(units::draw_scaled_spread(state) == 67698);
    OA_CHECK(state == 0x2a18e99eu);
}

void seat_playing(KingdomsPlayer& player, uint8_t status, uint8_t index) {
    player.occupied = 1;
    player.status = status;
    player.index = index;
    player.units_begin = 1;
    player.units_end = 0;
}

void check_walk() {
    std::printf("walk\n");
    Box& self = fresh();
    self.game.players[9].occupied = 1;
    self.game.players[9].status = 1;
    self.game.players[9].index = 0;
    self.game.players[9].units_begin = 1;
    self.game.players[9].units_end = 0;
    self.game.players[10].occupied = 1;
    self.game.players[10].status = 1;
    self.game.players[10].index = 0;
    self.game.players[10].units_begin = 1;
    self.game.players[10].units_end = 0;
    self.game.players[0].occupied = 0;
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 1);
    OA_CHECK(self.mark_phase == 0x1b);

    self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 1;
    self.game.players[0].index = 9;
    self.game.players[1].occupied = 1;
    self.game.players[1].status = 1;
    self.game.players[1].index = 10;
    for (int seat = 2; seat < 10; ++seat)
        self.game.players[seat].occupied = 0;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 0;
    self.game.players[1].units_begin = 1;
    self.game.players[1].units_end = 0;
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 1);

    self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 3;
    self.game.players[0].index = 0;
    self.game.players[0].team_seat[0] = 0;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 1;
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 0.0f;
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 1);
    OA_CHECK(self.show_count == 0);
    OA_CHECK(self.mark_phase == 0x1b);

    self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 4;
    self.game.players[0].index = 0;
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 0);

    self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 2;
    self.game.players[0].index = 0;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 0;
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 1);
    self.game.phase_timer.phase_marks = 0;
    self.mark_count = 0;
    units::walk_occupied_seats(self.env);
    OA_CHECK(self.mark_count == 0);

    self = fresh();
    self.game.players[0].occupied = 0;
    self.game.players[0].status = 4;
    self.game.players[0].index = 0;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 1;
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 0.0f;
    self.game.players[0].team_seat[0] = 0;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 0);
    self.game.players[0].team_seat[0] = 1;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 1);

    self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 1;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 1;
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 0.0f;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 1);
    self.show_count = 0;
    self.units[1].flags = 0x01001000u;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 0);
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 1.0f;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 0);
    self.units[1].build_remaining = -0.0f;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 1);
    self.units[1].flags = 0;
    self.show_count = 0;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 0);
    self.game.players[0].units_begin = 2;
    self.game.players[0].units_end = 1;
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 0.0f;
    units::walk_finished_units(self.env, self.game.players[0]);
    OA_CHECK(self.show_count == 0);
}

KingdomsUnit* place(Box& self, uint32_t slot, int32_t selector, uint32_t merge, int32_t pool) {
    return units::sim_place_unit(self.env, 0, 1, 10, 20, 30, selector, merge, slot, 0, pool);
}

void check_fill_and_place() {
    std::printf("place\n");
    Box& self = fresh();
    self.units[1].flags = 0x10000000u | 0x1202u;
    self.units[1].script_bits = 0xff;
    self.units[1].flag_tail = 0xffffffffu;
    self.units[1].squad_index = 0x11111111u;
    self.units[1].seat = 7;
    self.units[1].seat_byte = 3;
    KingdomsUnit* placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed == &self.units[1]);
    OA_CHECK(self.units[1].flags == 0xc1004020u);
    OA_CHECK(self.units[1].build_remaining == 1.0f);
    OA_CHECK(self.units[1].health == 0);
    OA_CHECK(self.units[1].heading == 36821);
    OA_CHECK(self.units[1].drawn_word == 15089);
    OA_CHECK(self.draw == 0x10d63af1u);
    OA_CHECK(self.units[1].bank == 0);
    OA_CHECK(self.units[1].pitch == 0);
    OA_CHECK(self.units[1].pos_x == 10);
    OA_CHECK(self.units[1].pos_y == 20);
    OA_CHECK(self.units[1].pos_z == 30);
    OA_CHECK(self.units[1].cell[0] == 0);
    OA_CHECK(self.units[1].cell[1] == 0);
    OA_CHECK(self.units[1].script_bits == 0xf0);
    OA_CHECK(self.units[1].flag_tail == 0xfffffff0u);
    OA_CHECK(self.units[1].squad_index == 0x11111111u);
    OA_CHECK(self.units[1].seat == 7);
    OA_CHECK(self.units[1].seat_byte == 3);
    OA_CHECK(self.units[1].attach_piece == -1);
    OA_CHECK(self.units[1].credit_seat == 10);
    OA_CHECK(self.units[1].credit_unit == 0);
    OA_CHECK(self.units[1].saved_cell_x == 0xd8f1);
    OA_CHECK(self.units[1].saved_cell_z == 0xd8f1);
    OA_CHECK(self.units[1].attack_scale == 1.0f);
    OA_CHECK(self.units[1].armor_scale == 1.0f);
    OA_CHECK(self.units[1].mana_current == 0.0f);
    OA_CHECK(self.units[1].experience == 0);
    OA_CHECK(self.units[1].trigger_bits == 0);
    OA_CHECK(self.units[1].dirty_bits == 0);
    OA_CHECK(self.units[1].kill_count == 0);
    OA_CHECK(self.units[1].track_count == 0);
    OA_CHECK(self.units[1].stage == 0);
    OA_CHECK(self.units[1].activity == 0);
    OA_CHECK(self.units[1].occupy_follow == 0);
    OA_CHECK(self.units[1].attach_extra == 0);
    OA_CHECK(self.units[1].health_extra == 0);
    OA_CHECK(self.units[1].place_mark_a == 0);
    OA_CHECK(self.units[1].place_mark_b == 0);
    OA_CHECK(self.units[1].callback_cleared == 0);
    OA_CHECK(self.units[1].def == 1);
    OA_CHECK(self.units[1].type_index == 1);
    OA_CHECK(self.units[1].motion == 1);
    OA_CHECK(self.env.motion.free_count == 0);
    OA_CHECK(self.units[1].sight.sight_distance == 77);
    OA_CHECK(self.units[1].sight.pos_copy[0] == 10);
    OA_CHECK(self.units[1].sight.pos_copy[1] == 20);
    OA_CHECK(self.units[1].sight.pos_copy[2] == 30);
    OA_CHECK(self.game.players[0].unit_limit == 1);
    OA_CHECK(self.game.players[0].pos_d == 1);
    OA_CHECK(
        std::strcmp(
            self.log,
            "c0 r0 c1 r1 c2 r2 asg0 bind script ready ctor note_m note_f spawn nplace mplace "
        ) == 0
    );
    OA_CHECK(self.spawn_count == 1);
    OA_CHECK(self.notify_place == 1);
    OA_CHECK(self.limit_count == -1);

    self = fresh();
    self.defs[1].trait_flags = 0x00800040u;
    placed = place(self, 1, 0, 2, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].flags == 0xc1004222u);

    self = fresh();
    self.defs[1].bmcode = 0;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].flags == 0xc3004020u);
    OA_CHECK(self.units[1].motion == 0);
    OA_CHECK(self.env.motion.free_count == 1);

    self = fresh();
    self.defs[1].trait_flags = 0x00810000u;
    self.defs[1].capability_flags = 0x04000001u;
    self.defs[1].weapon_1 = 4;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].flags == 0x09004020u);

    self = fresh();
    self.defs[1].trait_flags = 0x00810000u;
    self.defs[1].capability_flags = 0x0c000000u;
    self.defs[1].weapon_1 = 0;
    self.defs[1].weapon_2 = 5;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].flags == 0x49004020u);

    self = fresh();
    self.defs[1].max_damage = 0x00020001u;
    placed = place(self, 1, 1, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].health == 1);
    OA_CHECK(self.units[1].build_remaining == 0.0f);
    OA_CHECK(std::strstr(self.log, "complete ") != nullptr);

    self = fresh();
    self.units[1].type_index = 1;
    self.defs[1].footprint_x = 2;
    self.defs[1].footprint_z = 0;
    self.defs[1].build_angle = 0;
    units::fill_unit_slot(self.env, self.units[1], 0, 0, 0, 0);
    OA_CHECK(self.units[1].cell[0] == -1);
    OA_CHECK(self.units[1].cell[1] == 0);
    self.units[1].type_index = 1;
    self.defs[1].footprint_x = 0;
    units::fill_unit_slot(self.env, self.units[1], 0x80000, 0, 0x7ffff, 0);
    OA_CHECK(self.units[1].cell[0] == 1);
    OA_CHECK(self.units[1].cell[1] == 0);
    units::fill_unit_slot(self.env, self.units[1], -0x80001, 0, 0, 0);
    OA_CHECK(self.units[1].cell[0] == -1);

    self = fresh();
    self.defs[1].max_velocity = 256;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].speed_limit == 278);
    OA_CHECK(self.draw == 0x60b7acd9u);
    self = fresh();
    self.defs[1].max_velocity = -5;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(self.units[1].speed_limit == -5);
    OA_CHECK(self.draw == 0x10d63af1u);

    self = fresh();
    self.defs[1].max_mana = 4.5f;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(self.units[1].mana_current == 0.0f);
    OA_CHECK(self.units[1].mana_max == 4.5f);

    self = fresh();
    self.game.players[5].units_begin = 1;
    self.game.players[5].units_end = 1;
    self.env.calls.write_log = on_log;
    placed = units::sim_place_unit(self.env, 0x105, 1, 0, 0, 0, 0, 0, 1, 0, 0);
    OA_CHECK(placed == &self.units[1]);
    OA_CHECK(self.logged_n == 12);
    OA_CHECK(std::strcmp(self.logged, "5 - archer\r\n") == 0);
    OA_CHECK(self.game.players[5].unit_limit == 1);

    self = fresh();
    self.units[1].seat = 2;
    self.game.players[1].float_object = 1;
    self.pools[0].level = 1.0f;
    self.pools[0].total = 10.0;
    self.pools[0].cap = 2.0f;
    self.defs[1].mogrium_storage = 3.5f;
    placed = place(self, 1, 0, 0, 1);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.game.players[0].unit_limit == 1);
    OA_CHECK(self.game.players[1].unit_limit == 0);
    OA_CHECK(self.pools[0].level == 4.5f);
    OA_CHECK(self.pools[0].total == 13.5);
    OA_CHECK(self.pools[0].cap == 5.5f);

    self = fresh();
    OA_CHECK(units::sim_place_unit(self.env, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0) == nullptr);
    self.defs[1].trait_flags = 0;
    OA_CHECK(place(self, 1, 0, 0, 0) == nullptr);

    self = fresh();
    self.game.units_per_player = 10;
    self.game.players[0].unit_limit = 10;
    OA_CHECK(place(self, 1, 0, 0, 0) == nullptr);
    OA_CHECK(self.game.players[0].unit_limit == 10);
    self.game.players[0].unit_limit = 11;
    OA_CHECK(place(self, 1, 0, 0, 0) == &self.units[1]);
    OA_CHECK(self.game.players[0].unit_limit == 12);
    self = fresh();
    self.game.units_per_player = 10;
    self.game.players[0].unit_limit = 9;
    OA_CHECK(place(self, 1, 0, 0, 0) != nullptr);

    self = fresh();
    self.env.unit_count = 48;
    self.game.players[0].units_begin = 0;
    self.game.players[0].units_end = 41;
    self.game.units_per_player = -32768;
    self.game.players[0].unit_limit = 0;
    self.slot_seed = 1;
    placed = units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0);
    OA_CHECK(placed == &self.units[41]);
    self = fresh();
    self.env.unit_count = 48;
    self.game.players[0].units_begin = 0;
    self.game.players[0].units_end = 41;
    self.game.units_per_player = 32767;
    self.game.players[0].unit_limit = 0;
    self.slot_seed = 1;
    placed = units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0);
    OA_CHECK(placed == &self.units[40]);
    self = fresh();
    self.env.unit_count = 48;
    self.game.players[0].units_begin = 0;
    self.game.players[0].units_end = 41;
    self.game.units_per_player = -32768;
    self.game.players[0].unit_limit = 0;
    self.slot_seed = 10023;
    placed = units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0);
    OA_CHECK(placed == &self.units[1]);

    self = fresh();
    self.game.units_per_player = 0;
    self.game.players[0].unit_limit = 800;
    self.game.players[0].units_begin = 0;
    self.game.players[0].units_end = 1;
    self.slot_seed = 1;
    OA_CHECK(units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0) == nullptr);
    self = fresh();
    self.game.units_per_player = 10;
    self.game.players[0].unit_limit = 11;
    self.game.players[0].units_begin = 0;
    self.game.players[0].units_end = 1;
    self.slot_seed = 1;
    OA_CHECK(units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0) == &self.units[0]);

    self = fresh();
    self.units[1].flags = 0x01000000u;
    self.units[1].type_index = 1;
    self.units[2].flags = 0x01000000u;
    self.units[2].type_index = 1;
    self.units[3].flags = 0x01001000u;
    self.units[3].type_index = 1;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 4;
    self.defs[1].total_allowed = 2;
    OA_CHECK(units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 4, 0, 0) == nullptr);
    self.defs[1].total_allowed = 3;
    OA_CHECK(units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 4, 1, 0) == &self.units[4]);
    OA_CHECK(self.limit_count == 2);
    OA_CHECK(self.limit_seat == 0);
    OA_CHECK(self.limit_type == 1);
    self.limit_result = 0;
    self.units[4].flags = 0;
    OA_CHECK(units::sim_place_unit(self.env, 0, 1, 0, 0, 0, 0, 0, 4, 1, 0) == nullptr);

    self = fresh();
    self.defs[1].total_allowed = 0xffffffffu;
    self.game.players[1].units_live = 1;
    self.game.players[1].units_begin = 1;
    self.game.players[1].units_end = 1;
    OA_CHECK(units::sim_place_unit(self.env, 0x10001, 1, 0, 0, 0, 0, 0, 1, 1, 0) == &self.units[1]);
    OA_CHECK(self.limit_seat == 0x10001u);
    OA_CHECK(self.limit_type == 1);
    self = fresh();
    self.defs[1].total_allowed = 0xffffffffu;
    self.game.players[0].units_live = 0;
    self.limit_count = -1;
    OA_CHECK(place(self, 1, 0, 0, 0) != nullptr);
    OA_CHECK(self.limit_count == -1);

    self = fresh();
    self.defs[1].trait_flags = 0x01800000u;
    self.units[1].credit_state = 4;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.game.players[0].pos_d == 0);
    OA_CHECK(self.units[1].credit_state == 4);
    const uint32_t quiet = self.units[1].flags;
    OA_CHECK((quiet & 0x1000u) == 0);
    self = fresh();
    self.defs[1].trait_flags = 0x01840000u;
    placed = place(self, 1, 3, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].credit_state == 9);
    const uint32_t held = self.units[1].flags;
    OA_CHECK((held & 0x1000u) != 0);
    OA_CHECK(self.game.players[0].pos_d == 0);
    OA_CHECK(std::strstr(self.log, "complete ") != nullptr);
    OA_CHECK(std::strstr(self.log, "actsend 1 1 ") != nullptr);

    self = fresh();
    self.null_construct = 1;
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].motion == 0);
    OA_CHECK(self.env.motion.free_count == 0);

    self = fresh();
    self.game.players[10].units_begin = 1;
    self.game.players[10].units_end = 1;
    OA_CHECK(units::sim_place_unit(self.env, 10, 1, 0, 0, 0, 0, 0, 1, 0, 0) == &self.units[1]);
}

void arm_remove(Box& self, uint8_t step) {
    KingdomsUnit& unit = self.units[1];
    unit.flags = 0x01000000u;
    unit.seat = 1;
    unit.seat_byte = 0;
    unit.def = 1;
    unit.type_index = 1;
    unit.step_code = step;
    unit.build_remaining = 0.0f;
    unit.credit_seat = 2;
    unit.credit_unit = 3;
    unit.activity_gate = 0;
    self.game.players[0].index = 0;
    self.game.players[0].unit_limit = 4;
    self.game.players[0].apply_block[0] = 0;
    self.game.players[0].pos_b = 0;
    self.game.players[2].pos_a = 0;
    self.game.players[2].pos_c = 0;
    self.game.players[2].float_object = 1;
    self.game.send_enable = 0;
    self.defs[1].experience = 17;
    self.defs[1].mogrium_bounty = 2.25f;
    self.pools[0].level = 1.0f;
    self.pools[0].total = 10.0;
    self.pools[0].cap = 7.0f;
    self.word_n = 0;
    self.units[1].motion = 0;
    self.units[2].kill_count = 0;
    self.units[2].experience = 3;
    self.feat_n = 0;
    self.activity_arg = -1;
    self.log_n = 0;
    self.log[0] = '\0';
}

void check_remove() {
    std::printf("remove\n");
    Box& self = fresh();
    self.units[1].flags = 0;
    self.units[1].type_index = 9;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.units[1].type_index == 9);
    OA_CHECK(self.log_n == 0);

    arm_remove(self, 0);
    self.units[1].flags = 0x11000031u;
    self.game.players[0].unit_limit = 2;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(std::strcmp(self.log, "hother mrem nrem rel fly ") == 0);
    OA_CHECK(self.other_a == 0);
    OA_CHECK(self.other_b == 0);
    OA_CHECK(self.units[1].flags == 0x1u);
    OA_CHECK(self.units[1].type_index == 0);
    OA_CHECK(self.units[1].def == 0);
    OA_CHECK(self.game.players[0].unit_limit == 1);
    OA_CHECK(self.game.players[2].pos_a == 0);
    OA_CHECK(self.word_n == 0);

    arm_remove(self, 0);
    self.units[1].carrier = 3;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(std::strcmp(self.log, "hother mrem nrem rel carry fly ") == 0);
    OA_CHECK(self.carry[0] == 0);
    OA_CHECK(self.carry[1] == -1);
    OA_CHECK(self.carry[2] == 1);
    OA_CHECK(self.carry[3] == 0);

    arm_remove(self, 0);
    self.game.players[0].index = 4;
    self.game.periodic_seat = 4;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.owner_sight == 0x3c);
    OA_CHECK(std::strstr(self.log, "hown ") == self.log);

    const uint8_t steps[] = {
        0x00,
        0x10,
        0x20,
        0x30,
        0x40,
        0x50,
        0x60,
        0x70,
        0x80,
        0x90,
        0xa0,
        0xb0,
        0xc0,
        0xd0,
        0xe0,
        0xf0,
    };
    const int expect_a[] = {0, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 1};
    const int expect_b[] = {0, 1, 1, 1, 0, 1, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1};
    for (int i = 0; i < 16; ++i) {
        arm_remove(self, steps[i]);
        units::sim_remove_unit(self.env, self.units[1]);
        OA_CHECK(self.game.players[2].pos_a == expect_a[i]);
        OA_CHECK(self.game.players[0].pos_b == expect_b[i]);
    }

    arm_remove(self, 0x10);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[2].pos_c == 17);
    OA_CHECK(self.pools[0].level == 3.25f);
    OA_CHECK(self.pools[0].total == 12.25);
    OA_CHECK(self.pools[0].cap == 7.0f);
    OA_CHECK(self.units[2].kill_count == 1);
    OA_CHECK(self.units[2].experience == 20);

    arm_remove(self, 0x10);
    self.game.send_enable = 0x04;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[2].pos_a == 1);
    OA_CHECK(self.game.players[2].pos_c == 0);

    arm_remove(self, 0x10);
    self.game.players[0].apply_block[0] = 1;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[0].pos_b == 0);
    OA_CHECK(self.game.players[2].pos_a == 1);

    arm_remove(self, 0x10);
    self.units[1].credit_seat = 10;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[2].pos_a == 0);
    OA_CHECK(self.units[1].kill_count == 0);

    arm_remove(self, 0xe0);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.feat_n == 1);
    OA_CHECK(self.feat[0][0] == 0);
    OA_CHECK(self.feat[0][1] == 1);
    OA_CHECK(self.feat[0][2] == 0);
    OA_CHECK(self.feat[0][3] == 0);
    arm_remove(self, 0xf0);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.feat[0][0] == 0);
    OA_CHECK(self.feat[0][1] == 0);
    OA_CHECK(self.feat[0][2] == 0);
    OA_CHECK(self.feat[0][3] == 1);
    arm_remove(self, 0x11);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.feat_n == 1);
    OA_CHECK(self.feat[0][0] == 1);
    OA_CHECK(self.feat[0][1] == 1);
    OA_CHECK(self.feat[0][2] == 0);
    OA_CHECK(self.feat[0][3] == 0);
    OA_CHECK(self.game.players[2].pos_a == 1);
    arm_remove(self, 0x91);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.feat[0][0] == 1);
    OA_CHECK(self.feat[0][1] == 0);
    OA_CHECK(self.feat[0][2] == 0);
    OA_CHECK(self.feat[0][3] == 0);
    OA_CHECK(self.game.players[2].pos_a == 0);
    arm_remove(self, 0xe1);
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.feat_n == 2);
    OA_CHECK(self.feat[0][1] == 1);
    OA_CHECK(self.feat[1][0] == 1);
    OA_CHECK(self.feat[1][1] == 1);

    arm_remove(self, 0x50);
    self.units[1].activity_gate = 1;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == 1);
    arm_remove(self, 0x10);
    self.units[1].activity_gate = 1;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == 0);
    arm_remove(self, 0x50);
    self.units[1].activity_gate = 0;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == -1);
    arm_remove(self, 0x50);
    self.units[1].activity_gate = -1;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == -1);
    arm_remove(self, 0x50);
    self.units[1].activity_gate = 1;
    self.units[1].build_remaining = 1.0f;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == -1);
    arm_remove(self, 0x50);
    self.units[1].activity_gate = 1;
    self.units[1].build_remaining = -0.0f;
    self.game.link_flags = 2;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == -1);
    self.game.link_flags = 1;
    arm_remove(self, 0x50);
    self.units[1].activity_gate = 1;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.activity_arg == 1);

    arm_remove(self, 0);
    self.units[1].heap_block = 7;
    self.units[1].script = 4;
    self.units[1].script_machine = 8;
    self.units[1].motion = 1;
    self.env.motion.free_count = 0;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.units[1].heap_block == 0);
    OA_CHECK(self.units[1].script == 0);
    OA_CHECK(self.units[1].script_machine == 0);
    OA_CHECK(self.units[1].motion == 0);
    OA_CHECK(self.env.motion.free_count == 1);
    OA_CHECK(self.free_ids[0] == 1);
    OA_CHECK(std::strstr(self.log, "heap ") != nullptr);
    OA_CHECK(std::strstr(self.log, "srel 1 ") != nullptr);
    OA_CHECK(std::strstr(self.log, "dtor ") != nullptr);

    arm_remove(self, 0);
    self.game.players[0].unit_limit = 1;
    self.game.players[0].directplay_id = 44;
    self.word_results[0] = 3;
    self.word_results[1] = 2;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[0].unit_limit == 0);
    OA_CHECK(self.word_n == 2);
    OA_CHECK(self.word_three == 1);
    OA_CHECK(self.word_three_id == 44);
    OA_CHECK(self.word_two == 1);
    OA_CHECK(std::strstr(self.log, "word word3 word word2 ") != nullptr);

    arm_remove(self, 0);
    self.game.players[0].unit_limit = 0;
    units::sim_remove_unit(self.env, self.units[1]);
    OA_CHECK(self.game.players[0].unit_limit == 65535);
    OA_CHECK(self.word_n == 0);
}

void check_spawn() {
    std::printf("spawn\n");
    Box& self = fresh();
    UnitSpawnMessage message{};
    message.type = 1;
    message.slot = 1;
    message.pos_x = 8;
    message.pos_y = 9;
    message.pos_z = 10;
    message.heading = 0x1111;
    message.speed = 123456;
    message.flag_bits = 0xffffff02u;
    self.game.players[0].unit_limit = 4;
    self.game.players[0].pos_d = 6;
    KingdomsUnit* spawned = units::net_handle_unit_spawn(self.env, 0, message);
    OA_CHECK(spawned == &self.units[1]);
    OA_CHECK(self.spawn_count == 0);
    OA_CHECK(self.notify_place == 0);
    OA_CHECK(self.units[1].speed_limit == 123456);
    OA_CHECK((self.units[1].flags & 3u) == 2u);
    OA_CHECK(self.units[1].heading != 0x1111);
    OA_CHECK(self.game.players[0].unit_limit == 5);
    OA_CHECK(self.game.players[0].pos_d == 7);
    OA_CHECK(std::strstr(self.log, "spawn ") == nullptr);
    OA_CHECK(std::strstr(self.log, "nplace ") == nullptr);
    OA_CHECK(std::strstr(self.log, "mplace ") != nullptr);

    message.slot = 0;
    OA_CHECK(units::net_handle_unit_spawn(self.env, 0, message) == nullptr);
    message.slot = 1;
    OA_CHECK(units::net_handle_unit_spawn(self.env, 10, message) == nullptr);
    self.game.players[0].status = 4;
    OA_CHECK(units::net_handle_unit_spawn(self.env, 0, message) == nullptr);
    self.game.players[0].status = 3;
    self.game.players[0].index = 0;
    self.game.players[0].units_begin = 5;
    self.game.players[0].units_end = 5;
    message.slot = 1;
    // A live unit keeps its motion block, so the replacement needs another id.
    self.env.motion.free_count = 1;
    self.free_ids[0] = 2;
    OA_CHECK(units::net_handle_unit_spawn(self.env, 0, message) == &self.units[1]);

    self = fresh();
    self.units[1].flags = 0x11000000u;
    self.units[1].seat = 1;
    self.units[1].def = 1;
    self.game.players[0].unit_limit = 5;
    self.game.players[0].index = 0;
    message.slot = 1;
    message.flag_bits = 0;
    spawned = units::net_handle_unit_spawn(self.env, 0, message);
    OA_CHECK(spawned == &self.units[1]);
    OA_CHECK(self.death_count == 0);
    OA_CHECK(self.game.players[0].unit_limit == 5);
    const uint32_t live = self.units[1].flags;
    OA_CHECK((live & 0x01000000u) != 0);

    self = fresh();
    self.units[1].flags = 0x01000000u;
    self.units[1].seat = 1;
    self.game.players[0].unit_limit = 4;
    message.slot = 1;
    spawned = units::net_handle_unit_spawn(self.env, 0, message);
    OA_CHECK(spawned != nullptr);
    OA_CHECK(self.death_count == 1);
    OA_CHECK(self.death_zero == 0);
    OA_CHECK(self.game.players[0].unit_limit == 5);
    OA_CHECK(self.spawn_count == 0);
}

using Boom = void (*)();

void expect_abort(const char* expected, Boom fn) {
#ifndef _WIN32
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        fn();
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
#else
    (void)expected;
    (void)fn;
#endif
}

void boom_named() {
    oa::kingdoms::sim::core::not_implemented("sim_tick");
}

void boom_show() {
    units::walk_finished_units(box().env, box().game.players[0]);
}

void boom_motion() {
    units::attach_unit_motion(box().env, box().units[1]);
}

void boom_seat() {
    units::sim_place_unit(box().env, 11, 1, 0, 0, 0, 0, 0, 1, 0, 0);
}

void boom_owner() {
    units::sim_remove_unit(box().env, box().units[1]);
}

void boom_def() {
    units::sim_place_unit(box().env, 0, 3, 0, 0, 0, 0, 0, 1, 0, 0);
}

void check_ends() {
    std::printf("ends\n");
    expect_abort("not implemented: sim_tick\n", boom_named);
    Box& self = fresh();
    self.game.players[0].occupied = 1;
    self.game.players[0].status = 1;
    self.game.players[0].units_begin = 1;
    self.game.players[0].units_end = 1;
    self.units[1].flags = 0x01000000u;
    self.units[1].build_remaining = 0.0f;
    self.env.calls.show_finished_unit = nullptr;
    expect_abort("not implemented: show_finished_unit\n", boom_show);
    self = fresh();
    self.env.motion.free_count = 0;
    expect_abort("list full: unit motion\n", boom_motion);
    self = fresh();
    expect_abort("not implemented: unit seat\n", boom_seat);
    self = fresh();
    self.units[1].flags = 0x01000000u;
    self.units[1].seat = 1;
    self.units[1].def = 1;
    self.units[1].step_code = 0x10;
    self.units[1].build_remaining = 0.0f;
    self.units[1].credit_seat = 2;
    self.game.players[0].index = 10;
    self.game.local_seat = 0;
    expect_abort("not implemented: unit seat\n", boom_owner);
    self = fresh();
    self.env.def_count = 2;
    self.game.unit_def_count = 5;
    expect_abort("not implemented: unit def\n", boom_def);
}

void check_layout() {
    std::printf("message\n");
    OA_CHECK(sizeof(UnitSpawnMessage) == 31);
    OA_CHECK(offsetof(UnitSpawnMessage, message_type) == 0);
    OA_CHECK(offsetof(UnitSpawnMessage, type) == 1);
    OA_CHECK(offsetof(UnitSpawnMessage, slot) == 3);
    OA_CHECK(offsetof(UnitSpawnMessage, pos_x) == 5);
    OA_CHECK(offsetof(UnitSpawnMessage, speed) == 23);
    OA_CHECK(offsetof(UnitSpawnMessage, flag_bits) == 27);
}

} // namespace

void check_player_walk();
void check_match_tick();
void check_session();

int main() {
    const auto names = units::not_implemented_routines();
    std::printf("units not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    check_scale();
    check_walk();
    check_fill_and_place();
    check_remove();
    check_spawn();
    check_layout();
    check_ends();
    check_player_walk();
    check_match_tick();
    check_session();
    return oa::test::check_exit_status();
}
