// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat grid setup and release, footprint grades, chain marks, and order sounds. The
// reference cases are what the original program gave for each input; the checks
// beside them state values that those cases do not carry.

#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::FootprintGrade;
using oa::kingdoms::sim::orders::OrderSoundHooks;
using oa::kingdoms::sim::orders::SeatGridHooks;
using oa::kingdoms::sim::orders::map_grade_footprint_occupants;
using oa::kingdoms::sim::orders::seat_grids_not_implemented;
using oa::kingdoms::sim::orders::sim_chain_misses_mark;
using oa::kingdoms::sim::orders::sim_free_seat_grids;
using oa::kingdoms::sim::orders::sim_init_seat_grids;
using oa::kingdoms::sim::orders::sim_play_order_sound;

namespace {

// clang-format off
// Reference cases, generated: set rzjzxmjjgs, 6 cases. Do not edit by hand.
enum FreeSeatGridsBuffer : int8_t { free_seat_grids_game, free_seat_grids_knobs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreeSeatGridsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FreeSeatGridsCase {
    const char* name{};
    uint32_t game_s0_squad_group{};
    uint32_t game_s0_squads{};
    uint32_t game_s0_los_bytes{};
    uint32_t game_s0_los_pitch{};
    uint32_t game_s0_los_rows{};
    uint32_t game_s0_los_size{};
    uint32_t game_s0_schedule_tick{};
    uint16_t game_s0_pos_a{};
    uint8_t game_s0_index{};
    uint32_t game_s0_float_object{};
    uint32_t game_s1_squad_group{};
    uint32_t game_s1_squads{};
    uint32_t game_s1_los_bytes{};
    uint32_t game_s1_los_pitch{};
    uint32_t game_s1_los_rows{};
    uint32_t game_s1_los_size{};
    uint32_t game_s1_schedule_tick{};
    uint16_t game_s1_pos_a{};
    uint8_t game_s1_index{};
    uint32_t game_s1_float_object{};
    uint32_t game_s2_squad_group{};
    uint32_t game_s2_squads{};
    uint32_t game_s2_los_bytes{};
    uint32_t game_s2_los_pitch{};
    uint32_t game_s2_los_rows{};
    uint32_t game_s2_los_size{};
    uint32_t game_s2_schedule_tick{};
    uint16_t game_s2_pos_a{};
    uint8_t game_s2_index{};
    uint32_t game_s2_float_object{};
    uint32_t game_s10_squad_group{};
    uint32_t game_s10_squads{};
    uint32_t game_s10_los_bytes{};
    uint32_t game_s10_los_pitch{};
    uint32_t game_s10_los_rows{};
    uint32_t game_s10_los_size{};
    uint32_t game_s10_schedule_tick{};
    uint16_t game_s10_pos_a{};
    uint8_t game_s10_index{};
    uint32_t game_s10_float_object{};
    uint8_t knobs_picture_clears_token{};
    /// Index into free_seat_grids_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_seat_grids_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FreeSeatGridsCase free_seat_grids_cases[] = {
    {"no seat holds anything", 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 22},
    {"seat 0 holds an order object", 4660u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 2, 22, 25},
    {"first and last seat hold order objects", 4660u, 77u, 20480u, 9u, 5u, 48u, 900u, 12u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8738u, 3u, 24576u, 0u, 0u, 0u, 901u, 65535u, 7u, 1234u, 0u, 2, 11, 47, 29},
    {"seats 1 and 2: a float object alone, an order object alone", 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 28672u, 0u, 0u, 0u, 0u, 0u, 9u, 5678u, 13107u, 0u, 0u, 0u, 0u, 0u, 5u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 13, 5, 76, 26},
    {"all four seats hold everything", 1u, 1u, 4096u, 1u, 1u, 8u, 1u, 1u, 1u, 1u, 2u, 2u, 8192u, 2u, 2u, 16u, 2u, 2u, 2u, 2u, 3u, 3u, 12288u, 3u, 3u, 24u, 3u, 3u, 4u, 3u, 4u, 4u, 16384u, 4u, 4u, 32u, 4u, 4u, 8u, 4u, 0u, 18, 24, 102, 38},
    {"the picture release clears the order token", 4660u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 0u, 17476u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 42, 4, 140, 26},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreeSeatGridsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FreeSeatGridsChange free_seat_grids_changes[] = {
    {free_seat_grids_game, 9348, 0x00},
    {free_seat_grids_game, 9349, 0x00},
    {free_seat_grids_game, 9348, 0x00},
    {free_seat_grids_game, 9349, 0x00},
    {free_seat_grids_game, 9357, 0x00},
    {free_seat_grids_game, 9360, 0x00},
    {free_seat_grids_game, 9364, 0x00},
    {free_seat_grids_game, 9368, 0x00},
    {free_seat_grids_game, 12068, 0x00},
    {free_seat_grids_game, 12069, 0x00},
    {free_seat_grids_game, 12077, 0x00},
    {free_seat_grids_game, 12208, 0x00},
    {free_seat_grids_game, 12209, 0x00},
    {free_seat_grids_game, 9629, 0x00},
    {free_seat_grids_game, 9760, 0x00},
    {free_seat_grids_game, 9761, 0x00},
    {free_seat_grids_game, 9892, 0x00},
    {free_seat_grids_game, 9893, 0x00},
    {free_seat_grids_game, 9348, 0x00},
    {free_seat_grids_game, 9357, 0x00},
    {free_seat_grids_game, 9360, 0x00},
    {free_seat_grids_game, 9364, 0x00},
    {free_seat_grids_game, 9368, 0x00},
    {free_seat_grids_game, 9488, 0x00},
    {free_seat_grids_game, 9620, 0x00},
    {free_seat_grids_game, 9629, 0x00},
    {free_seat_grids_game, 9632, 0x00},
    {free_seat_grids_game, 9636, 0x00},
    {free_seat_grids_game, 9640, 0x00},
    {free_seat_grids_game, 9760, 0x00},
    {free_seat_grids_game, 9892, 0x00},
    {free_seat_grids_game, 9901, 0x00},
    {free_seat_grids_game, 9904, 0x00},
    {free_seat_grids_game, 9908, 0x00},
    {free_seat_grids_game, 9912, 0x00},
    {free_seat_grids_game, 10032, 0x00},
    {free_seat_grids_game, 12068, 0x00},
    {free_seat_grids_game, 12077, 0x00},
    {free_seat_grids_game, 12080, 0x00},
    {free_seat_grids_game, 12084, 0x00},
    {free_seat_grids_game, 12088, 0x00},
    {free_seat_grids_game, 12208, 0x00},
    {free_seat_grids_game, 9348, 0x00},
    {free_seat_grids_game, 9349, 0x00},
    {free_seat_grids_game, 9620, 0x00},
    {free_seat_grids_game, 9621, 0x00},
};
enum FreeSeatGridsCalled : uint8_t { free_seat_grids_calls_free, free_seat_grids_calls_free_squads, free_seat_grids_calls_release_build_picture, free_seat_grids_calls_free_seat_orders };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreeSeatGridsCall {
    FreeSeatGridsCalled called{};
    uint8_t argument_count{};
    FreeSeatGridsRef arguments[1]{};
    FreeSeatGridsRef result{};
};
inline constexpr FreeSeatGridsCall free_seat_grids_calls[] = {
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 4660}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 4660}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 20480}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 4660}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 4660}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 24576}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 7}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 8738}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 8738}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 1234}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 28672}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 5678}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 2}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 13107}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 13107}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 4096}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 1}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 1}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 8192}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 2}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 2}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 12288}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 4}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 16384}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 8}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 4}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 4}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 4}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9220}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 3}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9492}}, {-1, 0}},
    {free_seat_grids_calls_release_build_picture, 1, {{-1, 6}}, {-1, 0}},
    {free_seat_grids_calls_free_seat_orders, 1, {{-1, 17476}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 17476}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 9764}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10036}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10308}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10580}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 10852}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11124}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11396}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11668}}, {-1, 0}},
    {free_seat_grids_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {free_seat_grids_calls_free_squads, 1, {{free_seat_grids_game, 11940}}, {-1, 0}},
};
// End of reference cases rzjzxmjjgs.
// clang-format on

// clang-format off
// Reference cases, generated: set pkkvjvhpst, 16 cases. Do not edit by hand.
enum ChainMissesMarkBuffer : int8_t { chain_misses_mark_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChainMissesMarkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChainMissesMarkCase {
    const char* name{};
    ChainMissesMarkRef unit{};
    int32_t mark{};
    ChainMissesMarkRef units_u0_carrier{};
    ChainMissesMarkRef units_u0_chain{};
    ChainMissesMarkRef units_u1_chain_next{};
    int8_t units_u1_attach_piece{};
    ChainMissesMarkRef units_u2_chain_next{};
    int8_t units_u2_attach_piece{};
    ChainMissesMarkRef units_u3_chain_next{};
    int8_t units_u3_attach_piece{};
    ChainMissesMarkRef units_u4_chain_next{};
    int8_t units_u4_attach_piece{};
    ChainMissesMarkRef units_u5_chain_next{};
    int8_t units_u5_attach_piece{};
    ChainMissesMarkRef units_u6_chain_next{};
    int8_t units_u6_attach_piece{};
    int32_t result{};
};
inline constexpr ChainMissesMarkCase chain_misses_mark_cases[] = {
    {"no chain", {chain_misses_mark_units, 0}, 5, {-1, 0}, {-1, 0}, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"one link matches", {chain_misses_mark_units, 0}, 5, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, 5, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"one link differs", {chain_misses_mark_units, 0}, 5, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, 4, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"second link matches", {chain_misses_mark_units, 0}, 4, {-1, 0}, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 624}, 5, {-1, 0}, 4, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"last of six matches", {chain_misses_mark_units, 0}, 9, {-1, 0}, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 624}, 1, {chain_misses_mark_units, 936}, 2, {chain_misses_mark_units, 1248}, 3, {chain_misses_mark_units, 1560}, 4, {chain_misses_mark_units, 1872}, 5, {-1, 0}, 9, 0},
    {"six links none match", {chain_misses_mark_units, 0}, 9, {-1, 0}, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 624}, 1, {chain_misses_mark_units, 936}, 2, {chain_misses_mark_units, 1248}, 3, {chain_misses_mark_units, 1560}, 4, {chain_misses_mark_units, 1872}, 5, {-1, 0}, 6, 1},
    {"carried unit", {chain_misses_mark_units, 0}, 5, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 312}, {-1, 0}, 5, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"carried unit with no chain", {chain_misses_mark_units, 0}, 5, {chain_misses_mark_units, 624}, {-1, 0}, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"negative piece matches negative mark", {chain_misses_mark_units, 0}, -1, {-1, 0}, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 624}, 3, {-1, 0}, -1, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"lowest piece", {chain_misses_mark_units, 0}, -128, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, (-127 - 1), {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"mark 255 does not match piece -1", {chain_misses_mark_units, 0}, 255, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, -1, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"mark 128 does not match piece -128", {chain_misses_mark_units, 0}, 128, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, (-127 - 1), {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"mark beyond a byte does not match", {chain_misses_mark_units, 0}, 261, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, 5, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"mark zero against a zero piece", {chain_misses_mark_units, 0}, 0, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"mark zero against other pieces", {chain_misses_mark_units, 0}, 0, {-1, 0}, {chain_misses_mark_units, 312}, {chain_misses_mark_units, 624}, 1, {-1, 0}, 2, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
    {"a link ends the chain with a null next", {chain_misses_mark_units, 0}, 4, {-1, 0}, {chain_misses_mark_units, 312}, {-1, 0}, 5, {-1, 0}, 4, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, {-1, 0}, 0, 1},
};
// End of reference cases pkkvjvhpst.
// clang-format on

// clang-format off
// Reference cases, generated: set hjmmnnwqyq, 26 cases. Do not edit by hand.
enum PlayOrderSoundBuffer : int8_t { play_order_sound_units, play_order_sound_defs, play_order_sound_shell, play_order_sound_voice, play_order_sound_knobs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayOrderSoundRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlayOrderSoundCase {
    const char* name{};
    PlayOrderSoundRef unit{};
    int32_t command{};
    PlayOrderSoundRef units_definition{};
    uint32_t defs_d0_sound_class{};
    uint32_t defs_d1_sound_class{};
    uint32_t defs_d2_sound_class{};
    PlayOrderSoundRef shell_voice_block{};
    uint8_t voice_voice{};
    int32_t knobs_override{};
    /// Index into play_order_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PlayOrderSoundCase play_order_sound_cases[] = {
    {"command 1", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 0, 1},
    {"command 2", {play_order_sound_units, 0}, 2, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 1, 1},
    {"command 5", {play_order_sound_units, 0}, 5, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 2, 1},
    {"command 6", {play_order_sound_units, 0}, 6, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 3, 1},
    {"command 7", {play_order_sound_units, 0}, 7, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 4, 1},
    {"command 14", {play_order_sound_units, 0}, 14, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 5, 1},
    {"command 15", {play_order_sound_units, 0}, 15, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 6, 1},
    {"command 0 with a voice", {play_order_sound_units, 0}, 0, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 7, 1},
    {"command 3 with a voice", {play_order_sound_units, 0}, 3, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 8, 1},
    {"command 4 with a voice", {play_order_sound_units, 0}, 4, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 9, 1},
    {"command 8 with a voice", {play_order_sound_units, 0}, 8, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 10, 1},
    {"command 13 with a voice", {play_order_sound_units, 0}, 13, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 11, 1},
    {"command 16 with a voice", {play_order_sound_units, 0}, 16, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 12, 1},
    {"command -1 with a voice", {play_order_sound_units, 0}, -1, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 13, 1},
    {"command 257 with a voice", {play_order_sound_units, 0}, 257, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 14, 1},
    {"no voice, attack", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 0u, -1, 15, 1},
    {"no voice, select", {play_order_sound_units, 0}, 15, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 0u, -1, 16, 1},
    {"override replaces the class", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 3u, 0u, 0u, {play_order_sound_voice, 0}, 1u, 4, 17, 1},
    {"override zero plays", {play_order_sound_units, 0}, 7, {play_order_sound_defs, 0}, 99u, 0u, 0u, {play_order_sound_voice, 0}, 1u, 0, 18, 1},
    {"class zero plays", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 0u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 19, 1},
    {"class negative plays nothing", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 4294967295u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 20, 0},
    {"class lowest negative plays nothing", {play_order_sound_units, 0}, 1, {play_order_sound_defs, 0}, 2147483648u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 20, 0},
    {"class highest positive plays", {play_order_sound_units, 0}, 14, {play_order_sound_defs, 0}, 2147483647u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 20, 1},
    {"class 0x8000 is not negative", {play_order_sound_units, 0}, 5, {play_order_sound_defs, 0}, 32768u, 0u, 0u, {play_order_sound_voice, 0}, 1u, -1, 21, 1},
    {"second definition", {play_order_sound_units, 0}, 6, {play_order_sound_defs, 676}, 0u, 11u, 0u, {play_order_sound_voice, 0}, 1u, -1, 22, 1},
    {"third definition", {play_order_sound_units, 0}, 15, {play_order_sound_defs, 1352}, 0u, 0u, 12u, {play_order_sound_voice, 0}, 1u, -1, 23, 1},
};
enum PlayOrderSoundCalled : uint8_t { play_order_sound_calls_play };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayOrderSoundCall {
    PlayOrderSoundCalled called{};
    uint8_t argument_count{};
    PlayOrderSoundRef arguments[4]{};
    PlayOrderSoundRef result{};
};
inline constexpr PlayOrderSoundCall play_order_sound_calls[] = {
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 3}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 4}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 0}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 0}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 2147483647}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 32768}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 11}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
    {play_order_sound_calls_play, 4, {{-1, 12}, {-3, 0}, {-1, 7}, {-1, 127}}, {-1, 0}},
};
// End of reference cases hjmmnnwqyq.
// clang-format on

// clang-format off
// Reference cases, generated: set thjshwjhkj, 108 cases. Do not edit by hand.
enum GradeFootprintOccupantsBuffer : int8_t { grade_footprint_occupants_game, grade_footprint_occupants_def, grade_footprint_occupants_move, grade_footprint_occupants_plots, grade_footprint_occupants_features, grade_footprint_occupants_units, grade_footprint_occupants_odefs, grade_footprint_occupants_result, grade_footprint_occupants_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GradeFootprintOccupantsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GradeFootprintOccupantsCase {
    const char* name{};
    GradeFootprintOccupantsRef def_pointer{};
    uint16_t excluded{};
    int32_t packed{};
    int32_t mode{};
    GradeFootprintOccupantsRef result_pointer{};
    GradeFootprintOccupantsRef game_units_begin{};
    GradeFootprintOccupantsRef game_units_end{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    GradeFootprintOccupantsRef game_features{};
    uint8_t game_sea_level{};
    GradeFootprintOccupantsRef game_plots{};
    int16_t def_footprint_x{};
    int16_t def_footprint_z{};
    GradeFootprintOccupantsRef def_movement{};
    int16_t def_max_water_depth{};
    int16_t def_min_water_depth{};
    int16_t def_bad_max_water_depth{};
    int16_t def_bad_min_water_depth{};
    uint8_t def_max_slope{};
    uint8_t def_max_water_slope{};
    uint8_t def_bmcode{};
    uint8_t move_m0_bad_slope{};
    uint8_t move_m0_bad_water_slope{};
    uint8_t move_m1_bad_slope{};
    uint8_t move_m1_bad_water_slope{};
    uint16_t plots_c0_ground_unit{};
    uint8_t plots_c0_high{};
    uint8_t plots_c0_low{};
    uint16_t plots_c0_feature{};
    uint8_t plots_c0_back_z{};
    uint8_t plots_c0_back_x{};
    uint16_t plots_c0_marks{};
    uint16_t plots_c1_ground_unit{};
    uint8_t plots_c1_high{};
    uint8_t plots_c1_low{};
    uint16_t plots_c1_feature{};
    uint8_t plots_c1_back_z{};
    uint8_t plots_c1_back_x{};
    uint16_t plots_c1_marks{};
    uint16_t plots_c2_ground_unit{};
    uint8_t plots_c2_high{};
    uint8_t plots_c2_low{};
    uint16_t plots_c2_feature{};
    uint8_t plots_c2_back_z{};
    uint8_t plots_c2_back_x{};
    uint16_t plots_c2_marks{};
    uint16_t plots_c4_ground_unit{};
    uint8_t plots_c4_high{};
    uint8_t plots_c4_low{};
    uint16_t plots_c4_feature{};
    uint8_t plots_c4_back_z{};
    uint8_t plots_c4_back_x{};
    uint16_t plots_c4_marks{};
    uint16_t plots_c5_ground_unit{};
    uint8_t plots_c5_high{};
    uint8_t plots_c5_low{};
    uint16_t plots_c5_feature{};
    uint8_t plots_c5_back_z{};
    uint8_t plots_c5_back_x{};
    uint16_t plots_c5_marks{};
    uint16_t plots_c6_ground_unit{};
    uint8_t plots_c6_high{};
    uint8_t plots_c6_low{};
    uint16_t plots_c6_feature{};
    uint8_t plots_c6_back_z{};
    uint8_t plots_c6_back_x{};
    uint16_t plots_c6_marks{};
    uint16_t plots_c8_ground_unit{};
    uint8_t plots_c8_high{};
    uint8_t plots_c8_low{};
    uint16_t plots_c8_feature{};
    uint8_t plots_c8_back_z{};
    uint8_t plots_c8_back_x{};
    uint16_t plots_c8_marks{};
    uint16_t plots_c9_ground_unit{};
    uint8_t plots_c9_high{};
    uint8_t plots_c9_low{};
    uint16_t plots_c9_feature{};
    uint8_t plots_c9_back_z{};
    uint8_t plots_c9_back_x{};
    uint16_t plots_c9_marks{};
    uint16_t plots_c10_ground_unit{};
    uint8_t plots_c10_high{};
    uint8_t plots_c10_low{};
    uint16_t plots_c10_feature{};
    uint8_t plots_c10_back_z{};
    uint8_t plots_c10_back_x{};
    uint16_t plots_c10_marks{};
    uint32_t features_f0_flags{};
    uint32_t features_f1_flags{};
    uint32_t features_f2_flags{};
    uint16_t units_u0_slot_index{};
    GradeFootprintOccupantsRef units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    GradeFootprintOccupantsRef units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    GradeFootprintOccupantsRef units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    GradeFootprintOccupantsRef units_u3_definition{};
    uint32_t units_u3_flags{};
    uint32_t odefs_d0_capability_flags{};
    uint32_t odefs_d1_capability_flags{};
    int32_t result_grade_before{};
    GradeFootprintOccupantsRef result_head1{};
    GradeFootprintOccupantsRef result_nil1{};
    uint8_t result_duplicates1{};
    uint32_t result_count1{};
    GradeFootprintOccupantsRef result_head2{};
    GradeFootprintOccupantsRef result_nil2{};
    uint8_t result_duplicates2{};
    uint32_t result_count2{};
    uint8_t nodes_nil_black{};
    uint8_t nodes_nil_end{};
    GradeFootprintOccupantsRef nodes_head1_left{};
    GradeFootprintOccupantsRef nodes_head1_root{};
    GradeFootprintOccupantsRef nodes_head1_right{};
    GradeFootprintOccupantsRef nodes_head2_left{};
    GradeFootprintOccupantsRef nodes_head2_root{};
    GradeFootprintOccupantsRef nodes_head2_right{};
    GradeFootprintOccupantsRef nodes_pre1_left{};
    GradeFootprintOccupantsRef nodes_pre1_parent{};
    GradeFootprintOccupantsRef nodes_pre1_right{};
    uint16_t nodes_pre1_key{};
    uint8_t nodes_pre1_black{};
    GradeFootprintOccupantsRef nodes_pre2_left{};
    GradeFootprintOccupantsRef nodes_pre2_parent{};
    GradeFootprintOccupantsRef nodes_pre2_right{};
    uint16_t nodes_pre2_key{};
    uint8_t nodes_pre2_black{};
    int32_t result{};
    /// Index into grade_footprint_occupants_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grade_footprint_occupants_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GradeFootprintOccupantsCase grade_footprint_occupants_cases[] = {
    {"off the map to the left, mode 1", {grade_footprint_occupants_def, 0}, 9u, 65535, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 0, 4, 0, 0},
    {"off the map to the left, mode 2", {grade_footprint_occupants_def, 0}, 9u, 65535, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 4, 1, 0, 0},
    {"off the map above, mode 1", {grade_footprint_occupants_def, 0}, 9u, -65535, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 5, 4, 0, 0},
    {"off the map above, mode 2", {grade_footprint_occupants_def, 0}, 9u, -65535, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 9, 1, 0, 0},
    {"off the map to the right, mode 1", {grade_footprint_occupants_def, 0}, 9u, 65539, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 10, 4, 0, 0},
    {"off the map by the footprint, mode 1", {grade_footprint_occupants_def, 0}, 9u, 65538, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 14, 4, 0, 0},
    {"off the map by the footprint rows", {grade_footprint_occupants_def, 0}, 9u, 131073, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 2, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 18, 4, 0, 0},
    {"last column that fits", {grade_footprint_occupants_def, 0}, 9u, 2, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 22, 1, 0, 0},
    {"off the map by the footprint, mode 2", {grade_footprint_occupants_def, 0}, 9u, 65538, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 23, 1, 0, 0},
    {"off the map with a pre-existing occupant, mode 0", {grade_footprint_occupants_def, 0}, 9u, 65535, 0, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 3u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 7u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 24, 9, 0, 1},
    {"no motion, mode 1", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 33, 4, 1, 0},
    {"no motion, mode 2", {grade_footprint_occupants_def, 0}, 9u, 65537, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 37, 4, 1, 0},
    {"mode 0 is not scanned", {grade_footprint_occupants_def, 0}, 9u, 65537, 0, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 41, 1, 1, 0},
    {"mode 2 is not scanned", {grade_footprint_occupants_def, 0}, 9u, 65537, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 42, 1, 1, 0},
    {"mode 3 is not scanned", {grade_footprint_occupants_def, 0}, 9u, 65537, 3, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 43, 1, 1, 0},
    {"flat road cell", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 44, 1, 1, 0},
    {"a blocking feature", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 45, 4, 1, 0},
    {"a feature that does not block", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 49, 1, 1, 0},
    {"a feature with other flag bits only", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 4294967263u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 50, 1, 1, 0},
    {"a feature index equal to the count", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 1u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 51, 4, 1, 0},
    {"a feature index below the count", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 2, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 1u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 32u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 55, 4, 1, 0},
    {"a feature index below the count that does not block", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 2, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 1u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 59, 1, 1, 0},
    {"a feature index with no features", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 0, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 60, 4, 1, 0},
    {"a feature word at the index limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65530u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 64, 4, 1, 0},
    {"a feature word below the index limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 2, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65529u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 68, 4, 1, 0},
    {"a feature word just below the continuation", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65533u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 72, 4, 1, 0},
    {"a continuation to a blocking anchor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 76, 4, 1, 0},
    {"a continuation to a feature that does not block", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 80, 1, 1, 0},
    {"a continuation to nothing", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 81, 1, 1, 0},
    {"a continuation to a feature word at the index limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65530u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 82, 1, 1, 0},
    {"a continuation back to the first cell", {grade_footprint_occupants_def, 0}, 9u, 65536, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 1u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 83, 4, 1, 0},
    {"a continuation to a continuation", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 87, 1, 1, 0},
    {"a continuation upward", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 1u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 88, 4, 1, 0},
    {"a continuation to an anchor index past the count that blocks", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 2u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 0u, 32u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 92, 4, 1, 0},
    {"a continuation to an anchor index past the count that does not block", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 2u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 96, 1, 1, 0},
    {"a continuation to an anchor index at the count that blocks", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 1u, 0u, 0u, 32768u, 0u, 20u, 20u, 65534u, 0u, 1u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 32u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 97, 4, 1, 0},
    {"low corner below the water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 14u, 14u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 101, 4, 1, 0},
    {"low corner on the water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 15u, 15u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 105, 1, 1, 0},
    {"high corner above the water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 5u, 5u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 22u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 106, 4, 1, 0},
    {"high corner on the water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 5u, 5u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 21u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 110, 1, 1, 0},
    {"dry slope over the limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 111, 4, 1, 0},
    {"dry slope on the limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 22u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 115, 1, 1, 0},
    {"underwater slope over the limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 10000, -10000, 9u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 13u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 116, 4, 1, 0},
    {"underwater slope on the limit", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 10000, -10000, 9u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 11u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 120, 1, 1, 0},
    {"high corner below the low corner", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -10000, 1u, 1u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 22u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 121, 1, 1, 0},
    {"a high sea level and a high cell", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 200u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -100, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 210u, 210u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 122, 1, 1, 0},
    {"a high sea level and a low cell", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 200u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 20, -100, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 190u, 190u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 0u, 200u, 200u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 123, 1, 1, 0},
    {"sea level zero", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 0u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 0u, 0u, 0u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 124, 1, 1, 0},
    {"dry: the class slope", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 5, -10, 10000, -10000, 10u, 2u, 1u, 3u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 24u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 125, 1, 1, 0},
    {"dry: below the class slope", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 5, -10, 10000, -10000, 10u, 2u, 1u, 3u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 126, 1, 1, 0},
    {"dry: no class", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -10000, 10u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 24u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 127, 1, 1, 0},
    {"dry: the second class, the first would drop", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 852}, 5, -10, 10000, -10000, 10u, 2u, 1u, 1u, 0u, 5u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 128, 1, 1, 0},
    {"dry: the second class drops", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 852}, 5, -10, 10000, -10000, 10u, 2u, 1u, 9u, 0u, 2u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 129, 1, 1, 0},
    {"dry: the first class of two", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 5, -10, 10000, -10000, 10u, 2u, 1u, 2u, 0u, 9u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 130, 1, 1, 0},
    {"dry: below the bad water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, -3, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 22u, 22u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 131, 1, 1, 0},
    {"dry: on the bad water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, -3, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 23u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 132, 1, 1, 0},
    {"dry: above the bad water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -3, 5u, 5u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 24u, 22u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 133, 1, 1, 0},
    {"dry: on the bad water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -3, 5u, 5u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 23u, 22u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 134, 1, 1, 0},
    {"water: the class slope", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 15, -10, 10000, -10000, 9u, 9u, 1u, 0u, 1u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 12u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 135, 1, 1, 0},
    {"water: on the class slope", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 15, -10, 10000, -10000, 9u, 9u, 1u, 0u, 2u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 12u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 136, 1, 1, 0},
    {"water: no class", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 10000, -10000, 9u, 9u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 12u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 137, 1, 1, 0},
    {"water: the second class, the first would drop", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 852}, 15, -10, 10000, -10000, 9u, 9u, 1u, 0u, 0u, 0u, 5u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 12u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 138, 1, 1, 0},
    {"water: below the bad water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 5, -10000, 9u, 9u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 14u, 14u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 139, 1, 1, 0},
    {"water: on the bad water floor", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 5, -10000, 9u, 9u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 15u, 15u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 140, 1, 1, 0},
    {"water: above the bad water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 10000, 2, 9u, 9u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 19u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 141, 1, 1, 0},
    {"water: on the bad water ceiling", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 15, -10, 10000, 2, 9u, 9u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 18u, 10u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 142, 1, 1, 0},
    {"no road drops 7 to 6", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 6, 143, 1, 1, 0},
    {"no road leaves 4 at 4", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {grade_footprint_occupants_move, 0}, 5, -10, 10000, -10000, 10u, 2u, 1u, 3u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 24u, 20u, 65535u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 4, 144, 1, 1, 0},
    {"a road mark among others", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32767u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 6, 145, 1, 1, 0},
    {"only the last of two cells has no road", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 6, 146, 1, 1, 0},
    {"the first of two cells has no road", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 6, 147, 1, 1, 0},
    {"an ordinary occupant", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 148, 17, 1, 1},
    {"a gate occupant on a gate cell", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 165, 17, 2, 1},
    {"a gate unit on a cell with no gate mark", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 182, 17, 3, 1},
    {"a gate mark with a unit that is no gate", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 199, 17, 4, 1},
    {"a gate unit on a cell with a low mark bit only", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32769u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 216, 17, 5, 1},
    {"a gate mark and the road mark gone", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 8192u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 6, 233, 17, 6, 1},
    {"the excluded slot is not recorded", {grade_footprint_occupants_def, 0}, 7u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 7u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 250, 1, 7, 0},
    {"a slot next to the excluded one is recorded", {grade_footprint_occupants_def, 0}, 7u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 8u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 251, 17, 7, 1},
    {"a unit that is not alive", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777215u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 268, 1, 8, 0},
    {"a unit with the alive bit among others", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 4294967295u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 269, 17, 8, 1},
    {"a unit that is only alive", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777215u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 286, 1, 9, 0},
    {"ground slot zero is nobody", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 287, 1, 9, 0},
    {"the last unit of the window", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 3u, {grade_footprint_occupants_odefs, 676}, 16777216u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 288, 17, 9, 1},
    {"a slot past the window", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 4u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 305, 1, 10, 0},
    {"two occupants, ordered", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 5u, {grade_footprint_occupants_odefs, 676}, 16777216u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 306, 29, 10, 2},
    {"two occupants, already ordered", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 5u, {grade_footprint_occupants_odefs, 676}, 16777216u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 335, 29, 12, 2},
    {"the same occupant twice, kept once", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 364, 17, 14, 1},
    {"the same occupant twice, kept twice", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 1u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 381, 29, 15, 2},
    {"two gate occupants, ordered", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 40960u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 5u, {grade_footprint_occupants_odefs, 676}, 16777216u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 410, 29, 17, 2},
    {"the same gate occupant twice, kept twice", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 1u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 439, 29, 19, 2},
    {"an occupant on an earlier cell stays when a later cell rejects", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 468, 20, 21, 1},
    {"an occupant on a cell that rejects is not recorded", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 488, 4, 22, 0},
    {"an occupant on a cell with a steep slope is not recorded", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -10, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 24u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 492, 4, 22, 0},
    {"the lists are emptied first", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 3u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 4u, 1u, 1u, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2080}, {grade_footprint_occupants_nodes, 2080}, {grade_footprint_occupants_nodes, 2080}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 9u, 1u, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 8u, 1u, 7, 496, 11, 22, 2},
    {"an old ordinary list is replaced", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 3u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 2064}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 9u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 507, 20, 24, 2},
    {"an old gate list is replaced", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 40960u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 2u, {grade_footprint_occupants_odefs, 0}, 16777216u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 1073741824u, 1073741824u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 5u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 2080}, {grade_footprint_occupants_nodes, 2080}, {grade_footprint_occupants_nodes, 2080}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 8u, 1u, 7, 527, 20, 26, 2},
    {"three occupants, sorted", {grade_footprint_occupants_def, 0}, 9u, 65536, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 3, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 32768u, 1u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 9u, {grade_footprint_occupants_odefs, 676}, 16777216u, 4u, {grade_footprint_occupants_odefs, 0}, 16777216u, 6u, {grade_footprint_occupants_odefs, 676}, 16777216u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 547, 29, 28, 2},
    {"a footprint of four cells", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 2, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 2u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 3u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 6u, {grade_footprint_occupants_odefs, 0}, 16777216u, 4u, {grade_footprint_occupants_odefs, 676}, 16777216u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 576, 29, 30, 2},
    {"the second row blocks", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 2, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 605, 4, 32, 0},
    {"the last cell of three rows blocks", {grade_footprint_occupants_def, 0}, 9u, 0, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 3, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 609, 4, 32, 0},
    {"a footprint with no width is not walked", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 0, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 613, 1, 32, 0},
    {"a footprint with no depth is not walked", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 0, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 614, 1, 32, 0},
    {"a footprint with no depth, not on the map", {grade_footprint_occupants_def, 0}, 9u, 65535, 2, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 0, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 615, 1, 32, 0},
    {"a negative footprint", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, -1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 616, 1, 32, 0},
    {"a cell past the footprint is not read", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 617, 1, 32, 0},
    {"a cell in the next row is not read", {grade_footprint_occupants_def, 0}, 9u, 65537, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 2, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 7, 618, 1, 32, 0},
    {"mode 1 with the cell at the origin", {grade_footprint_occupants_def, 0}, 9u, 0, 1, {grade_footprint_occupants_result, 0}, {grade_footprint_occupants_units, 0}, {grade_footprint_occupants_units, 936}, 4, 4, 1, {grade_footprint_occupants_features, 0}, 20u, {grade_footprint_occupants_plots, 0}, 1, 1, {-1, 0}, 5, -1, 10000, -10000, 2u, 2u, 1u, 0u, 0u, 0u, 0u, 0u, 20u, 20u, 0u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 0u, 20u, 20u, 65535u, 0u, 0u, 32768u, 32u, 0u, 0u, 1u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, {grade_footprint_occupants_odefs, 0}, 0u, 0u, {grade_footprint_occupants_odefs, 676}, 0u, 0u, 0u, 123, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, 0u, 0u, 1u, 1u, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 16}, {grade_footprint_occupants_nodes, 32}, {grade_footprint_occupants_nodes, 0}, {grade_footprint_occupants_nodes, 32}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, -1, 619, 4, 32, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GradeFootprintOccupantsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GradeFootprintOccupantsChange grade_footprint_occupants_changes[] = {
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 20, 0x00},
    {grade_footprint_occupants_nodes, 17, 0xcb},
    {grade_footprint_occupants_nodes, 20, 0x00},
    {grade_footprint_occupants_nodes, 21, 0xcb},
    {grade_footprint_occupants_nodes, 25, 0xcb},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x06},
    {grade_footprint_occupants_result, 0, 0x04},
    {grade_footprint_occupants_result, 0, 0x06},
    {grade_footprint_occupants_result, 0, 0x06},
    {grade_footprint_occupants_result, 0, 0x06},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 40, 0x01},
    {grade_footprint_occupants_nodes, 32, 0x40},
    {grade_footprint_occupants_nodes, 36, 0x40},
    {grade_footprint_occupants_nodes, 40, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x20},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x06},
    {grade_footprint_occupants_result, 40, 0x01},
    {grade_footprint_occupants_nodes, 32, 0x40},
    {grade_footprint_occupants_nodes, 36, 0x40},
    {grade_footprint_occupants_nodes, 40, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x20},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x08},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x03},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x02},
    {grade_footprint_occupants_nodes, 16, 0x50},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 64, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x05},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x02},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x02},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 72, 0x50},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x05},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x02},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 72, 0x50},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x02},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 40, 0x02},
    {grade_footprint_occupants_nodes, 32, 0x50},
    {grade_footprint_occupants_nodes, 36, 0x40},
    {grade_footprint_occupants_nodes, 40, 0x40},
    {grade_footprint_occupants_nodes, 64, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x20},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x05},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x02},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 40, 0x02},
    {grade_footprint_occupants_nodes, 32, 0x40},
    {grade_footprint_occupants_nodes, 36, 0x40},
    {grade_footprint_occupants_nodes, 40, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x20},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 72, 0x50},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x02},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x00},
    {grade_footprint_occupants_result, 40, 0x00},
    {grade_footprint_occupants_nodes, 17, 0xcb},
    {grade_footprint_occupants_nodes, 20, 0x00},
    {grade_footprint_occupants_nodes, 21, 0xcb},
    {grade_footprint_occupants_nodes, 25, 0xcb},
    {grade_footprint_occupants_nodes, 33, 0xcb},
    {grade_footprint_occupants_nodes, 36, 0x00},
    {grade_footprint_occupants_nodes, 37, 0xcb},
    {grade_footprint_occupants_nodes, 41, 0xcb},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x01},
    {grade_footprint_occupants_nodes, 16, 0x40},
    {grade_footprint_occupants_nodes, 17, 0xcb},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 21, 0xcb},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 25, 0xcb},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 40, 0x01},
    {grade_footprint_occupants_nodes, 32, 0x40},
    {grade_footprint_occupants_nodes, 33, 0xcb},
    {grade_footprint_occupants_nodes, 36, 0x40},
    {grade_footprint_occupants_nodes, 37, 0xcb},
    {grade_footprint_occupants_nodes, 40, 0x40},
    {grade_footprint_occupants_nodes, 41, 0xcb},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x20},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x02},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x02},
    {grade_footprint_occupants_nodes, 16, 0x50},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 64, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x06},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x04},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 20, 0x02},
    {grade_footprint_occupants_nodes, 16, 0x50},
    {grade_footprint_occupants_nodes, 20, 0x40},
    {grade_footprint_occupants_nodes, 24, 0x40},
    {grade_footprint_occupants_nodes, 64, 0x50},
    {grade_footprint_occupants_nodes, 65, 0xcb},
    {grade_footprint_occupants_nodes, 66, 0x01},
    {grade_footprint_occupants_nodes, 67, 0x38},
    {grade_footprint_occupants_nodes, 68, 0x10},
    {grade_footprint_occupants_nodes, 69, 0xcb},
    {grade_footprint_occupants_nodes, 70, 0x01},
    {grade_footprint_occupants_nodes, 71, 0x38},
    {grade_footprint_occupants_nodes, 73, 0xcb},
    {grade_footprint_occupants_nodes, 74, 0x01},
    {grade_footprint_occupants_nodes, 75, 0x38},
    {grade_footprint_occupants_nodes, 76, 0x06},
    {grade_footprint_occupants_nodes, 78, 0x01},
    {grade_footprint_occupants_nodes, 81, 0xcb},
    {grade_footprint_occupants_nodes, 82, 0x01},
    {grade_footprint_occupants_nodes, 83, 0x38},
    {grade_footprint_occupants_nodes, 84, 0x40},
    {grade_footprint_occupants_nodes, 85, 0xcb},
    {grade_footprint_occupants_nodes, 86, 0x01},
    {grade_footprint_occupants_nodes, 87, 0x38},
    {grade_footprint_occupants_nodes, 89, 0xcb},
    {grade_footprint_occupants_nodes, 90, 0x01},
    {grade_footprint_occupants_nodes, 91, 0x38},
    {grade_footprint_occupants_nodes, 92, 0x04},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0x07},
    {grade_footprint_occupants_result, 0, 0xff},
    {grade_footprint_occupants_result, 1, 0xff},
    {grade_footprint_occupants_result, 2, 0xff},
    {grade_footprint_occupants_result, 3, 0xff},
};
enum GradeFootprintOccupantsCalled : uint8_t { grade_footprint_occupants_calls_free, grade_footprint_occupants_calls_alloc };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GradeFootprintOccupantsCall {
    GradeFootprintOccupantsCalled called{};
    uint8_t argument_count{};
    GradeFootprintOccupantsRef arguments[1]{};
    GradeFootprintOccupantsRef result{};
};
inline constexpr GradeFootprintOccupantsCall grade_footprint_occupants_calls[] = {
    {grade_footprint_occupants_calls_free, 1, {{grade_footprint_occupants_nodes, 2064}}, {-1, 0}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_free, 1, {{grade_footprint_occupants_nodes, 2064}}, {-1, 0}},
    {grade_footprint_occupants_calls_free, 1, {{grade_footprint_occupants_nodes, 2080}}, {-1, 0}},
    {grade_footprint_occupants_calls_free, 1, {{grade_footprint_occupants_nodes, 2064}}, {-1, 0}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_free, 1, {{grade_footprint_occupants_nodes, 2080}}, {-1, 0}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 64}},
    {grade_footprint_occupants_calls_alloc, 1, {{-1, 16}}, {grade_footprint_occupants_nodes, 80}},
};
// End of reference cases thjshwjhkj.
// clang-format on

/// The byte a case's call left at `offset` of `buffer`, given the byte before it.
template <typename Row>
uint8_t byte_after(
    const Row* rows, uint32_t first, uint32_t count, int8_t buffer, uint32_t offset, uint8_t before
) {
    uint8_t value = before;
    for (uint32_t i = 0; i < count; ++i) {
        const Row& row = rows[first + i];
        if (row.buffer == buffer && row.offset == offset)
            value = row.value;
    }
    return value;
}

/// Writes every byte a case changed in `buffer` over `bytes`.
template <typename Row>
void apply_changes(
    uint8_t* bytes, std::size_t size, const Row* rows, uint32_t first, uint32_t count, int8_t buffer
) {
    for (uint32_t i = 0; i < count; ++i) {
        const Row& row = rows[first + i];
        if (row.buffer != buffer)
            continue;
        OA_CHECK(row.offset < size);
        if (row.offset < size)
            bytes[row.offset] = row.value;
    }
}

/// The index a reference names in an array whose elements are `stride` bytes.
/// A plain number zero names the first element, which stands for a null reference
/// where the case leaves it so.
template <typename Ref>
uint32_t element_of(const Ref& ref, int8_t buffer, std::size_t stride) {
    if (ref.buffer == -1) {
        OA_CHECK(ref.offset == 0);
        return 0;
    }
    OA_CHECK(ref.buffer == buffer);
    OA_CHECK(ref.offset % static_cast<int64_t>(stride) == 0);
    return static_cast<uint32_t>(ref.offset / static_cast<int64_t>(stride));
}

constexpr int k_alloc = 1;
constexpr int k_init = 2;
constexpr int k_fill = 3;
constexpr int k_free_squads = 4;
constexpr int k_release = 5;
constexpr int k_free_orders = 6;

struct Log {
    int n = 0;
    int kind[40]{};
    int64_t a[40]{};
};

Log* logp = nullptr;
KingdomsGame* log_game = nullptr;
bool picture_clears_token = false;

void remember(int kind, int64_t a) {
    OA_CHECK(logp->n < 40);
    if (logp->n >= 40)
        return;
    logp->kind[logp->n] = kind;
    logp->a[logp->n] = a;
    ++logp->n;
}

void on_alloc(void*, KingdomsPlayer& seat) {
    remember(k_alloc, seat.index);
}

oa_ref32 on_init(void*, KingdomsPlayer& seat) {
    remember(k_init, seat.index);
    return 44;
}

void on_fill(void*, uint8_t seat_index) {
    remember(k_fill, seat_index);
}

void on_free_squads(void*, KingdomsPlayer& seat) {
    remember(k_free_squads, &seat - log_game->players);
}

void on_release(void*, uint8_t seat_index) {
    remember(k_release, seat_index);
    if (picture_clears_token)
        log_game->players[0].squad_group = 0;
}

void on_free_orders(void*, oa_ref32 orders) {
    remember(k_free_orders, orders);
}

SeatGridHooks grid_hooks() {
    SeatGridHooks hooks{};
    hooks.alloc_squads = on_alloc;
    hooks.free_squads = on_free_squads;
    hooks.init_seat_orders = on_init;
    hooks.free_seat_orders = on_free_orders;
    hooks.fill_build_picture = on_fill;
    hooks.release_build_picture = on_release;
    return hooks;
}

KingdomsGame& fresh_game() {
    static KingdomsGame stored;
    stored = KingdomsGame{};
    return stored;
}

// clang-format off
// Reference cases, generated: set tqtnzpnwsk, 8 cases. Do not edit by hand.
enum SeatGridBuffer : int8_t { seat_grid_player, seat_grid_game, seat_grid_grid };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatGridRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeatGridCase {
    SeatGridRef player_ref{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_index{};
    uint32_t player_old_grid{};
    int32_t game_width{};
    int32_t game_height{};
    uint32_t game_tick{};
    SeatGridRef game_ref{};
    /// Index into seat_grid_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_grid_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SeatGridCase seat_grid_cases[] = {
    {{seat_grid_player, 0}, 1u, 1u, 0u, 0u, 7, 7, 2309737967u, {seat_grid_game, 0}, 0, 51, 0, 6},
    {{seat_grid_player, 0}, 1u, 2u, 1u, 22u, 8, 4, 0u, {seat_grid_game, 0}, 51, 44, 6, 6},
    {{seat_grid_player, 0}, 1u, 3u, 9u, 43u, 6, 10, 937u, {seat_grid_game, 0}, 95, 48, 12, 3},
    {{seat_grid_player, 0}, 0u, 3u, 2u, 33u, 2, 2, 511u, {seat_grid_game, 0}, 143, 44, 15, 6},
    {{seat_grid_player, 0}, 1u, 1u, 1u, 3u, 0, 8, 7u, {seat_grid_game, 0}, 187, 33, 21, 5},
    {{seat_grid_player, 0}, 1u, 3u, 2u, 0u, 9, 1, 313u, {seat_grid_game, 0}, 220, 28, 26, 2},
    {{seat_grid_player, 0}, 1u, 2u, 3u, 0u, 16, 16, 4294967295u, {seat_grid_game, 0}, 248, 99, 28, 5},
    {{seat_grid_player, 0}, 1u, 4u, 8u, 4u, 14, 2, 305419896u, {seat_grid_game, 0}, 347, 44, 33, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatGridChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SeatGridChange seat_grid_changes[] = {
    {seat_grid_player, 128, 0x09},
    {seat_grid_player, 129, 0x03},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x03},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x03},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x10},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0xef},
    {seat_grid_player, 153, 0xcd},
    {seat_grid_player, 154, 0xab},
    {seat_grid_player, 155, 0x89},
    {seat_grid_player, 156, 0xef},
    {seat_grid_player, 157, 0xcd},
    {seat_grid_player, 158, 0xab},
    {seat_grid_player, 159, 0x89},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
    {seat_grid_grid, 8, 0x00},
    {seat_grid_grid, 9, 0x00},
    {seat_grid_grid, 10, 0x00},
    {seat_grid_grid, 11, 0x00},
    {seat_grid_grid, 12, 0x00},
    {seat_grid_grid, 13, 0x00},
    {seat_grid_grid, 14, 0x00},
    {seat_grid_grid, 15, 0x00},
    {seat_grid_player, 128, 0x09},
    {seat_grid_player, 129, 0x03},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 136, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x04},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x02},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x08},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0x00},
    {seat_grid_player, 153, 0x00},
    {seat_grid_player, 154, 0x00},
    {seat_grid_player, 155, 0x00},
    {seat_grid_player, 156, 0x00},
    {seat_grid_player, 157, 0x00},
    {seat_grid_player, 158, 0x00},
    {seat_grid_player, 159, 0x00},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
    {seat_grid_player, 136, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x03},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x05},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x10},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0xa9},
    {seat_grid_player, 153, 0x03},
    {seat_grid_player, 154, 0x00},
    {seat_grid_player, 155, 0x00},
    {seat_grid_player, 156, 0xa9},
    {seat_grid_player, 157, 0x03},
    {seat_grid_player, 158, 0x00},
    {seat_grid_player, 159, 0x00},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
    {seat_grid_grid, 8, 0x00},
    {seat_grid_grid, 9, 0x00},
    {seat_grid_grid, 10, 0x00},
    {seat_grid_grid, 11, 0x00},
    {seat_grid_grid, 12, 0x00},
    {seat_grid_grid, 13, 0x00},
    {seat_grid_grid, 14, 0x00},
    {seat_grid_grid, 15, 0x00},
    {seat_grid_player, 128, 0x09},
    {seat_grid_player, 129, 0x03},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 136, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x01},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x01},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x08},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0xff},
    {seat_grid_player, 153, 0x01},
    {seat_grid_player, 154, 0x00},
    {seat_grid_player, 155, 0x00},
    {seat_grid_player, 156, 0xff},
    {seat_grid_player, 157, 0x01},
    {seat_grid_player, 158, 0x00},
    {seat_grid_player, 159, 0x00},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
    {seat_grid_player, 128, 0x09},
    {seat_grid_player, 129, 0x03},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 136, 0x00},
    {seat_grid_player, 140, 0x00},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x04},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x00},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0x07},
    {seat_grid_player, 153, 0x00},
    {seat_grid_player, 154, 0x00},
    {seat_grid_player, 155, 0x00},
    {seat_grid_player, 156, 0x07},
    {seat_grid_player, 157, 0x00},
    {seat_grid_player, 158, 0x00},
    {seat_grid_player, 159, 0x00},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_player, 140, 0x04},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x00},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x00},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0x39},
    {seat_grid_player, 153, 0x01},
    {seat_grid_player, 154, 0x00},
    {seat_grid_player, 155, 0x00},
    {seat_grid_player, 156, 0x39},
    {seat_grid_player, 157, 0x01},
    {seat_grid_player, 158, 0x00},
    {seat_grid_player, 159, 0x00},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_player, 128, 0x00},
    {seat_grid_player, 129, 0x00},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x08},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x08},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x40},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0xff},
    {seat_grid_player, 153, 0xff},
    {seat_grid_player, 154, 0xff},
    {seat_grid_player, 155, 0xff},
    {seat_grid_player, 156, 0xff},
    {seat_grid_player, 157, 0xff},
    {seat_grid_player, 158, 0xff},
    {seat_grid_player, 159, 0xff},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
    {seat_grid_grid, 8, 0x00},
    {seat_grid_grid, 9, 0x00},
    {seat_grid_grid, 10, 0x00},
    {seat_grid_grid, 11, 0x00},
    {seat_grid_grid, 12, 0x00},
    {seat_grid_grid, 13, 0x00},
    {seat_grid_grid, 14, 0x00},
    {seat_grid_grid, 15, 0x00},
    {seat_grid_grid, 16, 0x00},
    {seat_grid_grid, 17, 0x00},
    {seat_grid_grid, 18, 0x00},
    {seat_grid_grid, 19, 0x00},
    {seat_grid_grid, 20, 0x00},
    {seat_grid_grid, 21, 0x00},
    {seat_grid_grid, 22, 0x00},
    {seat_grid_grid, 23, 0x00},
    {seat_grid_grid, 24, 0x00},
    {seat_grid_grid, 25, 0x00},
    {seat_grid_grid, 26, 0x00},
    {seat_grid_grid, 27, 0x00},
    {seat_grid_grid, 28, 0x00},
    {seat_grid_grid, 29, 0x00},
    {seat_grid_grid, 30, 0x00},
    {seat_grid_grid, 31, 0x00},
    {seat_grid_grid, 32, 0x00},
    {seat_grid_grid, 33, 0x00},
    {seat_grid_grid, 34, 0x00},
    {seat_grid_grid, 35, 0x00},
    {seat_grid_grid, 36, 0x00},
    {seat_grid_grid, 37, 0x00},
    {seat_grid_grid, 38, 0x00},
    {seat_grid_grid, 39, 0x00},
    {seat_grid_grid, 40, 0x00},
    {seat_grid_grid, 41, 0x00},
    {seat_grid_grid, 42, 0x00},
    {seat_grid_grid, 43, 0x00},
    {seat_grid_grid, 44, 0x00},
    {seat_grid_grid, 45, 0x00},
    {seat_grid_grid, 46, 0x00},
    {seat_grid_grid, 47, 0x00},
    {seat_grid_grid, 48, 0x00},
    {seat_grid_grid, 49, 0x00},
    {seat_grid_grid, 50, 0x00},
    {seat_grid_grid, 51, 0x00},
    {seat_grid_grid, 52, 0x00},
    {seat_grid_grid, 53, 0x00},
    {seat_grid_grid, 54, 0x00},
    {seat_grid_grid, 55, 0x00},
    {seat_grid_grid, 56, 0x00},
    {seat_grid_grid, 57, 0x00},
    {seat_grid_grid, 58, 0x00},
    {seat_grid_grid, 59, 0x00},
    {seat_grid_grid, 60, 0x00},
    {seat_grid_grid, 61, 0x00},
    {seat_grid_grid, 62, 0x00},
    {seat_grid_grid, 63, 0x00},
    {seat_grid_player, 128, 0x09},
    {seat_grid_player, 129, 0x03},
    {seat_grid_player, 130, 0x00},
    {seat_grid_player, 131, 0x00},
    {seat_grid_player, 136, 0x00},
    {seat_grid_player, 137, 0xb2},
    {seat_grid_player, 138, 0x01},
    {seat_grid_player, 139, 0x38},
    {seat_grid_player, 140, 0x07},
    {seat_grid_player, 141, 0x00},
    {seat_grid_player, 142, 0x00},
    {seat_grid_player, 143, 0x00},
    {seat_grid_player, 144, 0x01},
    {seat_grid_player, 145, 0x00},
    {seat_grid_player, 146, 0x00},
    {seat_grid_player, 147, 0x00},
    {seat_grid_player, 148, 0x08},
    {seat_grid_player, 149, 0x00},
    {seat_grid_player, 150, 0x00},
    {seat_grid_player, 151, 0x00},
    {seat_grid_player, 152, 0x78},
    {seat_grid_player, 153, 0x56},
    {seat_grid_player, 154, 0x34},
    {seat_grid_player, 155, 0x12},
    {seat_grid_player, 156, 0x78},
    {seat_grid_player, 157, 0x56},
    {seat_grid_player, 158, 0x34},
    {seat_grid_player, 159, 0x12},
    {seat_grid_player, 160, 0x00},
    {seat_grid_player, 161, 0x00},
    {seat_grid_player, 162, 0x00},
    {seat_grid_player, 163, 0x00},
    {seat_grid_player, 164, 0x00},
    {seat_grid_player, 165, 0x00},
    {seat_grid_player, 166, 0x00},
    {seat_grid_player, 167, 0x00},
    {seat_grid_grid, 0, 0x00},
    {seat_grid_grid, 1, 0x00},
    {seat_grid_grid, 2, 0x00},
    {seat_grid_grid, 3, 0x00},
    {seat_grid_grid, 4, 0x00},
    {seat_grid_grid, 5, 0x00},
    {seat_grid_grid, 6, 0x00},
    {seat_grid_grid, 7, 0x00},
};
enum SeatGridCalled : uint8_t { seat_grid_calls_release, seat_grid_calls_allocate, seat_grid_calls_squads, seat_grid_calls_orders, seat_grid_calls_picture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatGridCall {
    SeatGridCalled called{};
    uint8_t argument_count{};
    SeatGridRef arguments[2]{};
    SeatGridRef result{};
};
inline constexpr SeatGridCall seat_grid_calls[] = {
    {seat_grid_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 16}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 777}},
    {seat_grid_calls_orders, 2, {{-1, 777}, {seat_grid_player, 0}}, {-1, 777}},
    {seat_grid_calls_picture, 1, {{-1, 0}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 22}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 8}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 777}},
    {seat_grid_calls_orders, 2, {{-1, 777}, {seat_grid_player, 0}}, {-1, 777}},
    {seat_grid_calls_picture, 1, {{-1, 1}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 43}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 16}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 33}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 8}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 777}},
    {seat_grid_calls_orders, 2, {{-1, 777}, {seat_grid_player, 0}}, {-1, 777}},
    {seat_grid_calls_picture, 1, {{-1, 2}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 3}}, {-1, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 777}},
    {seat_grid_calls_orders, 2, {{-1, 777}, {seat_grid_player, 0}}, {-1, 777}},
    {seat_grid_calls_picture, 1, {{-1, 1}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 64}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 0}},
    {seat_grid_calls_picture, 1, {{-1, 3}}, {-1, 0}},
    {seat_grid_calls_release, 1, {{-1, 4}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 8}}, {seat_grid_grid, 0}},
    {seat_grid_calls_squads, 1, {{seat_grid_player, 0}}, {-1, 0}},
    {seat_grid_calls_allocate, 1, {{-1, 423}}, {-1, 777}},
    {seat_grid_calls_orders, 2, {{-1, 777}, {seat_grid_player, 0}}, {-1, 777}},
    {seat_grid_calls_picture, 1, {{-1, 8}}, {-1, 0}},
};
// End of reference cases tqtnzpnwsk.
// clang-format on

struct GridSetup {
    KingdomsPlayer* seat{};
    KingdomsPlayer expected{};
    std::array<uint8_t, 72> grid{};
    std::array<uint8_t, 72> cleared{};
    std::span<const SeatGridCall> calls;

    SeatGridCall take(SeatGridCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static void squads(void* data, KingdomsPlayer& player) {
        auto& self = *static_cast<GridSetup*>(data);
        const auto call = self.take(seat_grid_calls_squads);
        OA_CHECK(call.arguments[0].buffer == seat_grid_player);
        OA_CHECK(&player == self.seat);
        OA_CHECK(self.grid == self.cleared);
        auto before_orders = self.expected;
        before_orders.squad_group = 0xa5a5a5a5u;
        OA_CHECK(std::memcmp(&player, &before_orders, sizeof player) == 0);
    }

    static oa_ref32 orders(void* data, KingdomsPlayer& player) {
        auto& self = *static_cast<GridSetup*>(data);
        OA_CHECK(&player == self.seat);
        const auto allocation = self.take(seat_grid_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == 423);
        if (!allocation.result.offset)
            return 0;
        const auto call = self.take(seat_grid_calls_orders);
        OA_CHECK(call.arguments[0].offset == allocation.result.offset);
        OA_CHECK(call.arguments[1].buffer == seat_grid_player);
        return static_cast<oa_ref32>(call.result.offset);
    }

    static void picture(void* data, uint8_t index) {
        auto& self = *static_cast<GridSetup*>(data);
        const auto call = self.take(seat_grid_calls_picture);
        OA_CHECK(index == call.arguments[0].offset);
        OA_CHECK(self.seat->squad_group == self.expected.squad_group);
    }
};

void check_grid_setup() {
    for (const auto& c : seat_grid_cases) {
        KingdomsGame& game = fresh_game();
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.sim_tick = c.game_tick;
        KingdomsPlayer seat;
        std::memset(&seat, 0xa5, sizeof seat);
        seat.occupied = c.player_occupied;
        seat.index = c.player_index;
        seat.status = c.player_status;
        seat.los_bytes = c.player_old_grid;
        GridSetup setup{};
        setup.seat = &seat;
        setup.expected = seat;
        setup.grid.fill(0xdd);
        setup.cleared = setup.grid;
        setup.calls = std::span{seat_grid_calls}.subspan(c.first_call, c.call_count);
        auto* bytes = reinterpret_cast<uint8_t*>(&setup.expected);
        for (const auto& change :
             std::span{seat_grid_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == seat_grid_player)
                bytes[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == seat_grid_grid);
                setup.cleared.at(change.offset) = change.value;
            }
        }
        const auto release = setup.take(seat_grid_calls_release);
        OA_CHECK(release.arguments[0].offset == seat.los_bytes);
        // Each match keeps its own array of sight slots, one per seat.
        if (setup.expected.los_bytes) {
            const auto allocation = setup.take(seat_grid_calls_allocate);
            OA_CHECK(allocation.result.buffer == seat_grid_grid);
            OA_CHECK(allocation.arguments[0].offset == setup.expected.los_size);
            setup.expected.los_bytes = c.player_index + 1u;
        }
        SeatGridHooks hooks{};
        hooks.context = &setup;
        hooks.alloc_squads = GridSetup::squads;
        hooks.init_seat_orders = GridSetup::orders;
        hooks.fill_build_picture = GridSetup::picture;
        const auto capacity = setup.expected.los_size;
        sim_init_seat_grids(seat, game, capacity ? setup.grid.data() : nullptr, capacity, hooks);
        OA_CHECK(setup.calls.empty());
        OA_CHECK(setup.grid == setup.cleared);
        OA_CHECK(std::memcmp(&seat, &setup.expected, sizeof seat) == 0);
    }
}

void check_names() {
    std::printf("not implemented %zu\n", seat_grids_not_implemented.size());
    OA_CHECK(seat_grids_not_implemented.empty());
}

void load_seat(
    KingdomsPlayer& seat,
    uint32_t group,
    uint32_t squads,
    uint32_t grid,
    uint32_t pitch,
    uint32_t rows,
    uint32_t size,
    uint32_t tick,
    uint16_t pos,
    uint8_t index,
    uint32_t floating
) {
    seat.squad_group = group;
    seat.squads = squads;
    seat.los_bytes = grid;
    seat.los_pitch = pitch;
    seat.los_rows = rows;
    seat.los_size = size;
    seat.schedule_tick = tick;
    seat.pos_a = pos;
    seat.index = index;
    seat.float_object = floating;
}

void check_free_cases() {
    std::printf("seat grids released\n");
    constexpr std::size_t players_offset = offsetof(KingdomsGame, players);
    static uint8_t expected[sizeof(KingdomsGame)];
    for (const FreeSeatGridsCase& c : free_seat_grids_cases) {
        std::printf("  %s\n", c.name);
        KingdomsGame& game = fresh_game();
        load_seat(
            game.players[0],
            c.game_s0_squad_group,
            c.game_s0_squads,
            c.game_s0_los_bytes,
            c.game_s0_los_pitch,
            c.game_s0_los_rows,
            c.game_s0_los_size,
            c.game_s0_schedule_tick,
            c.game_s0_pos_a,
            c.game_s0_index,
            c.game_s0_float_object
        );
        load_seat(
            game.players[1],
            c.game_s1_squad_group,
            c.game_s1_squads,
            c.game_s1_los_bytes,
            c.game_s1_los_pitch,
            c.game_s1_los_rows,
            c.game_s1_los_size,
            c.game_s1_schedule_tick,
            c.game_s1_pos_a,
            c.game_s1_index,
            c.game_s1_float_object
        );
        load_seat(
            game.players[2],
            c.game_s2_squad_group,
            c.game_s2_squads,
            c.game_s2_los_bytes,
            c.game_s2_los_pitch,
            c.game_s2_los_rows,
            c.game_s2_los_size,
            c.game_s2_schedule_tick,
            c.game_s2_pos_a,
            c.game_s2_index,
            c.game_s2_float_object
        );
        load_seat(
            game.players[10],
            c.game_s10_squad_group,
            c.game_s10_squads,
            c.game_s10_los_bytes,
            c.game_s10_los_pitch,
            c.game_s10_los_rows,
            c.game_s10_los_size,
            c.game_s10_schedule_tick,
            c.game_s10_pos_a,
            c.game_s10_index,
            c.game_s10_float_object
        );
        std::memcpy(expected, &game, sizeof game);
        apply_changes(
            expected,
            sizeof game,
            free_seat_grids_changes,
            c.first_change,
            c.change_count,
            free_seat_grids_game
        );
        Log log{};
        logp = &log;
        log_game = &game;
        picture_clears_token = c.knobs_picture_clears_token != 0;
        sim_free_seat_grids(game, grid_hooks());
        OA_CHECK(std::memcmp(&game, expected, sizeof game) == 0);

        int seen = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const FreeSeatGridsCall& call = free_seat_grids_calls[c.first_call + i];
            int kind = 0;
            int64_t value = 0;
            switch (call.called) {
            case free_seat_grids_calls_free:
                continue;
            case free_seat_grids_calls_free_squads:
                kind = k_free_squads;
                OA_CHECK(call.arguments[0].buffer == free_seat_grids_game);
                value = (call.arguments[0].offset - static_cast<int64_t>(players_offset)) /
                        static_cast<int64_t>(sizeof(KingdomsPlayer));
                break;
            case free_seat_grids_calls_release_build_picture:
                kind = k_release;
                value = call.arguments[0].offset;
                break;
            case free_seat_grids_calls_free_seat_orders:
                kind = k_free_orders;
                value = call.arguments[0].offset;
                break;
            }
            OA_CHECK(seen < log.n);
            if (seen < log.n) {
                OA_CHECK(log.kind[seen] == kind);
                OA_CHECK(log.a[seen] == value);
            }
            ++seen;
        }
        OA_CHECK(seen == log.n);
    }
    picture_clears_token = false;
}

void check_chain_cases() {
    std::printf("chain mark\n");
    for (const ChainMissesMarkCase& c : chain_misses_mark_cases) {
        std::printf("  %s\n", c.name);
        KingdomsUnit units[7]{};
        const std::size_t stride = sizeof(KingdomsUnit);
        units[0].carrier = element_of(c.units_u0_carrier, chain_misses_mark_units, stride);
        units[0].chain = element_of(c.units_u0_chain, chain_misses_mark_units, stride);
        units[1].chain_next = element_of(c.units_u1_chain_next, chain_misses_mark_units, stride);
        units[1].attach_piece = c.units_u1_attach_piece;
        units[2].chain_next = element_of(c.units_u2_chain_next, chain_misses_mark_units, stride);
        units[2].attach_piece = c.units_u2_attach_piece;
        units[3].chain_next = element_of(c.units_u3_chain_next, chain_misses_mark_units, stride);
        units[3].attach_piece = c.units_u3_attach_piece;
        units[4].chain_next = element_of(c.units_u4_chain_next, chain_misses_mark_units, stride);
        units[4].attach_piece = c.units_u4_attach_piece;
        units[5].chain_next = element_of(c.units_u5_chain_next, chain_misses_mark_units, stride);
        units[5].attach_piece = c.units_u5_attach_piece;
        units[6].chain_next = element_of(c.units_u6_chain_next, chain_misses_mark_units, stride);
        units[6].attach_piece = c.units_u6_attach_piece;
        OA_CHECK(sim_chain_misses_mark(units[0], c.mark, units) == c.result);
    }
}

struct Played {
    int n = 0;
    int32_t sound = 0;
    int32_t mode = 0;
    int32_t volume = 0;
    char name[16]{};
};

Played* played = nullptr;

void on_play(void*, int32_t sound_class, const char* name, int32_t mode, int32_t volume) {
    ++played->n;
    played->sound = sound_class;
    played->mode = mode;
    played->volume = volume;
    std::snprintf(played->name, sizeof played->name, "%s", name);
}

void check_sound_cases() {
    std::printf("order sound\n");
    for (const PlayOrderSoundCase& c : play_order_sound_cases) {
        std::printf("  %s\n", c.name);
        KingdomsUnitDef defs[3]{};
        defs[0].sound_class = c.defs_d0_sound_class;
        defs[1].sound_class = c.defs_d1_sound_class;
        defs[2].sound_class = c.defs_d2_sound_class;
        KingdomsUnit unit{};
        unit.def = element_of(c.units_definition, play_order_sound_defs, sizeof(KingdomsUnitDef));
        Played seen{};
        played = &seen;
        OrderSoundHooks hooks{};
        hooks.play_named_sound = on_play;
        sim_play_order_sound(unit, c.command, c.knobs_override, c.voice_voice, defs, hooks);
        OA_CHECK(static_cast<uint32_t>(seen.n) == c.call_count);
        if (c.call_count == 1 && seen.n == 1) {
            const PlayOrderSoundCall& call = play_order_sound_calls[c.first_call];
            OA_CHECK(call.argument_count == 4);
            OA_CHECK(seen.sound == call.arguments[0].offset);
            OA_CHECK(call.arguments[1].buffer == -3);
            OA_CHECK(seen.mode == call.arguments[2].offset);
            OA_CHECK(seen.volume == call.arguments[3].offset);
        }
    }
}

/// The cue names are text the reference cases cannot state. These follow the
/// order commands the game's cue table names.
void expect_play(int32_t command, int32_t voice, const char* name) {
    KingdomsUnitDef defs[1]{};
    defs[0].sound_class = 3;
    KingdomsUnit unit{};
    Played seen{};
    played = &seen;
    OrderSoundHooks hooks{};
    hooks.play_named_sound = on_play;
    sim_play_order_sound(unit, command, -1, voice, defs, hooks);
    OA_CHECK(seen.n == 1);
    OA_CHECK(std::strcmp(seen.name, name) == 0);
    OA_CHECK(seen.sound == 3);
    OA_CHECK(seen.mode == 7);
    OA_CHECK(seen.volume == 127);
}

void check_sound_names() {
    std::printf("cue names\n");
    expect_play(1, 1, "attack");
    expect_play(2, 1, "attack");
    expect_play(5, 1, "guard");
    expect_play(6, 1, "guard");
    expect_play(7, 1, "patrol");
    expect_play(14, 1, "move");
    expect_play(15, 1, "select");
    expect_play(0, 1, "default");
    expect_play(3, 1, "default");
    expect_play(4, 1, "default");
    expect_play(8, 1, "default");
    expect_play(13, 1, "default");
    expect_play(16, 1, "default");
    expect_play(1, 0, "default");
    expect_play(15, 0, "default");
}

struct GradeWorld {
    KingdomsUnitDef def{};
    MovementClass classes[2]{};
    MapPlot plots[16]{};
    KingdomsFeature features[3]{};
    /// One more than the span the routine is given: a unit that is alive, read past the
    /// window, would be recorded.
    KingdomsUnit units[5]{};
    KingdomsUnitDef occupant_defs[2]{};
    uint16_t ordinary[16]{};
    uint16_t gates[16]{};
    FootprintGrade result{};
    KingdomsGame* game = nullptr;
};

void set_plot(
    MapPlot& plot,
    uint16_t ground_unit,
    uint8_t high,
    uint8_t low,
    uint16_t feature,
    uint8_t back_z,
    uint8_t back_x,
    uint16_t marks
) {
    plot.ground_unit = ground_unit;
    plot.high_height = high;
    plot.low_height = low;
    plot.feature = feature;
    plot.back_z = back_z;
    plot.back_x = back_x;
    plot.marks = marks;
}

void set_unit(KingdomsUnit& unit, uint16_t slot_index, uint32_t definition, uint32_t flags) {
    unit.slot_index = slot_index;
    unit.def = definition;
    unit.flags = flags;
}

GradeWorld& grade_world() {
    static GradeWorld world;
    world = GradeWorld{};
    static KingdomsGame stored;
    stored = KingdomsGame{};
    world.game = &stored;
    world.result.occupants.slots = world.ordinary;
    world.result.occupants.capacity = 16;
    world.result.gate_occupants.slots = world.gates;
    world.result.gate_occupants.capacity = 16;
    set_unit(world.units[4], 63, 0, 0x01000000u);
    return world;
}

int32_t grade_in(GradeWorld& w, int32_t packed, int32_t mode, uint16_t excluded) {
    return map_grade_footprint_occupants(
        w.def,
        excluded,
        packed,
        mode,
        w.result,
        *w.game,
        w.plots,
        w.features,
        std::span<const KingdomsUnit>(w.units, 4),
        w.occupant_defs,
        w.classes
    );
}

void check_grade_cases() {
    std::printf("footprint grade\n");
    using Row = GradeFootprintOccupantsChange;
    for (const GradeFootprintOccupantsCase& c : grade_footprint_occupants_cases) {
        std::printf("  %s\n", c.name);
        GradeWorld& w = grade_world();
        KingdomsGame& game = *w.game;
        game.map_tiles_x = c.game_map_tiles_x;
        game.map_tiles_y = c.game_map_tiles_y;
        game.feature_def_count = c.game_feature_def_count;
        game.sea_level = c.game_sea_level;
        w.def.footprint_x = c.def_footprint_x;
        w.def.footprint_z = c.def_footprint_z;
        w.def.max_water_depth = c.def_max_water_depth;
        w.def.min_water_depth = c.def_min_water_depth;
        w.def.bad_max_water_depth = c.def_bad_max_water_depth;
        w.def.bad_min_water_depth = c.def_bad_min_water_depth;
        w.def.max_slope = c.def_max_slope;
        w.def.max_water_slope = c.def_max_water_slope;
        w.def.bmcode = c.def_bmcode;
        if (c.def_movement.buffer == -1) {
            OA_CHECK(c.def_movement.offset == 0);
            w.def.movement_class = 0;
        } else {
            w.def.movement_class =
                element_of(c.def_movement, grade_footprint_occupants_move, sizeof(MovementClass)) +
                1;
        }
        w.classes[0].bad_slope = c.move_m0_bad_slope;
        w.classes[0].bad_water_slope = c.move_m0_bad_water_slope;
        w.classes[1].bad_slope = c.move_m1_bad_slope;
        w.classes[1].bad_water_slope = c.move_m1_bad_water_slope;
        set_plot(
            w.plots[0],
            c.plots_c0_ground_unit,
            c.plots_c0_high,
            c.plots_c0_low,
            c.plots_c0_feature,
            c.plots_c0_back_z,
            c.plots_c0_back_x,
            c.plots_c0_marks
        );
        set_plot(
            w.plots[1],
            c.plots_c1_ground_unit,
            c.plots_c1_high,
            c.plots_c1_low,
            c.plots_c1_feature,
            c.plots_c1_back_z,
            c.plots_c1_back_x,
            c.plots_c1_marks
        );
        set_plot(
            w.plots[2],
            c.plots_c2_ground_unit,
            c.plots_c2_high,
            c.plots_c2_low,
            c.plots_c2_feature,
            c.plots_c2_back_z,
            c.plots_c2_back_x,
            c.plots_c2_marks
        );
        set_plot(
            w.plots[4],
            c.plots_c4_ground_unit,
            c.plots_c4_high,
            c.plots_c4_low,
            c.plots_c4_feature,
            c.plots_c4_back_z,
            c.plots_c4_back_x,
            c.plots_c4_marks
        );
        set_plot(
            w.plots[5],
            c.plots_c5_ground_unit,
            c.plots_c5_high,
            c.plots_c5_low,
            c.plots_c5_feature,
            c.plots_c5_back_z,
            c.plots_c5_back_x,
            c.plots_c5_marks
        );
        set_plot(
            w.plots[6],
            c.plots_c6_ground_unit,
            c.plots_c6_high,
            c.plots_c6_low,
            c.plots_c6_feature,
            c.plots_c6_back_z,
            c.plots_c6_back_x,
            c.plots_c6_marks
        );
        set_plot(
            w.plots[8],
            c.plots_c8_ground_unit,
            c.plots_c8_high,
            c.plots_c8_low,
            c.plots_c8_feature,
            c.plots_c8_back_z,
            c.plots_c8_back_x,
            c.plots_c8_marks
        );
        set_plot(
            w.plots[9],
            c.plots_c9_ground_unit,
            c.plots_c9_high,
            c.plots_c9_low,
            c.plots_c9_feature,
            c.plots_c9_back_z,
            c.plots_c9_back_x,
            c.plots_c9_marks
        );
        set_plot(
            w.plots[10],
            c.plots_c10_ground_unit,
            c.plots_c10_high,
            c.plots_c10_low,
            c.plots_c10_feature,
            c.plots_c10_back_z,
            c.plots_c10_back_x,
            c.plots_c10_marks
        );
        w.features[0].flags = c.features_f0_flags;
        w.features[1].flags = c.features_f1_flags;
        w.features[2].flags = c.features_f2_flags;
        const std::size_t def_stride = sizeof(KingdomsUnitDef);
        const int8_t defs_buffer = grade_footprint_occupants_odefs;
        set_unit(
            w.units[0],
            c.units_u0_slot_index,
            element_of(c.units_u0_definition, defs_buffer, def_stride),
            c.units_u0_flags
        );
        set_unit(
            w.units[1],
            c.units_u1_slot_index,
            element_of(c.units_u1_definition, defs_buffer, def_stride),
            c.units_u1_flags
        );
        set_unit(
            w.units[2],
            c.units_u2_slot_index,
            element_of(c.units_u2_definition, defs_buffer, def_stride),
            c.units_u2_flags
        );
        set_unit(
            w.units[3],
            c.units_u3_slot_index,
            element_of(c.units_u3_definition, defs_buffer, def_stride),
            c.units_u3_flags
        );
        w.occupant_defs[0].capability_flags = c.odefs_d0_capability_flags;
        w.occupant_defs[1].capability_flags = c.odefs_d1_capability_flags;
        w.result.grade = c.result_grade_before;
        w.result.occupants.allow_duplicates = c.result_duplicates1;
        w.result.occupants.count = static_cast<int32_t>(c.result_count1);
        w.result.gate_occupants.allow_duplicates = c.result_duplicates2;
        w.result.gate_occupants.count = static_cast<int32_t>(c.result_count2);

        const int32_t grade = grade_in(w, c.packed, c.mode, c.excluded);

        // What the program left in the grade word of its result record.
        uint8_t word[4];
        const int32_t before = c.result_grade_before;
        std::memcpy(word, &before, sizeof word);
        for (uint32_t k = 0; k < sizeof word; ++k)
            word[k] = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_result,
                k,
                word[k]
            );
        int32_t stored = 0;
        std::memcpy(&stored, word, sizeof stored);
        OA_CHECK(c.result == stored);
        OA_CHECK(grade == c.result);
        OA_CHECK(w.result.grade == c.result);

        // The program keeps its two lists as trees. A list holds the slots of the nodes
        // it asked for, in order; the list that grew is the one whose root moved.
        bool first_root_moved = false;
        bool second_root_moved = false;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const Row& row = grade_footprint_occupants_changes[c.first_change + i];
            OA_CHECK(
                row.buffer == grade_footprint_occupants_result ||
                row.buffer == grade_footprint_occupants_nodes
            );
            if (row.buffer != grade_footprint_occupants_nodes)
                continue;
            first_root_moved = first_root_moved || (row.offset >= 20 && row.offset < 24);
            second_root_moved = second_root_moved || (row.offset >= 36 && row.offset < 40);
        }
        uint16_t slots[16]{};
        int32_t slot_count = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const GradeFootprintOccupantsCall& call =
                grade_footprint_occupants_calls[c.first_call + i];
            if (call.called != grade_footprint_occupants_calls_alloc)
                continue;
            OA_CHECK(call.result.buffer == grade_footprint_occupants_nodes);
            const uint32_t node = static_cast<uint32_t>(call.result.offset);
            const uint32_t low = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_nodes,
                node + 12,
                0
            );
            const uint32_t high = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_nodes,
                node + 13,
                0
            );
            OA_CHECK(slot_count < 16);
            slots[slot_count++] = static_cast<uint16_t>(low | (high << 8));
        }
        OA_CHECK(slot_count == 0 || first_root_moved != second_root_moved);
        std::sort(slots, slots + slot_count);
        const int32_t want_ordinary = second_root_moved ? 0 : slot_count;
        const int32_t want_gate = second_root_moved ? slot_count : 0;
        OA_CHECK(w.result.occupants.count == want_ordinary);
        OA_CHECK(w.result.gate_occupants.count == want_gate);
        for (int32_t i = 0; i < want_ordinary && i < w.result.occupants.count; ++i)
            OA_CHECK(w.ordinary[i] == slots[i]);
        for (int32_t i = 0; i < want_gate && i < w.result.gate_occupants.count; ++i)
            OA_CHECK(w.gates[i] == slots[i]);
    }
}

void check_grade_lists() {
    std::printf("footprint occupant lists\n");
    GradeWorld& w = grade_world();
    w.game->map_tiles_x = 4;
    w.game->map_tiles_y = 4;
    w.game->sea_level = 20;
    w.game->feature_def_count = 1;
    w.def.bmcode = 1;
    w.def.footprint_x = 3;
    w.def.footprint_z = 1;
    w.def.max_water_depth = 5;
    w.def.min_water_depth = -1;
    w.def.bad_max_water_depth = 10000;
    w.def.bad_min_water_depth = -10000;
    w.def.max_slope = 2;
    w.def.max_water_slope = 2;
    for (MapPlot& plot : w.plots)
        set_plot(plot, 0, 20, 20, 0xffff, 0, 0, 0x8000);
    w.plots[4].ground_unit = 3;
    w.plots[5].ground_unit = 1;
    w.plots[6].ground_unit = 2;
    set_unit(w.units[1], 9, 0, 0x01000000u);
    set_unit(w.units[2], 4, 0, 0x01000000u);
    set_unit(w.units[3], 6, 0, 0x01000000u);
    OA_CHECK(grade_in(w, 0x00010000, 1, 77) == 7);
    OA_CHECK(w.result.occupants.count == 3);
    OA_CHECK(w.ordinary[0] == 4);
    OA_CHECK(w.ordinary[1] == 6);
    OA_CHECK(w.ordinary[2] == 9);

    w.result.occupants.capacity = 3;
    OA_CHECK(grade_in(w, 0x00010000, 1, 77) == 7);
    OA_CHECK(w.result.occupants.count == 3);
}

#ifndef _WIN32
KingdomsGame* abort_game = nullptr;
KingdomsUnit* abort_units = nullptr;
GradeWorld* abort_world = nullptr;
SeatGridHooks abort_hooks{};

void expect_abort(const char* expected, void (*call)()) {
    std::printf("  %s", expected);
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
    char text[160] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_init() {
    KingdomsPlayer seat{};
    abort_game->map_tiles_x = 4;
    abort_game->map_tiles_y = 4;
    uint8_t short_grid[7]{};
    sim_init_seat_grids(seat, *abort_game, short_grid, sizeof short_grid, abort_hooks);
}

void abort_free_squads() {
    SeatGridHooks hooks = abort_hooks;
    hooks.free_squads = nullptr;
    sim_free_seat_grids(*abort_game, hooks);
}

void abort_release_picture() {
    abort_game->players[3].squad_group = 5;
    SeatGridHooks hooks = abort_hooks;
    hooks.release_build_picture = nullptr;
    sim_free_seat_grids(*abort_game, hooks);
}

void abort_free_orders() {
    abort_game->players[3].squad_group = 5;
    SeatGridHooks hooks = abort_hooks;
    hooks.free_seat_orders = nullptr;
    sim_free_seat_grids(*abort_game, hooks);
}

void abort_chain_past() {
    KingdomsUnit unit{};
    unit.chain = 2;
    (void)sim_chain_misses_mark(unit, 1, std::span<const KingdomsUnit>(abort_units, 2));
}

void abort_sound_hook() {
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    def.sound_class = 1;
    sim_play_order_sound(
        unit, 1, -1, 1, std::span<const KingdomsUnitDef>(&def, 1), OrderSoundHooks{}
    );
}

void abort_sound_definition() {
    KingdomsUnit unit{};
    unit.def = 1;
    KingdomsUnitDef def{};
    sim_play_order_sound(
        unit, 1, -1, 1, std::span<const KingdomsUnitDef>(&def, 1), OrderSoundHooks{}
    );
}

void abort_plots_short() {
    (void)map_grade_footprint_occupants(
        abort_world->def,
        0,
        0x00010001,
        1,
        abort_world->result,
        *abort_world->game,
        std::span<const MapPlot>(abort_world->plots, 5),
        abort_world->features,
        abort_world->units,
        abort_world->occupant_defs,
        abort_world->classes
    );
}

void abort_anchor_before_the_map() {
    abort_world->plots[5].feature = 0xfffe;
    abort_world->plots[5].back_x = 6;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_features_short() {
    abort_world->game->feature_def_count = 5;
    abort_world->plots[5].feature = 2;
    (void)map_grade_footprint_occupants(
        abort_world->def,
        0,
        0x00010001,
        1,
        abort_world->result,
        *abort_world->game,
        abort_world->plots,
        std::span<const KingdomsFeature>(abort_world->features, 2),
        abort_world->units,
        abort_world->occupant_defs,
        abort_world->classes
    );
}

void abort_occupant_definition() {
    abort_world->plots[5].ground_unit = 2;
    abort_world->units[2].flags = 0x01000000u;
    abort_world->units[2].slot_index = 2;
    abort_world->units[2].def = 2;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_movement_class() {
    abort_world->def.movement_class = 3;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_occupants_full() {
    abort_world->result.occupants.capacity = 1;
    abort_world->def.footprint_x = 2;
    abort_world->plots[5].ground_unit = 1;
    abort_world->plots[6].ground_unit = 2;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    abort_world->units[2].flags = 0x01000000u;
    abort_world->units[2].slot_index = 2;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_occupants_none() {
    abort_world->result.occupants.slots = nullptr;
    abort_world->plots[5].ground_unit = 1;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_gates_full() {
    abort_world->result.gate_occupants.capacity = 0;
    abort_world->plots[5].ground_unit = 1;
    abort_world->plots[5].marks = 0x8000 | 0x2000;
    abort_world->occupant_defs[0].capability_flags = 0x40000000u;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

GradeWorld& armed_world() {
    GradeWorld& w = grade_world();
    w.game->map_tiles_x = 4;
    w.game->map_tiles_y = 4;
    w.game->sea_level = 20;
    w.game->feature_def_count = 1;
    w.def.bmcode = 1;
    w.def.footprint_x = 1;
    w.def.footprint_z = 1;
    w.def.max_water_depth = 5;
    w.def.min_water_depth = -1;
    w.def.bad_max_water_depth = 10000;
    w.def.bad_min_water_depth = -10000;
    w.def.max_slope = 2;
    w.def.max_water_slope = 2;
    for (MapPlot& plot : w.plots)
        set_plot(plot, 0, 20, 20, 0xffff, 0, 0, 0x8000);
    return w;
}

void check_aborts() {
    std::printf("ends\n");
    KingdomsGame& game = fresh_game();
    Log log{};
    logp = &log;
    log_game = &game;
    abort_game = &game;
    abort_hooks = grid_hooks();
    expect_abort("list full: line of sight grid\n", abort_init);
    expect_abort("missing call: free squads\n", abort_free_squads);
    expect_abort("missing call: release build picture\n", abort_release_picture);
    expect_abort("missing call: free seat orders\n", abort_free_orders);

    KingdomsUnit units[3]{};
    abort_units = units;
    expect_abort("bad index: carried units\n", abort_chain_past);
    expect_abort("missing call: play named sound\n", abort_sound_hook);
    expect_abort("bad index: unit definitions\n", abort_sound_definition);

    abort_world = &armed_world();
    expect_abort("bad index: map plots\n", abort_plots_short);
    abort_world = &armed_world();
    expect_abort("bad index: map plots\n", abort_anchor_before_the_map);
    abort_world = &armed_world();
    expect_abort("bad index: feature definitions\n", abort_features_short);
    abort_world = &armed_world();
    expect_abort("bad index: unit definitions\n", abort_occupant_definition);
    abort_world = &armed_world();
    expect_abort("bad index: movement classes\n", abort_movement_class);
    abort_world = &armed_world();
    expect_abort("list full: footprint occupants\n", abort_occupants_full);
    abort_world = &armed_world();
    expect_abort("list full: footprint occupants\n", abort_occupants_none);
    abort_world = &armed_world();
    expect_abort("list full: gate occupants\n", abort_gates_full);
}
#endif

} // namespace

int main() {
    check_names();
    check_grid_setup();
    check_free_cases();
    check_chain_cases();
    check_sound_cases();
    check_sound_names();
    check_grade_cases();
    check_grade_lists();
#ifndef _WIN32
    check_aborts();
#endif
    if (oa::test::failed_checks() == 0) {
        std::printf("seat grids ok\n");
    }
    return oa::test::check_exit_status();
}
