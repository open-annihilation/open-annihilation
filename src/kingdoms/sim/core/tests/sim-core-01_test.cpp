// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placing a unit, filling its slot, spawning one from a message, and removing one.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"
#include "oa/test/check.hpp"

#include "oa/data/mission_bind.hpp"

#include <bit>
#include <initializer_list>
#include <type_traits>
#include <span>
#include <string_view>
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
using oa::kingdoms::KingdomsMatchSettings;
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
    int spawn_count = 0;
    int notify_place = 0;
    int death_count = 0;
    int death_zero = -1;
    int word_three = 0;
    int word_two = 0;
    uint32_t word_three_id = 0;
    uint32_t limit_seat = 0;
    uint32_t limit_type = 0;
    int32_t limit_count = -1;
    int32_t limit_result = 1;
    int activity_arg = -1;
    units::MissionHeader mission{};
    KingdomsMatchSettings settings{};
    uint32_t grid_link = 0;
    uint8_t los_byte = 0;
    uint16_t sight_word = 0;
    oa::kingdoms::sim::visibility::SightQueue queue{};
    oa::kingdoms::sim::orders::IssueOrderHooks activity{};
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

void on_release_navigator(void*, oa::kingdoms::oa_ref32 navigator, int32_t release) {
    OA_CHECK(navigator == 1);
    OA_CHECK(release == 1);
    if (box().env.motion.free_count != 0)
        add("early ");
    add("dtor ");
}

void on_bind(void*, KingdomsUnit&) {
    add("bind ");
}

int32_t on_limit(void*, uint32_t seat, uint32_t type, int32_t count) {
    Box& self = box();
    self.limit_seat = seat;
    self.limit_type = type;
    self.limit_count = count;
    add("limit ");
    return self.limit_result;
}

void on_tick(void*, oa::kingdoms::oa_ref32, uint32_t) {
    add("tick ");
}

void on_foot(void*, KingdomsUnit&, uint32_t) {
    add("foot ");
}

void on_height(void*, KingdomsUnit&) {
    add("height ");
}

uint32_t* on_grid(void*, KingdomsUnit&) {
    return &box().grid_link;
}

void on_grids(void*, KingdomsUnit&) {
}

void on_spawn(void*, KingdomsUnit&) {
    ++box().spawn_count;
    add("spawn ");
}

void on_complete(void*, KingdomsUnit&, KingdomsUnit&) {
    add("complete ");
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

void on_carry(void*, KingdomsUnit&, int32_t second, int32_t third, int32_t fourth, int32_t fifth) {
    Box& self = box();
    self.carry[0] = second;
    self.carry[1] = third;
    self.carry[2] = fourth;
    self.carry[3] = fifth;
    self.carry_n = 4;
    add("carry ");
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

void on_script_rel(void*, KingdomsUnit& unit, int32_t one) {
    if (unit.heap_block == 0)
        add("heap ");
    char item[16];
    std::snprintf(item, sizeof item, "srel %d ", one);
    add(item);
}

void on_machine(void*, oa::kingdoms::oa_ref32) {
    add("machine ");
}

void on_start_script(void*, oa::kingdoms::oa_ref32, const char* name, int32_t, int32_t) {
    if (name != nullptr && std::strcmp(name, "Activate") == 0)
        add("actsend 1 1 ");
}

KingdomsPlayer* on_player(void*, oa::kingdoms::oa_ref32 ref) {
    if (ref == 0 || ref > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        return nullptr;
    return &box().game.players[ref - 1];
}

void on_notice(void*, uint32_t, const oa::kingdoms::sim::orders::ActivityNotice&) {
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
    self.env.settings = &self.settings;
    self.env.los_bytes = &self.los_byte;
    self.env.sight_words = &self.sight_word;
    self.env.sight_queue = &self.queue;
    self.env.mission = &self.mission;
    self.activity.context = &self;
    self.activity.start_script = on_start_script;
    self.activity.player_from_ref = on_player;
    self.activity.send_notice = on_notice;
    self.env.activity = &self.activity;
    self.env.footprint.note_motion_tick = on_tick;
    self.env.footprint.retarget_grid_link = on_foot;
    self.env.footprint.grid_link = on_grid;
    self.env.footprint.stamp_class_grids = on_grids;
    self.env.settle.settle_pieces = on_height;
    units::UnitCalls& calls = self.env.calls;
    calls.context = &self;
    calls.clear_weapon_words = on_clear;
    calls.ready_weapon_slot = on_ready_slot;
    calls.assign_squad = on_assign;
    calls.release_navigator = on_release_navigator;
    calls.bind_script = on_bind;
    calls.seat_type_limit = on_limit;
    calls.send_unit_spawn = on_spawn;
    calls.send_build_complete = on_complete;
    calls.mission_placed = on_mission_place;
    calls.mission_removed = on_mission_remove;
    calls.notify_placed = on_notify_place;
    calls.notify_removed = on_notify_remove;
    calls.write_log = nullptr;
    calls.send_unit_death = on_death;
    calls.send_carry_link = on_carry;
    calls.place_feature = on_feature;
    calls.notify_activity = on_activity;
    calls.release_script = on_script_rel;
    calls.release_script_machine = on_machine;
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
    for (KingdomsUnit& unit : self.units)
        unit.seat = 1;
    self.units[1].seat_byte = 0;
    self.draw = 1;
    self.slot_seed = 1;
    return self;
}

// clang-format off
// Reference cases, generated: set vkwjgzqyss, 16 cases. Do not edit by hand.
struct ScaleCase {
    int32_t value{};
    int32_t result{};
};
inline constexpr ScaleCase scale_cases[] = {
    {0, 58982},
    {1, 59047},
    {-1, 58916},
    {200, 72089},
    {900, 117964},
    {1100, 131072},
    {-900, 0},
    {31867, 2147418},
    {31868, -2147483},
    {32767, -2088566},
    {-32768, -2088501},
    {65535, 58916},
    {65536, 58982},
    {98304, -2088501},
    {2147483647, 58916},
    {(-2147483647 - 1), 58982},
};
// End of reference cases vkwjgzqyss.
// Reference cases, generated: set kvrmthmtxt, 18 cases. Do not edit by hand.
struct UnscaleCase {
    int32_t value{};
    int32_t result{};
};
inline constexpr UnscaleCase unscale_cases[] = {
    {0, -900},
    {1, -900},
    {-1, -900},
    {200, -897},
    {900, -886},
    {1100, -883},
    {-900, -914},
    {32767, -400},
    {-32768, -1400},
    {58982, 0},
    {72089, 200},
    {-4096, -962},
    {4096, -837},
    {530219, 7190},
    {65536, 100},
    {-65536, -1900},
    {2147483647, -900},
    {(-2147483647 - 1), -900},
};
// End of reference cases kvrmthmtxt.
// Reference cases, generated: set qtvvzkrsyx, 4 cases. Do not edit by hand.
struct DrawSpreadCase {
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
};
inline constexpr DrawSpreadCase draw_spread_cases[] = {
    {1u, 67108, true, 16807u},
    {305419896u, 67698, true, 706275742u},
    {201u, 58982, true, 3378207u},
    {47u, 72089, true, 789929u},
};
// End of reference cases qtvvzkrsyx.
// Reference cases, generated: set yznvrgkwpr, 6 cases. Do not edit by hand.
enum SessionKindBuffer : int8_t { session_kind_header };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SessionKindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SessionKindCase {
    SessionKindRef object{};
    int32_t header_kind{};
    int32_t result{};
};
inline constexpr SessionKindCase session_kind_cases[] = {
    {{session_kind_header, 0}, 0, 0},
    {{session_kind_header, 0}, 2, 2},
    {{session_kind_header, 0}, 3, 3},
    {{session_kind_header, 0}, 65538, 65538},
    {{session_kind_header, 0}, -3, -3},
    {{session_kind_header, 0}, (-2147483647 - 1), (-2147483647 - 1)},
};
// End of reference cases yznvrgkwpr.
// Reference cases, generated: set tnpkkkkhmy, 10 cases. Do not edit by hand.
enum FinishedWalkBuffer : int8_t { finished_walk_game, finished_walk_slots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FinishedWalkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FinishedWalkCase {
    const char* name{};
    FinishedWalkRef player{};
    uint8_t game_team{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    FinishedWalkRef game_first{};
    FinishedWalkRef game_last{};
    uint32_t slots_flags1{};
    uint32_t slots_build1{};
    uint32_t slots_flags2{};
    uint32_t slots_build2{};
    uint32_t slots_flags3{};
    uint32_t slots_build3{};
    FinishedWalkRef match{};
    /// Index into finished_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FinishedWalkCase finished_walk_cases[] = {
    {"all", {finished_walk_game, 10580}, 0u, 1u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 0, 3},
    {"one", {finished_walk_game, 10580}, 0u, 1u, 2u, 5u, {finished_walk_slots, 624}, {finished_walk_slots, 624}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 3, 1},
    {"empty", {finished_walk_game, 10580}, 0u, 1u, 1u, 5u, {finished_walk_slots, 936}, {finished_walk_slots, 312}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 4, 0},
    {"vacant", {finished_walk_game, 10580}, 0u, 0u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 4, 0},
    {"team", {finished_walk_game, 10580}, 1u, 0u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 4, 3},
    {"remote", {finished_walk_game, 10580}, 0u, 1u, 3u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 7, 0},
    {"remote ally", {finished_walk_game, 10580}, 1u, 1u, 3u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 0u, 16777216u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 7, 3},
    {"live and free", {finished_walk_game, 10580}, 0u, 1u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 0u, 0u, 16781312u, 0u, 16777216u, 0u, {finished_walk_game, 0}, 10, 1},
    {"remainder", {finished_walk_game, 10580}, 0u, 1u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 2143289344u, 16777216u, 2147483648u, 16777216u, 1u, {finished_walk_game, 0}, 11, 2},
    {"unfinished", {finished_walk_game, 10580}, 0u, 1u, 1u, 5u, {finished_walk_slots, 312}, {finished_walk_slots, 936}, 16777216u, 1065353216u, 16777216u, 3212836864u, 16777216u, 0u, {finished_walk_game, 0}, 13, 1},
};
enum FinishedWalkCalled : uint8_t { finished_walk_calls_show };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FinishedWalkCall {
    FinishedWalkCalled called{};
    uint8_t argument_count{};
    FinishedWalkRef arguments[1]{};
    FinishedWalkRef result{};
};
inline constexpr FinishedWalkCall finished_walk_calls[] = {
    {finished_walk_calls_show, 1, {{finished_walk_slots, 312}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 624}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 936}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 624}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 312}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 624}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 936}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 312}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 624}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 936}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 936}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 312}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 624}}, {-1, 0}},
    {finished_walk_calls_show, 1, {{finished_walk_slots, 936}}, {-1, 0}},
};
// End of reference cases tnpkkkkhmy.
// Reference cases, generated: set jnwqjtxtjj, 3 cases. Do not edit by hand.
enum SeatWalkBuffer : int8_t { seat_walk_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatWalkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeatWalkCase {
    const char* name{};
    uint32_t game_marks{};
    uint32_t game_occupied0{};
    uint8_t game_status0{};
    uint8_t game_index0{};
    uint32_t game_occupied1{};
    uint8_t game_status1{};
    uint8_t game_index1{};
    uint32_t game_occupied2{};
    uint8_t game_status2{};
    uint8_t game_index2{};
    uint32_t game_occupied3{};
    uint8_t game_status3{};
    uint8_t game_index3{};
    uint32_t game_occupied4{};
    uint8_t game_status4{};
    uint8_t game_index4{};
    uint32_t game_occupied9{};
    uint8_t game_status9{};
    uint8_t game_index9{};
    uint32_t game_occupied10{};
    uint8_t game_status10{};
    uint8_t game_index10{};
    SeatWalkRef match{};
    /// Index into seat_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SeatWalkCase seat_walk_cases[] = {
    {"playing", 1u, 1u, 1u, 9u, 0u, 1u, 1u, 1u, 2u, 2u, 1u, 3u, 3u, 1u, 4u, 4u, 1u, 1u, 0u, 1u, 1u, 8u, {seat_walk_game, 0}, 0, 8},
    {"without marks", 0u, 1u, 1u, 9u, 0u, 1u, 1u, 1u, 2u, 2u, 1u, 3u, 3u, 1u, 4u, 4u, 1u, 1u, 0u, 1u, 1u, 8u, {seat_walk_game, 0}, 8, 4},
    {"absent", 1u, 1u, 1u, 10u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 9u, 0u, 0u, 0u, {seat_walk_game, 0}, 12, 2},
};
enum SeatWalkCalled : uint8_t { seat_walk_calls_walk, seat_walk_calls_phase };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatWalkCall {
    SeatWalkCalled called{};
    uint8_t argument_count{};
    SeatWalkRef arguments[2]{};
    SeatWalkRef result{};
};
inline constexpr SeatWalkCall seat_walk_calls[] = {
    {seat_walk_calls_walk, 1, {{seat_walk_game, 9220}}, {-1, 0}},
    {seat_walk_calls_phase, 2, {{seat_walk_game, 97824}, {-1, 27}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 9764}}, {-1, 0}},
    {seat_walk_calls_phase, 2, {{seat_walk_game, 97824}, {-1, 27}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 10036}}, {-1, 0}},
    {seat_walk_calls_phase, 2, {{seat_walk_game, 97824}, {-1, 27}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 11668}}, {-1, 0}},
    {seat_walk_calls_phase, 2, {{seat_walk_game, 97824}, {-1, 27}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 9220}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 9764}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 10036}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 11668}}, {-1, 0}},
    {seat_walk_calls_walk, 1, {{seat_walk_game, 11668}}, {-1, 0}},
    {seat_walk_calls_phase, 2, {{seat_walk_game, 97824}, {-1, 27}}, {-1, 0}},
};
// End of reference cases jnwqjtxtjj.
// clang-format on

void check_scale() {
    for (const auto& c : scale_cases)
        OA_CHECK(units::scale_spread(c.value) == c.result);
    for (const auto& c : unscale_cases)
        OA_CHECK(units::unscale_spread(c.value) == c.result);
    for (const auto& c : draw_spread_cases) {
        uint32_t seed = c.seed;
        OA_CHECK(units::draw_scaled_spread(seed) == c.result);
        OA_CHECK(seed == c.seed_after);
    }
    for (const auto& c : session_kind_cases) {
        const units::MissionHeader header{c.header_kind};
        OA_CHECK(oa::data::mission_bind::campaign_kind(&header) == c.result);
    }
}

float float_bits(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

// clang-format off
// Reference cases, generated: set gqwznmknjx, 6 cases. Do not edit by hand.
enum SightWalkBuffer : int8_t { sight_walk_game, sight_walk_owner, sight_walk_settings, sight_walk_player, sight_walk_los, sight_walk_heights, sight_walk_words, sight_walk_effect, sight_walk_unit, sight_walk_home };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SightWalkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SightWalkCase {
    const char* name{};
    SightWalkRef seat{};
    uint8_t game_periodic{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    SightWalkRef game_words{};
    uint8_t game_sea{};
    SightWalkRef game_heights{};
    int32_t game_columns{};
    int32_t game_rows{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    SightWalkRef game_first{};
    SightWalkRef game_last{};
    SightWalkRef game_seat_los{};
    int32_t game_pitch{};
    SightWalkRef owner_settings{};
    uint8_t settings_los_on{};
    uint8_t settings_mapping{};
    SightWalkRef player_los{};
    int32_t player_pitch{};
    uint8_t player_index{};
    uint16_t heights_peak{};
    uint16_t heights_slope{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    SightWalkRef unit_sight_player{};
    int32_t unit_sight_pos_x{};
    int32_t unit_sight_pos_y{};
    int32_t unit_sight_pos_z{};
    int16_t unit_sight_cell_x{};
    int16_t unit_sight_cell_z{};
    int32_t unit_sight_height{};
    int16_t unit_sight_distance{};
    uint8_t unit_sight_extent{};
    uint8_t unit_sight_live{};
    uint32_t unit_flags{};
    SightWalkRef game_ptr{};
    SightWalkRef owner_ptr{};
    /// Index into sight_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SightWalkCase sight_walk_cases[] = {
    {"grid 0 cell 0", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 0u, 0, 0, 4194304, {sight_walk_player, 0}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 0, 28},
    {"grid 0 cell 1", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 255u, 2097152, 0, 4194304, {sight_walk_player, 0}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 28, 37},
    {"grid 0 cell 2", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 255u, 4194304, 0, 4194304, {sight_walk_player, 0}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 65, 39},
    {"grid 1 cell 0", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 0u, 0, 0, 4194304, {sight_walk_game, 10580}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 104, 28},
    {"grid 1 cell 1", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 255u, 2097152, 0, 4194304, {sight_walk_game, 10580}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 132, 37},
    {"grid 1 cell 2", {sight_walk_game, 10580}, 9u, 8, 8, {sight_walk_words, 0}, 2u, {sight_walk_heights, 0}, 4, 4, 1u, 1u, 5u, {sight_walk_unit, 0}, {sight_walk_unit, 0}, {sight_walk_home, 0}, 6, {sight_walk_settings, 0}, 1u, 1u, {sight_walk_los, 0}, 8, 1u, 65535u, 255u, 4194304, 0, 4194304, {sight_walk_game, 10580}, 0, 0, 0, -1, -1, 3, 64, 8u, 0u, 16777216u, {sight_walk_game, 0}, {sight_walk_owner, 0}, 169, 39},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SightWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SightWalkChange sight_walk_changes[] = {
    {sight_walk_los, 1, 0x01},
    {sight_walk_los, 8, 0x01},
    {sight_walk_los, 9, 0x01},
    {sight_walk_los, 10, 0x01},
    {sight_walk_los, 16, 0x01},
    {sight_walk_los, 17, 0x01},
    {sight_walk_los, 18, 0x01},
    {sight_walk_los, 24, 0x01},
    {sight_walk_los, 25, 0x01},
    {sight_walk_los, 26, 0x01},
    {sight_walk_words, 2, 0x02},
    {sight_walk_words, 8, 0x02},
    {sight_walk_words, 10, 0x02},
    {sight_walk_words, 12, 0x02},
    {sight_walk_words, 16, 0x02},
    {sight_walk_words, 18, 0x02},
    {sight_walk_words, 20, 0x02},
    {sight_walk_words, 24, 0x02},
    {sight_walk_words, 26, 0x02},
    {sight_walk_words, 28, 0x02},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x00},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_los, 1, 0x01},
    {sight_walk_los, 2, 0x01},
    {sight_walk_los, 8, 0x01},
    {sight_walk_los, 9, 0x01},
    {sight_walk_los, 10, 0x01},
    {sight_walk_los, 11, 0x01},
    {sight_walk_los, 16, 0x01},
    {sight_walk_los, 17, 0x01},
    {sight_walk_los, 18, 0x01},
    {sight_walk_los, 19, 0x01},
    {sight_walk_los, 24, 0x01},
    {sight_walk_los, 25, 0x01},
    {sight_walk_los, 26, 0x01},
    {sight_walk_los, 27, 0x01},
    {sight_walk_words, 2, 0x02},
    {sight_walk_words, 4, 0x02},
    {sight_walk_words, 8, 0x02},
    {sight_walk_words, 10, 0x02},
    {sight_walk_words, 12, 0x02},
    {sight_walk_words, 14, 0x02},
    {sight_walk_words, 16, 0x02},
    {sight_walk_words, 18, 0x02},
    {sight_walk_words, 20, 0x02},
    {sight_walk_words, 22, 0x02},
    {sight_walk_words, 24, 0x02},
    {sight_walk_words, 26, 0x02},
    {sight_walk_words, 28, 0x02},
    {sight_walk_words, 30, 0x02},
    {sight_walk_unit, 142, 0x20},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x01},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_los, 1, 0x01},
    {sight_walk_los, 2, 0x01},
    {sight_walk_los, 3, 0x01},
    {sight_walk_los, 8, 0x01},
    {sight_walk_los, 9, 0x01},
    {sight_walk_los, 10, 0x01},
    {sight_walk_los, 11, 0x01},
    {sight_walk_los, 16, 0x01},
    {sight_walk_los, 17, 0x01},
    {sight_walk_los, 18, 0x01},
    {sight_walk_los, 19, 0x01},
    {sight_walk_los, 24, 0x01},
    {sight_walk_los, 25, 0x01},
    {sight_walk_los, 26, 0x01},
    {sight_walk_los, 27, 0x01},
    {sight_walk_words, 2, 0x02},
    {sight_walk_words, 4, 0x02},
    {sight_walk_words, 6, 0x02},
    {sight_walk_words, 8, 0x02},
    {sight_walk_words, 10, 0x02},
    {sight_walk_words, 12, 0x02},
    {sight_walk_words, 14, 0x02},
    {sight_walk_words, 16, 0x02},
    {sight_walk_words, 18, 0x02},
    {sight_walk_words, 20, 0x02},
    {sight_walk_words, 22, 0x02},
    {sight_walk_words, 24, 0x02},
    {sight_walk_words, 26, 0x02},
    {sight_walk_words, 28, 0x02},
    {sight_walk_words, 30, 0x02},
    {sight_walk_unit, 142, 0x40},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x02},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_words, 2, 0x20},
    {sight_walk_words, 8, 0x20},
    {sight_walk_words, 10, 0x20},
    {sight_walk_words, 12, 0x20},
    {sight_walk_words, 16, 0x20},
    {sight_walk_words, 18, 0x20},
    {sight_walk_words, 20, 0x20},
    {sight_walk_words, 24, 0x20},
    {sight_walk_words, 26, 0x20},
    {sight_walk_words, 28, 0x20},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x00},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_home, 1, 0x01},
    {sight_walk_home, 6, 0x01},
    {sight_walk_home, 7, 0x01},
    {sight_walk_home, 8, 0x01},
    {sight_walk_home, 12, 0x01},
    {sight_walk_home, 13, 0x01},
    {sight_walk_home, 14, 0x01},
    {sight_walk_home, 18, 0x01},
    {sight_walk_home, 19, 0x01},
    {sight_walk_home, 20, 0x01},
    {sight_walk_words, 2, 0x20},
    {sight_walk_words, 4, 0x20},
    {sight_walk_words, 8, 0x20},
    {sight_walk_words, 10, 0x20},
    {sight_walk_words, 12, 0x20},
    {sight_walk_words, 14, 0x20},
    {sight_walk_words, 16, 0x20},
    {sight_walk_words, 18, 0x20},
    {sight_walk_words, 20, 0x20},
    {sight_walk_words, 22, 0x20},
    {sight_walk_words, 24, 0x20},
    {sight_walk_words, 26, 0x20},
    {sight_walk_words, 28, 0x20},
    {sight_walk_words, 30, 0x20},
    {sight_walk_unit, 142, 0x20},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x01},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_home, 1, 0x01},
    {sight_walk_home, 2, 0x01},
    {sight_walk_home, 6, 0x01},
    {sight_walk_home, 7, 0x01},
    {sight_walk_home, 8, 0x01},
    {sight_walk_home, 9, 0x01},
    {sight_walk_home, 12, 0x01},
    {sight_walk_home, 13, 0x01},
    {sight_walk_home, 14, 0x01},
    {sight_walk_home, 15, 0x01},
    {sight_walk_home, 18, 0x01},
    {sight_walk_home, 19, 0x01},
    {sight_walk_home, 20, 0x01},
    {sight_walk_home, 21, 0x01},
    {sight_walk_words, 2, 0x20},
    {sight_walk_words, 4, 0x20},
    {sight_walk_words, 6, 0x20},
    {sight_walk_words, 8, 0x20},
    {sight_walk_words, 10, 0x20},
    {sight_walk_words, 12, 0x20},
    {sight_walk_words, 14, 0x20},
    {sight_walk_words, 16, 0x20},
    {sight_walk_words, 18, 0x20},
    {sight_walk_words, 20, 0x20},
    {sight_walk_words, 22, 0x20},
    {sight_walk_words, 24, 0x20},
    {sight_walk_words, 26, 0x20},
    {sight_walk_words, 28, 0x20},
    {sight_walk_words, 30, 0x20},
    {sight_walk_unit, 142, 0x40},
    {sight_walk_unit, 146, 0x03},
    {sight_walk_unit, 150, 0x40},
    {sight_walk_unit, 152, 0x02},
    {sight_walk_unit, 153, 0x00},
    {sight_walk_unit, 154, 0x02},
    {sight_walk_unit, 155, 0x00},
    {sight_walk_unit, 156, 0x0b},
    {sight_walk_unit, 163, 0x01},
    {sight_walk_home, 1, 0x01},
    {sight_walk_home, 2, 0x01},
    {sight_walk_home, 3, 0x01},
    {sight_walk_home, 6, 0x01},
    {sight_walk_home, 7, 0x01},
    {sight_walk_home, 8, 0x01},
    {sight_walk_home, 9, 0x01},
    {sight_walk_home, 12, 0x01},
    {sight_walk_home, 13, 0x01},
    {sight_walk_home, 14, 0x01},
    {sight_walk_home, 15, 0x01},
    {sight_walk_home, 18, 0x01},
    {sight_walk_home, 19, 0x01},
    {sight_walk_home, 20, 0x01},
    {sight_walk_home, 21, 0x01},
};
// End of reference cases gqwznmknjx.
// clang-format on

/// A unit contributes sight to its selected player, with that player's row pitch.
void check_sight_walk() {
    for (const auto& c : sight_walk_cases) {
        Box& self = fresh();
        auto& game = self.game;
        game.periodic_seat = c.game_periodic;
        game.map_tiles_x = c.game_tiles_x;
        game.map_tiles_y = c.game_tiles_y;
        game.sea_level = c.game_sea;
        game.height_columns = c.game_columns;
        game.height_rows = c.game_rows;
        self.settings.los_on = c.settings_los_on;
        self.settings.mapping_on = c.settings_mapping;
        auto& owner = game.players[c.game_index];
        owner.occupied = c.game_occupied;
        owner.status = c.game_status;
        owner.index = c.game_index;
        owner.units_begin = owner.units_end = 1;
        owner.los_pitch = c.game_pitch;
        auto& viewer = game.players[c.player_index];
        viewer.index = c.player_index;
        viewer.los_pitch = c.player_pitch;
        auto& unit = self.units[1];
        unit.flags = c.unit_flags;
        unit.pos_x = c.unit_pos_x;
        unit.pos_y = c.unit_pos_y;
        unit.pos_z = c.unit_pos_z;
        auto& sight = unit.sight;
        sight.selected_seat =
            1u + (c.unit_sight_player.buffer == sight_walk_player ? viewer.index : owner.index);
        sight.pos_copy[0] = c.unit_sight_pos_x;
        sight.pos_copy[1] = c.unit_sight_pos_y;
        sight.pos_copy[2] = c.unit_sight_pos_z;
        sight.cell_x = c.unit_sight_cell_x;
        sight.cell_z = c.unit_sight_cell_z;
        sight.height = c.unit_sight_height;
        sight.sight_distance = c.unit_sight_distance;
        sight.extent = c.unit_sight_extent;
        sight.live = c.unit_sight_live;

        uint8_t home[128]{}, los[128]{};
        uint16_t words[32]{}, heights[128]{c.heights_peak, c.heights_slope};
        auto& buffers = self.sight.buffers;
        buffers.los[owner.index] = home;
        buffers.los[viewer.index] = los;
        self.env.los_bytes = nullptr;
        self.env.sight_words = buffers.grid = words;
        self.env.height_bytes = buffers.heights = reinterpret_cast<const uint8_t*>(heights);

        uint8_t want_home[sizeof(home)]{}, want_los[sizeof(los)]{}, want_words[sizeof(words)]{};
        auto expected = unit;
        for (const auto& change :
             std::span{sight_walk_changes}.subspan(c.first_change, c.change_count)) {
            switch (change.buffer) {
            case sight_walk_home:
                want_home[change.offset] = change.value;
                break;
            case sight_walk_los:
                want_los[change.offset] = change.value;
                break;
            case sight_walk_words:
                want_words[change.offset] = change.value;
                break;
            case sight_walk_unit:
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
                break;
            default:
                OA_CHECK(false);
            }
        }
        units::walk_finished_units(self.env, owner);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof(unit)) == 0);
        OA_CHECK(std::memcmp(home, want_home, sizeof(home)) == 0);
        OA_CHECK(std::memcmp(los, want_los, sizeof(los)) == 0);
        OA_CHECK(std::memcmp(words, want_words, sizeof(words)) == 0);
    }
}

void check_walk() {
    for (const auto& c : finished_walk_cases) {
        Box& self = fresh();
        auto& player = self.game.players[5];
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.index = c.game_index;
        self.game.players[0].team_seat[5] = c.game_team;
        player.units_begin =
            static_cast<oa::kingdoms::oa_ref32>(c.game_first.offset / sizeof(KingdomsUnit));
        player.units_end =
            static_cast<oa::kingdoms::oa_ref32>(c.game_last.offset / sizeof(KingdomsUnit));
        const uint32_t flags[] = {c.slots_flags1, c.slots_flags2, c.slots_flags3};
        const uint32_t build[] = {c.slots_build1, c.slots_build2, c.slots_build3};
        for (int i = 0; i < 3; ++i) {
            auto& unit = self.units[i + 1];
            unit.flags = flags[i];
            unit.build_remaining = float_bits(build[i]);
            unit.pos_x = 11 + i;
        }
        units::walk_finished_units(self.env, player);
        auto calls = std::span{finished_walk_calls}.subspan(c.first_call, c.call_count);
        for (int i = 1; i <= 3; ++i) {
            const auto& unit = self.units[i];
            if (unit.sight.pos_copy[0] == 0)
                continue;
            OA_CHECK(unit.sight.pos_copy[0] == unit.pos_x);
            OA_CHECK(!calls.empty());
            if (!calls.empty()) {
                OA_CHECK(calls.front().arguments[0].offset == i * 312);
                calls = calls.subspan(1);
            }
        }
        OA_CHECK(calls.empty());
    }
    for (const auto& c : seat_walk_cases) {
        Box& self = fresh();
        self.env.unit_count = 12;
        auto seat = [&](int i, uint32_t occupied, uint8_t status, uint8_t index) {
            auto& player = self.game.players[i];
            player.occupied = occupied;
            player.status = status;
            player.index = index;
            player.units_begin = player.units_end = i + 1;
            self.units[i + 1].flags = 0x01000000u;
            self.units[i + 1].pos_x = i + 1;
        };
        seat(0, c.game_occupied0, c.game_status0, c.game_index0);
        seat(1, c.game_occupied1, c.game_status1, c.game_index1);
        seat(2, c.game_occupied2, c.game_status2, c.game_index2);
        seat(3, c.game_occupied3, c.game_status3, c.game_index3);
        seat(4, c.game_occupied4, c.game_status4, c.game_index4);
        seat(9, c.game_occupied9, c.game_status9, c.game_index9);
        seat(10, c.game_occupied10, c.game_status10, c.game_index10);
        self.game.players[0].team_seat[3] = 1;
        auto& timer = self.game.phase_timer;
        timer.phase_marks = c.game_marks;
        timer.sampling = 1;
        auto calls = std::span{seat_walk_calls}.subspan(c.first_call, c.call_count);

        struct Samples {
            std::span<const SeatWalkCall> calls;
            uint32_t next{};
        } samples{calls};

        self.env.phase.context = &samples;
        self.env.phase.read_cycles = [](void* context) -> uint64_t {
            auto& log = *static_cast<Samples*>(context);
            OA_CHECK(log.next + 1 < log.calls.size());
            if (log.next + 1 >= log.calls.size())
                return 0;
            const auto& walk = log.calls[log.next++];
            const auto& mark = log.calls[log.next++];
            OA_CHECK(walk.called == seat_walk_calls_walk);
            OA_CHECK(mark.called == seat_walk_calls_phase);
            const auto i = (walk.arguments[0].offset - offsetof(KingdomsGame, players)) /
                           sizeof(KingdomsPlayer);
            OA_CHECK(box().units[i + 1].sight.pos_copy[0] == static_cast<int32_t>(i + 1));
            OA_CHECK(mark.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
            return log.next / 2;
        };
        units::walk_occupied_seats(self.env);
        uint32_t phases = 0;
        for (const auto& call : calls) {
            if (call.called == seat_walk_calls_phase) {
                ++phases;
                OA_CHECK(timer.accum[call.arguments[1].offset].low == c.call_count / 2);
            } else {
                const auto i = (call.arguments[0].offset - offsetof(KingdomsGame, players)) /
                               sizeof(KingdomsPlayer);
                OA_CHECK(self.units[i + 1].sight.pos_copy[0] == static_cast<int32_t>(i + 1));
                self.units[i + 1].sight.pos_copy[0] = 0;
            }
        }
        OA_CHECK(samples.next == 2 * phases);
        for (const auto& unit : self.units)
            OA_CHECK(unit.sight.pos_copy[0] == 0);
    }
}

KingdomsUnit* place(Box& self, uint32_t slot, int32_t selector, uint32_t merge, int32_t pool) {
    return units::sim_place_unit(self.env, 0, 1, 10, 20, 30, selector, merge, slot, 0, pool);
}

// clang-format off
// Reference cases, generated: set vmygqgqmrn, 5 cases. Do not edit by hand.
enum PlacedFlagsBuffer : int8_t { placed_flags_game, placed_flags_defs, placed_flags_units, placed_flags_mission, placed_flags_pool, placed_flags_runtime, placed_flags_notice };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacedFlagsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlacedFlagsCase {
    const char* name{};
    uint32_t seat{};
    uint32_t type{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t selector{};
    uint32_t merge{};
    uint32_t slot{};
    int32_t gate{};
    int32_t deposit{};
    uint16_t game_maximum{};
    PlacedFlagsRef game_first{};
    uint8_t game_live{};
    uint16_t game_current{};
    uint32_t defs_traits{};
    uint32_t defs_allowed{};
    int32_t defs_speed{};
    uint8_t defs_movement{};
    uint32_t defs_capability{};
    uint32_t defs_one{};
    uint32_t defs_two{};
    uint16_t defs_angle{};
    uint16_t defs_orientation{};
    uint32_t units_second{};
    uint32_t units_first{};
    uint16_t units_first_type{};
    uint32_t runtime_seed{};
    PlacedFlagsRef match{};
    uint32_t log_handle{};
    uint32_t draw{};
    PlacedFlagsRef notify{};
    PlacedFlagsRef result{};
    bool draw_written{};
    uint32_t draw_after{};
    /// Index into placed_flags_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into placed_flags_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PlacedFlagsCase placed_flags_cases[] = {
    {"moving", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {placed_flags_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 1u, 0u, 0u, 0u, 100u, 4096u, 0u, 268440066u, 1u, 1u, {placed_flags_game, 0}, 0u, 1u, {placed_flags_notice, 0}, {placed_flags_units, 312}, true, 282475249u, 0, 33, 0, 14},
    {"cloaked", 0u, 1u, 10, 20, 30, 0, 2u, 1u, 0, 0, 100u, {placed_flags_units, 312}, 1u, 0u, 8388672u, 4294967295u, 0, 1u, 0u, 0u, 0u, 100u, 4096u, 0u, 0u, 1u, 1u, {placed_flags_game, 0}, 0u, 1u, {placed_flags_notice, 0}, {placed_flags_units, 312}, true, 282475249u, 33, 33, 14, 14},
    {"still", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {placed_flags_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 0u, 0u, 100u, 4096u, 0u, 0u, 1u, 1u, {placed_flags_game, 0}, 0u, 1u, {placed_flags_notice, 0}, {placed_flags_units, 312}, true, 282475249u, 66, 32, 28, 13},
    {"first", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {placed_flags_units, 312}, 1u, 0u, 8454144u, 4294967295u, 0, 1u, 67108865u, 4u, 0u, 100u, 4096u, 0u, 0u, 1u, 1u, {placed_flags_game, 0}, 0u, 1u, {placed_flags_notice, 0}, {placed_flags_units, 312}, true, 282475249u, 98, 32, 41, 14},
    {"second", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {placed_flags_units, 312}, 1u, 0u, 8454144u, 4294967295u, 0, 1u, 201326592u, 0u, 5u, 100u, 4096u, 0u, 0u, 1u, 1u, {placed_flags_game, 0}, 0u, 1u, {placed_flags_notice, 0}, {placed_flags_units, 312}, true, 282475249u, 130, 32, 55, 14},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlacedFlagsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlacedFlagsChange placed_flags_changes[] = {
    {placed_flags_game, 9448, 0x01},
    {placed_flags_game, 9452, 0x01},
    {placed_flags_units, 416, 0x0a},
    {placed_flags_units, 420, 0x14},
    {placed_flags_units, 424, 0x1e},
    {placed_flags_units, 432, 0x01},
    {placed_flags_units, 434, 0x01},
    {placed_flags_units, 438, 0xd5},
    {placed_flags_units, 439, 0x8f},
    {placed_flags_units, 442, 0xf1},
    {placed_flags_units, 443, 0x3a},
    {placed_flags_units, 452, 0x0a},
    {placed_flags_units, 456, 0x14},
    {placed_flags_units, 460, 0x1e},
    {placed_flags_units, 464, 0xff},
    {placed_flags_units, 465, 0xff},
    {placed_flags_units, 466, 0xff},
    {placed_flags_units, 467, 0xff},
    {placed_flags_units, 546, 0x80},
    {placed_flags_units, 547, 0x3f},
    {placed_flags_units, 550, 0x80},
    {placed_flags_units, 551, 0x3f},
    {placed_flags_units, 564, 0x0a},
    {placed_flags_units, 578, 0x80},
    {placed_flags_units, 579, 0x3f},
    {placed_flags_units, 586, 0xff},
    {placed_flags_units, 606, 0xf1},
    {placed_flags_units, 607, 0xd8},
    {placed_flags_units, 608, 0xf1},
    {placed_flags_units, 609, 0xd8},
    {placed_flags_units, 616, 0x20},
    {placed_flags_units, 617, 0x00},
    {placed_flags_units, 619, 0xc1},
    {placed_flags_game, 9448, 0x01},
    {placed_flags_game, 9452, 0x01},
    {placed_flags_units, 416, 0x0a},
    {placed_flags_units, 420, 0x14},
    {placed_flags_units, 424, 0x1e},
    {placed_flags_units, 432, 0x01},
    {placed_flags_units, 434, 0x01},
    {placed_flags_units, 438, 0xd5},
    {placed_flags_units, 439, 0x8f},
    {placed_flags_units, 442, 0xf1},
    {placed_flags_units, 443, 0x3a},
    {placed_flags_units, 452, 0x0a},
    {placed_flags_units, 456, 0x14},
    {placed_flags_units, 460, 0x1e},
    {placed_flags_units, 464, 0xff},
    {placed_flags_units, 465, 0xff},
    {placed_flags_units, 466, 0xff},
    {placed_flags_units, 467, 0xff},
    {placed_flags_units, 546, 0x80},
    {placed_flags_units, 547, 0x3f},
    {placed_flags_units, 550, 0x80},
    {placed_flags_units, 551, 0x3f},
    {placed_flags_units, 564, 0x0a},
    {placed_flags_units, 578, 0x80},
    {placed_flags_units, 579, 0x3f},
    {placed_flags_units, 586, 0xff},
    {placed_flags_units, 606, 0xf1},
    {placed_flags_units, 607, 0xd8},
    {placed_flags_units, 608, 0xf1},
    {placed_flags_units, 609, 0xd8},
    {placed_flags_units, 616, 0x22},
    {placed_flags_units, 617, 0x02},
    {placed_flags_units, 619, 0xc1},
    {placed_flags_game, 9448, 0x01},
    {placed_flags_game, 9452, 0x01},
    {placed_flags_units, 416, 0x0a},
    {placed_flags_units, 420, 0x14},
    {placed_flags_units, 424, 0x1e},
    {placed_flags_units, 432, 0x01},
    {placed_flags_units, 434, 0x01},
    {placed_flags_units, 438, 0xd5},
    {placed_flags_units, 439, 0x8f},
    {placed_flags_units, 442, 0xf1},
    {placed_flags_units, 443, 0x3a},
    {placed_flags_units, 452, 0x0a},
    {placed_flags_units, 456, 0x14},
    {placed_flags_units, 460, 0x1e},
    {placed_flags_units, 464, 0xff},
    {placed_flags_units, 465, 0xff},
    {placed_flags_units, 466, 0xff},
    {placed_flags_units, 467, 0xff},
    {placed_flags_units, 546, 0x80},
    {placed_flags_units, 547, 0x3f},
    {placed_flags_units, 550, 0x80},
    {placed_flags_units, 551, 0x3f},
    {placed_flags_units, 564, 0x0a},
    {placed_flags_units, 578, 0x80},
    {placed_flags_units, 579, 0x3f},
    {placed_flags_units, 586, 0xff},
    {placed_flags_units, 606, 0xf1},
    {placed_flags_units, 607, 0xd8},
    {placed_flags_units, 608, 0xf1},
    {placed_flags_units, 609, 0xd8},
    {placed_flags_units, 616, 0x20},
    {placed_flags_units, 619, 0xc3},
    {placed_flags_game, 9448, 0x01},
    {placed_flags_game, 9452, 0x01},
    {placed_flags_units, 416, 0x0a},
    {placed_flags_units, 420, 0x14},
    {placed_flags_units, 424, 0x1e},
    {placed_flags_units, 432, 0x01},
    {placed_flags_units, 434, 0x01},
    {placed_flags_units, 438, 0xd5},
    {placed_flags_units, 439, 0x8f},
    {placed_flags_units, 442, 0xf1},
    {placed_flags_units, 443, 0x3a},
    {placed_flags_units, 452, 0x0a},
    {placed_flags_units, 456, 0x14},
    {placed_flags_units, 460, 0x1e},
    {placed_flags_units, 464, 0xff},
    {placed_flags_units, 465, 0xff},
    {placed_flags_units, 466, 0xff},
    {placed_flags_units, 467, 0xff},
    {placed_flags_units, 546, 0x80},
    {placed_flags_units, 547, 0x3f},
    {placed_flags_units, 550, 0x80},
    {placed_flags_units, 551, 0x3f},
    {placed_flags_units, 564, 0x0a},
    {placed_flags_units, 578, 0x80},
    {placed_flags_units, 579, 0x3f},
    {placed_flags_units, 586, 0xff},
    {placed_flags_units, 606, 0xf1},
    {placed_flags_units, 607, 0xd8},
    {placed_flags_units, 608, 0xf1},
    {placed_flags_units, 609, 0xd8},
    {placed_flags_units, 616, 0x20},
    {placed_flags_units, 619, 0x09},
    {placed_flags_game, 9448, 0x01},
    {placed_flags_game, 9452, 0x01},
    {placed_flags_units, 416, 0x0a},
    {placed_flags_units, 420, 0x14},
    {placed_flags_units, 424, 0x1e},
    {placed_flags_units, 432, 0x01},
    {placed_flags_units, 434, 0x01},
    {placed_flags_units, 438, 0xd5},
    {placed_flags_units, 439, 0x8f},
    {placed_flags_units, 442, 0xf1},
    {placed_flags_units, 443, 0x3a},
    {placed_flags_units, 452, 0x0a},
    {placed_flags_units, 456, 0x14},
    {placed_flags_units, 460, 0x1e},
    {placed_flags_units, 464, 0xff},
    {placed_flags_units, 465, 0xff},
    {placed_flags_units, 466, 0xff},
    {placed_flags_units, 467, 0xff},
    {placed_flags_units, 546, 0x80},
    {placed_flags_units, 547, 0x3f},
    {placed_flags_units, 550, 0x80},
    {placed_flags_units, 551, 0x3f},
    {placed_flags_units, 564, 0x0a},
    {placed_flags_units, 578, 0x80},
    {placed_flags_units, 579, 0x3f},
    {placed_flags_units, 586, 0xff},
    {placed_flags_units, 606, 0xf1},
    {placed_flags_units, 607, 0xd8},
    {placed_flags_units, 608, 0xf1},
    {placed_flags_units, 609, 0xd8},
    {placed_flags_units, 616, 0x20},
    {placed_flags_units, 619, 0x49},
};
enum PlacedFlagsCalled : uint8_t { placed_flags_calls_clear, placed_flags_calls_ready, placed_flags_calls_squad, placed_flags_calls_bind, placed_flags_calls_script, placed_flags_calls_foot, placed_flags_calls_mission, placed_flags_calls_limit, placed_flags_calls_runtime, placed_flags_calls_send, placed_flags_calls_complete, placed_flags_calls_notify, placed_flags_calls_motion, placed_flags_calls_attach };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlacedFlagsCall {
    PlacedFlagsCalled called{};
    uint8_t argument_count{};
    PlacedFlagsRef arguments[2]{};
    PlacedFlagsRef result{};
};
inline constexpr PlacedFlagsCall placed_flags_calls[] = {
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_squad, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_bind, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_attach, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_motion, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_foot, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_send, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_notify, 2, {{placed_flags_notice, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_mission, 2, {{placed_flags_mission, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_squad, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_bind, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_attach, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_motion, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_foot, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_send, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_notify, 2, {{placed_flags_notice, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_mission, 2, {{placed_flags_mission, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_squad, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_bind, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_attach, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_foot, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_send, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_notify, 2, {{placed_flags_notice, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_mission, 2, {{placed_flags_mission, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_squad, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_bind, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_attach, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_motion, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_foot, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_send, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_notify, 2, {{placed_flags_notice, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_mission, 2, {{placed_flags_mission, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 1}}, {-1, 0}},
    {placed_flags_calls_clear, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_ready, 2, {{placed_flags_units, 312}, {-1, 2}}, {-1, 0}},
    {placed_flags_calls_squad, 2, {{placed_flags_units, 312}, {-1, 0}}, {-1, 0}},
    {placed_flags_calls_bind, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_attach, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_motion, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_foot, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_send, 1, {{placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_notify, 2, {{placed_flags_notice, 0}, {placed_flags_units, 312}}, {-1, 0}},
    {placed_flags_calls_mission, 2, {{placed_flags_mission, 0}, {placed_flags_units, 312}}, {-1, 0}},
};
// End of reference cases vmygqgqmrn.
// clang-format on

/// Compare the flag word after the height adjustment, including the bits
/// carried from the previous occupant of the slot.
void check_settled_flags() {
    for (const auto& c : placed_flags_cases) {
        Box& self = fresh();
        self.draw = c.draw;
        self.units[1].flags = c.units_first;
        auto& def = self.defs[1];
        def.bmcode = c.defs_movement;
        def.capability_flags = c.defs_capability;
        def.trait_flags = c.defs_traits;
        def.weapon_1 = c.defs_one;
        def.weapon_2 = c.defs_two;
        def.build_angle = c.defs_angle;
        def.orientation = c.defs_orientation;
        uint32_t flags = c.units_first;
        auto bytes = std::as_writable_bytes(std::span{&flags, 1});
        const auto start = sizeof(KingdomsUnit) + offsetof(KingdomsUnit, flags);
        for (const auto& change :
             std::span{placed_flags_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == placed_flags_units && change.offset >= start &&
                change.offset < start + sizeof flags)
                bytes[change.offset - start] = std::byte{change.value};
        }
        KingdomsUnit* placed = units::sim_place_unit(
            self.env, c.seat, c.type, c.x, c.y, c.z, c.selector, c.merge, c.slot, c.gate, c.deposit
        );
        OA_CHECK(placed == &self.units[1]);
        OA_CHECK(self.units[1].flags == flags);
        OA_CHECK(self.draw == c.draw_after);
        bool attached_motion = false;
        for (const auto& call : std::span{placed_flags_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == placed_flags_calls_motion) {
                OA_CHECK(call.arguments[0].offset == c.result.offset);
                attached_motion = true;
            }
        }
        OA_CHECK((self.units[1].motion != 0) == attached_motion);
        OA_CHECK((std::strstr(self.log, "tick foot ") != nullptr) == attached_motion);
        if (!attached_motion) {
            OA_CHECK(self.units[1].motion == 0);
            OA_CHECK(self.env.motion.free_count == 1);
        }
    }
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
    OA_CHECK(self.units[1].flags == 0xc1000020u);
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
    OA_CHECK(self.game.players[0].units_built == 1);
    OA_CHECK(
        std::strcmp(
            self.log, "c0 r0 c1 r1 c2 r2 asg0 bind script tick foot spawn nplace mplace "
        ) == 0
    );
    OA_CHECK(self.spawn_count == 1);
    OA_CHECK(self.notify_place == 1);
    OA_CHECK(self.limit_count == -1);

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
    OA_CHECK(self.game.players[0].units_built == 0);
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
    OA_CHECK(self.game.players[0].units_built == 0);
    OA_CHECK(std::strstr(self.log, "complete ") != nullptr);
    OA_CHECK(std::strstr(self.log, "actsend 1 1 ") != nullptr);

    self = fresh();
    placed = place(self, 1, 0, 0, 0);
    OA_CHECK(placed != nullptr);
    OA_CHECK(self.units[1].motion == 1);
    OA_CHECK(self.motions[0].navigator == 0u);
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
    self.game.players[0].losses = 0;
    self.game.players[2].kills = 0;
    self.game.players[2].score = 0;
    self.game.players[2].float_object = 1;
    self.game.send_enable = 0;
    self.defs[1].experience = 17;
    self.defs[1].mogrium_bounty = 2.25f;
    self.pools[0].level = 1.0f;
    self.pools[0].total = 10.0;
    self.pools[0].cap = 7.0f;
    self.units[1].motion = 0;
    self.units[2].kill_count = 0;
    self.units[2].experience = 3;
    self.feat_n = 0;
    self.activity_arg = -1;
    self.log_n = 0;
    self.log[0] = '\0';
}

// clang-format off
// Reference cases, generated: set pztssjksky, 55 cases. Do not edit by hand.
enum RemovalBuffer : int8_t { removal_unit, removal_game, removal_killer, removal_pool, removal_defs, removal_notice, removal_scripts, removal_mission, removal_motion, removal_navigator };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemovalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemovalCase {
    const char* name{};
    RemovalRef target{};
    uint32_t unit_block{};
    RemovalRef unit_motion{};
    uint32_t unit_carrier{};
    RemovalRef unit_owner{};
    RemovalRef unit_script{};
    uint32_t unit_machine{};
    RemovalRef unit_credit{};
    uint8_t unit_credit_seat{};
    uint8_t unit_seat{};
    /// Bit pattern.
    uint32_t unit_build{};
    int8_t unit_gate{};
    uint8_t unit_step{};
    uint32_t unit_flags{};
    uint8_t game_apply_zero{};
    uint8_t game_apply_three{};
    uint16_t game_count{};
    uint8_t game_periodic{};
    uint8_t game_send{};
    uint16_t game_link{};
    int32_t mission_kind{};
    RemovalRef motion_object{};
    RemovalRef match{};
    RemovalRef notifier{};
    /// Index into removal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into removal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RemovalCase removal_cases[] = {
    {"empty slot", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 0u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 0, 0, 0, 0},
    {"step 0", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 285212721u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 0, 9, 0, 4},
    {"step 16", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 9, 17, 4, 4},
    {"step 32", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 32u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 26, 17, 8, 4},
    {"step 48", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 48u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 43, 17, 12, 4},
    {"step 64", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 64u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 60, 8, 16, 4},
    {"step 80", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 80u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 68, 9, 20, 4},
    {"step 96", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 96u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 77, 8, 24, 4},
    {"step 112", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 112u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 85, 17, 28, 4},
    {"step 128", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 128u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 102, 17, 32, 4},
    {"step 144", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 144u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 119, 8, 36, 4},
    {"step 160", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 160u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 127, 8, 40, 4},
    {"step 176", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 176u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 135, 8, 44, 4},
    {"step 192", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 192u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 143, 8, 48, 4},
    {"step 208", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 208u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 151, 9, 52, 4},
    {"step 224", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 224u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 160, 17, 56, 5},
    {"step 240", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 240u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 177, 17, 61, 5},
    {"other flags survive", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 4282384383u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 194, 18, 66, 4},
    {"carried", {removal_unit, 0}, 0u, {-1, 0}, 3u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 212, 8, 70, 5},
    {"periodic seat", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 4u, 0u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 220, 8, 75, 4},
    {"experience withheld", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 4u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 228, 16, 79, 4},
    {"other send flag", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 2u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 244, 17, 83, 4},
    {"own loss withheld", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 1u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 261, 16, 87, 4},
    {"third seat loss withheld", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 10036}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 1u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 277, 16, 91, 4},
    {"third seat loss counted", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 10036}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 1u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 293, 17, 95, 4},
    {"loss only third seat withheld", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 10036}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 208u, 16777216u, 0u, 1u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 310, 8, 99, 4},
    {"loss only third seat counted", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 10036}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 208u, 16777216u, 1u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 318, 9, 103, 4},
    {"seat credit only", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {-1, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 327, 15, 107, 4},
    {"own kill", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 2u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 342, 9, 111, 4},
    {"unfinished kill", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x3f800000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 351, 9, 115, 4},
    {"unit credit only", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 10u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 360, 11, 119, 4},
    {"neither seat nor unit", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {-1, 0}, 10u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 371, 9, 123, 4},
    {"same absent seat", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 10u, 10u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 380, 9, 127, 4},
    {"unfinished with no seat", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 10u, 0u, 0x3f800000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 389, 9, 131, 4},
    {"unordered remainder", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x7fc00000u, 1, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 398, 17, 135, 5},
    {"negative zero", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x80000000u, 1, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 415, 17, 140, 5},
    {"small positive remainder", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000001u, 1, 16u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 432, 9, 145, 4},
    {"low feature", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 17u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 441, 17, 149, 5},
    {"quiet feature", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 145u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 458, 8, 154, 5},
    {"high and low features", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 225u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 466, 17, 159, 6},
    {"effect withheld", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 152u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 483, 8, 165, 5},
    {"effect requested", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 136u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 491, 17, 170, 5},
    {"notify before feature", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 1, 88u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 508, 9, 175, 6},
    {"notify between features", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 1, 225u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 517, 17, 181, 7},
    {"negative gate", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, -1, 80u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 534, 9, 188, 4},
    {"unfinished activity", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x3f800000u, 1, 80u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 543, 9, 192, 4},
    {"lost link", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 1, 80u, 16777216u, 0u, 0u, 4u, 4u, 0u, 2u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 552, 9, 196, 4},
    {"other link flag", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 1, 80u, 16777216u, 0u, 0u, 4u, 4u, 0u, 1u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 561, 9, 200, 5},
    {"release all", {removal_unit, 0}, 7u, {removal_motion, 0}, 0u, {removal_game, 9220}, {removal_scripts, 4}, 8u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {removal_navigator, 0}, {removal_game, 0}, {removal_notice, 0}, 570, 17, 205, 9},
    {"last unit by network id", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 1u, 4u, 0u, 0u, 3, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 587, 8, 214, 5},
    {"last unit by seat", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 1u, 4u, 0u, 0u, 2, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 595, 8, 219, 5},
    {"last unit no message", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 1u, 4u, 0u, 0u, 4, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 603, 8, 224, 4},
    {"count wraps", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 0u, 4u, 0u, 0u, 3, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 611, 9, 228, 4},
    {"motion without navigator", {removal_unit, 0}, 7u, {removal_motion, 0}, 0u, {removal_game, 9220}, {removal_scripts, 4}, 8u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 16777216u, 0u, 0u, 4u, 4u, 0u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 620, 17, 232, 8},
    {"low send bit", {removal_unit, 0}, 0u, {-1, 0}, 0u, {removal_game, 9220}, {-1, 0}, 0u, {removal_killer, 0}, 2u, 0u, 0x00000000u, 0, 16u, 16777216u, 0u, 0u, 4u, 4u, 1u, 0u, 0, {-1, 0}, {removal_game, 0}, {removal_notice, 0}, 637, 17, 240, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemovalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemovalChange removal_changes[] = {
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 304, 0x01},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 304, 0xcf},
    {removal_unit, 307, 0xee},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_game, 10268, 0x03},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_game, 10198, 0x01},
    {removal_game, 10268, 0x03},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 10268, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 10198, 0x01},
    {removal_game, 10268, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 4, 0x00},
    {removal_unit, 9, 0x00},
    {removal_unit, 10, 0x00},
    {removal_unit, 11, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 188, 0x00},
    {removal_unit, 189, 0x00},
    {removal_unit, 190, 0x00},
    {removal_unit, 191, 0x00},
    {removal_unit, 192, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x00},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x00},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x00},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0xff},
    {removal_game, 9453, 0xff},
    {removal_unit, 0, 0x00},
    {removal_unit, 4, 0x00},
    {removal_unit, 9, 0x00},
    {removal_unit, 10, 0x00},
    {removal_unit, 11, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 188, 0x00},
    {removal_unit, 189, 0x00},
    {removal_unit, 190, 0x00},
    {removal_unit, 191, 0x00},
    {removal_unit, 192, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9452, 0x03},
    {removal_unit, 0, 0x00},
    {removal_unit, 163, 0x00},
    {removal_unit, 180, 0x00},
    {removal_unit, 181, 0x00},
    {removal_unit, 182, 0x00},
    {removal_unit, 183, 0x00},
    {removal_unit, 307, 0x00},
    {removal_game, 9382, 0x01},
    {removal_game, 9452, 0x03},
    {removal_game, 9924, 0x01},
    {removal_game, 9928, 0x11},
    {removal_killer, 240, 0x14},
    {removal_killer, 254, 0x01},
    {removal_pool, 2, 0x50},
    {removal_pool, 3, 0x40},
    {removal_pool, 29, 0x80},
    {removal_pool, 30, 0x28},
};
enum RemovalCalled : uint8_t { removal_calls_queue, removal_calls_stamp, removal_calls_mission, removal_calls_notify, removal_calls_carry, removal_calls_unlink, removal_calls_feature, removal_calls_activity, removal_calls_free, removal_calls_script, removal_calls_machine, removal_calls_navigator_release, removal_calls_return, removal_calls_hud_three, removal_calls_hud_two };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemovalCall {
    RemovalCalled called{};
    uint8_t argument_count{};
    RemovalRef arguments[5]{};
    RemovalRef result{};
};
inline constexpr RemovalCall removal_calls[] = {
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_carry, 5, {{removal_unit, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_queue, 3, {{removal_unit, 132}, {removal_unit, 0}, {-1, 60}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_activity, 2, {{removal_unit, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_activity, 2, {{removal_unit, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 8}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 8}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_activity, 2, {{removal_unit, 0}, {-1, 1}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 8}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {removal_calls_activity, 2, {{removal_unit, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_feature, 5, {{removal_unit, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_activity, 2, {{removal_unit, 0}, {-1, 1}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_free, 1, {{-1, 7}}, {-1, 0}},
    {removal_calls_script, 2, {{removal_scripts, 4}, {-1, 1}}, {-1, 0}},
    {removal_calls_machine, 1, {{-1, 8}}, {-1, 0}},
    {removal_calls_navigator_release, 2, {{removal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {removal_calls_return, 1, {{removal_motion, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_hud_three, 1, {{-1, 44}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_hud_two, 1, {{removal_game, 9220}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
    {removal_calls_free, 1, {{-1, 7}}, {-1, 0}},
    {removal_calls_script, 2, {{removal_scripts, 4}, {-1, 1}}, {-1, 0}},
    {removal_calls_machine, 1, {{-1, 8}}, {-1, 0}},
    {removal_calls_return, 1, {{removal_motion, 0}}, {-1, 0}},
    {removal_calls_stamp, 3, {{removal_unit, 132}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {removal_calls_mission, 2, {{removal_mission, 4}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_notify, 2, {{removal_notice, 0}, {removal_unit, 0}}, {-1, 0}},
    {removal_calls_unlink, 1, {{removal_unit, 0}}, {-1, 0}},
};
// End of reference cases pztssjksky.
// clang-format on

/// Watches the point where the grid releases the unit, and the resources
/// which must already have been cleared at each subsequent release.
void watch_removal(Box& self) {
    self.env.calls.mission_removed = [](void* context, KingdomsGame& game, KingdomsUnit& unit) {
        OA_CHECK(&game == &box().game);
        OA_CHECK(&unit == &box().units[1]);
        OA_CHECK(unit.sight.live == 0);
        on_mission_remove(context, game, unit);
    };
    self.env.footprint.stamp_class_grids = [](void*, KingdomsUnit& unit) {
        OA_CHECK(&unit == &box().units[1]);
        add("unlink ");
    };
    self.env.calls.release_script = [](void* context, KingdomsUnit& unit, int32_t release) {
        OA_CHECK(unit.script == 4);
        OA_CHECK(unit.script_machine == 8);
        on_script_rel(context, unit, release);
    };
    self.env.calls.release_script_machine = [](void* context, oa::kingdoms::oa_ref32 machine) {
        OA_CHECK(box().units[1].script == 0);
        OA_CHECK(machine == box().units[1].script_machine);
        OA_CHECK(box().units[1].motion == 1);
        on_machine(context, machine);
    };
    self.env.calls.release_navigator =
        [](void* context, oa::kingdoms::oa_ref32 navigator, int32_t release) {
            OA_CHECK(box().units[1].script_machine == 0);
            OA_CHECK(box().units[1].motion == 1);
            on_release_navigator(context, navigator, release);
        };
    self.env.calls.mission_word_two = [](void* context, KingdomsPlayer& player) {
        OA_CHECK(&player == &box().game.players[0]);
        on_word_two(context, player);
    };
}

/// Checks the sequence of callbacks and the effects of sight and motion calls.
void check_removal_calls(const Box& self, const RemovalCase& c) {
    std::string_view log(self.log);
    auto take = [&log](std::string_view item) {
        OA_CHECK(log.starts_with(item));
        if (log.starts_with(item))
            log.remove_prefix(item.size());
    };
    int features = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const RemovalCall& call = removal_calls[c.first_call + i];
        const auto* args = call.arguments;
        switch (call.called) {
        case removal_calls_queue:
            OA_CHECK(self.queue.count == 1);
            OA_CHECK(self.queue.entries[0].live == 1);
            OA_CHECK(self.queue.entries[0].deadline == self.game.sim_tick + args[2].offset);
            break;
        case removal_calls_stamp:
            OA_CHECK(self.queue.count == 0);
            OA_CHECK(self.units[1].sight.live == args[1].offset);
            OA_CHECK(self.sight_word == args[2].offset);
            break;
        case removal_calls_mission:
            take("mrem ");
            break;
        case removal_calls_notify:
            take("nrem ");
            break;
        case removal_calls_carry:
            take("carry ");
            OA_CHECK(self.carry_n == 4);
            for (int j = 0; j < 4; ++j)
                OA_CHECK(static_cast<uint32_t>(self.carry[j]) == args[j + 1].offset);
            break;
        case removal_calls_unlink:
            take("unlink ");
            break;
        case removal_calls_feature:
            take("feat ");
            OA_CHECK(features < self.feat_n);
            for (int j = 0; j < 4; ++j)
                OA_CHECK(self.feat[features][j] == args[j + 1].offset);
            ++features;
            break;
        case removal_calls_activity:
            take("act ");
            OA_CHECK(self.activity_arg == args[1].offset);
            break;
        case removal_calls_free:
            OA_CHECK(c.unit_block == args[0].offset);
            take("heap ");
            break;
        case removal_calls_script:
            OA_CHECK(c.unit_script.offset == args[0].offset);
            OA_CHECK(args[1].offset == 1);
            take("srel 1 ");
            break;
        case removal_calls_machine:
            OA_CHECK(c.unit_machine == args[0].offset);
            take("machine ");
            break;
        case removal_calls_navigator_release:
            OA_CHECK(args[0].buffer == removal_navigator);
            OA_CHECK(args[0].offset == 0);
            OA_CHECK(args[1].offset == 1);
            take("dtor ");
            break;
        case removal_calls_return:
            OA_CHECK(self.env.motion.free_count == 1);
            OA_CHECK(args[0].buffer == removal_motion);
            OA_CHECK(args[0].offset == 0);
            OA_CHECK(self.free_ids[0] == 1);
            break;
        case removal_calls_hud_three:
            take("word3 ");
            OA_CHECK(self.word_three_id == args[0].offset);
            break;
        case removal_calls_hud_two:
            OA_CHECK(c.unit_owner.offset == args[0].offset);
            take("word2 ");
            break;
        }
    }
    OA_CHECK(features == self.feat_n);
    OA_CHECK(log.empty());
}

// clang-format off
// Reference cases, generated: set rhqmjqqwny, 2 cases. Do not edit by hand.
enum ReleaseFlyerBuffer : int8_t { release_flyer_flyer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseFlyerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseFlyerCase {
    const char* name{};
    ReleaseFlyerRef object{};
    uint32_t release{};
    uint32_t flyer_goal{};
    uint32_t flyer_unit{};
    uint8_t flyer_flag{};
    ReleaseFlyerRef result{};
    /// Index into release_flyer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseFlyerCase release_flyer_cases[] = {
    {"without a goal", {release_flyer_flyer, 0}, 1u, 0u, 1u, 1u, {release_flyer_flyer, 0}, 0, 1},
    {"with a goal", {release_flyer_flyer, 0}, 1u, 25u, 2u, 7u, {release_flyer_flyer, 0}, 1, 1},
};
enum ReleaseFlyerCalled : uint8_t { release_flyer_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseFlyerCall {
    ReleaseFlyerCalled called{};
    uint8_t argument_count{};
    ReleaseFlyerRef arguments[1]{};
    ReleaseFlyerRef result{};
};
inline constexpr ReleaseFlyerCall release_flyer_calls[] = {
    {release_flyer_calls_free, 1, {{release_flyer_flyer, 0}}, {-1, 0}},
    {release_flyer_calls_free, 1, {{release_flyer_flyer, 0}}, {-1, 0}},
};
// End of reference cases rhqmjqqwny.
// clang-format on

/// A stop heading marks a ground unit's route. A flyer's reference lies past both ground
/// ranges; its heading is kept the same way and marks no route.
void check_local_navigator() {
    namespace movement = oa::kingdoms::sim::movement;
    constexpr uint16_t heading = 0x4000;
    movement::Navigator ground[2]{};
    movement::RemotePath mirrored[2]{};
    movement::LocalFlyer flights[2]{};
    units::MotionStore store{};
    store.paths = ground;
    store.remote_paths = mirrored;
    store.local_flyers = flights;
    for (const uint32_t ref : {2u, 6u}) {
        ground[1].flags = 0;
        movement::Motion motion{};
        motion.navigator = ref;
        const uint8_t marked = ref == 2 ? movement::path_mark_changed : 0;
        movement::set_rest_heading(motion, store.local_navigator(motion.navigator), heading);
        OA_CHECK(static_cast<uint16_t>(motion.rest_heading) == heading);
        OA_CHECK(motion.flags & movement::motion_stop_and_face);
        OA_CHECK(ground[1].flags == marked);
        ground[1].flags = 0;
        movement::clear_rest_heading(motion, store.local_navigator(motion.navigator));
        OA_CHECK(!(motion.flags & movement::motion_stop_and_face));
        OA_CHECK(ground[1].flags == marked);
        OA_CHECK(ground[0].flags == 0 && flights[1].flag == 0);
    }
}

/// A hovering unit that has not moved since it was made stands level on the water, whatever the
/// display clock says and however early in the battle it is.
void check_new_hoverer() {
    namespace movement = oa::kingdoms::sim::movement;
    namespace map = oa::kingdoms::sim::map;
    constexpr int32_t tiles = 8;
    constexpr int32_t sea_level = 20;
    constexpr int32_t middle = 0x400000;
    constexpr int32_t corner = 0x80000;
    const map::MapPlot plots[tiles * tiles]{};
    for (const uint32_t made : {0u, 1u, 500u, UINT32_MAX}) {
        Box& self = fresh();
        self.game.map_tiles_x = self.game.map_tiles_y = tiles;
        self.game.sea_level = sea_level;
        self.game.sim_tick = made;
        auto& def = self.defs[1];
        def.trait_flags = OA_KINGDOMS_TRAIT_CAN_HOVER;
        def.bank_scale = def.pitch_scale = 0x10000;
        KingdomsUnit& unit = self.units[1];
        unit.def = 1;
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.speed_limit = 0x10000;
        unit.pos_x = unit.pos_z = middle;
        movement::Motion motions[1]{};
        movement::Navigator paths[1]{};
        int32_t ids[] = {1};
        self.env.motion = {motions, ids, 1, 1, paths};
        units::attach_unit_motion(self.env, unit);
        OA_CHECK(unit.motion == 1);
        const oa::kingdoms::KingdomsPoint corners[] = {
            {-corner, 0, corner}, {corner, 0, corner}, {corner, 0, -corner}, {-corner, 0, -corner}
        };
        for (uint32_t clock = 0; clock < 64; ++clock) {
            self.game.sim_tick = made + clock;
            map::map_settle_pieces(
                self.game, plots, unit, def, corners, motions, &clock, [](void* now) {
                    return *static_cast<uint32_t*>(now);
                }
            );
            OA_CHECK(unit.pos_y == sea_level * 0x10000);
            OA_CHECK(unit.pitch == 0 && unit.bank == 0);
        }
    }
}

/// A local flyer borrows its goal. Only the motion slot goes back on the free list.
void check_flyer_removal() {
    namespace movement = oa::kingdoms::sim::movement;
    for (const auto& c : release_flyer_cases) {
        Box& self = fresh();
        arm_remove(self, 0);
        auto& store = self.env.motion;
        movement::Navigator ground[2]{};
        movement::RemotePath mirrored[2]{};
        movement::LocalFlyer flights[2]{};
        store.paths = ground;
        store.remote_paths = mirrored;
        store.local_flyers = flights;
        store.free_count = 0;
        self.env.calls.release_navigator = nullptr;
        auto& unit = self.units[1];
        unit.motion = c.flyer_unit;
        auto& flyer = flights[unit.motion - 1];
        flyer.prefix.kind = 1;
        flyer.prefix.unit = c.flyer_unit;
        flyer.prefix.goal = c.flyer_goal;
        flyer.flag = c.flyer_flag;
        self.motions[unit.motion - 1].navigator = 4 + unit.motion;
        OA_CHECK(store.local_flyer(4) == nullptr);
        OA_CHECK(store.local_flyer(7) == nullptr);
        OA_CHECK(store.local_flyer(4 + unit.motion) == &flyer);
        auto expected = flyer;
        expected.prefix.kind = 0;
        units::sim_remove_unit(self.env, unit);
        OA_CHECK(unit.motion == 0);
        OA_CHECK(store.free_count == static_cast<int32_t>(c.call_count));
        const auto& release = release_flyer_calls[c.first_call];
        const auto freed = release.arguments[0];
        const auto* returned = store.local_flyer(4 + static_cast<uint32_t>(store.free_ids[0]));
        if (release.called == release_flyer_calls_free && freed.buffer == release_flyer_flyer &&
            freed.offset == 0)
            OA_CHECK(returned == &flyer);
        else
            OA_CHECK(false);
        OA_CHECK(std::memcmp(&flyer, &expected, sizeof flyer) == 0);
    }
}

/// Replays the changed bytes on copies of the four affected records. Both
/// the definition and the script have nonzero low bytes and clear to zero,
/// so their references can be checked like the other fields.
void check_recorded_removal() {
    for (const RemovalCase& c : removal_cases) {
        Box& self = fresh();
        arm_remove(self, c.unit_step);
        watch_removal(self);
        KingdomsUnit& unit = self.units[1];
        unit.flags = c.unit_flags;
        unit.heap_block = c.unit_block;
        unit.motion = c.unit_motion.buffer == removal_motion ? 1u : 0u;
        self.motions[0].navigator = c.motion_object.buffer == removal_navigator ? 1u : 0u;
        self.env.motion.free_count = 0;
        self.free_ids[0] = 0;
        unit.carrier = c.unit_carrier;
        unit.sight.live = 1;
        unit.sight.extent = 1;
        unit.script = static_cast<uint32_t>(c.unit_script.offset);
        unit.script_machine = c.unit_machine;
        const auto player_offset =
            static_cast<std::size_t>(c.unit_owner.offset) - offsetof(KingdomsGame, players);
        unit.seat = static_cast<uint32_t>(player_offset / sizeof(KingdomsPlayer)) + 1;
        unit.credit_seat = c.unit_credit_seat;
        unit.credit_unit = c.unit_credit.buffer == removal_killer ? 3u : 0u;
        unit.seat_byte = c.unit_seat;
        unit.build_remaining = float_bits(c.unit_build);
        unit.activity_gate = c.unit_gate;

        KingdomsGame& game = self.game;
        game.players[0].apply_block[0] = c.game_apply_zero;
        game.players[0].apply_block[3] = c.game_apply_three;
        game.players[0].unit_limit = c.game_count;
        game.players[0].directplay_id = 44;
        game.players[3].unit_limit = 4;
        game.players[3].index = 3;
        game.periodic_seat = c.game_periodic;
        game.send_enable = c.game_send;
        game.link_flags = c.game_link;
        game.sim_tick = 7;
        self.settings.los_on = 1;
        self.mission.kind = c.mission_kind;

        KingdomsGame expected_game = game;
        KingdomsUnit expected_unit = unit;
        KingdomsUnit expected_killer = self.units[2];
        KingdomsPlayerPool expected_pool = self.pools[0];
        auto patch = [&c](int8_t buffer, auto& record) {
            auto bytes = std::as_writable_bytes(std::span{&record, 1});
            for (uint32_t i = 0; i < c.change_count; ++i) {
                const auto& change = removal_changes[c.first_change + i];
                if (change.buffer == buffer)
                    bytes[change.offset] = std::byte{change.value};
            }
        };
        patch(removal_game, expected_game);
        patch(removal_unit, expected_unit);
        // The recorded motion pointers end in a zero byte, unlike id 1.
        // The recorded final reference is null in both release cases.
        expected_unit.motion = 0;
        patch(removal_killer, expected_killer);
        patch(removal_pool, expected_pool);

        units::sim_remove_unit(self.env, unit);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&self.units[2], &expected_killer, sizeof expected_killer) == 0);
        OA_CHECK(std::memcmp(&self.pools[0], &expected_pool, sizeof expected_pool) == 0);
        check_removal_calls(self, c);
    }
}

// clang-format off
// Reference cases, generated: set xjtjnntmqv, 2 cases. Do not edit by hand.
enum ReplaceLiveBuffer : int8_t { replace_live_game, replace_live_defs, replace_live_units, replace_live_mission, replace_live_pool, replace_live_packet, replace_live_state, replace_live_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceLiveRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReplaceLiveCase {
    const char* name{};
    uint8_t seat{};
    ReplaceLiveRef message{};
    uint16_t game_maximum{};
    uint32_t game_occupied{};
    uint16_t game_current{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint32_t defs_traits{};
    uint32_t defs_allowed{};
    int32_t defs_speed{};
    uint32_t units_second{};
    uint16_t units_slot{};
    ReplaceLiveRef units_state{};
    ReplaceLiveRef units_motion{};
    uint16_t packet_type{};
    uint16_t packet_slot{};
    int32_t packet_x{};
    int32_t packet_y{};
    int32_t packet_z{};
    int32_t packet_speed{};
    uint32_t packet_bits{};
    uint8_t state_hold{};
    ReplaceLiveRef match{};
    uint32_t log_handle{};
    uint32_t draw{};
    ReplaceLiveRef result{};
    bool draw_written{};
    uint32_t draw_after{};
    /// Index into replace_live_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_live_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReplaceLiveCase replace_live_cases[] = {
    {"hold 0", 0u, {replace_live_packet, 0}, 100u, 1u, 3u, 1u, 0u, 8388608u, 4294967295u, 0, 16777216u, 2u, {replace_live_state, 0}, {replace_live_motion, 0}, 1u, 2u, 1048575, 40, 1048576, 77, 0u, 0u, {replace_live_game, 0}, 0u, 1u, {replace_live_units, 624}, true, 16807u, 0, 40, 0, 19},
    {"hold 1", 0u, {replace_live_packet, 0}, 100u, 1u, 3u, 1u, 0u, 8388608u, 4294967295u, 0, 16777216u, 2u, {replace_live_state, 0}, {replace_live_motion, 0}, 1u, 2u, 1048575, 40, 1048576, 77, 0u, 1u, {replace_live_game, 0}, 0u, 1u, {replace_live_units, 624}, true, 16807u, 40, 41, 19, 18},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceLiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReplaceLiveChange replace_live_changes[] = {
    {replace_live_game, 9448, 0x01},
    {replace_live_units, 624, 0x01},
    {replace_live_units, 662, 0x04},
    {replace_live_units, 690, 0x05},
    {replace_live_units, 718, 0x06},
    {replace_live_units, 728, 0xff},
    {replace_live_units, 729, 0xff},
    {replace_live_units, 730, 0x0f},
    {replace_live_units, 732, 0x28},
    {replace_live_units, 738, 0x10},
    {replace_live_units, 742, 0x01},
    {replace_live_units, 744, 0x01},
    {replace_live_units, 746, 0x01},
    {replace_live_units, 751, 0x80},
    {replace_live_units, 754, 0xa7},
    {replace_live_units, 755, 0x41},
    {replace_live_units, 764, 0xff},
    {replace_live_units, 765, 0xff},
    {replace_live_units, 766, 0x0f},
    {replace_live_units, 768, 0x28},
    {replace_live_units, 774, 0x10},
    {replace_live_units, 776, 0xff},
    {replace_live_units, 777, 0xff},
    {replace_live_units, 778, 0xff},
    {replace_live_units, 779, 0xff},
    {replace_live_units, 858, 0x80},
    {replace_live_units, 859, 0x3f},
    {replace_live_units, 862, 0x80},
    {replace_live_units, 863, 0x3f},
    {replace_live_units, 876, 0x0a},
    {replace_live_units, 890, 0x80},
    {replace_live_units, 891, 0x3f},
    {replace_live_units, 898, 0xff},
    {replace_live_units, 918, 0xf1},
    {replace_live_units, 919, 0xd8},
    {replace_live_units, 920, 0xf1},
    {replace_live_units, 921, 0xd8},
    {replace_live_units, 923, 0x4d},
    {replace_live_units, 928, 0x20},
    {replace_live_units, 931, 0xc3},
    {replace_live_game, 9448, 0x01},
    {replace_live_game, 9452, 0x04},
    {replace_live_units, 624, 0x01},
    {replace_live_units, 662, 0x04},
    {replace_live_units, 690, 0x05},
    {replace_live_units, 718, 0x06},
    {replace_live_units, 728, 0xff},
    {replace_live_units, 729, 0xff},
    {replace_live_units, 730, 0x0f},
    {replace_live_units, 732, 0x28},
    {replace_live_units, 738, 0x10},
    {replace_live_units, 742, 0x01},
    {replace_live_units, 744, 0x01},
    {replace_live_units, 746, 0x01},
    {replace_live_units, 751, 0x80},
    {replace_live_units, 754, 0xa7},
    {replace_live_units, 755, 0x41},
    {replace_live_units, 764, 0xff},
    {replace_live_units, 765, 0xff},
    {replace_live_units, 766, 0x0f},
    {replace_live_units, 768, 0x28},
    {replace_live_units, 774, 0x10},
    {replace_live_units, 776, 0xff},
    {replace_live_units, 777, 0xff},
    {replace_live_units, 778, 0xff},
    {replace_live_units, 779, 0xff},
    {replace_live_units, 858, 0x80},
    {replace_live_units, 859, 0x3f},
    {replace_live_units, 862, 0x80},
    {replace_live_units, 863, 0x3f},
    {replace_live_units, 876, 0x0a},
    {replace_live_units, 890, 0x80},
    {replace_live_units, 891, 0x3f},
    {replace_live_units, 898, 0xff},
    {replace_live_units, 918, 0xf1},
    {replace_live_units, 919, 0xd8},
    {replace_live_units, 920, 0xf1},
    {replace_live_units, 921, 0xd8},
    {replace_live_units, 923, 0x4d},
    {replace_live_units, 928, 0x20},
    {replace_live_units, 931, 0xc3},
};
enum ReplaceLiveCalled : uint8_t { replace_live_calls_clear, replace_live_calls_ready, replace_live_calls_squad, replace_live_calls_bind, replace_live_calls_script, replace_live_calls_foot, replace_live_calls_mission, replace_live_calls_remove, replace_live_calls_encode, replace_live_calls_send_death, replace_live_calls_decode, replace_live_calls_mark, replace_live_calls_stop, replace_live_calls_callbacks };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceLiveCall {
    ReplaceLiveCalled called{};
    uint8_t argument_count{};
    ReplaceLiveRef arguments[9]{};
    ReplaceLiveRef result{};
};
inline constexpr ReplaceLiveCall replace_live_calls[] = {
    {replace_live_calls_encode, 1, {{-1, 0}}, {-1, 0}},
    {replace_live_calls_send_death, 3, {{-1, 0}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {replace_live_calls_decode, 1, {{-1, 0}}, {-1, 10}},
    {replace_live_calls_mark, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_squad, 2, {{replace_live_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {replace_live_calls_stop, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_callbacks, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_remove, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 2}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 2}}, {-1, 0}},
    {replace_live_calls_squad, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_bind, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_foot, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_mission, 2, {{replace_live_mission, 0}, {replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_encode, 1, {{-1, 0}}, {-1, 0}},
    {replace_live_calls_send_death, 3, {{-1, 0}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {replace_live_calls_decode, 1, {{-1, 0}}, {-1, 10}},
    {replace_live_calls_mark, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_squad, 2, {{replace_live_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {replace_live_calls_stop, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_callbacks, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 1}}, {-1, 0}},
    {replace_live_calls_clear, 2, {{replace_live_units, 624}, {-1, 2}}, {-1, 0}},
    {replace_live_calls_ready, 2, {{replace_live_units, 624}, {-1, 2}}, {-1, 0}},
    {replace_live_calls_squad, 2, {{replace_live_units, 624}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_bind, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {replace_live_calls_foot, 1, {{replace_live_units, 624}}, {-1, 0}},
    {replace_live_calls_mission, 2, {{replace_live_mission, 0}, {replace_live_units, 624}}, {-1, 0}},
};
// End of reference cases xjtjnntmqv.
// clang-format on

/// The local handling of a death notice can give back the old motion
/// before the replacement needs one. A script hold delays that release.
void check_live_replacement() {
    namespace pool = oa::kingdoms::sim::core::pool;
    for (const auto& c : replace_live_cases) {
        Box& self = fresh();
        auto& player = self.game.players[c.seat];
        player.unit_limit = c.game_current;
        player.status = c.game_status;
        player.occupied = c.game_occupied;
        auto& old = self.units[c.units_slot];
        old.slot_index = c.units_slot;
        old.flags = c.units_second;
        old.def = 1;
        old.motion = 1;
        self.free_ids[0] = 2;
        auto hold = static_cast<int8_t>(c.state_hold);
        self.env.calls.context = &hold;
        self.env.calls.send_unit_death = [](void* context, KingdomsUnit& unit, int32_t reason) {
            OA_CHECK(reason == 0);
            pool::KillRecord record{};
            record.slot = unit.slot_index;
            pool::DeathHooks hooks{};
            hooks.context = context;
            hooks.credit_seat = [](void*, uint32_t) -> uint8_t { return 10; };
            hooks.hold = [](void* state, const KingdomsUnit&) -> int8_t {
                return *static_cast<int8_t*>(state);
            };
            hooks.mark_death = [](void*, KingdomsUnit&, int32_t) {};
            hooks.assign_squad = hooks.mark_death;
            hooks.stop_orders = hooks.mark_death;
            hooks.clear_callbacks = [](void*, KingdomsUnit&) {};
            pool::net_handle_unit_death(box().env, record, 1, hooks);
        };
        const UnitSpawnMessage message{
            6,
            c.packet_type,
            c.packet_slot,
            c.packet_x,
            c.packet_y,
            c.packet_z,
            0,
            0,
            0,
            c.packet_speed,
            c.packet_bits
        };
        const auto* placed = units::net_handle_unit_spawn(self.env, c.seat, message);
        OA_CHECK(placed == &old);
        bool removed = false;
        for (const auto& call : std::span{replace_live_calls}.subspan(c.first_call, c.call_count))
            if (call.called == replace_live_calls_remove) {
                OA_CHECK(call.arguments[0].offset == c.result.offset);
                removed = true;
            }
        auto count = c.game_current;
        for (const auto& change :
             std::span{replace_live_changes}.subspan(c.first_change, c.change_count))
            if (change.buffer == replace_live_game &&
                change.offset ==
                    offsetof(KingdomsGame, players) + offsetof(KingdomsPlayer, unit_limit))
                count = change.value;
        OA_CHECK(player.unit_limit == count);
        OA_CHECK(old.motion == (removed ? 1u : 2u));
        OA_CHECK(self.env.motion.free_count == (removed ? 1 : 0));
    }
}

// clang-format off
// Reference cases, generated: set grrpyjzrpr, 1 case. Do not edit by hand.
enum RemoveSightBuffer : int8_t { remove_sight_unit, remove_sight_game, remove_sight_killer, remove_sight_pool, remove_sight_defs, remove_sight_notice, remove_sight_scripts, remove_sight_mission, remove_sight_motion, remove_sight_navigator, remove_sight_area, remove_sight_cells, remove_sight_other, remove_sight_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemoveSightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemoveSightCase {
    const char* name{};
    RemoveSightRef target{};
    uint32_t unit_block{};
    RemoveSightRef unit_motion{};
    uint32_t unit_carrier{};
    RemoveSightRef unit_owner{};
    RemoveSightRef unit_script{};
    uint32_t unit_machine{};
    RemoveSightRef unit_credit{};
    uint8_t unit_credit_seat{};
    uint8_t unit_seat{};
    /// Bit pattern.
    uint32_t unit_build{};
    int8_t unit_gate{};
    uint8_t unit_step{};
    uint32_t unit_flags{};
    RemoveSightRef unit_viewer{};
    int16_t unit_width{};
    int16_t unit_depth{};
    uint8_t game_apply_zero{};
    uint8_t game_apply_three{};
    uint16_t game_count{};
    uint8_t game_periodic{};
    uint8_t game_send{};
    uint16_t game_link{};
    int32_t game_width{};
    int32_t game_depth{};
    RemoveSightRef game_words{};
    RemoveSightRef game_los{};
    RemoveSightRef game_cells{};
    int32_t game_columns{};
    int32_t game_rows{};
    RemoveSightRef game_plots{};
    int32_t mission_kind{};
    RemoveSightRef motion_object{};
    uint8_t area_count{};
    uint16_t area_mark{};
    RemoveSightRef cells_first{};
    uint32_t other_flags{};
    int16_t other_width{};
    int16_t other_depth{};
    RemoveSightRef match{};
    RemoveSightRef notifier{};
    /// Index into remove_sight_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remove_sight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RemoveSightCase remove_sight_cases[] = {
    {"one shared cell", {remove_sight_unit, 0}, 0u, {-1, 0}, 0u, {remove_sight_game, 9220}, {-1, 0}, 0u, {remove_sight_killer, 0}, 2u, 0u, 0x00000000u, 0, 0u, 20971520u, {remove_sight_game, 9220}, 1, 1, 0u, 0u, 4u, 4u, 0u, 0u, 2, 2, {remove_sight_area, 2}, {remove_sight_area, 0}, {remove_sight_cells, 0}, 1, 1, {remove_sight_plots, 0}, 0, {-1, 0}, 2u, 72u, {remove_sight_other, 0}, 25165824u, 1, 1, {remove_sight_game, 0}, {remove_sight_notice, 0}, 0, 11, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemoveSightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RemoveSightChange remove_sight_changes[] = {
    {remove_sight_unit, 0, 0x00},
    {remove_sight_unit, 163, 0x00},
    {remove_sight_unit, 180, 0x00},
    {remove_sight_unit, 181, 0x00},
    {remove_sight_unit, 182, 0x00},
    {remove_sight_unit, 183, 0x00},
    {remove_sight_unit, 306, 0x00},
    {remove_sight_unit, 307, 0x00},
    {remove_sight_game, 9452, 0x03},
    {remove_sight_area, 0, 0x01},
    {remove_sight_other, 306, 0x00},
};
enum RemoveSightCalled : uint8_t { remove_sight_calls_queue, remove_sight_calls_mission, remove_sight_calls_notify, remove_sight_calls_carry, remove_sight_calls_feature, remove_sight_calls_activity, remove_sight_calls_free, remove_sight_calls_script, remove_sight_calls_machine, remove_sight_calls_navigator_release, remove_sight_calls_return, remove_sight_calls_hud_three, remove_sight_calls_hud_two, remove_sight_calls_stamp_classes };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemoveSightCall {
    RemoveSightCalled called{};
    uint8_t argument_count{};
    RemoveSightRef arguments[2]{};
    RemoveSightRef result{};
};
inline constexpr RemoveSightCall remove_sight_calls[] = {
    {remove_sight_calls_mission, 2, {{remove_sight_mission, 4}, {remove_sight_unit, 0}}, {-1, 0}},
    {remove_sight_calls_notify, 2, {{remove_sight_notice, 0}, {remove_sight_unit, 0}}, {-1, 0}},
    {remove_sight_calls_stamp_classes, 1, {{remove_sight_unit, 0}}, {-1, 0}},
};
// End of reference cases grrpyjzrpr.
// clang-format on

/// Removing one source of sight decrements coverage without marking the cell.
void check_removed_sight() {
    for (const auto& c : remove_sight_cases) {
        Box& self = fresh();
        arm_remove(self, c.unit_step);
        self.game.periodic_seat = c.game_periodic;
        self.game.map_tiles_x = c.game_width;
        self.game.map_tiles_y = c.game_depth;
        self.game.players[0].unit_limit = c.game_count;
        auto& unit = self.units[1];
        unit.flags = c.unit_flags;
        unit.sight.selected_seat = 1;
        unit.sight.extent = 1;
        unit.sight.live = 1;
        unit.footprint_x = c.unit_width;
        unit.footprint_z = c.unit_depth;
        self.game.unit_grid_x = c.game_columns;
        self.game.unit_grid_y = c.game_rows;
        oa::kingdoms::sim::map::UnitGridCell cell{};
        oa::kingdoms::sim::map::MapPlot plots[4]{};
        self.env.map.unit_grid = &cell;
        self.env.map.plots = plots;
        self.env.footprint.stamp_class_grids = [](void*, KingdomsUnit&) { add("classes "); };
        // A second unit in the last slot has a pending footprint in this cell.
        cell.head = static_cast<uint32_t>(self.env.unit_count - 1);
        auto& other = self.units[cell.head];
        other.flags = c.other_flags;
        other.footprint_x = c.other_width;
        other.footprint_z = c.other_depth;
        KingdomsUnit expected = other;
        self.los_byte = c.area_count;
        self.sight_word = c.area_mark;
        units::sim_remove_unit(self.env, unit);
        for (const auto& change :
             std::span{remove_sight_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == remove_sight_area) {
                OA_CHECK(change.offset == c.game_los.offset);
                OA_CHECK(self.los_byte == change.value);
            }
            if (change.buffer == remove_sight_other)
                std::as_writable_bytes(std::span{&expected, 1})[change.offset] =
                    std::byte{change.value};
        }
        std::string_view events = self.log;
        for (const auto& call : std::span{remove_sight_calls}.subspan(c.first_call, c.call_count)) {
            std::string_view name;
            switch (call.called) {
            case remove_sight_calls_mission:
                name = "mrem ";
                break;
            case remove_sight_calls_notify:
                name = "nrem ";
                break;
            case remove_sight_calls_stamp_classes:
                name = "classes ";
                break;
            default:
                OA_CHECK(false);
                break;
            }
            OA_CHECK(events.starts_with(name));
            if (events.starts_with(name))
                events.remove_prefix(name.size());
        }
        OA_CHECK(events.empty());
        OA_CHECK(std::memcmp(&other, &expected, sizeof other) == 0);
        OA_CHECK(self.sight_word == c.area_mark);
        OA_CHECK(unit.sight.live == 0);
    }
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
    self.game.players[0].units_built = 6;
    KingdomsUnit* spawned = units::net_handle_unit_spawn(self.env, 0, message);
    OA_CHECK(spawned == &self.units[1]);
    OA_CHECK(self.spawn_count == 0);
    OA_CHECK(self.notify_place == 0);
    OA_CHECK(self.units[1].speed_limit == 123456);
    OA_CHECK((self.units[1].flags & 3u) == 2u);
    OA_CHECK(self.units[1].heading != 0x1111);
    OA_CHECK(self.game.players[0].unit_limit == 5);
    OA_CHECK(self.game.players[0].units_built == 7);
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
    // This death notice leaves the old motion in use.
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
    (void)units::sim_place_unit(box().env, 11, 1, 0, 0, 0, 0, 0, 1, 0, 0);
}

void boom_owner() {
    units::sim_remove_unit(box().env, box().units[1]);
}

void boom_def() {
    (void)units::sim_place_unit(box().env, 0, 3, 0, 0, 0, 0, 0, 1, 0, 0);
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
    self.env.sight_words = nullptr;
    expect_abort("not implemented: sight\n", boom_show);
    self.env.settings = nullptr;
    expect_abort("not implemented: settings\n", boom_show);
    self = fresh();
    self.env.unit_count = 0;
    expect_abort("not implemented: units\n", boom_motion);
    self = fresh();
    self.env.units = nullptr;
    expect_abort("not implemented: units\n", boom_motion);
    self = fresh();
    self.shots.definitions.count = 1;
    expect_abort("not implemented: unit_def\n", [] { (void)place(box(), 1, 0, 0, 0); });
    self = fresh();
    self.game.phase_timer.phase_marks = 1;
    units::walk_occupied_seats(self.env);
    self.game.phase_timer.sampling = 1;
    expect_abort("not implemented: read_cycles\n", [] { units::walk_occupied_seats(box().env); });
    self = fresh();
    arm_remove(self, 0);
    self.game.periodic_seat = 0;
    self.env.sight_queue = nullptr;
    expect_abort("not implemented: sight queue\n", boom_owner);
    self.env.sight_queue = &self.queue;
    self.env.sight = nullptr;
    expect_abort("not implemented: queue_sight_stamp\n", boom_owner);
    self.env.settings = nullptr;
    expect_abort("not implemented: settings\n", boom_owner);
    self = fresh();
    arm_remove(self, 0);
    self.game.players[0].unit_limit = 1;
    self.env.mission = nullptr;
    expect_abort("not implemented: mission word\n", boom_owner);
    self.env.los_bytes = nullptr;
    expect_abort("not implemented: sight\n", boom_owner);
    self = fresh();
    self.defs[1].trait_flags = 0x00840000u;
    self.env.activity = nullptr;
    expect_abort("not implemented: net_send_unit_activity\n", [] {
        (void)place(box(), 1, 1, 0, 0);
    });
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

void arm_fill(Box& self, uint32_t flags, uint32_t traits, uint8_t code) {
    self.defs[1] = KingdomsUnitDef{};
    self.defs[1].trait_flags = OA_KINGDOMS_TRAIT_ACCEPTED | traits;
    self.defs[1].bmcode = code;
    self.defs[1].total_allowed = 0xffffffffu;
    self.defs[1].footprint_x = 1;
    self.defs[1].footprint_z = 1;
    KingdomsUnit& unit = self.units[1];
    unit = KingdomsUnit{};
    unit.seat = 1;
    unit.type_index = 1;
    unit.flags = flags;
    unit.flag_tail = 0xffffffffu;
    unit.script_bits = 0xff;
    self.draw = 1;
}

void check_ground_spawn() {
    Box& self = fresh();
    UnitSpawnMessage message{};
    message.type = 1;
    message.slot = 1;
    message.flag_bits = 1;
    OA_CHECK(units::net_handle_unit_spawn(self.env, 0, message) != nullptr);
    OA_CHECK(
        std::strcmp(self.log, "c0 r0 c1 r1 c2 r2 asg0 bind script height tick foot mplace ") == 0
    );
}

// clang-format off
// Reference cases, generated: set twzwxqwwss, 23 cases. Do not edit by hand.
enum FillSlotBuffer : int8_t { fill_slot_game, fill_slot_slot, fill_slot_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FillSlotCase {
    const char* name{};
    FillSlotRef unit{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t selector{};
    FillSlotRef game_defs{};
    uint32_t game_defs_base{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint16_t slot_type{};
    FillSlotRef slot_seat{};
    uint32_t slot_flags{};
    uint32_t slot_tail{};
    uint8_t slot_bits{};
    /// Bit pattern.
    uint32_t slot_mana{};
    int16_t slot_health{};
    int8_t slot_stage{};
    uint32_t slot_seat_word{};
    uint8_t slot_pattern{};
    uint32_t defs_traits{};
    uint32_t defs_capability{};
    uint32_t defs_weapons[3]{};
    uint8_t defs_movement{};
    int16_t defs_size_x{};
    int16_t defs_size_z{};
    uint16_t defs_orientation{};
    uint16_t defs_angle{};
    uint32_t defs_health{};
    /// Bit pattern.
    uint32_t defs_mana{};
    int16_t defs_sight{};
    uint32_t defs_move_class{};
    FillSlotRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into fill_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FillSlotCase fill_slot_cases[] = {
    {"plain", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 0, 37, 0, 7},
    {"mobile", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 1u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 7u, {fill_slot_game, 0}, 1u, true, 16807u, 37, 37, 7, 7},
    {"air base", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8389120u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 74, 37, 14, 7},
    {"armed", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 111, 37, 21, 7},
    {"first", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 4294967295u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 67108864u, {5u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 148, 38, 28, 7},
    {"second", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 201326592u, {0u, 5u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 186, 37, 35, 7},
    {"second absent", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 201326592u, {5u, 0u, 5u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 223, 37, 42, 7},
    {"out of range", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 469762048u, {5u, 5u, 5u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 260, 37, 49, 7},
    {"third", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 4093640704u, {0u, 0u, 5u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 297, 37, 56, 7},
    {"unarmed", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 201326592u, {5u, 5u, 5u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 334, 37, 63, 7},
    {"fixed", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8454144u, 134217728u, {5u, 5u, 5u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 371, 37, 70, 7},
    {"clear orders", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 4294967295u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 408, 38, 77, 7},
    {"keep orders", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 4294967295u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388735u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 446, 38, 84, 7},
    {"set orders", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 0u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388735u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 484, 38, 91, 7},
    {"full health", {fill_slot_slot, 0}, 10, 20, 30, 1, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 33059u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 522, 37, 98, 7},
    {"heading", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 4660u, 16384u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 282475249u, 559, 38, 105, 7},
    {"odd spread", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 3u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 282475249u, 597, 37, 112, 7},
    {"no spread", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 1u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 634, 37, 119, 7},
    {"signed footprint", {fill_slot_slot, 0}, 19398656, 0, -524288, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 3, -2, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 671, 42, 126, 7},
    {"edge", {fill_slot_slot, 0}, 1048575, 0, 1048576, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 713, 40, 133, 7},
    {"wrap", {fill_slot_slot, 0}, 2147483647, 0, (-2147483647 - 1), 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 2, 2, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 753, 45, 140, 7},
    {"tail", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 305419896u, 90u, 0x00000000u, 0, 0, 1u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x00000000u, 0, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 798, 37, 147, 7},
    {"reused", {fill_slot_slot, 0}, 10, 20, 30, 0, {fill_slot_defs, 0}, 939624448u, 1u, 1u, 1u, {-1, 1}, 268440066u, 4294967295u, 255u, 0x40a00000u, 7, 9, 1u, 73u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 0u, 0x420e0000u, 77, 0u, {fill_slot_game, 0}, 1u, true, 16807u, 835, 134, 154, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FillSlotChange fill_slot_changes[] = {
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc1},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc7},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xcb},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0xe1},
    {fill_slot_slot, 305, 0x6c},
    {fill_slot_slot, 306, 0x00},
    {fill_slot_slot, 307, 0x2b},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0x4b},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xcb},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xcb},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0x8b},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xcb},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0xe1},
    {fill_slot_slot, 305, 0x6c},
    {fill_slot_slot, 306, 0x00},
    {fill_slot_slot, 307, 0xe3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0xe1},
    {fill_slot_slot, 305, 0x6e},
    {fill_slot_slot, 306, 0x3f},
    {fill_slot_slot, 307, 0xe3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x42},
    {fill_slot_slot, 306, 0x3f},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 268, 0x23},
    {fill_slot_slot, 269, 0x81},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 126, 0xdb},
    {fill_slot_slot, 127, 0x73},
    {fill_slot_slot, 130, 0xf1},
    {fill_slot_slot, 131, 0x3a},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xf1},
    {fill_slot_slot, 131, 0x3a},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 106, 0x28},
    {fill_slot_slot, 107, 0x01},
    {fill_slot_slot, 114, 0xf8},
    {fill_slot_slot, 115, 0xff},
    {fill_slot_slot, 116, 0x11},
    {fill_slot_slot, 118, 0x01},
    {fill_slot_slot, 120, 0x03},
    {fill_slot_slot, 122, 0xfe},
    {fill_slot_slot, 123, 0xff},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 142, 0x28},
    {fill_slot_slot, 143, 0x01},
    {fill_slot_slot, 150, 0xf8},
    {fill_slot_slot, 151, 0xff},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0xff},
    {fill_slot_slot, 105, 0xff},
    {fill_slot_slot, 106, 0x0f},
    {fill_slot_slot, 114, 0x10},
    {fill_slot_slot, 118, 0x01},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0xff},
    {fill_slot_slot, 141, 0xff},
    {fill_slot_slot, 142, 0x0f},
    {fill_slot_slot, 150, 0x10},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0xff},
    {fill_slot_slot, 105, 0xff},
    {fill_slot_slot, 106, 0xff},
    {fill_slot_slot, 107, 0x7f},
    {fill_slot_slot, 115, 0x80},
    {fill_slot_slot, 116, 0xff},
    {fill_slot_slot, 117, 0x07},
    {fill_slot_slot, 118, 0xff},
    {fill_slot_slot, 119, 0x07},
    {fill_slot_slot, 120, 0x02},
    {fill_slot_slot, 122, 0x02},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0xff},
    {fill_slot_slot, 141, 0xff},
    {fill_slot_slot, 142, 0xff},
    {fill_slot_slot, 143, 0x7f},
    {fill_slot_slot, 151, 0x80},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 303, 0x50},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0x70},
    {fill_slot_slot, 4, 0x00},
    {fill_slot_slot, 5, 0x00},
    {fill_slot_slot, 6, 0x00},
    {fill_slot_slot, 7, 0x00},
    {fill_slot_slot, 104, 0x0a},
    {fill_slot_slot, 105, 0x00},
    {fill_slot_slot, 106, 0x00},
    {fill_slot_slot, 107, 0x00},
    {fill_slot_slot, 108, 0x14},
    {fill_slot_slot, 109, 0x00},
    {fill_slot_slot, 110, 0x00},
    {fill_slot_slot, 111, 0x00},
    {fill_slot_slot, 112, 0x1e},
    {fill_slot_slot, 113, 0x00},
    {fill_slot_slot, 114, 0x00},
    {fill_slot_slot, 115, 0x00},
    {fill_slot_slot, 116, 0x00},
    {fill_slot_slot, 117, 0x00},
    {fill_slot_slot, 118, 0x00},
    {fill_slot_slot, 119, 0x00},
    {fill_slot_slot, 120, 0x01},
    {fill_slot_slot, 121, 0x00},
    {fill_slot_slot, 122, 0x01},
    {fill_slot_slot, 123, 0x00},
    {fill_slot_slot, 124, 0x00},
    {fill_slot_slot, 125, 0x00},
    {fill_slot_slot, 126, 0x00},
    {fill_slot_slot, 127, 0x80},
    {fill_slot_slot, 128, 0x00},
    {fill_slot_slot, 129, 0x00},
    {fill_slot_slot, 130, 0xa7},
    {fill_slot_slot, 131, 0x41},
    {fill_slot_slot, 132, 0x01},
    {fill_slot_slot, 133, 0x00},
    {fill_slot_slot, 134, 0x00},
    {fill_slot_slot, 135, 0x00},
    {fill_slot_slot, 136, 0x00},
    {fill_slot_slot, 137, 0x00},
    {fill_slot_slot, 138, 0x00},
    {fill_slot_slot, 139, 0x00},
    {fill_slot_slot, 140, 0x0a},
    {fill_slot_slot, 141, 0x00},
    {fill_slot_slot, 142, 0x00},
    {fill_slot_slot, 143, 0x00},
    {fill_slot_slot, 144, 0x14},
    {fill_slot_slot, 145, 0x00},
    {fill_slot_slot, 146, 0x00},
    {fill_slot_slot, 147, 0x00},
    {fill_slot_slot, 148, 0x1e},
    {fill_slot_slot, 149, 0x00},
    {fill_slot_slot, 150, 0x00},
    {fill_slot_slot, 151, 0x00},
    {fill_slot_slot, 152, 0xff},
    {fill_slot_slot, 153, 0xff},
    {fill_slot_slot, 154, 0xff},
    {fill_slot_slot, 155, 0xff},
    {fill_slot_slot, 156, 0x00},
    {fill_slot_slot, 157, 0x00},
    {fill_slot_slot, 158, 0x00},
    {fill_slot_slot, 159, 0x00},
    {fill_slot_slot, 160, 0x4d},
    {fill_slot_slot, 162, 0x00},
    {fill_slot_slot, 163, 0x00},
    {fill_slot_slot, 180, 0xa4},
    {fill_slot_slot, 181, 0x8a},
    {fill_slot_slot, 182, 0x01},
    {fill_slot_slot, 183, 0x38},
    {fill_slot_slot, 204, 0x00},
    {fill_slot_slot, 205, 0x00},
    {fill_slot_slot, 206, 0x00},
    {fill_slot_slot, 207, 0x00},
    {fill_slot_slot, 208, 0x00},
    {fill_slot_slot, 209, 0x00},
    {fill_slot_slot, 210, 0x00},
    {fill_slot_slot, 211, 0x00},
    {fill_slot_slot, 212, 0x00},
    {fill_slot_slot, 213, 0x00},
    {fill_slot_slot, 214, 0x00},
    {fill_slot_slot, 215, 0x00},
    {fill_slot_slot, 218, 0x00},
    {fill_slot_slot, 219, 0x00},
    {fill_slot_slot, 220, 0x00},
    {fill_slot_slot, 221, 0x00},
    {fill_slot_slot, 222, 0x0e},
    {fill_slot_slot, 223, 0x42},
    {fill_slot_slot, 232, 0x00},
    {fill_slot_slot, 233, 0x00},
    {fill_slot_slot, 234, 0x80},
    {fill_slot_slot, 235, 0x3f},
    {fill_slot_slot, 236, 0x00},
    {fill_slot_slot, 237, 0x00},
    {fill_slot_slot, 238, 0x80},
    {fill_slot_slot, 239, 0x3f},
    {fill_slot_slot, 240, 0x00},
    {fill_slot_slot, 241, 0x00},
    {fill_slot_slot, 242, 0x00},
    {fill_slot_slot, 243, 0x00},
    {fill_slot_slot, 244, 0x00},
    {fill_slot_slot, 245, 0x00},
    {fill_slot_slot, 246, 0x00},
    {fill_slot_slot, 247, 0x00},
    {fill_slot_slot, 248, 0x00},
    {fill_slot_slot, 249, 0x00},
    {fill_slot_slot, 250, 0x00},
    {fill_slot_slot, 251, 0x00},
    {fill_slot_slot, 252, 0x0a},
    {fill_slot_slot, 254, 0x00},
    {fill_slot_slot, 255, 0x00},
    {fill_slot_slot, 260, 0x00},
    {fill_slot_slot, 261, 0x00},
    {fill_slot_slot, 262, 0x00},
    {fill_slot_slot, 263, 0x00},
    {fill_slot_slot, 264, 0x00},
    {fill_slot_slot, 265, 0x00},
    {fill_slot_slot, 266, 0x80},
    {fill_slot_slot, 267, 0x3f},
    {fill_slot_slot, 268, 0x00},
    {fill_slot_slot, 270, 0x00},
    {fill_slot_slot, 272, 0x00},
    {fill_slot_slot, 273, 0x00},
    {fill_slot_slot, 274, 0xff},
    {fill_slot_slot, 275, 0x00},
    {fill_slot_slot, 276, 0x00},
    {fill_slot_slot, 279, 0x00},
    {fill_slot_slot, 294, 0xf1},
    {fill_slot_slot, 295, 0xd8},
    {fill_slot_slot, 296, 0xf1},
    {fill_slot_slot, 297, 0xd8},
    {fill_slot_slot, 298, 0x00},
    {fill_slot_slot, 303, 0xf0},
    {fill_slot_slot, 304, 0x21},
    {fill_slot_slot, 305, 0x40},
    {fill_slot_slot, 307, 0xc3},
    {fill_slot_slot, 308, 0xf0},
};
enum FillSlotCalled : uint8_t { fill_slot_calls_clear, fill_slot_calls_ready, fill_slot_calls_squad };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillSlotCall {
    FillSlotCalled called{};
    uint8_t argument_count{};
    FillSlotRef arguments[2]{};
    FillSlotRef result{};
};
inline constexpr FillSlotCall fill_slot_calls[] = {
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {fill_slot_calls_clear, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_ready, 2, {{fill_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {fill_slot_calls_squad, 2, {{fill_slot_slot, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases twzwxqwwss.
// Reference cases, generated: set xxnxymvyxg, 3 cases. Do not edit by hand.
enum PrepareSlotBuffer : int8_t { prepare_slot_game, prepare_slot_slot, prepare_slot_defs, prepare_slot_motions };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PrepareSlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PrepareSlotCase {
    const char* name{};
    uint32_t type{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t selector{};
    PrepareSlotRef unit{};
    PrepareSlotRef game_defs{};
    uint32_t game_defs_base{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint16_t slot_type{};
    PrepareSlotRef slot_seat{};
    uint32_t slot_flags{};
    uint32_t slot_tail{};
    uint8_t slot_bits{};
    /// Bit pattern.
    uint32_t slot_mana{};
    int16_t slot_health{};
    int8_t slot_stage{};
    uint32_t slot_seat_word{};
    uint8_t slot_pattern{};
    uint32_t defs_traits{};
    uint32_t defs_capability{};
    uint32_t defs_weapons[3]{};
    uint8_t defs_movement{};
    int16_t defs_size_x{};
    int16_t defs_size_z{};
    uint16_t defs_orientation{};
    uint16_t defs_angle{};
    uint32_t defs_health{};
    /// Bit pattern.
    uint32_t defs_mana{};
    int16_t defs_sight{};
    uint32_t defs_move_class{};
    uint32_t motions_base{};
    PrepareSlotRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into prepare_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prepare_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PrepareSlotCase prepare_slot_cases[] = {
    {"still", 1u, 10, 20, 30, 0, {prepare_slot_slot, 0}, {prepare_slot_defs, 0}, 939624448u, 1u, 1u, 0u, {prepare_slot_game, 9220}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 939537412u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 0u, 1, 1, 0u, 0u, 87u, 0x00000000u, 0, 0u, 939625984u, {prepare_slot_game, 0}, 1u, true, 16807u, 0, 43, 0, 9},
    {"moving", 65537u, 10, 20, 30, 1, {prepare_slot_slot, 0}, {prepare_slot_defs, 0}, 939624448u, 1u, 1u, 0u, {prepare_slot_game, 9220}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 939537412u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 1u, 1, 1, 0u, 0u, 87u, 0x00000000u, 0, 7u, 939625984u, {prepare_slot_game, 0}, 1u, true, 16807u, 43, 48, 9, 11},
    {"other", 1u, 10, 20, 30, 0, {prepare_slot_slot, 0}, {prepare_slot_defs, 0}, 939624448u, 1u, 1u, 0u, {prepare_slot_game, 9220}, 268440066u, 4294967295u, 255u, 0x00000000u, 0, 0, 939537412u, 0u, 8388608u, 0u, {0u, 0u, 0u}, 2u, 1, 1, 0u, 0u, 87u, 0x00000000u, 0, 7u, 939625984u, {prepare_slot_game, 0}, 1u, true, 16807u, 91, 43, 20, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PrepareSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PrepareSlotChange prepare_slot_changes[] = {
    {prepare_slot_slot, 0, 0x01},
    {prepare_slot_slot, 38, 0x04},
    {prepare_slot_slot, 66, 0x05},
    {prepare_slot_slot, 94, 0x06},
    {prepare_slot_slot, 104, 0x0a},
    {prepare_slot_slot, 108, 0x14},
    {prepare_slot_slot, 112, 0x1e},
    {prepare_slot_slot, 120, 0x01},
    {prepare_slot_slot, 122, 0x01},
    {prepare_slot_slot, 127, 0x80},
    {prepare_slot_slot, 130, 0xa7},
    {prepare_slot_slot, 131, 0x41},
    {prepare_slot_slot, 132, 0x04},
    {prepare_slot_slot, 133, 0x34},
    {prepare_slot_slot, 135, 0x38},
    {prepare_slot_slot, 140, 0x0a},
    {prepare_slot_slot, 144, 0x14},
    {prepare_slot_slot, 148, 0x1e},
    {prepare_slot_slot, 152, 0xff},
    {prepare_slot_slot, 153, 0xff},
    {prepare_slot_slot, 154, 0xff},
    {prepare_slot_slot, 155, 0xff},
    {prepare_slot_slot, 180, 0xa4},
    {prepare_slot_slot, 181, 0x8a},
    {prepare_slot_slot, 182, 0x01},
    {prepare_slot_slot, 183, 0x38},
    {prepare_slot_slot, 234, 0x80},
    {prepare_slot_slot, 235, 0x3f},
    {prepare_slot_slot, 238, 0x80},
    {prepare_slot_slot, 239, 0x3f},
    {prepare_slot_slot, 252, 0x0a},
    {prepare_slot_slot, 266, 0x80},
    {prepare_slot_slot, 267, 0x3f},
    {prepare_slot_slot, 274, 0xff},
    {prepare_slot_slot, 294, 0xf1},
    {prepare_slot_slot, 295, 0xd8},
    {prepare_slot_slot, 296, 0xf1},
    {prepare_slot_slot, 297, 0xd8},
    {prepare_slot_slot, 303, 0xf0},
    {prepare_slot_slot, 304, 0x21},
    {prepare_slot_slot, 305, 0x40},
    {prepare_slot_slot, 307, 0xc3},
    {prepare_slot_slot, 308, 0xf0},
    {prepare_slot_slot, 0, 0x01},
    {prepare_slot_slot, 8, 0x38},
    {prepare_slot_slot, 9, 0x8e},
    {prepare_slot_slot, 10, 0x01},
    {prepare_slot_slot, 11, 0x38},
    {prepare_slot_slot, 38, 0x04},
    {prepare_slot_slot, 66, 0x05},
    {prepare_slot_slot, 94, 0x06},
    {prepare_slot_slot, 104, 0x0a},
    {prepare_slot_slot, 108, 0x14},
    {prepare_slot_slot, 112, 0x1e},
    {prepare_slot_slot, 120, 0x01},
    {prepare_slot_slot, 122, 0x01},
    {prepare_slot_slot, 127, 0x80},
    {prepare_slot_slot, 130, 0xa7},
    {prepare_slot_slot, 131, 0x41},
    {prepare_slot_slot, 132, 0x04},
    {prepare_slot_slot, 133, 0x34},
    {prepare_slot_slot, 135, 0x38},
    {prepare_slot_slot, 140, 0x0a},
    {prepare_slot_slot, 144, 0x14},
    {prepare_slot_slot, 148, 0x1e},
    {prepare_slot_slot, 152, 0xff},
    {prepare_slot_slot, 153, 0xff},
    {prepare_slot_slot, 154, 0xff},
    {prepare_slot_slot, 155, 0xff},
    {prepare_slot_slot, 180, 0xa4},
    {prepare_slot_slot, 181, 0x8a},
    {prepare_slot_slot, 182, 0x01},
    {prepare_slot_slot, 183, 0x38},
    {prepare_slot_slot, 234, 0x80},
    {prepare_slot_slot, 235, 0x3f},
    {prepare_slot_slot, 238, 0x80},
    {prepare_slot_slot, 239, 0x3f},
    {prepare_slot_slot, 252, 0x0a},
    {prepare_slot_slot, 268, 0x57},
    {prepare_slot_slot, 274, 0xff},
    {prepare_slot_slot, 294, 0xf1},
    {prepare_slot_slot, 295, 0xd8},
    {prepare_slot_slot, 296, 0xf1},
    {prepare_slot_slot, 297, 0xd8},
    {prepare_slot_slot, 303, 0xf0},
    {prepare_slot_slot, 304, 0x21},
    {prepare_slot_slot, 305, 0x40},
    {prepare_slot_slot, 307, 0xc1},
    {prepare_slot_slot, 308, 0xf0},
    {prepare_slot_motions, 60, 0x07},
    {prepare_slot_motions, 110, 0x01},
    {prepare_slot_slot, 0, 0x01},
    {prepare_slot_slot, 38, 0x04},
    {prepare_slot_slot, 66, 0x05},
    {prepare_slot_slot, 94, 0x06},
    {prepare_slot_slot, 104, 0x0a},
    {prepare_slot_slot, 108, 0x14},
    {prepare_slot_slot, 112, 0x1e},
    {prepare_slot_slot, 120, 0x01},
    {prepare_slot_slot, 122, 0x01},
    {prepare_slot_slot, 127, 0x80},
    {prepare_slot_slot, 130, 0xa7},
    {prepare_slot_slot, 131, 0x41},
    {prepare_slot_slot, 132, 0x04},
    {prepare_slot_slot, 133, 0x34},
    {prepare_slot_slot, 135, 0x38},
    {prepare_slot_slot, 140, 0x0a},
    {prepare_slot_slot, 144, 0x14},
    {prepare_slot_slot, 148, 0x1e},
    {prepare_slot_slot, 152, 0xff},
    {prepare_slot_slot, 153, 0xff},
    {prepare_slot_slot, 154, 0xff},
    {prepare_slot_slot, 155, 0xff},
    {prepare_slot_slot, 180, 0xa4},
    {prepare_slot_slot, 181, 0x8a},
    {prepare_slot_slot, 182, 0x01},
    {prepare_slot_slot, 183, 0x38},
    {prepare_slot_slot, 234, 0x80},
    {prepare_slot_slot, 235, 0x3f},
    {prepare_slot_slot, 238, 0x80},
    {prepare_slot_slot, 239, 0x3f},
    {prepare_slot_slot, 252, 0x0a},
    {prepare_slot_slot, 266, 0x80},
    {prepare_slot_slot, 267, 0x3f},
    {prepare_slot_slot, 274, 0xff},
    {prepare_slot_slot, 294, 0xf1},
    {prepare_slot_slot, 295, 0xd8},
    {prepare_slot_slot, 296, 0xf1},
    {prepare_slot_slot, 297, 0xd8},
    {prepare_slot_slot, 303, 0xf0},
    {prepare_slot_slot, 304, 0x21},
    {prepare_slot_slot, 305, 0x40},
    {prepare_slot_slot, 307, 0xc1},
    {prepare_slot_slot, 308, 0xf0},
};
enum PrepareSlotCalled : uint8_t { prepare_slot_calls_clear, prepare_slot_calls_ready, prepare_slot_calls_squad, prepare_slot_calls_bind, prepare_slot_calls_script, prepare_slot_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PrepareSlotCall {
    PrepareSlotCalled called{};
    uint8_t argument_count{};
    PrepareSlotRef arguments[9]{};
    PrepareSlotRef result{};
};
inline constexpr PrepareSlotCall prepare_slot_calls[] = {
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_squad, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_bind, 1, {{prepare_slot_slot, 0}}, {-1, 0}},
    {prepare_slot_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_squad, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_bind, 1, {{prepare_slot_slot, 0}}, {-1, 0}},
    {prepare_slot_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_allocate, 1, {{-1, 56}}, {prepare_slot_motions, 56}},
    {prepare_slot_calls_allocate, 1, {{-1, 277}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 1}}, {-1, 0}},
    {prepare_slot_calls_clear, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_ready, 2, {{prepare_slot_slot, 0}, {-1, 2}}, {-1, 0}},
    {prepare_slot_calls_squad, 2, {{prepare_slot_slot, 0}, {-1, 0}}, {-1, 0}},
    {prepare_slot_calls_bind, 1, {{prepare_slot_slot, 0}}, {-1, 0}},
    {prepare_slot_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xxnxymvyxg.
// Reference cases, generated: set hxtszkvtsw, 4 cases. Do not edit by hand.
enum AttachMotionBuffer : int8_t { attach_motion_slot, attach_motion_definition, attach_motion_owner, attach_motion_motions, attach_motion_navigator };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AttachMotionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AttachMotionCase {
    const char* name{};
    AttachMotionRef unit{};
    AttachMotionRef slot_def{};
    AttachMotionRef slot_seat{};
    uint32_t definition_move_class{};
    uint32_t definition_traits{};
    uint32_t owner_occupied{};
    uint8_t owner_status{};
    uint32_t motions_base{};
    uint32_t motions_nav_base{};
    /// Index into attach_motion_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into attach_motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AttachMotionCase attach_motion_cases[] = {
    {"local", {attach_motion_slot, 0}, {attach_motion_definition, 0}, {attach_motion_owner, 0}, 11u, 0u, 1u, 1u, 939529984u, 939530240u, 0, 53, 0, 3},
    {"remote", {attach_motion_slot, 0}, {attach_motion_definition, 0}, {attach_motion_owner, 0}, 11u, 0u, 1u, 3u, 939529984u, 939530240u, 53, 53, 3, 3},
    {"flyer", {attach_motion_slot, 0}, {attach_motion_definition, 0}, {attach_motion_owner, 0}, 11u, 2048u, 1u, 1u, 939529984u, 939530240u, 106, 53, 6, 3},
    {"remote flyer", {attach_motion_slot, 0}, {attach_motion_definition, 0}, {attach_motion_owner, 0}, 11u, 2048u, 1u, 3u, 939529984u, 939530240u, 159, 53, 9, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AttachMotionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AttachMotionChange attach_motion_changes[] = {
    {attach_motion_slot, 8, 0x38},
    {attach_motion_slot, 9, 0x17},
    {attach_motion_slot, 11, 0x38},
    {attach_motion_motions, 56, 0x00},
    {attach_motion_motions, 57, 0x18},
    {attach_motion_motions, 58, 0x00},
    {attach_motion_motions, 59, 0x38},
    {attach_motion_motions, 60, 0x0b},
    {attach_motion_motions, 61, 0x00},
    {attach_motion_motions, 62, 0x00},
    {attach_motion_motions, 63, 0x00},
    {attach_motion_motions, 64, 0x00},
    {attach_motion_motions, 65, 0x00},
    {attach_motion_motions, 66, 0x00},
    {attach_motion_motions, 67, 0x00},
    {attach_motion_motions, 68, 0x00},
    {attach_motion_motions, 69, 0x00},
    {attach_motion_motions, 70, 0x00},
    {attach_motion_motions, 71, 0x00},
    {attach_motion_motions, 72, 0x00},
    {attach_motion_motions, 73, 0x00},
    {attach_motion_motions, 74, 0x00},
    {attach_motion_motions, 75, 0x00},
    {attach_motion_motions, 76, 0x00},
    {attach_motion_motions, 77, 0x00},
    {attach_motion_motions, 78, 0x00},
    {attach_motion_motions, 79, 0x00},
    {attach_motion_motions, 80, 0x00},
    {attach_motion_motions, 81, 0x00},
    {attach_motion_motions, 82, 0x00},
    {attach_motion_motions, 83, 0x00},
    {attach_motion_motions, 84, 0x00},
    {attach_motion_motions, 85, 0x00},
    {attach_motion_motions, 86, 0x00},
    {attach_motion_motions, 87, 0x00},
    {attach_motion_motions, 88, 0x00},
    {attach_motion_motions, 89, 0x00},
    {attach_motion_motions, 90, 0x00},
    {attach_motion_motions, 91, 0x00},
    {attach_motion_motions, 92, 0x00},
    {attach_motion_motions, 93, 0x00},
    {attach_motion_motions, 94, 0x00},
    {attach_motion_motions, 95, 0x00},
    {attach_motion_motions, 96, 0x00},
    {attach_motion_motions, 97, 0x00},
    {attach_motion_motions, 98, 0x00},
    {attach_motion_motions, 99, 0x00},
    {attach_motion_motions, 104, 0x00},
    {attach_motion_motions, 105, 0x00},
    {attach_motion_motions, 106, 0x00},
    {attach_motion_motions, 107, 0x00},
    {attach_motion_motions, 110, 0x01},
    {attach_motion_motions, 111, 0xa0},
    {attach_motion_slot, 8, 0x38},
    {attach_motion_slot, 9, 0x17},
    {attach_motion_slot, 11, 0x38},
    {attach_motion_motions, 56, 0x00},
    {attach_motion_motions, 57, 0x18},
    {attach_motion_motions, 58, 0x00},
    {attach_motion_motions, 59, 0x38},
    {attach_motion_motions, 60, 0x0b},
    {attach_motion_motions, 61, 0x00},
    {attach_motion_motions, 62, 0x00},
    {attach_motion_motions, 63, 0x00},
    {attach_motion_motions, 64, 0x00},
    {attach_motion_motions, 65, 0x00},
    {attach_motion_motions, 66, 0x00},
    {attach_motion_motions, 67, 0x00},
    {attach_motion_motions, 68, 0x00},
    {attach_motion_motions, 69, 0x00},
    {attach_motion_motions, 70, 0x00},
    {attach_motion_motions, 71, 0x00},
    {attach_motion_motions, 72, 0x00},
    {attach_motion_motions, 73, 0x00},
    {attach_motion_motions, 74, 0x00},
    {attach_motion_motions, 75, 0x00},
    {attach_motion_motions, 76, 0x00},
    {attach_motion_motions, 77, 0x00},
    {attach_motion_motions, 78, 0x00},
    {attach_motion_motions, 79, 0x00},
    {attach_motion_motions, 80, 0x00},
    {attach_motion_motions, 81, 0x00},
    {attach_motion_motions, 82, 0x00},
    {attach_motion_motions, 83, 0x00},
    {attach_motion_motions, 84, 0x00},
    {attach_motion_motions, 85, 0x00},
    {attach_motion_motions, 86, 0x00},
    {attach_motion_motions, 87, 0x00},
    {attach_motion_motions, 88, 0x00},
    {attach_motion_motions, 89, 0x00},
    {attach_motion_motions, 90, 0x00},
    {attach_motion_motions, 91, 0x00},
    {attach_motion_motions, 92, 0x00},
    {attach_motion_motions, 93, 0x00},
    {attach_motion_motions, 94, 0x00},
    {attach_motion_motions, 95, 0x00},
    {attach_motion_motions, 96, 0x00},
    {attach_motion_motions, 97, 0x00},
    {attach_motion_motions, 98, 0x00},
    {attach_motion_motions, 99, 0x00},
    {attach_motion_motions, 104, 0x00},
    {attach_motion_motions, 105, 0x00},
    {attach_motion_motions, 106, 0x00},
    {attach_motion_motions, 107, 0x00},
    {attach_motion_motions, 110, 0x01},
    {attach_motion_motions, 111, 0xa0},
    {attach_motion_slot, 8, 0x38},
    {attach_motion_slot, 9, 0x17},
    {attach_motion_slot, 11, 0x38},
    {attach_motion_motions, 56, 0x00},
    {attach_motion_motions, 57, 0x18},
    {attach_motion_motions, 58, 0x00},
    {attach_motion_motions, 59, 0x38},
    {attach_motion_motions, 60, 0x0b},
    {attach_motion_motions, 61, 0x00},
    {attach_motion_motions, 62, 0x00},
    {attach_motion_motions, 63, 0x00},
    {attach_motion_motions, 64, 0x00},
    {attach_motion_motions, 65, 0x00},
    {attach_motion_motions, 66, 0x00},
    {attach_motion_motions, 67, 0x00},
    {attach_motion_motions, 68, 0x00},
    {attach_motion_motions, 69, 0x00},
    {attach_motion_motions, 70, 0x00},
    {attach_motion_motions, 71, 0x00},
    {attach_motion_motions, 72, 0x00},
    {attach_motion_motions, 73, 0x00},
    {attach_motion_motions, 74, 0x00},
    {attach_motion_motions, 75, 0x00},
    {attach_motion_motions, 76, 0x00},
    {attach_motion_motions, 77, 0x00},
    {attach_motion_motions, 78, 0x00},
    {attach_motion_motions, 79, 0x00},
    {attach_motion_motions, 80, 0x00},
    {attach_motion_motions, 81, 0x00},
    {attach_motion_motions, 82, 0x00},
    {attach_motion_motions, 83, 0x00},
    {attach_motion_motions, 84, 0x00},
    {attach_motion_motions, 85, 0x00},
    {attach_motion_motions, 86, 0x00},
    {attach_motion_motions, 87, 0x00},
    {attach_motion_motions, 88, 0x00},
    {attach_motion_motions, 89, 0x00},
    {attach_motion_motions, 90, 0x00},
    {attach_motion_motions, 91, 0x00},
    {attach_motion_motions, 92, 0x00},
    {attach_motion_motions, 93, 0x00},
    {attach_motion_motions, 94, 0x00},
    {attach_motion_motions, 95, 0x00},
    {attach_motion_motions, 96, 0x00},
    {attach_motion_motions, 97, 0x00},
    {attach_motion_motions, 98, 0x00},
    {attach_motion_motions, 99, 0x00},
    {attach_motion_motions, 104, 0x00},
    {attach_motion_motions, 105, 0x00},
    {attach_motion_motions, 106, 0x00},
    {attach_motion_motions, 107, 0x00},
    {attach_motion_motions, 110, 0x01},
    {attach_motion_motions, 111, 0xa0},
    {attach_motion_slot, 8, 0x38},
    {attach_motion_slot, 9, 0x17},
    {attach_motion_slot, 11, 0x38},
    {attach_motion_motions, 56, 0x00},
    {attach_motion_motions, 57, 0x18},
    {attach_motion_motions, 58, 0x00},
    {attach_motion_motions, 59, 0x38},
    {attach_motion_motions, 60, 0x0b},
    {attach_motion_motions, 61, 0x00},
    {attach_motion_motions, 62, 0x00},
    {attach_motion_motions, 63, 0x00},
    {attach_motion_motions, 64, 0x00},
    {attach_motion_motions, 65, 0x00},
    {attach_motion_motions, 66, 0x00},
    {attach_motion_motions, 67, 0x00},
    {attach_motion_motions, 68, 0x00},
    {attach_motion_motions, 69, 0x00},
    {attach_motion_motions, 70, 0x00},
    {attach_motion_motions, 71, 0x00},
    {attach_motion_motions, 72, 0x00},
    {attach_motion_motions, 73, 0x00},
    {attach_motion_motions, 74, 0x00},
    {attach_motion_motions, 75, 0x00},
    {attach_motion_motions, 76, 0x00},
    {attach_motion_motions, 77, 0x00},
    {attach_motion_motions, 78, 0x00},
    {attach_motion_motions, 79, 0x00},
    {attach_motion_motions, 80, 0x00},
    {attach_motion_motions, 81, 0x00},
    {attach_motion_motions, 82, 0x00},
    {attach_motion_motions, 83, 0x00},
    {attach_motion_motions, 84, 0x00},
    {attach_motion_motions, 85, 0x00},
    {attach_motion_motions, 86, 0x00},
    {attach_motion_motions, 87, 0x00},
    {attach_motion_motions, 88, 0x00},
    {attach_motion_motions, 89, 0x00},
    {attach_motion_motions, 90, 0x00},
    {attach_motion_motions, 91, 0x00},
    {attach_motion_motions, 92, 0x00},
    {attach_motion_motions, 93, 0x00},
    {attach_motion_motions, 94, 0x00},
    {attach_motion_motions, 95, 0x00},
    {attach_motion_motions, 96, 0x00},
    {attach_motion_motions, 97, 0x00},
    {attach_motion_motions, 98, 0x00},
    {attach_motion_motions, 99, 0x00},
    {attach_motion_motions, 104, 0x00},
    {attach_motion_motions, 105, 0x00},
    {attach_motion_motions, 106, 0x00},
    {attach_motion_motions, 107, 0x00},
    {attach_motion_motions, 110, 0x01},
    {attach_motion_motions, 111, 0xa0},
};
enum AttachMotionCalled : uint8_t { attach_motion_calls_allocate, attach_motion_calls_local, attach_motion_calls_remote, attach_motion_calls_flyer, attach_motion_calls_remote_flyer };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AttachMotionCall {
    AttachMotionCalled called{};
    uint8_t argument_count{};
    AttachMotionRef arguments[2]{};
    AttachMotionRef result{};
};
inline constexpr AttachMotionCall attach_motion_calls[] = {
    {attach_motion_calls_allocate, 1, {{-1, 56}}, {attach_motion_motions, 56}},
    {attach_motion_calls_allocate, 1, {{-1, 277}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_local, 2, {{attach_motion_navigator, 0}, {attach_motion_slot, 0}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_allocate, 1, {{-1, 56}}, {attach_motion_motions, 56}},
    {attach_motion_calls_allocate, 1, {{-1, 36}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_remote, 2, {{attach_motion_navigator, 0}, {attach_motion_slot, 0}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_allocate, 1, {{-1, 56}}, {attach_motion_motions, 56}},
    {attach_motion_calls_allocate, 1, {{-1, 40}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_flyer, 2, {{attach_motion_navigator, 0}, {attach_motion_slot, 0}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_allocate, 1, {{-1, 56}}, {attach_motion_motions, 56}},
    {attach_motion_calls_allocate, 1, {{-1, 39}}, {attach_motion_navigator, 0}},
    {attach_motion_calls_remote_flyer, 2, {{attach_motion_navigator, 0}, {attach_motion_slot, 0}}, {attach_motion_navigator, 0}},
};
// End of reference cases hxtszkvtsw.
// clang-format on

/// A slot and its motion store, with just the bytes each operation changes applied.
struct SlotResult {
    KingdomsUnit unit{};
    UnitMotion motions[2]{};

    void read(const auto& changes, const auto& row, int8_t store = -1) {
        const auto slot = std::as_writable_bytes(std::span{&unit, 1});
        const auto blocks = std::as_writable_bytes(std::span{motions});
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == row.unit.buffer || change.buffer == store);
            const auto bytes = change.buffer == store ? std::span<std::byte>{blocks} : slot;
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = std::byte{change.value};
        }
    }

    template <typename Call>
    void check_motion(const Box& self, uint32_t base, std::span<const Call> calls, int8_t store) {
        if (calls.empty()) {
            OA_CHECK(unit.motion == 0);
            OA_CHECK(self.env.motion.free_count == 1);
        } else {
            // The store supplies the motion block before the navigator is requested.
            OA_CHECK(calls.size() == 2);
            const auto& take = calls.front();
            OA_CHECK(take.arguments[0].offset == 56);
            OA_CHECK(take.result.buffer == store);
            OA_CHECK(unit.motion == base + take.result.offset);
            unit.motion = 1 + static_cast<uint32_t>(take.result.offset / 56);
            OA_CHECK(calls.back().result.offset == 0);
            OA_CHECK(self.env.motion.free_count == 0);
        }
        OA_CHECK(std::memcmp(motions, self.motions, sizeof motions) == 0);
    }
};

/// Check each slot operation as it happens, including which unit receives it.
template <typename Call>
struct SlotCalls {
    std::span<const Call> pending{};

    const Call* next(uint8_t operation) {
        OA_CHECK(!pending.empty());
        if (pending.empty())
            return nullptr;
        const Call& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == operation);
        return &call;
    }

    void slot(uint8_t operation, KingdomsUnit& unit, int32_t index) {
        OA_CHECK(&unit == &box().units[1]);
        if (const auto* call = next(operation)) {
            OA_CHECK(call->arguments[0].buffer == fill_slot_slot);
            OA_CHECK(call->arguments[0].offset == 0);
            OA_CHECK(call->arguments[1].offset == index);
        }
    }

    void install(Box& self) {
        auto& hooks = self.env.calls;
        hooks.context = this;
        hooks.clear_weapon_words = [](void* p, KingdomsUnit& unit, int32_t index) {
            static_cast<SlotCalls*>(p)->slot(fill_slot_calls_clear, unit, index);
        };
        hooks.ready_weapon_slot = [](void* p, KingdomsUnit& unit, int32_t index) {
            static_cast<SlotCalls*>(p)->slot(fill_slot_calls_ready, unit, index);
        };
        hooks.assign_squad = [](void* p, KingdomsUnit& unit, int32_t index) {
            OA_CHECK(unit.sight.sight_distance == 0);
            static_cast<SlotCalls*>(p)->slot(fill_slot_calls_squad, unit, index);
        };
    }
};

/// Bind the script and check the reload notice before any motion has been taken.
void watch_preparation(Box& self, SlotCalls<PrepareSlotCall>& calls) {
    self.env.calls.bind_script = [](void* p, KingdomsUnit& unit) {
        OA_CHECK(&unit == &box().units[1]);
        if (const auto* call =
                static_cast<SlotCalls<PrepareSlotCall>*>(p)->next(prepare_slot_calls_bind)) {
            OA_CHECK(call->arguments[0].buffer == prepare_slot_slot);
            OA_CHECK(call->arguments[0].offset == 0);
        }
    };
    self.shots.calls.context = &calls;
    self.shots.calls.run_script = [](void* p,
                                     oa::kingdoms::oa_ref32 script,
                                     const char* name,
                                     int32_t a,
                                     int32_t b,
                                     int32_t c,
                                     int32_t d,
                                     int32_t e,
                                     int32_t f,
                                     int32_t g) {
        OA_CHECK(box().env.motion.free_count == 1);
        if (const auto* call =
                static_cast<SlotCalls<PrepareSlotCall>*>(p)->next(prepare_slot_calls_script)) {
            OA_CHECK(call->arguments[0].offset == script);
            OA_CHECK(std::strcmp(name, "SetMaxReloadTime") == 0);
            const int32_t values[]{a, b, c, d, e, f, g};
            for (int i = 0; i < 7; ++i)
                OA_CHECK(call->arguments[i + 2].offset == values[i]);
        }
    };
}

/// Apply the same initial state to a bare fill and the full preparation sequence.
template <typename Call>
void check_slot_case(const auto& row, const auto& changes, const Call* calls) {
    Box& self = fresh();
    arm_fill(self, row.slot_flags, row.defs_traits, row.defs_movement);
    self.draw = row.seed;
    self.game.players[0].occupied = row.game_occupied;
    self.game.players[0].status = row.game_status;
    auto& def = self.defs[1];
    def.trait_flags = row.defs_traits;
    def.capability_flags = row.defs_capability;
    def.footprint_x = row.defs_size_x;
    def.footprint_z = row.defs_size_z;
    def.weapon_1 = row.defs_weapons[0];
    def.weapon_2 = row.defs_weapons[1];
    def.weapon_3 = row.defs_weapons[2];
    def.max_damage = row.defs_health;
    def.max_mana = std::bit_cast<float>(row.defs_mana);
    def.orientation = row.defs_orientation;
    def.build_angle = row.defs_angle;
    def.sight_distance = row.defs_sight;
    def.movement_class = row.defs_move_class;
    KingdomsUnit& unit = self.units[1];
    std::memset(&unit, row.slot_pattern, sizeof unit);
    unit.motion = 0;
    unit.seat_byte = 0;
    unit.seat = 1;
    unit.sight.sight_distance = 0;
    unit.type_index = row.slot_type;
    unit.flags = row.slot_flags;
    unit.flag_tail = row.slot_tail;
    unit.script_bits = row.slot_bits;
    unit.mana_current = std::bit_cast<float>(row.slot_mana);
    unit.health = row.slot_health;
    unit.stage = row.slot_stage;

    SlotResult expected{unit};
    SlotCalls<Call> expected_calls{std::span<const Call>{calls + row.first_call, row.call_count}};
    expected_calls.install(self);
    if constexpr (requires { row.type; }) {
        watch_preparation(self, expected_calls);
        self.free_ids[0] = 2;
        self.motions[0].navigator = row.motions_base;
        expected.motions[0] = self.motions[0];
        expected.read(changes, row, prepare_slot_motions);
        units::prepare_placed_unit(self.env, unit, row.type, row.x, row.y, row.z, row.selector);
        for (const auto& call : expected_calls.pending)
            OA_CHECK(call.called == prepare_slot_calls_allocate);
        expected.check_motion(self, row.motions_base, expected_calls.pending, prepare_slot_motions);
    } else {
        expected.read(changes, row);
        units::fill_unit_slot(self.env, unit, row.x, row.y, row.z, row.selector);
        OA_CHECK(expected_calls.pending.empty());
    }
    // Match references by their table entries, then compare the entire packed slot.
    OA_CHECK(expected.unit.def == row.game_defs_base + sizeof(KingdomsUnitDef));
    expected.unit.def = 1;
    OA_CHECK(expected.unit.sight.selected_seat == row.slot_seat_word);
    expected.unit.sight.selected_seat = 1;
    OA_CHECK(std::memcmp(&unit, &expected.unit, sizeof unit) == 0);
    OA_CHECK(self.draw == (row.seed_written ? row.seed_after : row.seed));
}

/// Exercise slot creation, preparation with and without motion, and motion reuse.
void check_recorded_fill() {
    for (const auto& row : fill_slot_cases)
        check_slot_case(row, fill_slot_changes, fill_slot_calls);
    for (const auto& row : prepare_slot_cases)
        check_slot_case(row, prepare_slot_changes, prepare_slot_calls);
    for (const auto& row : attach_motion_cases) {
        for (bool pooled : {false, true}) {
            Box& self = fresh();
            auto& unit = self.units[1];
            unit.def = 1;
            self.env.unit_count = 2;
            oa::kingdoms::sim::movement::Navigator paths[2]{};
            oa::kingdoms::sim::movement::RemotePath remotes[2]{};
            oa::kingdoms::sim::movement::LocalFlyer local_flyers[2]{};
            oa::kingdoms::sim::movement::RemoteFlyer remote_flyers[2]{};
            auto& path = paths[pooled];
            auto& remote = remotes[pooled];
            if (pooled) {
                self.env.motion.paths = paths;
                self.env.motion.remote_paths = remotes;
                self.env.motion.local_flyers = local_flyers;
                self.env.motion.remote_flyers = remote_flyers;
            }
            auto& local_flyer = local_flyers[pooled];
            auto& remote_flyer = remote_flyers[pooled];
            self.env.offer = {paths, remotes, local_flyers, remote_flyers};
            self.defs[1].movement_class = row.definition_move_class;
            self.defs[1].trait_flags = row.definition_traits;
            self.game.players[0].occupied = row.owner_occupied;
            self.game.players[0].status = row.owner_status;
            self.free_ids[0] = 2;
            SlotResult expected{unit};
            for (auto& byte : std::as_writable_bytes(std::span{expected.motions}))
                byte = std::byte{0xa5};
            expected.motions[0].navigator = row.motions_base;
            expected.motions[0].movement_class = row.motions_nav_base;
            std::memcpy(self.motions, expected.motions, sizeof expected.motions);
            expected.read(attach_motion_changes, row, attach_motion_motions);
            units::attach_unit_motion(self.env, unit);
            const auto calls =
                std::span{attach_motion_calls}.subspan(row.first_call, row.call_count);
            OA_CHECK(calls.size() == 3);
            OA_CHECK(calls[1].result.buffer == attach_motion_navigator);
            const auto& init = calls.back();
            OA_CHECK(init.arguments[0].buffer == calls[1].result.buffer);
            OA_CHECK(init.arguments[1].buffer == row.unit.buffer);
            OA_CHECK(init.arguments[1].offset == row.unit.offset);
            OA_CHECK(expected.motions[1].navigator == row.motions_nav_base);
            expected.motions[1].navigator = 1;
            if (pooled) {
                OA_CHECK(!paths[0].unit && !remotes[0].unit);
                OA_CHECK(!local_flyers[0].prefix.unit && !remote_flyers[0].prefix.unit);
                if (init.called == attach_motion_calls_flyer)
                    expected.motions[1].navigator = 6;
                if (init.called == attach_motion_calls_remote_flyer)
                    expected.motions[1].navigator = 8;
                if (init.called == attach_motion_calls_local)
                    expected.motions[1].navigator = 2;
                if (init.called == attach_motion_calls_remote)
                    expected.motions[1].navigator = 4;
            }
            OA_CHECK(path.unit == (init.called == attach_motion_calls_local ? 1u : 0u));
            OA_CHECK(remote.unit == (init.called == attach_motion_calls_remote ? 1u : 0u));
            OA_CHECK(
                local_flyer.prefix.unit == (init.called == attach_motion_calls_flyer ? 1u : 0u)
            );
            OA_CHECK(
                remote_flyer.prefix.unit ==
                (init.called == attach_motion_calls_remote_flyer ? 1u : 0u)
            );
            expected.check_motion(self, row.motions_base, calls.first(2), attach_motion_motions);
            OA_CHECK(std::memcmp(&unit, &expected.unit, sizeof unit) == 0);
        }
    }
}

// clang-format off
// Reference cases, generated: set nwshxptvwk, 36 cases. Do not edit by hand.
enum RecordedPlaceBuffer : int8_t { recorded_place_game, recorded_place_defs, recorded_place_units, recorded_place_mission, recorded_place_pool, recorded_place_runtime, recorded_place_notice };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RecordedPlaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RecordedPlaceCase {
    const char* name{};
    uint32_t seat{};
    uint32_t type{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t selector{};
    uint32_t merge{};
    uint32_t slot{};
    int32_t gate{};
    int32_t deposit{};
    uint16_t game_maximum{};
    RecordedPlaceRef game_first{};
    uint8_t game_live{};
    uint16_t game_current{};
    uint32_t defs_traits{};
    uint32_t defs_allowed{};
    int32_t defs_speed{};
    uint32_t units_second{};
    uint32_t units_first{};
    uint16_t units_first_type{};
    uint16_t units_fourth_type{};
    uint32_t units_fourth{};
    uint16_t units_fifth_type{};
    uint32_t units_fifth{};
    uint32_t runtime_seed{};
    RecordedPlaceRef match{};
    uint32_t log_handle{};
    uint32_t draw{};
    RecordedPlaceRef notify{};
    RecordedPlaceRef result{};
    bool draw_written{};
    uint32_t draw_after{};
    /// Index into recorded_place_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into recorded_place_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RecordedPlaceCase recorded_place_cases[] = {
    {"zero type", 0u, 0u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 0, 0, 0, 0},
    {"last type", 0u, 3u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 0, 33, 0, 13},
    {"past last type", 0u, 4u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 33, 0, 13, 0},
    {"rejected", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 0u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 33, 0, 13, 0},
    {"special seat", 10u, 1u, 10, 20, 30, 0, 0u, 1u, 1, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 33, 34, 13, 13},
    {"empty list", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 1, 0, 100u, {recorded_place_units, 312}, 0u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 67, 34, 26, 13},
    {"gate closed", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 101, 34, 39, 13},
    {"gate open", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 1, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 135, 0, 52, 1},
    {"limited gate closed", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 2u, 0, 0u, 16777216u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 624}, true, 16807u, 135, 35, 53, 13},
    {"limited gate open", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 1, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 2u, 0, 0u, 16777216u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 170, 0, 66, 1},
    {"same type", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 1u, 0, 0u, 16777216u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 170, 0, 67, 0},
    {"other type", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 1u, 0, 0u, 16777216u, 2u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 624}, true, 16807u, 170, 35, 67, 13},
    {"held", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 1u, 0, 0u, 16781312u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 624}, true, 16807u, 205, 35, 80, 13},
    {"full", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 5u, {recorded_place_units, 312}, 1u, 5u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 240, 0, 93, 0},
    {"above limit", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 5u, {recorded_place_units, 312}, 1u, 6u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 240, 34, 93, 13},
    {"free slot", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 274, 37, 106, 14},
    {"third free", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 8u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 936}, true, 16807u, 311, 39, 120, 14},
    {"skip live", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 8u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 16777216u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 1248}, true, 16807u, 350, 39, 134, 14},
    {"past all free", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 389, 4, 148, 1},
    {"below range", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 624}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 393, 0, 149, 0},
    {"already live", 0u, 1u, 10, 20, 30, 0, 0u, 2u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 16777216u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 393, 0, 149, 0},
    {"last allowed", 0u, 1u, 10, 20, 30, 0, 0u, 4u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 1248}, true, 16807u, 393, 35, 149, 13},
    {"past range", 0u, 1u, 10, 20, 30, 0, 0u, 5u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 428, 0, 162, 0},
    {"low word", 0u, 1u, 10, 20, 30, 0, 0u, 65538u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 624}, true, 16807u, 428, 35, 162, 13},
    {"low two bits", 0u, 1u, 10, 20, 30, 0, 4294967294u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, -5, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 463, 38, 175, 13},
    {"speed draw", 0u, 1u, 10, 20, 30, 0, 3u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 256, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 282475249u, 501, 35, 188, 13},
    {"completed feature", 0u, 1u, 10, 20, 30, 1, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 25165824u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 536, 35, 201, 14},
    {"deposit", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 1, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 571, 39, 215, 13},
    {"type low word", 0u, 65537u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 610, 34, 228, 13},
    {"slot low word zero", 0u, 1u, 10, 20, 30, 0, 0u, 65536u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 644, 37, 241, 14},
    {"speed of one", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 1, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 282475249u, 681, 35, 255, 13},
    {"negative free count", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 1u, {recorded_place_units, 312}, 1u, 5u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 716, 4, 268, 1},
    {"count fourth", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 1u, 0, 0u, 0u, 1u, 1u, 16777216u, 0u, 0u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 720, 0, 269, 0},
    {"count fifth", 0u, 1u, 10, 20, 30, 0, 0u, 1u, 0, 0, 100u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 1u, 0, 0u, 0u, 1u, 0u, 0u, 1u, 16777216u, 1u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 312}, true, 16807u, 720, 34, 269, 13},
    {"past last free slot", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 12u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {-1, 0}, false, 0, 754, 4, 282, 1},
    {"last free slot", 0u, 1u, 10, 20, 30, 0, 0u, 0u, 0, 0, 10u, {recorded_place_units, 312}, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 19088743u, {recorded_place_game, 0}, 0u, 1u, {recorded_place_notice, 0}, {recorded_place_units, 1248}, true, 16807u, 758, 39, 283, 14},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RecordedPlaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RecordedPlaceChange recorded_place_changes[] = {
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 312, 0x03},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 12168, 0x01},
    {recorded_place_game, 12172, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 624, 0x01},
    {recorded_place_units, 662, 0x04},
    {recorded_place_units, 690, 0x05},
    {recorded_place_units, 718, 0x06},
    {recorded_place_units, 728, 0x0a},
    {recorded_place_units, 732, 0x14},
    {recorded_place_units, 736, 0x1e},
    {recorded_place_units, 744, 0x01},
    {recorded_place_units, 746, 0x01},
    {recorded_place_units, 751, 0x80},
    {recorded_place_units, 754, 0xa7},
    {recorded_place_units, 755, 0x41},
    {recorded_place_units, 764, 0x0a},
    {recorded_place_units, 768, 0x14},
    {recorded_place_units, 772, 0x1e},
    {recorded_place_units, 776, 0xff},
    {recorded_place_units, 777, 0xff},
    {recorded_place_units, 778, 0xff},
    {recorded_place_units, 779, 0xff},
    {recorded_place_units, 858, 0x80},
    {recorded_place_units, 859, 0x3f},
    {recorded_place_units, 862, 0x80},
    {recorded_place_units, 863, 0x3f},
    {recorded_place_units, 876, 0x0a},
    {recorded_place_units, 890, 0x80},
    {recorded_place_units, 891, 0x3f},
    {recorded_place_units, 898, 0xff},
    {recorded_place_units, 918, 0xf1},
    {recorded_place_units, 919, 0xd8},
    {recorded_place_units, 920, 0xf1},
    {recorded_place_units, 921, 0xd8},
    {recorded_place_units, 928, 0x20},
    {recorded_place_units, 931, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 624, 0x01},
    {recorded_place_units, 662, 0x04},
    {recorded_place_units, 690, 0x05},
    {recorded_place_units, 718, 0x06},
    {recorded_place_units, 728, 0x0a},
    {recorded_place_units, 732, 0x14},
    {recorded_place_units, 736, 0x1e},
    {recorded_place_units, 744, 0x01},
    {recorded_place_units, 746, 0x01},
    {recorded_place_units, 751, 0x80},
    {recorded_place_units, 754, 0xa7},
    {recorded_place_units, 755, 0x41},
    {recorded_place_units, 764, 0x0a},
    {recorded_place_units, 768, 0x14},
    {recorded_place_units, 772, 0x1e},
    {recorded_place_units, 776, 0xff},
    {recorded_place_units, 777, 0xff},
    {recorded_place_units, 778, 0xff},
    {recorded_place_units, 779, 0xff},
    {recorded_place_units, 858, 0x80},
    {recorded_place_units, 859, 0x3f},
    {recorded_place_units, 862, 0x80},
    {recorded_place_units, 863, 0x3f},
    {recorded_place_units, 876, 0x0a},
    {recorded_place_units, 890, 0x80},
    {recorded_place_units, 891, 0x3f},
    {recorded_place_units, 898, 0xff},
    {recorded_place_units, 918, 0xf1},
    {recorded_place_units, 919, 0xd8},
    {recorded_place_units, 920, 0xf1},
    {recorded_place_units, 921, 0xd8},
    {recorded_place_units, 928, 0x20},
    {recorded_place_units, 931, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 624, 0x01},
    {recorded_place_units, 662, 0x04},
    {recorded_place_units, 690, 0x05},
    {recorded_place_units, 718, 0x06},
    {recorded_place_units, 728, 0x0a},
    {recorded_place_units, 732, 0x14},
    {recorded_place_units, 736, 0x1e},
    {recorded_place_units, 744, 0x01},
    {recorded_place_units, 746, 0x01},
    {recorded_place_units, 751, 0x80},
    {recorded_place_units, 754, 0xa7},
    {recorded_place_units, 755, 0x41},
    {recorded_place_units, 764, 0x0a},
    {recorded_place_units, 768, 0x14},
    {recorded_place_units, 772, 0x1e},
    {recorded_place_units, 776, 0xff},
    {recorded_place_units, 777, 0xff},
    {recorded_place_units, 778, 0xff},
    {recorded_place_units, 779, 0xff},
    {recorded_place_units, 858, 0x80},
    {recorded_place_units, 859, 0x3f},
    {recorded_place_units, 862, 0x80},
    {recorded_place_units, 863, 0x3f},
    {recorded_place_units, 876, 0x0a},
    {recorded_place_units, 890, 0x80},
    {recorded_place_units, 891, 0x3f},
    {recorded_place_units, 898, 0xff},
    {recorded_place_units, 918, 0xf1},
    {recorded_place_units, 919, 0xd8},
    {recorded_place_units, 920, 0xf1},
    {recorded_place_units, 921, 0xd8},
    {recorded_place_units, 928, 0x20},
    {recorded_place_units, 931, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x07},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_runtime, 20, 0xc0},
    {recorded_place_runtime, 21, 0xe2},
    {recorded_place_runtime, 22, 0x29},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 936, 0x01},
    {recorded_place_units, 974, 0x04},
    {recorded_place_units, 1002, 0x05},
    {recorded_place_units, 1030, 0x06},
    {recorded_place_units, 1040, 0x0a},
    {recorded_place_units, 1044, 0x14},
    {recorded_place_units, 1048, 0x1e},
    {recorded_place_units, 1056, 0x01},
    {recorded_place_units, 1058, 0x01},
    {recorded_place_units, 1063, 0x80},
    {recorded_place_units, 1066, 0xa7},
    {recorded_place_units, 1067, 0x41},
    {recorded_place_units, 1076, 0x0a},
    {recorded_place_units, 1080, 0x14},
    {recorded_place_units, 1084, 0x1e},
    {recorded_place_units, 1088, 0xff},
    {recorded_place_units, 1089, 0xff},
    {recorded_place_units, 1090, 0xff},
    {recorded_place_units, 1091, 0xff},
    {recorded_place_units, 1170, 0x80},
    {recorded_place_units, 1171, 0x3f},
    {recorded_place_units, 1174, 0x80},
    {recorded_place_units, 1175, 0x3f},
    {recorded_place_units, 1188, 0x0a},
    {recorded_place_units, 1202, 0x80},
    {recorded_place_units, 1203, 0x3f},
    {recorded_place_units, 1210, 0xff},
    {recorded_place_units, 1230, 0xf1},
    {recorded_place_units, 1231, 0xd8},
    {recorded_place_units, 1232, 0xf1},
    {recorded_place_units, 1233, 0xd8},
    {recorded_place_units, 1240, 0x20},
    {recorded_place_units, 1243, 0xc3},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 1248, 0x01},
    {recorded_place_units, 1286, 0x04},
    {recorded_place_units, 1314, 0x05},
    {recorded_place_units, 1342, 0x06},
    {recorded_place_units, 1352, 0x0a},
    {recorded_place_units, 1356, 0x14},
    {recorded_place_units, 1360, 0x1e},
    {recorded_place_units, 1368, 0x01},
    {recorded_place_units, 1370, 0x01},
    {recorded_place_units, 1375, 0x80},
    {recorded_place_units, 1378, 0xa7},
    {recorded_place_units, 1379, 0x41},
    {recorded_place_units, 1388, 0x0a},
    {recorded_place_units, 1392, 0x14},
    {recorded_place_units, 1396, 0x1e},
    {recorded_place_units, 1400, 0xff},
    {recorded_place_units, 1401, 0xff},
    {recorded_place_units, 1402, 0xff},
    {recorded_place_units, 1403, 0xff},
    {recorded_place_units, 1482, 0x80},
    {recorded_place_units, 1483, 0x3f},
    {recorded_place_units, 1486, 0x80},
    {recorded_place_units, 1487, 0x3f},
    {recorded_place_units, 1500, 0x0a},
    {recorded_place_units, 1514, 0x80},
    {recorded_place_units, 1515, 0x3f},
    {recorded_place_units, 1522, 0xff},
    {recorded_place_units, 1542, 0xf1},
    {recorded_place_units, 1543, 0xd8},
    {recorded_place_units, 1544, 0xf1},
    {recorded_place_units, 1545, 0xd8},
    {recorded_place_units, 1552, 0x20},
    {recorded_place_units, 1555, 0xc3},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 1248, 0x01},
    {recorded_place_units, 1286, 0x04},
    {recorded_place_units, 1314, 0x05},
    {recorded_place_units, 1342, 0x06},
    {recorded_place_units, 1352, 0x0a},
    {recorded_place_units, 1356, 0x14},
    {recorded_place_units, 1360, 0x1e},
    {recorded_place_units, 1368, 0x01},
    {recorded_place_units, 1370, 0x01},
    {recorded_place_units, 1375, 0x80},
    {recorded_place_units, 1378, 0xa7},
    {recorded_place_units, 1379, 0x41},
    {recorded_place_units, 1388, 0x0a},
    {recorded_place_units, 1392, 0x14},
    {recorded_place_units, 1396, 0x1e},
    {recorded_place_units, 1400, 0xff},
    {recorded_place_units, 1401, 0xff},
    {recorded_place_units, 1402, 0xff},
    {recorded_place_units, 1403, 0xff},
    {recorded_place_units, 1482, 0x80},
    {recorded_place_units, 1483, 0x3f},
    {recorded_place_units, 1486, 0x80},
    {recorded_place_units, 1487, 0x3f},
    {recorded_place_units, 1500, 0x0a},
    {recorded_place_units, 1514, 0x80},
    {recorded_place_units, 1515, 0x3f},
    {recorded_place_units, 1522, 0xff},
    {recorded_place_units, 1542, 0xf1},
    {recorded_place_units, 1543, 0xd8},
    {recorded_place_units, 1544, 0xf1},
    {recorded_place_units, 1545, 0xd8},
    {recorded_place_units, 1552, 0x20},
    {recorded_place_units, 1555, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 624, 0x01},
    {recorded_place_units, 662, 0x04},
    {recorded_place_units, 690, 0x05},
    {recorded_place_units, 718, 0x06},
    {recorded_place_units, 728, 0x0a},
    {recorded_place_units, 732, 0x14},
    {recorded_place_units, 736, 0x1e},
    {recorded_place_units, 744, 0x01},
    {recorded_place_units, 746, 0x01},
    {recorded_place_units, 751, 0x80},
    {recorded_place_units, 754, 0xa7},
    {recorded_place_units, 755, 0x41},
    {recorded_place_units, 764, 0x0a},
    {recorded_place_units, 768, 0x14},
    {recorded_place_units, 772, 0x1e},
    {recorded_place_units, 776, 0xff},
    {recorded_place_units, 777, 0xff},
    {recorded_place_units, 778, 0xff},
    {recorded_place_units, 779, 0xff},
    {recorded_place_units, 858, 0x80},
    {recorded_place_units, 859, 0x3f},
    {recorded_place_units, 862, 0x80},
    {recorded_place_units, 863, 0x3f},
    {recorded_place_units, 876, 0x0a},
    {recorded_place_units, 890, 0x80},
    {recorded_place_units, 891, 0x3f},
    {recorded_place_units, 898, 0xff},
    {recorded_place_units, 918, 0xf1},
    {recorded_place_units, 919, 0xd8},
    {recorded_place_units, 920, 0xf1},
    {recorded_place_units, 921, 0xd8},
    {recorded_place_units, 928, 0x20},
    {recorded_place_units, 931, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 611, 0xfb},
    {recorded_place_units, 612, 0xff},
    {recorded_place_units, 613, 0xff},
    {recorded_place_units, 614, 0xff},
    {recorded_place_units, 616, 0x22},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 612, 0x01},
    {recorded_place_units, 616, 0x23},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 580, 0x23},
    {recorded_place_units, 581, 0x81},
    {recorded_place_units, 583, 0x09},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 617, 0x10},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_pool, 2, 0x60},
    {recorded_place_pool, 3, 0x40},
    {recorded_place_pool, 6, 0x18},
    {recorded_place_pool, 7, 0x41},
    {recorded_place_pool, 30, 0x29},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_runtime, 20, 0xc0},
    {recorded_place_runtime, 21, 0xe2},
    {recorded_place_runtime, 22, 0x29},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 611, 0x01},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 350, 0x04},
    {recorded_place_units, 378, 0x05},
    {recorded_place_units, 406, 0x06},
    {recorded_place_units, 416, 0x0a},
    {recorded_place_units, 420, 0x14},
    {recorded_place_units, 424, 0x1e},
    {recorded_place_units, 432, 0x01},
    {recorded_place_units, 434, 0x01},
    {recorded_place_units, 439, 0x80},
    {recorded_place_units, 442, 0xa7},
    {recorded_place_units, 443, 0x41},
    {recorded_place_units, 452, 0x0a},
    {recorded_place_units, 456, 0x14},
    {recorded_place_units, 460, 0x1e},
    {recorded_place_units, 464, 0xff},
    {recorded_place_units, 465, 0xff},
    {recorded_place_units, 466, 0xff},
    {recorded_place_units, 467, 0xff},
    {recorded_place_units, 546, 0x80},
    {recorded_place_units, 547, 0x3f},
    {recorded_place_units, 550, 0x80},
    {recorded_place_units, 551, 0x3f},
    {recorded_place_units, 564, 0x0a},
    {recorded_place_units, 578, 0x80},
    {recorded_place_units, 579, 0x3f},
    {recorded_place_units, 586, 0xff},
    {recorded_place_units, 606, 0xf1},
    {recorded_place_units, 607, 0xd8},
    {recorded_place_units, 608, 0xf1},
    {recorded_place_units, 609, 0xd8},
    {recorded_place_units, 616, 0x20},
    {recorded_place_units, 619, 0xc3},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
    {recorded_place_game, 9448, 0x01},
    {recorded_place_game, 9452, 0x01},
    {recorded_place_units, 1248, 0x01},
    {recorded_place_units, 1286, 0x04},
    {recorded_place_units, 1314, 0x05},
    {recorded_place_units, 1342, 0x06},
    {recorded_place_units, 1352, 0x0a},
    {recorded_place_units, 1356, 0x14},
    {recorded_place_units, 1360, 0x1e},
    {recorded_place_units, 1368, 0x01},
    {recorded_place_units, 1370, 0x01},
    {recorded_place_units, 1375, 0x80},
    {recorded_place_units, 1378, 0xa7},
    {recorded_place_units, 1379, 0x41},
    {recorded_place_units, 1388, 0x0a},
    {recorded_place_units, 1392, 0x14},
    {recorded_place_units, 1396, 0x1e},
    {recorded_place_units, 1400, 0xff},
    {recorded_place_units, 1401, 0xff},
    {recorded_place_units, 1402, 0xff},
    {recorded_place_units, 1403, 0xff},
    {recorded_place_units, 1482, 0x80},
    {recorded_place_units, 1483, 0x3f},
    {recorded_place_units, 1486, 0x80},
    {recorded_place_units, 1487, 0x3f},
    {recorded_place_units, 1500, 0x0a},
    {recorded_place_units, 1514, 0x80},
    {recorded_place_units, 1515, 0x3f},
    {recorded_place_units, 1522, 0xff},
    {recorded_place_units, 1542, 0xf1},
    {recorded_place_units, 1543, 0xd8},
    {recorded_place_units, 1544, 0xf1},
    {recorded_place_units, 1545, 0xd8},
    {recorded_place_units, 1552, 0x20},
    {recorded_place_units, 1555, 0xc3},
    {recorded_place_runtime, 20, 0x8e},
    {recorded_place_runtime, 21, 0x2a},
    {recorded_place_runtime, 22, 0x61},
    {recorded_place_runtime, 23, 0x2b},
};
enum RecordedPlaceCalled : uint8_t { recorded_place_calls_clear, recorded_place_calls_ready, recorded_place_calls_squad, recorded_place_calls_bind, recorded_place_calls_script, recorded_place_calls_foot, recorded_place_calls_mission, recorded_place_calls_limit, recorded_place_calls_runtime, recorded_place_calls_send, recorded_place_calls_complete, recorded_place_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RecordedPlaceCall {
    RecordedPlaceCalled called{};
    uint8_t argument_count{};
    RecordedPlaceRef arguments[9]{};
    RecordedPlaceRef result{};
};
inline constexpr RecordedPlaceCall recorded_place_calls[] = {
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_limit, 3, {{-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_limit, 3, {{-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 936}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 936}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 936}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 936}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 936}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 936}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 936}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 936}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 936}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 936}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 936}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 936}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 624}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_complete, 2, {{recorded_place_units, 312}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 312}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 312}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 312}}, {-1, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_runtime, 0, {}, {recorded_place_runtime, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 1}}, {-1, 0}},
    {recorded_place_calls_clear, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_ready, 2, {{recorded_place_units, 1248}, {-1, 2}}, {-1, 0}},
    {recorded_place_calls_squad, 2, {{recorded_place_units, 1248}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_bind, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_place_calls_foot, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_send, 1, {{recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_notify, 2, {{recorded_place_notice, 0}, {recorded_place_units, 1248}}, {-1, 0}},
    {recorded_place_calls_mission, 2, {{recorded_place_mission, 0}, {recorded_place_units, 1248}}, {-1, 0}},
};
// End of reference cases nwshxptvwk.
// Reference cases, generated: set qspntvhyjn, 17 cases. Do not edit by hand.
enum RecordedSpawnBuffer : int8_t { recorded_spawn_game, recorded_spawn_defs, recorded_spawn_units, recorded_spawn_mission, recorded_spawn_pool, recorded_spawn_packet };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RecordedSpawnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RecordedSpawnCase {
    const char* name{};
    uint8_t seat{};
    RecordedSpawnRef message{};
    uint16_t game_maximum{};
    uint32_t game_occupied{};
    uint16_t game_current{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint32_t defs_traits{};
    uint32_t defs_allowed{};
    int32_t defs_speed{};
    uint32_t units_second{};
    uint16_t packet_type{};
    uint16_t packet_slot{};
    int32_t packet_x{};
    int32_t packet_y{};
    int32_t packet_z{};
    int32_t packet_speed{};
    uint32_t packet_bits{};
    RecordedSpawnRef match{};
    uint32_t log_handle{};
    uint32_t draw{};
    RecordedSpawnRef result{};
    bool log_handle_written{};
    uint32_t log_handle_after{};
    bool draw_written{};
    uint32_t draw_after{};
    /// Index into recorded_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into recorded_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RecordedSpawnCase recorded_spawn_cases[] = {
    {"last seat", 9u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 0, 41, 0, 11},
    {"past last seat", 10u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 41, 0, 11, 0},
    {"absent player", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 10u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 41, 0, 11, 0},
    {"empty player", 0u, {recorded_spawn_packet, 0}, 100u, 0u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 41, 0, 11, 0},
    {"no status", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 0u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 41, 0, 11, 0},
    {"second status", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 2u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, -9, 4294967294u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 41, 44, 11, 11},
    {"third status", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 3u, 0u, 8388608u, 4294967295u, 256, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 85, 41, 22, 11},
    {"fourth status", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 4u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 126, 0, 33, 0},
    {"zero slot", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 0u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 126, 0, 33, 0},
    {"last slot", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 11u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 3432}, false, 0, true, 16807u, 126, 41, 33, 11},
    {"past last slot", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 12u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {-1, 0}, false, 0, false, 0, 167, 0, 44, 0},
    {"outside player range", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 7u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 2184}, false, 0, true, 16807u, 167, 41, 44, 11},
    {"replace live", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 16777216u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 208, 41, 55, 12},
    {"feature", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 25165824u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 249, 40, 67, 11},
    {"replace dying", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 3u, 1u, 0u, 8388608u, 4294967295u, 0, 285212672u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 289, 40, 78, 12},
    {"zero type", 0u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 0u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 0u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 329, 39, 90, 11},
    {"logged spawn", 9u, {recorded_spawn_packet, 0}, 100u, 1u, 0u, 1u, 0u, 8388608u, 4294967295u, 0, 0u, 1u, 2u, 1048575, 40, 1048576, 77, 0u, {recorded_spawn_game, 0}, 7u, 1u, {recorded_spawn_units, 624}, false, 0, true, 16807u, 368, 41, 101, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RecordedSpawnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RecordedSpawnChange recorded_spawn_changes[] = {
    {recorded_spawn_game, 11896, 0x01},
    {recorded_spawn_game, 11900, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0xf7},
    {recorded_spawn_units, 924, 0xff},
    {recorded_spawn_units, 925, 0xff},
    {recorded_spawn_units, 926, 0xff},
    {recorded_spawn_units, 928, 0x22},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 3432, 0x01},
    {recorded_spawn_units, 3470, 0x04},
    {recorded_spawn_units, 3498, 0x05},
    {recorded_spawn_units, 3526, 0x06},
    {recorded_spawn_units, 3536, 0xff},
    {recorded_spawn_units, 3537, 0xff},
    {recorded_spawn_units, 3538, 0x0f},
    {recorded_spawn_units, 3540, 0x28},
    {recorded_spawn_units, 3546, 0x10},
    {recorded_spawn_units, 3550, 0x01},
    {recorded_spawn_units, 3552, 0x01},
    {recorded_spawn_units, 3554, 0x01},
    {recorded_spawn_units, 3559, 0x80},
    {recorded_spawn_units, 3562, 0xa7},
    {recorded_spawn_units, 3563, 0x41},
    {recorded_spawn_units, 3572, 0xff},
    {recorded_spawn_units, 3573, 0xff},
    {recorded_spawn_units, 3574, 0x0f},
    {recorded_spawn_units, 3576, 0x28},
    {recorded_spawn_units, 3582, 0x10},
    {recorded_spawn_units, 3584, 0xff},
    {recorded_spawn_units, 3585, 0xff},
    {recorded_spawn_units, 3586, 0xff},
    {recorded_spawn_units, 3587, 0xff},
    {recorded_spawn_units, 3666, 0x80},
    {recorded_spawn_units, 3667, 0x3f},
    {recorded_spawn_units, 3670, 0x80},
    {recorded_spawn_units, 3671, 0x3f},
    {recorded_spawn_units, 3684, 0x0a},
    {recorded_spawn_units, 3698, 0x80},
    {recorded_spawn_units, 3699, 0x3f},
    {recorded_spawn_units, 3706, 0xff},
    {recorded_spawn_units, 3726, 0xf1},
    {recorded_spawn_units, 3727, 0xd8},
    {recorded_spawn_units, 3728, 0xf1},
    {recorded_spawn_units, 3729, 0xd8},
    {recorded_spawn_units, 3731, 0x4d},
    {recorded_spawn_units, 3736, 0x20},
    {recorded_spawn_units, 3739, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 2184, 0x01},
    {recorded_spawn_units, 2222, 0x04},
    {recorded_spawn_units, 2250, 0x05},
    {recorded_spawn_units, 2278, 0x06},
    {recorded_spawn_units, 2288, 0xff},
    {recorded_spawn_units, 2289, 0xff},
    {recorded_spawn_units, 2290, 0x0f},
    {recorded_spawn_units, 2292, 0x28},
    {recorded_spawn_units, 2298, 0x10},
    {recorded_spawn_units, 2302, 0x01},
    {recorded_spawn_units, 2304, 0x01},
    {recorded_spawn_units, 2306, 0x01},
    {recorded_spawn_units, 2311, 0x80},
    {recorded_spawn_units, 2314, 0xa7},
    {recorded_spawn_units, 2315, 0x41},
    {recorded_spawn_units, 2324, 0xff},
    {recorded_spawn_units, 2325, 0xff},
    {recorded_spawn_units, 2326, 0x0f},
    {recorded_spawn_units, 2328, 0x28},
    {recorded_spawn_units, 2334, 0x10},
    {recorded_spawn_units, 2336, 0xff},
    {recorded_spawn_units, 2337, 0xff},
    {recorded_spawn_units, 2338, 0xff},
    {recorded_spawn_units, 2339, 0xff},
    {recorded_spawn_units, 2418, 0x80},
    {recorded_spawn_units, 2419, 0x3f},
    {recorded_spawn_units, 2422, 0x80},
    {recorded_spawn_units, 2423, 0x3f},
    {recorded_spawn_units, 2436, 0x0a},
    {recorded_spawn_units, 2450, 0x80},
    {recorded_spawn_units, 2451, 0x3f},
    {recorded_spawn_units, 2458, 0xff},
    {recorded_spawn_units, 2478, 0xf1},
    {recorded_spawn_units, 2479, 0xd8},
    {recorded_spawn_units, 2480, 0xf1},
    {recorded_spawn_units, 2481, 0xd8},
    {recorded_spawn_units, 2483, 0x4d},
    {recorded_spawn_units, 2488, 0x20},
    {recorded_spawn_units, 2491, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 9448, 0x01},
    {recorded_spawn_game, 9452, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 740, 0x01},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
    {recorded_spawn_game, 11896, 0x01},
    {recorded_spawn_game, 11900, 0x01},
    {recorded_spawn_units, 624, 0x01},
    {recorded_spawn_units, 662, 0x04},
    {recorded_spawn_units, 690, 0x05},
    {recorded_spawn_units, 718, 0x06},
    {recorded_spawn_units, 728, 0xff},
    {recorded_spawn_units, 729, 0xff},
    {recorded_spawn_units, 730, 0x0f},
    {recorded_spawn_units, 732, 0x28},
    {recorded_spawn_units, 738, 0x10},
    {recorded_spawn_units, 742, 0x01},
    {recorded_spawn_units, 744, 0x01},
    {recorded_spawn_units, 746, 0x01},
    {recorded_spawn_units, 751, 0x80},
    {recorded_spawn_units, 754, 0xa7},
    {recorded_spawn_units, 755, 0x41},
    {recorded_spawn_units, 764, 0xff},
    {recorded_spawn_units, 765, 0xff},
    {recorded_spawn_units, 766, 0x0f},
    {recorded_spawn_units, 768, 0x28},
    {recorded_spawn_units, 774, 0x10},
    {recorded_spawn_units, 776, 0xff},
    {recorded_spawn_units, 777, 0xff},
    {recorded_spawn_units, 778, 0xff},
    {recorded_spawn_units, 779, 0xff},
    {recorded_spawn_units, 858, 0x80},
    {recorded_spawn_units, 859, 0x3f},
    {recorded_spawn_units, 862, 0x80},
    {recorded_spawn_units, 863, 0x3f},
    {recorded_spawn_units, 876, 0x0a},
    {recorded_spawn_units, 890, 0x80},
    {recorded_spawn_units, 891, 0x3f},
    {recorded_spawn_units, 898, 0xff},
    {recorded_spawn_units, 918, 0xf1},
    {recorded_spawn_units, 919, 0xd8},
    {recorded_spawn_units, 920, 0xf1},
    {recorded_spawn_units, 921, 0xd8},
    {recorded_spawn_units, 923, 0x4d},
    {recorded_spawn_units, 928, 0x20},
    {recorded_spawn_units, 931, 0xc3},
};
enum RecordedSpawnCalled : uint8_t { recorded_spawn_calls_clear, recorded_spawn_calls_ready, recorded_spawn_calls_squad, recorded_spawn_calls_bind, recorded_spawn_calls_script, recorded_spawn_calls_foot, recorded_spawn_calls_mission, recorded_spawn_calls_death, recorded_spawn_calls_remove, recorded_spawn_calls_write_line };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RecordedSpawnCall {
    RecordedSpawnCalled called{};
    uint8_t argument_count{};
    RecordedSpawnRef arguments[9]{};
    RecordedSpawnRef result{};
};
inline constexpr RecordedSpawnCall recorded_spawn_calls[] = {
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 3432}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 3432}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 3432}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 3432}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 3432}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 3432}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 3432}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 3432}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 3432}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 3432}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 2184}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 2184}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 2184}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 2184}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 2184}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 2184}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 2184}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 2184}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 2184}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 2184}}, {-1, 0}},
    {recorded_spawn_calls_death, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_remove, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 1}}, {-1, 0}},
    {recorded_spawn_calls_clear, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_ready, 2, {{recorded_spawn_units, 624}, {-1, 2}}, {-1, 0}},
    {recorded_spawn_calls_squad, 2, {{recorded_spawn_units, 624}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_bind, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_script, 9, {{-1, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {recorded_spawn_calls_foot, 1, {{recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_mission, 2, {{recorded_spawn_mission, 0}, {recorded_spawn_units, 624}}, {-1, 0}},
    {recorded_spawn_calls_write_line, 5, {{-1, 7}, {-2, 0}, {-1, 6}, {-2, 0}, {-1, 0}}, {-1, 1}},
};
// End of reference cases qspntvhyjn.
// clang-format on

/// Checks the unit passed to each hook along with the order and arguments.
template <typename Call>
struct PlacementCalls {
    using Ref = decltype(Call::result);
    static constexpr bool local = std::is_same_v<Call, RecordedPlaceCall>;
    std::span<const Call> pending{};
    KingdomsUnit* removing{};

    static PlacementCalls& from_context(void* context) {
        return *static_cast<PlacementCalls*>(context);
    }

    static Ref unit_ref(KingdomsUnit& unit) {
        const auto index = &unit - box().units;
        constexpr int8_t table = local ? +recorded_place_units : +recorded_spawn_units;
        return {table, index * static_cast<int64_t>(sizeof(KingdomsUnit))};
    }

    void check(int kind, std::initializer_list<Ref> args) {
        if constexpr (local) {
            // The slot draw advances the caller's seed directly.
            if (!pending.empty() && pending.front().called == recorded_place_calls_runtime)
                pending = pending.subspan(1);
        }
        OA_CHECK(!pending.empty());
        if (pending.empty())
            return;
        const Call& next = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(next.called == kind);
        OA_CHECK(next.argument_count == args.size());
        std::size_t i = 0;
        for (Ref arg : args) {
            OA_CHECK(next.arguments[i].buffer == arg.buffer);
            OA_CHECK(next.arguments[i].offset == arg.offset);
            ++i;
        }
    }

    void install(Box& self) {
        auto& calls = self.env.calls;
        calls.context = this;
        self.shots.calls.context = this;
        self.env.footprint.context = this;
        calls.clear_weapon_words = [](void* context, KingdomsUnit& unit, int32_t slot) {
            from_context(context).check(
                local ? +recorded_place_calls_clear : +recorded_spawn_calls_clear,
                {unit_ref(unit), {-1, slot}}
            );
        };
        calls.ready_weapon_slot = [](void* context, KingdomsUnit& unit, int32_t slot) {
            from_context(context).check(
                local ? +recorded_place_calls_ready : +recorded_spawn_calls_ready,
                {unit_ref(unit), {-1, slot}}
            );
        };
        calls.assign_squad = [](void* context, KingdomsUnit& unit, int32_t squad) {
            from_context(context).check(
                local ? +recorded_place_calls_squad : +recorded_spawn_calls_squad,
                {unit_ref(unit), {-1, squad}}
            );
        };
        calls.bind_script = [](void* context, KingdomsUnit& unit) {
            from_context(context).check(
                local ? +recorded_place_calls_bind : +recorded_spawn_calls_bind, {unit_ref(unit)}
            );
        };
        self.shots.calls.run_script = [](void* context,
                                         oa::kingdoms::oa_ref32 script,
                                         const char* name,
                                         int32_t a,
                                         int32_t b,
                                         int32_t c,
                                         int32_t d,
                                         int32_t e,
                                         int32_t f,
                                         int32_t g) {
            OA_CHECK(std::strcmp(name, "SetMaxReloadTime") == 0);
            from_context(context).check(
                local ? +recorded_place_calls_script : +recorded_spawn_calls_script,
                {{-1, script},
                 {-3, 0},
                 {-1, a},
                 {-1, b},
                 {-1, c},
                 {-1, d},
                 {-1, e},
                 {-1, f},
                 {-1, g}}
            );
        };
        self.env.footprint.retarget_grid_link = [](void* context, KingdomsUnit& unit, uint32_t) {
            from_context(context).check(
                local ? +recorded_place_calls_foot : +recorded_spawn_calls_foot, {unit_ref(unit)}
            );
        };
        calls.mission_placed = [](void* context, KingdomsGame& game, KingdomsUnit& unit) {
            OA_CHECK(&game == &box().game);
            constexpr int8_t mission = local ? +recorded_place_mission : +recorded_spawn_mission;
            from_context(context).check(
                local ? +recorded_place_calls_mission : +recorded_spawn_calls_mission,
                {{mission, 0}, unit_ref(unit)}
            );
        };
        if constexpr (local) {
            calls.seat_type_limit =
                [](void* context, uint32_t seat, uint32_t type, int32_t count) -> int32_t {
                from_context(context).check(
                    recorded_place_calls_limit, {{-1, seat}, {-1, type}, {-1, count}}
                );
                return 0;
            };
            calls.send_unit_spawn = [](void* context, KingdomsUnit& unit) {
                from_context(context).check(recorded_place_calls_send, {unit_ref(unit)});
            };
            calls.send_build_complete = [](void* context, KingdomsUnit& unit, KingdomsUnit& other) {
                from_context(context).check(
                    recorded_place_calls_complete, {unit_ref(unit), unit_ref(other)}
                );
            };
            calls.notify_placed = [](void* context, KingdomsUnit& unit) {
                from_context(context).check(
                    recorded_place_calls_notify, {{recorded_place_notice, 0}, unit_ref(unit)}
                );
            };
        } else {
            calls.send_unit_death = [](void* context, KingdomsUnit& unit, int32_t zero) {
                from_context(context).check(
                    recorded_spawn_calls_death, {unit_ref(unit), {-1, zero}}
                );
            };
            calls.mission_removed = [](void* context, KingdomsGame&, KingdomsUnit& unit) {
                from_context(context).check(recorded_spawn_calls_remove, {unit_ref(unit)});
                from_context(context).removing = &unit;
            };
            calls.notify_removed = [](void* context, KingdomsUnit& unit) {
                OA_CHECK(from_context(context).removing == &unit);
                from_context(context).removing = nullptr;
            };
        }
    }
};

/// Applies each change to the initial records, preserving the engine's references.
template <typename Case, typename Change, typename Call, typename Action>
void check_placement_case(const Case& c, const Change* changes, const Call* calls, Action run) {
    constexpr bool local = PlacementCalls<Call>::local;
    Box& self = fresh();
    self.env.unit_count = 12;
    self.draw = c.draw;
    self.game.units_per_player = static_cast<int16_t>(c.game_maximum);
    auto& player = self.game.players[c.seat];
    player.units_begin = 1;
    player.units_end = 4;
    player.units_live = 1;
    player.unit_limit = c.game_current;
    player.float_object = 1;
    self.game.players[0].float_object = 1;
    self.pools[0].level = 1.0f;
    self.pools[0].cap = 7.0f;
    self.pools[0].total = 10.0;
    for (auto& def : self.defs) {
        def = {};
        def.total_allowed = 0xffffffffu;
        def.trait_flags = 0x800000u;
    }
    auto& def = self.defs[1];
    def.trait_flags = c.defs_traits;
    def.total_allowed = c.defs_allowed;
    def.max_velocity = c.defs_speed;
    def.max_damage = 0x8123;
    def.mogrium_storage = 2.5f;
    def.footprint_x = 1;
    def.footprint_z = 1;
    self.units[2].flags = c.units_second;
    if constexpr (local) {
        self.slot_seed = c.runtime_seed;
        player.units_begin = static_cast<uint32_t>(c.game_first.offset) / sizeof(KingdomsUnit);
        player.units_live = c.game_live;
        player.occupied = 1;
        player.status = 1;
        player.index = c.seat == 0 ? 0 : 3;
        self.units[1].flags = c.units_first;
        self.units[1].type_index = c.units_first_type;
        self.units[4].type_index = c.units_fourth_type;
        self.units[4].flags = c.units_fourth;
        self.units[5].type_index = c.units_fifth_type;
        self.units[5].flags = c.units_fifth;
        for (int i = 1; i <= 4; ++i) {
            self.units[i].def = static_cast<uint16_t>(c.type);
            self.units[i].sight.selected_seat = 1;
        }
    } else {
        player.occupied = c.game_occupied;
        player.status = c.game_status;
        player.index = c.seat == 0 ? c.game_index : 3;
        for (int i : {2, 7, 11}) {
            self.units[i].def = c.packet_type;
            self.units[i].sight.selected_seat = 1;
        }
    }
    static KingdomsGame game;
    game = self.game;
    KingdomsUnit table[12]{};
    std::memcpy(table, self.units, sizeof table);
    KingdomsPlayerPool pool = self.pools[0];
    uint32_t seed = self.slot_seed;
    auto bytes = [](auto& record) { return std::as_writable_bytes(std::span{&record, 1}); };
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        const auto value = static_cast<std::byte>(change.value);
        const uint32_t pos = change.offset;
        if (change.buffer == (local ? +recorded_place_game : +recorded_spawn_game))
            bytes(game)[pos] = value;
        else if (change.buffer == (local ? +recorded_place_units : +recorded_spawn_units))
            bytes(table)[pos] = value;
        else if (change.buffer == (local ? +recorded_place_pool : +recorded_spawn_pool))
            bytes(pool)[pos] = value;
        else if (local && change.buffer == recorded_place_runtime) {
            constexpr uint32_t seed_start = 20;
            OA_CHECK(pos >= seed_start && pos < seed_start + sizeof seed);
            bytes(seed)[pos - seed_start] = value;
        } else
            OA_CHECK(false);
    }

    PlacementCalls<Call> expected_calls{{calls + c.first_call, c.call_count}};
    expected_calls.install(self);
    KingdomsUnit* unit = run(self.env);
    if constexpr (local) {
        if (expected_calls.pending.size() == 1 &&
            expected_calls.pending.front().called == recorded_place_calls_runtime)
            expected_calls.pending = expected_calls.pending.subspan(1);
    }
    OA_CHECK(expected_calls.pending.empty());
    OA_CHECK(expected_calls.removing == nullptr);
    OA_CHECK(self.log_n == 0);
    const auto actual = unit ? PlacementCalls<Call>::unit_ref(*unit) : decltype(c.result){-1, 0};
    OA_CHECK(actual.buffer == c.result.buffer && actual.offset == c.result.offset);
    OA_CHECK(self.draw == (c.draw_written ? c.draw_after : c.draw));
    OA_CHECK(self.slot_seed == seed);
    OA_CHECK(std::memcmp(&game, &self.game, sizeof game) == 0);
    OA_CHECK(std::memcmp(table, self.units, sizeof table) == 0);
    OA_CHECK(std::memcmp(&pool, &self.pools[0], sizeof pool) == 0);
}

void check_recorded_placement() {
    for (const auto& c : recorded_place_cases) {
        check_placement_case(c, recorded_place_changes, recorded_place_calls, [&](UnitEnv& env) {
            return units::sim_place_unit(
                env, c.seat, c.type, c.x, c.y, c.z, c.selector, c.merge, c.slot, c.gate, c.deposit
            );
        });
    }
    for (const auto& c : recorded_spawn_cases) {
        const UnitSpawnMessage message{
            6,
            c.packet_type,
            c.packet_slot,
            c.packet_x,
            c.packet_y,
            c.packet_z,
            0x1111,
            0x2222,
            0x3333,
            c.packet_speed,
            c.packet_bits
        };
        check_placement_case(c, recorded_spawn_changes, recorded_spawn_calls, [&](UnitEnv& env) {
            if (c.log_handle != 0) {
                env.calls.write_log = [](void* context, const char* line, int32_t length) {
                    PlacementCalls<RecordedSpawnCall>::from_context(context).check(
                        recorded_spawn_calls_write_line,
                        {{-1, 7}, {-2, 0}, {-1, length}, {-2, 0}, {-1, 0}}
                    );
                    OA_CHECK(std::strcmp(line, "9 - \r\n") == 0);
                };
            }
            return units::net_handle_unit_spawn(env, c.seat, message);
        });
    }
}

// Reference cases, generated: set pxmnnnkpvs, 3 cases. Do not edit by hand.
enum ColumnBuffer : int8_t { column_point };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ColumnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ColumnCase {
    const char* name{};
    ColumnRef where{};
    int32_t size{};
    int32_t time{};
    int32_t layer{};
};

inline constexpr ColumnCase column_cases[] = {
    {"above", {column_point, 0}, 7, 15, 9},
    {"corpse", {column_point, 0}, 15, 900, 9},
    {"signed", {column_point, 0}, -1, -2, -3},
};
// End of reference cases pxmnnnkpvs.

void check_effect_column() {
    using oa::kingdoms::sim::map::CellPoint;
    // Input points from the recorded buffers.
    constexpr CellPoint points[] = {
        {-1935006193, 1234030595, 1853872077},
        {1236315440, 269842682, -1421265670},
        {1846095465, -1686070940, -2137455484}
    };
    size_t index = 0;
    for (const auto& c : column_cases) {
        auto point = points[index];
        units::sim_effect_column(point, c.size, c.time, c.layer);
        OA_CHECK(std::memcmp(&point, &points[index], sizeof point) == 0);
        ++index;
    }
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

int main() {
    const auto names = units::not_implemented_routines();
    std::printf("units not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    check_scale();
    check_walk();
    check_sight_walk();
    check_settled_flags();
    check_fill_and_place();
    check_recorded_removal();
    check_local_navigator();
    check_new_hoverer();
    check_flyer_removal();
    check_removed_sight();
    check_spawn();
    check_live_replacement();
    check_ground_spawn();
    check_recorded_fill();
    check_recorded_placement();
    check_effect_column();
    check_layout();
    check_ends();
    check_player_walk();
    check_match_tick();
    return oa::test::check_exit_status();
}
