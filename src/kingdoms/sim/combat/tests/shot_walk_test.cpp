// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shot order, burst timing, random draws, weapon steps and compaction.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;
using data::defs_units::BehaviorKind;
using data::defs_units::LoadedWeapon;

// Reference cases, generated: set hhnxqmzkph, 34 cases. Do not edit by hand.
enum ShotWalkBuffer : int8_t {
    shot_walk_pool,
    shot_walk_weapon,
    shot_walk_unit,
    shot_walk_game,
    shot_walk_behavior,
    shot_walk_child
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShotWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShotWalkCase {
    const char* name{};
    ShotWalkRef pool_weapon{};
    ShotWalkRef pool_owner{};
    ShotWalkRef pool_second_weapon{};
    ShotWalkRef pool_second_owner{};
    uint16_t pool_left{};
    uint32_t pool_time{};
    uint32_t pool_divisor{};
    uint32_t pool_numerator{};
    int16_t pool_angle{};
    int16_t pool_pitch{};
    int16_t pool_piece{};
    int32_t pool_horizontal{};
    int32_t pool_depth{};
    uint32_t pool_mark{};
    uint32_t pool_ready{};
    uint32_t pool_deadline{};
    int32_t pool_vertical{};
    int16_t pool_roll{};
    uint32_t pool_last{};
    ShotWalkRef pool_child{};
    ShotWalkRef weapon_behavior{};
    uint16_t weapon_timer{};
    uint16_t weapon_rate{};
    uint16_t weapon_spray{};
    uint16_t weapon_decay{};
    uint16_t weapon_sound{};
    uint32_t weapon_flags{};
    uint32_t weapon_speed{};
    int32_t weapon_steps{};
    uint16_t weapon_spin{};
    ShotWalkRef unit_first{};
    ShotWalkRef unit_second{};
    ShotWalkRef unit_third{};
    int16_t unit_heading{};
    uint32_t unit_flags{};
    uint32_t game_tick{};
    ShotWalkRef world{};
    ShotWalkRef array{};
    int32_t count{};
    uint32_t seed{};
    bool count_written{};
    int32_t count_after{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into shot_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shot_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShotWalkCase shot_walk_cases[] = {
    {"due",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     0,
     39,
     0,
     3},
    {"end",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     1u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     12345u,
     17u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     true,
     1126542223u,
     39,
     41,
     3,
     4},
    {"no query",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     2u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     4u,
     0u,
     0u,
     48294u,
     0u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     80,
     33,
     7,
     1},
    {"idle",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     113,
     0,
     8,
     1},
    {"remote",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     113,
     0,
     9,
     1},
    {"empty",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     0,
     42u,
     false,
     0,
     false,
     0,
     113,
     0,
     10,
     0},
    {"late",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     106u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     113,
     0,
     10,
     0},
    {"early",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     104u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     113,
     39,
     10,
     3},
    {"first",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     0u,
     4u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {shot_walk_weapon, 0},
     {-1, 0},
     {-1, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     152,
     40,
     13,
     3},
    {"second",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     4u,
     0u,
     2u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {shot_walk_weapon, 0},
     {-1, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     true,
     705894u,
     192,
     39,
     16,
     3},
    {"missing",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     4u,
     1u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     231,
     44,
     19,
     3},
    {"repeated",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     2u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     315u,
     1u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {shot_walk_weapon, 0},
     {shot_walk_weapon, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     true,
     705894u,
     275,
     44,
     22,
     3},
    {"fixed piece",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     3,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     319,
     38,
     25,
     3},
    {"unsigned",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     2u,
     105u,
     65536u,
     4026536500u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     0u,
     5u,
     65535u,
     65535u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     true,
     1126542223u,
     357,
     49,
     28,
     3},
    {"wrap",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     4294967291u,
     2147483649u,
     4293918720u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     0u,
     6u,
     23100u,
     57200u,
     48294u,
     512u,
     4206681618u,
     345,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     1u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     1u,
     true,
     2,
     true,
     282475249u,
     406,
     52,
     31,
     3},
    {"clock",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     4294967294u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     65535u,
     0u,
     0u,
     0u,
     48294u,
     256u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     4294967295u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     458,
     42,
     34,
     2},
    {"one divisor",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     3u,
     105u,
     1u,
     21845u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     0u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     500,
     40,
     36,
     3},
    {"even",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     2u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     2,
     false,
     0,
     540,
     39,
     39,
     3},
    {"wait",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     65535u,
     0u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     65535u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     65534u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     579,
     0,
     42,
     0},
    {"dead",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     2u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     0,
     false,
     0,
     579,
     0,
     42,
     1},
    {"single",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     1u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     0u,
     0u,
     2u,
     1u,
     48294u,
     1024u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     true,
     705894u,
     579,
     43,
     43,
     3},
    {"mind",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     111u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     622,
     0,
     46,
     0},
    {"stone",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     111u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     622,
     0,
     46,
     0},
    {"frozen",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     111u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     622,
     0,
     46,
     0},
    {"line",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     110u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     622,
     2,
     46,
     0},
    {"lightning",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     110u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     624,
     2,
     46,
     0},
    {"fire",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     111u,
     215u,
     -8,
     -257,
     4u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     626,
     0,
     46,
     0},
    {"wandering",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     111u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     626,
     0,
     46,
     0},
    {"ballistic flight",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     109u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     0,
     false,
     0,
     626,
     11,
     46,
     2},
    {"melee flight",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     109u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     true,
     0,
     false,
     0,
     637,
     1,
     48,
     2},
    {"mind flight",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     109u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     638,
     10,
     50,
     2},
    {"stone flight",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     109u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     648,
     10,
     52,
     2},
    {"frozen flight",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     109u,
     215u,
     -8,
     -257,
     0u,
     {-1, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     110u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     658,
     10,
     54,
     2},
    {"hail",
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     {shot_walk_weapon, 0},
     {shot_walk_unit, 0},
     0u,
     105u,
     3112u,
     12345u,
     -3300,
     5000,
     -1,
     12,
     -45,
     4257012257u,
     123456u,
     215u,
     -8,
     -257,
     0u,
     {shot_walk_child, 0},
     {shot_walk_behavior, 0},
     20u,
     5u,
     0u,
     0u,
     48294u,
     512u,
     65537u,
     2,
     17u,
     {-1, 0},
     {-1, 0},
     {shot_walk_weapon, 0},
     -2345,
     16777216u,
     300u,
     {shot_walk_game, 0},
     {shot_walk_pool, 0},
     1,
     42u,
     false,
     0,
     false,
     0,
     668,
     8,
     56,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShotWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShotWalkChange shot_walk_changes[] = {
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17},
    {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c},
    {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff},
    {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff},
    {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff},
    {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3},
    {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01},
    {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39},
    {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2},
    {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x82},
    {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 58, 0x01},  {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 112, 0x7d},
    {shot_walk_pool, 142, 0x00}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28},
    {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x7d}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 100, 0x6d},
    {shot_walk_pool, 142, 0x01}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28},
    {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x82}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},
    {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 100, 0x6d},
    {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28},
    {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x82}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},
    {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 100, 0x6d},
    {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28},
    {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0xc2}, {shot_walk_pool, 333, 0x01},
    {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 100, 0x6d}, {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17},
    {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c},
    {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff},
    {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff},
    {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff},
    {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3},
    {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01},
    {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39},
    {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2},
    {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x81},
    {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 28, 0x97},  {shot_walk_pool, 29, 0x8e},  {shot_walk_pool, 36, 0x68},
    {shot_walk_pool, 37, 0x50},  {shot_walk_pool, 38, 0xfe},  {shot_walk_pool, 100, 0x6d},
    {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28},
    {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x82}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},
    {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 28, 0x43},
    {shot_walk_pool, 29, 0x89},  {shot_walk_pool, 36, 0xbe},  {shot_walk_pool, 37, 0x4e},
    {shot_walk_pool, 38, 0xfe},  {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 142, 0x01},
    {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43},
    {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff},
    {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3},
    {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff},
    {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c},
    {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13},
    {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c},
    {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40},
    {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e},
    {shot_walk_pool, 332, 0x82}, {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff},
    {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc},
    {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},
    {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 142, 0x02},
    {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43},
    {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff},
    {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3},
    {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff},
    {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c},
    {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13},
    {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c},
    {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40},
    {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e},
    {shot_walk_pool, 332, 0x82}, {shot_walk_pool, 364, 0x03}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 28, 0xb0},  {shot_walk_pool, 29, 0xca},  {shot_walk_pool, 30, 0xfe},
    {shot_walk_pool, 31, 0xff},  {shot_walk_pool, 36, 0x01},  {shot_walk_pool, 37, 0x4d},
    {shot_walk_pool, 38, 0x01},  {shot_walk_pool, 39, 0x00},  {shot_walk_pool, 100, 0x6e},
    {shot_walk_pool, 142, 0x01}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 310, 0x01},
    {shot_walk_pool, 312, 0x34}, {shot_walk_pool, 313, 0x12}, {shot_walk_pool, 315, 0xf0},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0xef}, {shot_walk_pool, 333, 0x35},
    {shot_walk_pool, 334, 0x01}, {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff},
    {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc},
    {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},
    {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 28, 0x39},  {shot_walk_pool, 29, 0xb3},
    {shot_walk_pool, 31, 0xf4},  {shot_walk_pool, 36, 0x9c},  {shot_walk_pool, 37, 0x27},
    {shot_walk_pool, 38, 0x09},  {shot_walk_pool, 39, 0x11},  {shot_walk_pool, 100, 0x01},
    {shot_walk_pool, 101, 0x00}, {shot_walk_pool, 102, 0x00}, {shot_walk_pool, 103, 0x00},
    {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x01},
    {shot_walk_pool, 311, 0x80}, {shot_walk_pool, 314, 0xf0}, {shot_walk_pool, 315, 0xff},
    {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01},
    {shot_walk_pool, 320, 0x01}, {shot_walk_pool, 332, 0xf0}, {shot_walk_pool, 333, 0xd1},
    {shot_walk_pool, 334, 0xff}, {shot_walk_pool, 335, 0xff}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},
    {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 142, 0x02},
    {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43},
    {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff},
    {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3},
    {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff},
    {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c},
    {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13},
    {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c},
    {shot_walk_pool, 312, 0x39}, {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40},
    {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0xff},
    {shot_walk_pool, 321, 0xff}, {shot_walk_pool, 322, 0xff}, {shot_walk_pool, 323, 0xff},
    {shot_walk_pool, 332, 0xfe}, {shot_walk_pool, 333, 0xff}, {shot_walk_pool, 364, 0xff},
    {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda},
    {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 4, 0x17},
    {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},  {shot_walk_pool, 100, 0x6e},
    {shot_walk_pool, 142, 0x02}, {shot_walk_pool, 224, 0x17}, {shot_walk_pool, 228, 0x2d},
    {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c}, {shot_walk_pool, 252, 0xf8},
    {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff}, {shot_walk_pool, 255, 0xff},
    {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff}, {shot_walk_pool, 258, 0xff},
    {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff}, {shot_walk_pool, 273, 0xfe},
    {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3}, {shot_walk_pool, 276, 0x88},
    {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01}, {shot_walk_pool, 308, 0x01},
    {shot_walk_pool, 312, 0x55}, {shot_walk_pool, 313, 0x55}, {shot_walk_pool, 316, 0x40},
    {shot_walk_pool, 317, 0xe2}, {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e},
    {shot_walk_pool, 332, 0xc3}, {shot_walk_pool, 333, 0x55}, {shot_walk_pool, 334, 0x10},
    {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 142, 0x01}, {shot_walk_pool, 224, 0x17},
    {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c},
    {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff},
    {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff},
    {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff},
    {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3},
    {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01},
    {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39},
    {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2},
    {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0x82},
    {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff}, {shot_walk_pool, 404, 0x21},
    {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc}, {shot_walk_pool, 407, 0xfd},
    {shot_walk_pool, 4, 0x17},   {shot_walk_pool, 8, 0x2d},   {shot_walk_pool, 12, 0x43},
    {shot_walk_pool, 58, 0x01},  {shot_walk_pool, 100, 0x6e}, {shot_walk_pool, 112, 0xc2},
    {shot_walk_pool, 113, 0x01}, {shot_walk_pool, 142, 0x00}, {shot_walk_pool, 224, 0x17},
    {shot_walk_pool, 228, 0x2d}, {shot_walk_pool, 232, 0x43}, {shot_walk_pool, 248, 0x0c},
    {shot_walk_pool, 252, 0xf8}, {shot_walk_pool, 253, 0xff}, {shot_walk_pool, 254, 0xff},
    {shot_walk_pool, 255, 0xff}, {shot_walk_pool, 256, 0xd3}, {shot_walk_pool, 257, 0xff},
    {shot_walk_pool, 258, 0xff}, {shot_walk_pool, 259, 0xff}, {shot_walk_pool, 272, 0xff},
    {shot_walk_pool, 273, 0xfe}, {shot_walk_pool, 274, 0x1c}, {shot_walk_pool, 275, 0xf3},
    {shot_walk_pool, 276, 0x88}, {shot_walk_pool, 277, 0x13}, {shot_walk_pool, 278, 0x01},
    {shot_walk_pool, 308, 0x28}, {shot_walk_pool, 309, 0x0c}, {shot_walk_pool, 312, 0x39},
    {shot_walk_pool, 313, 0x30}, {shot_walk_pool, 316, 0x40}, {shot_walk_pool, 317, 0xe2},
    {shot_walk_pool, 318, 0x01}, {shot_walk_pool, 320, 0x6e}, {shot_walk_pool, 332, 0xc2},
    {shot_walk_pool, 333, 0x01}, {shot_walk_pool, 364, 0xff}, {shot_walk_pool, 365, 0xff},
    {shot_walk_pool, 404, 0x21}, {shot_walk_pool, 405, 0xda}, {shot_walk_pool, 406, 0xbc},
    {shot_walk_pool, 407, 0xfd}, {shot_walk_pool, 54, 0xf3},  {shot_walk_pool, 55, 0xe9},
    {shot_walk_pool, 54, 0xf3},  {shot_walk_pool, 55, 0xe9},  {shot_walk_pool, 4, 0x0c},
    {shot_walk_pool, 8, 0xf8},   {shot_walk_pool, 9, 0xff},   {shot_walk_pool, 10, 0xff},
    {shot_walk_pool, 11, 0xff},  {shot_walk_pool, 12, 0xd3},  {shot_walk_pool, 13, 0xff},
    {shot_walk_pool, 14, 0xff},  {shot_walk_pool, 15, 0xff},  {shot_walk_pool, 54, 0x2d},
    {shot_walk_pool, 216, 0x02}, {shot_walk_pool, 216, 0x02}, {shot_walk_pool, 4, 0x18},
    {shot_walk_pool, 8, 0xf0},   {shot_walk_pool, 9, 0xff},   {shot_walk_pool, 10, 0xff},
    {shot_walk_pool, 11, 0xff},  {shot_walk_pool, 12, 0xa6},  {shot_walk_pool, 13, 0xff},
    {shot_walk_pool, 14, 0xff},  {shot_walk_pool, 15, 0xff},  {shot_walk_pool, 54, 0x3e},
    {shot_walk_pool, 4, 0x18},   {shot_walk_pool, 8, 0xf0},   {shot_walk_pool, 9, 0xff},
    {shot_walk_pool, 10, 0xff},  {shot_walk_pool, 11, 0xff},  {shot_walk_pool, 12, 0xa6},
    {shot_walk_pool, 13, 0xff},  {shot_walk_pool, 14, 0xff},  {shot_walk_pool, 15, 0xff},
    {shot_walk_pool, 54, 0x3e},  {shot_walk_pool, 4, 0x18},   {shot_walk_pool, 8, 0xf0},
    {shot_walk_pool, 9, 0xff},   {shot_walk_pool, 10, 0xff},  {shot_walk_pool, 11, 0xff},
    {shot_walk_pool, 12, 0xa6},  {shot_walk_pool, 13, 0xff},  {shot_walk_pool, 14, 0xff},
    {shot_walk_pool, 15, 0xff},  {shot_walk_pool, 54, 0x3e},  {shot_walk_pool, 104, 0xff},
    {shot_walk_pool, 105, 0xff}, {shot_walk_pool, 106, 0xff}, {shot_walk_pool, 107, 0xff},
    {shot_walk_pool, 108, 0xff}, {shot_walk_pool, 109, 0xff}, {shot_walk_pool, 110, 0xff},
    {shot_walk_pool, 111, 0xff},
};

enum ShotWalkCalled : uint8_t {
    shot_walk_calls_guided,
    shot_walk_calls_remote,
    shot_walk_calls_sound,
    shot_walk_calls_release,
    shot_walk_calls_position,
    shot_walk_calls_plot,
    shot_walk_calls_reap
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShotWalkCall {
    ShotWalkCalled called{};
    uint8_t argument_count{};
    ShotWalkRef arguments[4]{};
    ShotWalkRef result{};
};

inline constexpr ShotWalkCall shot_walk_calls[] = {
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_release, 1, {{shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_remote, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 0}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 1}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 3}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 0}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 3}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_sound, 3, {{-1, 48294}, {-1, 4}, {shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_position,
     4,
     {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, 2}, {-1, 65535}},
     {-1, 0}},
    {shot_walk_calls_release, 1, {{shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_guided, 2, {{shot_walk_behavior, 0}, {shot_walk_pool, 220}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_release, 1, {{shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_release, 1, {{shot_walk_pool, 0}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_plot, 1, {{shot_walk_pool, 4}}, {-1, 0}},
    {shot_walk_calls_reap, 1, {{shot_walk_child, 0}}, {-1, 1}},
};
// End of reference cases hhnxqmzkph.

/// Selects the behavior used by the case. Bursts use guided rounds.
BehaviorKind behavior(std::string_view name) {
    if (name == "remote")
        return BehaviorKind::remote_other;
    if (name.starts_with("mind"))
        return BehaviorKind::line_mind;
    if (name.starts_with("stone"))
        return BehaviorKind::line_stone;
    if (name.starts_with("frozen"))
        return BehaviorKind::line_frozen;
    if (name == "line")
        return BehaviorKind::line_other;
    if (name == "lightning")
        return BehaviorKind::lightning;
    if (name == "fire")
        return BehaviorKind::fire;
    if (name == "wandering")
        return BehaviorKind::wandering;
    if (name == "hail")
        return BehaviorKind::hail;
    if (name == "ballistic flight")
        return BehaviorKind::ballistic;
    if (name == "melee flight")
        return BehaviorKind::melee;
    return BehaviorKind::guided;
}

/// Checks match calls in order, before compaction can move a shot.
struct Walk {
    ShotPool pool{};
    KingdomsUnit unit{};
    KingdomsGame game{};
    KingdomsFeature feature{};
    KingdomsWeapon weapons[2]{};
    LoadedWeapon loaded{};
    uint32_t seed{};
    std::span<const ShotWalkCall> calls{};

    /// Returns the shot's location in the pool.
    ShotWalkRef at(const KingdomsShot& shot) const {
        return {shot_walk_pool, (&shot - pool.shots) * 220};
    }

    /// Consumes exactly one call and compares both scalar and record arguments.
    void check(ShotWalkCalled kind, std::initializer_list<ShotWalkRef> args) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == args.size());
        size_t i = 0;
        for (auto arg : args) {
            OA_CHECK(call.arguments[i].buffer == arg.buffer);
            OA_CHECK(call.arguments[i].offset == arg.offset);
            ++i;
        }
    }
};

/// Resolves a unit's pieces. The burst cases use a unit without a script machine.
script::calls::PieceTable
pieces(void* context, const KingdomsUnit& owner, uint32_t slot, int32_t piece) {
    auto& walk = *static_cast<Walk*>(context);
    OA_CHECK(&owner == &walk.unit);
    if (walk.loaded.assets.kind == BehaviorKind::fire) {
        OA_CHECK(slot == 1 && piece == -1);
    } else {
        walk.check(
            shot_walk_calls_position,
            {{shot_walk_unit, 0}, {shot_walk_pool, 4}, {-1, slot}, {-1, piece}}
        );
    }
    return {};
}

/// Checks a shot and all its neighbors against the changed bytes.
void run(const ShotWalkCase& c) {
    Walk walk{};
    walk.calls = std::span{shot_walk_calls}.subspan(c.first_call, c.call_count);
    walk.game.sim_tick = c.game_tick;
    walk.seed = c.seed;
    auto& unit = walk.unit;
    unit.weapons[0].weapon = c.unit_first.buffer == shot_walk_weapon;
    unit.weapons[1].weapon = c.unit_second.buffer == shot_walk_weapon;
    unit.weapons[2].weapon = c.unit_third.buffer == shot_walk_weapon;
    unit.pos_x = 23;
    unit.pos_y = 45;
    unit.pos_z = 67;
    unit.heading = c.unit_heading;
    unit.flags = c.unit_flags;
    const auto before_unit = unit;
    auto& weapon = walk.weapons[1];
    weapon.behavior = c.weapon_behavior.buffer == shot_walk_behavior;
    weapon.weapon_timer = c.weapon_timer;
    weapon.burst_rate = c.weapon_rate;
    weapon.spray_angle = c.weapon_spray;
    weapon.random_decay = c.weapon_decay;
    weapon.sound_start = c.weapon_sound;
    weapon.flags = c.weapon_flags;
    weapon.velocity_step = c.weapon_speed;
    weapon.velocity_divisor = c.weapon_steps;
    weapon.spin_heading = c.weapon_spin;
    walk.loaded.assets.kind = behavior(c.name);
    walk.loaded.weapon = weapon;
    auto& pool = walk.pool;
    pool.count = c.count;
    auto& shot = pool.shots[0];
    shot.weapon = c.pool_weapon.buffer == shot_walk_weapon;
    shot.owner = c.pool_owner.buffer == shot_walk_unit;
    pool.shots[1].weapon = c.pool_second_weapon.buffer == shot_walk_weapon;
    pool.shots[1].owner = c.pool_second_owner.buffer == shot_walk_unit;
    shot.burst_left = c.pool_left;
    shot.tick = c.pool_time;
    shot.step_divisor_src = c.pool_divisor;
    shot.step_numer = c.pool_numerator;
    shot.spray_base = c.pool_angle;
    shot.spray_heading = c.pool_pitch;
    shot.script_arg = c.pool_piece;
    shot.step_component_a = c.pool_horizontal;
    shot.step_component_b = c.pool_depth;
    shot.wander_seed = c.pool_mark;
    shot.ready_tick = c.pool_ready;
    shot.next_tick = c.pool_deadline;
    shot.step_y = c.pool_vertical;
    shot.roll = c.pool_roll;
    shot.flags = c.pool_last;
    shot.object_b = c.pool_child.buffer == shot_walk_child;
    auto expected = pool;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{shot_walk_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == shot_walk_pool);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }

    ShotEnv env{};
    env.game = &walk.game;
    env.pool = &pool;
    env.units = {&unit, &unit};
    env.weapons = {walk.weapons, 2};
    env.features = &walk.feature;
    env.draw_state = &walk.seed;
    env.calls.context = &walk;
    env.calls.release_shot = [](void* p, KingdomsShot& retiring) {
        auto& w = *static_cast<Walk*>(p);
        w.check(shot_walk_calls_release, {w.at(retiring)});
        retiring.flags |= 2;
    };
    env.calls.plot_at = [](void* p, const int32_t* pos) -> const map::MapPlot* {
        auto& w = *static_cast<Walk*>(p);
        const auto& current = w.pool.shots[0];
        OA_CHECK(pos[0] == current.live_x && pos[1] == current.live_y && pos[2] == current.live_z);
        w.check(shot_walk_calls_plot, {{shot_walk_pool, 4}});
        return nullptr;
    };
    ShotWalkHooks hooks{};
    hooks.context = &walk;
    hooks.pieces = pieces;
    hooks.hail.context = &walk;
    hooks.hail.reap = [](void* p, oa_ref32 child) -> uint8_t {
        auto& w = *static_cast<Walk*>(p);
        OA_CHECK(child == 1);
        w.check(shot_walk_calls_reap, {{shot_walk_child, 0}});
        return 1;
    };
    hooks.guided =
        [](void* p, const KingdomsGuidedBehavior& guide, KingdomsShot& round, ShotEnv& e) {
            auto& w = *static_cast<Walk*>(p);
            OA_CHECK(&guide == &w.loaded.assets.guided && e.pool == &w.pool);
            w.check(shot_walk_calls_guided, {{shot_walk_behavior, 0}, w.at(round)});
        };
    hooks.remote = [](void* p, const LoadedWeapon& remote, KingdomsShot& round, ShotEnv& e) {
        auto& w = *static_cast<Walk*>(p);
        OA_CHECK(&remote == &w.loaded && e.pool == &w.pool);
        w.check(shot_walk_calls_remote, {{shot_walk_behavior, 0}, w.at(round)});
    };
    hooks.sound = [](void* p, uint16_t sound, int32_t priority, map::CellPoint point) {
        auto& w = *static_cast<Walk*>(p);
        const auto& current = w.pool.shots[0];
        OA_CHECK(
            point.x == current.live_x && point.y == current.live_y && point.z == current.live_z
        );
        w.check(shot_walk_calls_sound, {{-1, sound}, {-1, priority}, {shot_walk_pool, 4}});
    };
    sim_step_shot_records(env, {&walk.loaded, 1}, hooks);
    OA_CHECK(walk.calls.empty());
    OA_CHECK(pool.count == (c.count_written ? c.count_after : c.count));
    OA_CHECK(walk.seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(&unit, &before_unit, sizeof(unit)) == 0);
    OA_CHECK(std::memcmp(&weapon, &walk.loaded.weapon, sizeof(weapon)) == 0);
    const auto actual = std::as_bytes(std::span{pool.shots});
    for (size_t i = 0; i < actual.size(); ++i) {
        if (actual[i] != bytes[i]) {
            std::fprintf(
                stderr,
                "%s, byte %zu: got %u, expected %u\n",
                c.name,
                i,
                static_cast<unsigned>(actual[i]),
                static_cast<unsigned>(bytes[i])
            );
            OA_CHECK(actual[i] == bytes[i]);
            break;
        }
    }
}

// Reference cases, generated: set srjhhrymrq, 2 cases. Do not edit by hand.
enum FullPoolBuffer : int8_t { full_pool_pool, full_pool_weapon, full_pool_unit, full_pool_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FullPoolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FullPoolCase {
    const char* name{};
    FullPoolRef pool_owner{};
    uint16_t pool_left{};
    uint32_t pool_tick{};
    uint16_t weapon_rate{};
    uint16_t weapon_spray{};
    uint16_t weapon_decay{};
    uint32_t weapon_flags{};
    uint32_t game_tick{};
    FullPoolRef world{};
    FullPoolRef array{};
    int32_t count{};
    uint32_t seed{};
    bool count_written{};
    int32_t count_after{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into full_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into full_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FullPoolCase full_pool_cases[] = {
    {"full 1",
     {full_pool_unit, 0},
     1u,
     106u,
     4u,
     34u,
     23u,
     512u,
     110u,
     {full_pool_game, 0},
     {full_pool_pool, 0},
     300,
     7u,
     true,
     299,
     false,
     0,
     0,
     6,
     0,
     2},
    {"full 2",
     {full_pool_unit, 0},
     2u,
     106u,
     4u,
     34u,
     23u,
     512u,
     110u,
     {full_pool_game, 0},
     {full_pool_pool, 0},
     300,
     7u,
     false,
     0,
     false,
     0,
     6,
     2,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FullPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FullPoolChange full_pool_changes[] = {
    {full_pool_pool, 65784, 0x17},
    {full_pool_pool, 65788, 0x2d},
    {full_pool_pool, 65792, 0x43},
    {full_pool_pool, 65880, 0x6e},
    {full_pool_pool, 65922, 0x00},
    {full_pool_pool, 65996, 0x02},
    {full_pool_pool, 65880, 0x6e},
    {full_pool_pool, 65922, 0x01},
};

enum FullPoolCalled : uint8_t {
    full_pool_calls_sound,
    full_pool_calls_release,
    full_pool_calls_position
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FullPoolCall {
    FullPoolCalled called{};
    uint8_t argument_count{};
    FullPoolRef arguments[4]{};
    FullPoolRef result{};
};

inline constexpr FullPoolCall full_pool_calls[] = {
    {full_pool_calls_position,
     4,
     {{full_pool_unit, 0}, {full_pool_pool, 65784}, {-1, 3}, {-1, 0}},
     {-1, 0}},
    {full_pool_calls_release, 1, {{full_pool_pool, 65780}}, {-1, 0}},
};
// End of reference cases srjhhrymrq.

/// Checks a last-slot burst with no room for its round. Earlier bursts are waiting.
void check_full(const FullPoolCase& c) {
    Walk walk{};
    auto& pool = walk.pool;
    pool.count = c.count;
    for (uint16_t i = 0; i < 300; ++i) {
        auto& waiting = pool.shots[i];
        waiting.link_index = i;
        waiting.weapon = 1;
        waiting.tick = 110;
        waiting.burst_left = 2;
    }
    auto& last = pool.shots[299];
    last.owner = c.pool_owner.buffer == full_pool_unit;
    last.burst_left = c.pool_left;
    last.tick = c.pool_tick;
    walk.game.sim_tick = c.game_tick;
    walk.seed = c.seed;
    walk.unit.pos_x = 23;
    walk.unit.pos_y = 45;
    walk.unit.pos_z = 67;
    auto& weapon = walk.weapons[1];
    weapon.burst_rate = c.weapon_rate;
    weapon.random_decay = c.weapon_decay;
    weapon.spray_angle = c.weapon_spray;
    weapon.flags = c.weapon_flags;
    auto expected = pool;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{full_pool_changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == full_pool_pool);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }

    struct Full {
        Walk& walk;
        std::span<const FullPoolCall> calls;
    } log{walk, std::span{full_pool_calls}.subspan(c.first_call, c.call_count)};

    ShotEnv env{};
    env.pool = &pool;
    env.game = &walk.game;
    env.units = {&walk.unit, &walk.unit};
    env.weapons = {walk.weapons, 2};
    env.draw_state = &walk.seed;
    env.calls.context = &log;
    env.calls.release_shot = [](void* ctx, KingdomsShot& shot) {
        auto& state = *static_cast<Full*>(ctx);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return;
        const auto& call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(call.called == full_pool_calls_release);
        OA_CHECK(call.arguments[0].buffer == full_pool_pool);
        OA_CHECK(call.arguments[0].offset == state.walk.at(shot).offset);
        shot.flags |= 2;
    };
    ShotWalkHooks hooks{};
    hooks.context = &log;
    hooks.pieces = [](
                       void* ctx, const KingdomsUnit& owner, uint32_t slot, int32_t piece
                   ) -> script::calls::PieceTable {
        auto& state = *static_cast<Full*>(ctx);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return {};
        const auto& call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(call.called == full_pool_calls_position);
        OA_CHECK(call.arguments[0].buffer == full_pool_unit && &owner == &state.walk.unit);
        OA_CHECK(call.arguments[1].buffer == full_pool_pool && call.arguments[1].offset == 65784);
        OA_CHECK(call.arguments[2].offset == slot && call.arguments[3].offset == piece);
        return {};
    };
    sim_step_shot_records(env, {&walk.loaded, 1}, hooks);
    OA_CHECK(log.calls.empty());
    OA_CHECK(pool.count == (c.count_written ? c.count_after : c.count));
    OA_CHECK(walk.seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(std::memcmp(pool.shots, expected.shots, sizeof(pool.shots)) == 0);
}

// clang-format off
// Reference cases, generated: set mkkjhghknt, 6 cases. Do not edit by hand.
enum RetireOwnedBuffer : int8_t { retire_owned_actor, retire_owned_shots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RetireOwnedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RetireOwnedCase {
    const char* name{};
    RetireOwnedRef unit{};
    int32_t all{};
    RetireOwnedRef shots_owner0{};
    int16_t shots_burst0{};
    RetireOwnedRef shots_owner1{};
    int16_t shots_burst1{};
    RetireOwnedRef shots_owner2{};
    int16_t shots_burst2{};
    RetireOwnedRef pool{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into retire_owned_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RetireOwnedCase retire_owned_cases[] = {
    {"none", {retire_owned_actor, 0}, 0, {retire_owned_actor, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 0, false, 0, 0, 1},
    {"foreign", {retire_owned_actor, 0}, 1, {-1, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 1, false, 0, 1, 1},
    {"burst", {retire_owned_actor, 0}, 0, {retire_owned_actor, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 3, false, 0, 2, 2},
    {"all", {retire_owned_actor, 0}, 1, {retire_owned_actor, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 3, false, 0, 4, 3},
    {"negative", {retire_owned_actor, 0}, -1, {retire_owned_actor, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 3, false, 0, 7, 3},
    {"no_active", {retire_owned_actor, 0}, 0, {retire_owned_actor, 0}, 0, {-1, 0}, 1, {retire_owned_actor, 0}, -1, {retire_owned_shots, 0}, 1, false, 0, 10, 1},
};
enum RetireOwnedCalled : uint8_t { retire_owned_calls_release, retire_owned_calls_compact };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RetireOwnedCall {
    RetireOwnedCalled called{};
    uint8_t argument_count{};
    RetireOwnedRef arguments[1]{};
    RetireOwnedRef result{};
};
inline constexpr RetireOwnedCall retire_owned_calls[] = {
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
    {retire_owned_calls_release, 1, {{retire_owned_shots, 440}}, {-1, 0}},
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
    {retire_owned_calls_release, 1, {{retire_owned_shots, 0}}, {-1, 0}},
    {retire_owned_calls_release, 1, {{retire_owned_shots, 440}}, {-1, 0}},
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
    {retire_owned_calls_release, 1, {{retire_owned_shots, 0}}, {-1, 0}},
    {retire_owned_calls_release, 1, {{retire_owned_shots, 440}}, {-1, 0}},
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
    {retire_owned_calls_compact, 0, {}, {-1, 0}},
};
// End of reference cases mkkjhghknt.
// clang-format on

void check_retirement(const RetireOwnedCase& row) {
    ShotPool pool{};
    ShotEnv env{};
    env.pool = &pool;
    pool.count = row.count;
    const RetireOwnedRef sources[]{row.shots_owner0, row.shots_owner1, row.shots_owner2};
    const int16_t bursts[]{row.shots_burst0, row.shots_burst1, row.shots_burst2};
    for (int i = 0; i < pool.count; ++i) {
        pool.shots[i].owner = sources[i].buffer == row.unit.buffer ? 1u : 0u;
        pool.shots[i].burst_left = bursts[i];
    }

    struct Retirement {
        ShotPool& pool;
        uint32_t index;
        uint32_t end;
    } log{pool, row.first_call, row.first_call + row.call_count};

    env.calls.context = &log;
    env.calls.release_shot = [](void* owner, KingdomsShot& shot) {
        auto& state = *static_cast<Retirement*>(owner);
        OA_CHECK(state.index < state.end);
        if (state.index >= state.end)
            return;
        const auto& call = retire_owned_calls[state.index++];
        OA_CHECK(call.called == retire_owned_calls_release);
        OA_CHECK(call.arguments[0].buffer == retire_owned_shots);
        OA_CHECK(
            call.arguments[0].offset ==
            (&shot - state.pool.shots) * static_cast<int64_t>(sizeof(shot))
        );
        shot.flags |= OA_KINGDOMS_SHOT_DEAD;
    };
    sim_retire_owned_shots(env, 1, row.all);
    OA_CHECK(log.index + 1 == log.end);
    OA_CHECK(retire_owned_calls[log.end - 1].called == retire_owned_calls_compact);
    OA_CHECK(pool.count == row.count - static_cast<int32_t>(row.call_count - 1));
    for (int i = 0; i < pool.count; ++i)
        OA_CHECK(!(pool.shots[i].flags & OA_KINGDOMS_SHOT_DEAD));
}

// clang-format off
// Reference cases, generated: set qzvxyktzyz, 3 cases. Do not edit by hand.
enum LostShotsBuffer : int8_t { lost_shots_places, lost_shots_game, lost_shots_shots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LostShotsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LostShotsCase {
    const char* name{};
    uint32_t owner{};
    int32_t all{};
    LostShotsRef places_first{};
    uint32_t places_first_word{};
    uint32_t shots_owner0{};
    int16_t shots_left0{};
    uint32_t shots_mark0{};
    LostShotsRef shots_link0{};
    uint32_t shots_flags0{};
    uint32_t shots_owner1{};
    int16_t shots_left1{};
    uint32_t shots_mark1{};
    LostShotsRef shots_link1{};
    uint32_t shots_flags1{};
    uint32_t shots_owner2{};
    int16_t shots_left2{};
    uint32_t shots_mark2{};
    LostShotsRef shots_link2{};
    uint32_t shots_flags2{};
    uint32_t shots_owner3{};
    int16_t shots_left3{};
    uint32_t shots_mark3{};
    LostShotsRef shots_link3{};
    uint32_t shots_flags3{};
    LostShotsRef match{};
    LostShotsRef pool{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into lost_shots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LostShotsCase lost_shots_cases[] = {
    {"neighbours", 1u, 0, {lost_shots_shots, 0}, 939614464u, 1u, 2, 101u, {-1, 0}, 0u, 1u, 1, 102u, {-1, 0}, 0u, 1u, 0, 103u, {-1, 0}, 0u, 0u, 3, 104u, {lost_shots_shots, 440}, 0u, {lost_shots_game, 0}, {lost_shots_shots, 0}, 4, true, 2, 0, 12},
    {"every shot", 1u, 1, {lost_shots_shots, 0}, 939614464u, 1u, 0, 101u, {-1, 0}, 0u, 1u, 1, 102u, {-1, 0}, 0u, 1u, 0, 103u, {-1, 0}, 0u, 0u, 3, 104u, {lost_shots_shots, 0}, 0u, {lost_shots_game, 0}, {lost_shots_shots, 0}, 4, true, 1, 12, 12},
    {"none lost", 1u, 0, {lost_shots_shots, 0}, 939614464u, 0u, 1, 101u, {lost_shots_shots, 440}, 0u, 1u, 0, 102u, {-1, 0}, 2u, 1u, 0, 103u, {lost_shots_shots, 660}, 0u, 0u, 3, 104u, {lost_shots_shots, 440}, 0u, {lost_shots_game, 0}, {lost_shots_shots, 0}, 4, true, 3, 24, 14},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LostShotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LostShotsChange lost_shots_changes[] = {
    {lost_shots_shots, 58, 0x02},
    {lost_shots_shots, 142, 0x00},
    {lost_shots_shots, 184, 0x67},
    {lost_shots_shots, 278, 0x03},
    {lost_shots_shots, 344, 0x00},
    {lost_shots_shots, 353, 0x61},
    {lost_shots_shots, 354, 0x01},
    {lost_shots_shots, 355, 0x38},
    {lost_shots_shots, 362, 0x03},
    {lost_shots_shots, 404, 0x68},
    {lost_shots_shots, 498, 0x02},
    {lost_shots_shots, 718, 0x03},
    {lost_shots_shots, 58, 0x03},
    {lost_shots_shots, 124, 0x00},
    {lost_shots_shots, 133, 0x61},
    {lost_shots_shots, 134, 0x01},
    {lost_shots_shots, 135, 0x38},
    {lost_shots_shots, 142, 0x03},
    {lost_shots_shots, 184, 0x68},
    {lost_shots_shots, 278, 0x01},
    {lost_shots_shots, 436, 0x02},
    {lost_shots_shots, 498, 0x02},
    {lost_shots_shots, 656, 0x02},
    {lost_shots_shots, 718, 0x03},
    {lost_shots_shots, 278, 0x02},
    {lost_shots_shots, 352, 0xb8},
    {lost_shots_shots, 353, 0x62},
    {lost_shots_shots, 354, 0x01},
    {lost_shots_shots, 355, 0x38},
    {lost_shots_shots, 404, 0x67},
    {lost_shots_shots, 436, 0x00},
    {lost_shots_shots, 498, 0x03},
    {lost_shots_shots, 564, 0x00},
    {lost_shots_shots, 572, 0xdc},
    {lost_shots_shots, 573, 0x61},
    {lost_shots_shots, 582, 0x03},
    {lost_shots_shots, 624, 0x68},
    {lost_shots_shots, 718, 0x03},
};
// End of reference cases qzvxyktzyz.
// clang-format on

/// Checks which shots a unit loses, and what is left after the one compaction
/// at the end.
void check_lost_shots(const LostShotsCase& row) {
    ShotPool pool{};
    pool.count = row.count;
    const LostShotsRef links[]{row.shots_link0, row.shots_link1, row.shots_link2, row.shots_link3};
    const uint32_t owners[]{row.shots_owner0, row.shots_owner1, row.shots_owner2, row.shots_owner3};
    const int16_t lefts[]{row.shots_left0, row.shots_left1, row.shots_left2, row.shots_left3};
    const uint32_t marks[]{row.shots_mark0, row.shots_mark1, row.shots_mark2, row.shots_mark3};
    const uint32_t flags[]{row.shots_flags0, row.shots_flags1, row.shots_flags2, row.shots_flags3};
    constexpr auto stride = static_cast<uint32_t>(sizeof(KingdomsShot));
    const uint32_t first = row.places_first_word;
    for (int i = 0; i < row.count; ++i) {
        auto& shot = pool.shots[i];
        shot.owner = owners[i];
        shot.burst_left = static_cast<uint16_t>(lefts[i]);
        shot.wander_seed = marks[i];
        shot.flags = flags[i];
        if (links[i].buffer == lost_shots_shots)
            shot.slide_link = 1 + static_cast<uint32_t>(links[i].offset) / stride;
    }
    // The recorded bytes hold a link as the other shot's address.
    auto expected = pool;
    for (auto& shot : expected.shots)
        if (shot.slide_link != 0)
            shot.slide_link = first + (shot.slide_link - 1) * stride;
    auto bytes = std::as_writable_bytes(std::span{expected.shots});
    for (const auto& change :
         std::span{lost_shots_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == lost_shots_shots);
        bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    for (auto& shot : expected.shots)
        if (shot.slide_link != 0)
            shot.slide_link = 1 + (shot.slide_link - first) / stride;

    KingdomsGame game{};
    ShotEnv env{};
    env.pool = &pool;
    env.game = &game;
    env.calls.context = &env;
    env.calls.release_shot = [](void* context, KingdomsShot& shot) {
        render_release_focus_object(shot, *static_cast<ShotEnv*>(context));
    };
    sim_retire_owned_shots(env, row.owner, row.all);
    OA_CHECK(pool.count == (row.count_written ? row.count_after : row.count));
    OA_CHECK(std::memcmp(pool.shots, expected.shots, sizeof(pool.shots)) == 0);
}
} // namespace

int main() {
    for (const auto& row : lost_shots_cases)
        check_lost_shots(row);
    for (const auto& c : retire_owned_cases)
        check_retirement(c);
    for (const auto& row : full_pool_cases)
        check_full(row);
    for (const auto& row : shot_walk_cases)
        run(row);
    return oa::test::check_exit_status();
}
