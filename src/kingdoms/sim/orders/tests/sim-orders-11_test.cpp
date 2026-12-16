// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL follow, landing, pickup, and the landing pad.
//
// Every case states what one routine did for one set of inputs: the result, the bytes it
// changed, the generator state it left, and each call it made, with the arguments it passed.
// The test builds those inputs, answers each call as the case says, and checks all of it.
// A new order, its queue, its release, the parked order, the issued order, the nearby
// builder, the script choice, and the pad chain run as the order queue's own routines.
// The orders and goals they leave are what the test checks for those calls.

#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"

#include "oa/test/check.hpp"

#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace orders = oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using map::CellPoint;
using orders::KingdomsOrder;
using orders::OrderChoiceHooks;
using orders::OrderChoiceView;
using orders::OrderPieceEnv;
using orders::OrderQueueEnv;
using orders::ScriptKind;
using oa::kingdoms::oa_ref32;

namespace {

/// A position a recorded call was given, with the call's row in its block and the argument it was.
struct PointRow {
    uint32_t call{};
    uint8_t argument{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

// clang-format off
// Reference cases, generated: set yxjssxsjmr, 35 cases. Do not edit by hand.
enum VtolFollowBuffer : int8_t { vtol_follow_unit, vtol_follow_order, vtol_follow_definition, vtol_follow_goal, vtol_follow_made, vtol_follow_game, vtol_follow_seat, vtol_follow_visit_seat, vtol_follow_visit_unit, vtol_follow_visited, vtol_follow_scriptbyte };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolFollowRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolFollowCase {
    const char* name{};
    VtolFollowRef unit_ref{};
    VtolFollowRef order_ref{};
    uint32_t events{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int32_t unit_altitude{};
    uint16_t unit_heading{};
    int16_t unit_footprint_x{};
    uint8_t unit_stage{};
    VtolFollowRef unit_motion{};
    uint32_t unit_flags{};
    VtolFollowRef unit_def_ref{};
    VtolFollowRef unit_seat_ref{};
    VtolFollowRef unit_carrier{};
    VtolFollowRef unit_chain{};
    uint32_t unit_script{};
    uint32_t unit_build_remaining{};
    uint32_t unit_occupy_follow{};
    uint32_t unit_dirty_bits{};
    uint16_t unit_slot_index{};
    VtolFollowRef unit_node_ref{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    VtolFollowRef order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_tail_a{};
    int16_t definition_footprint_x{};
    int16_t definition_footprint_z{};
    int32_t definition_extent_or_model{};
    int32_t definition_max_velocity{};
    int16_t definition_sight_distance{};
    uint16_t definition_transport_distance{};
    uint32_t definition_trait_flags{};
    uint32_t definition_capability_flags{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    uint8_t game_sea_level{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    uint32_t game_fx_mindspin{};
    uint32_t game_fx_transswirl{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint8_t seat_index{};
    uint8_t seat_allied0{};
    uint8_t seat_allied1{};
    uint8_t seat_units_live{};
    uint8_t visit_seat_index{};
    int32_t visit_unit_pos_x{};
    int32_t visit_unit_pos_y{};
    int32_t visit_unit_pos_z{};
    int32_t visit_unit_altitude{};
    uint16_t visit_unit_heading{};
    int16_t visit_unit_footprint_x{};
    uint8_t visit_unit_stage{};
    VtolFollowRef visit_unit_motion{};
    uint32_t visit_unit_flags{};
    VtolFollowRef visit_unit_def_ref{};
    VtolFollowRef visit_unit_seat_ref{};
    VtolFollowRef visit_unit_carrier{};
    VtolFollowRef visit_unit_chain{};
    uint32_t visit_unit_script{};
    uint32_t visit_unit_build_remaining{};
    uint32_t visit_unit_occupy_follow{};
    uint32_t visit_unit_dirty_bits{};
    uint16_t visit_unit_slot_index{};
    VtolFollowRef visit_unit_node_ref{};
    VtolFollowRef visited_unit_ptr{};
    uint8_t scriptbyte_kind{};
    VtolFollowRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into vtol_follow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_follow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolFollowCase vtol_follow_cases[] = {
    {"pull", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 50, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 2, false, 0, 0, 1, 0, 5},
    {"pull on the map limit", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 16777216, 0, 16777216, 50, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 2, false, 0, 1, 1, 5, 5},
    {"pull on the lower edge", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 12582912, 0, 12582912, 50, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 2, false, 0, 2, 1, 10, 5},
    {"step out", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 3, 5u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 9u, 2, true, 151263u, 3, 2, 15, 4},
    {"step out without the script", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 5u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 9u, 8, true, 151263u, 5, 0, 19, 5},
    {"stage above 127 is not the high stage", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 128u, {-1, 1}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 8u, 1, true, 1437098323u, 5, 2, 24, 7},
    {"first span, slot on the unit", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 0, false, 0, 7, 0, 31, 6},
    {"first span, slot off on z only", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 0, false, 0, 7, 1, 37, 6},
    {"first span, slot off on height only", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 0, false, 0, 8, 1, 43, 6},
    {"first span, far bit, draw of 4 is zero", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 134217728u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 9, 0, 49, 4},
    {"second span", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 0, false, 0, 9, 0, 53, 6},
    {"phase 0 without motion", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 7, false, 0, 9, 0, 59, 2},
    {"phase 0 without flight", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 7, false, 0, 9, 0, 61, 2},
    {"phase 0 starts flight", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 1792u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 1, false, 0, 9, 1, 63, 5},
    {"far bit cleared", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 134217728u, 1792u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 10u, 1, true, 168070u, 10, 2, 68, 5},
    {"phase 1 length below the floor", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 16777216, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 3u, 1, true, 807347327u, 12, 2, 73, 7},
    {"phase 1 unequal axes", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 47185920, 0, 30408704, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 1, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 11u, 1, true, 1847779995u, 14, 2, 80, 7},
    {"phase 1 negative high word", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 1892679680, 0, 1892679680, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 11u, 1, true, 96962003u, 16, 2, 87, 7},
    {"phase 1 offsets equal three times the high word", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 16777216, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 8u, 1, true, 1437098323u, 18, 2, 94, 7},
    {"phase 1 fast base", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 16777216, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 196609, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 8u, 1, true, 1437098323u, 20, 2, 101, 7},
    {"phase 1 third equals the floor", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 29360128, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 3u, 1, true, 1284843143u, 22, 2, 108, 7},
    {"phase 1 third equals the roll", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 45088768, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 31u, 1, true, 984370217u, 24, 2, 115, 7},
    {"phase 1 returns the last roll", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 52953088, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 1, true, 470211272u, 26, 2, 122, 7},
    {"phase 1 redraws then keeps the third", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 52953088, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 10u, 1, true, 407145426u, 28, 2, 129, 7},
    {"phase 1 redraws then takes the last roll", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 52953088, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 12u, 1, true, 1212330528u, 30, 2, 136, 7},
    {"phase 1 fast base returns another roll", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 52953088, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 196609, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 1, true, 1144108930u, 32, 2, 143, 7},
    {"phase 2 caller hold", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 1792u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 6, false, 0, 34, 1, 150, 2},
    {"phase 2 waits", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 35, 3, 152, 3},
    {"phase 2 empty visit", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 38, 3, 155, 5},
    {"phase 2 queues the visit", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 50331648u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_follow_visit_unit, 0}, 4u, {vtol_follow_game, 0}, 4u, 3, false, 0, 41, 1, 160, 9},
    {"phase 2 visit script missing", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 1u, 0u, 1u, 0u, 1u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 50331648u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_follow_visit_unit, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 42, 3, 169, 6},
    {"phase 2 visit not alive", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 2u, 0u, 1u, 0u, 1u, 1u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 33554432u, {vtol_follow_definition, 0}, {vtol_follow_visit_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_follow_visit_unit, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 45, 3, 175, 6},
    {"phase 2 visit build remains", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 2u, 0u, 1u, 0u, 1u, 1u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 50331648u, {vtol_follow_definition, 0}, {vtol_follow_visit_seat, 0}, {-1, 0}, {-1, 0}, 0u, 1065353216u, 0u, 0u, 1u, {-1, 0}, {vtol_follow_visit_unit, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 48, 3, 181, 6},
    {"phase 2 visit not a structure", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, 2u, 0u, 1u, 0u, 1u, 1u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {vtol_follow_visit_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_follow_visit_unit, 0}, 0u, {vtol_follow_game, 0}, 4u, 2, true, 67228u, 51, 3, 187, 6},
    {"phase 2 other state", {vtol_follow_unit, 0}, {vtol_follow_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_follow_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 448, 448, 0u, 50, 10u, 3u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0, 0, 0, 0u, 0, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u, {vtol_follow_game, 0}, 1u, 7, false, 0, 54, 0, 193, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolFollowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolFollowChange vtol_follow_changes[] = {
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 93, 0x08},
    {vtol_follow_order, 93, 0x08},
    {vtol_follow_order, 107, 0x00},
    {vtol_follow_order, 93, 0x00},
    {vtol_follow_order, 107, 0x00},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 10, 0x0b},
    {vtol_follow_order, 5, 0x01},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
    {vtol_follow_order, 5, 0x01},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
    {vtol_follow_order, 6, 0x01},
    {vtol_follow_order, 7, 0x07},
    {vtol_follow_order, 10, 0x17},
};
enum VtolFollowCalled : uint8_t { vtol_follow_calls_within_span, vtol_follow_calls_span_point, vtol_follow_calls_heading, vtol_follow_calls_alloc, vtol_follow_calls_goal_at_point, vtol_follow_calls_set_arrival, vtol_follow_calls_replace_goal, vtol_follow_calls_script, vtol_follow_calls_construct, vtol_follow_calls_queue, vtol_follow_calls_destroy, vtol_follow_calls_free, vtol_follow_calls_drop_pieces, vtol_follow_calls_release_formation, vtol_follow_calls_ensure_parked, vtol_follow_calls_begin_flight, vtol_follow_calls_weapons, vtol_follow_calls_pick, vtol_follow_calls_chosen, vtol_follow_calls_visit, vtol_follow_calls_choose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolFollowCall {
    VtolFollowCalled called{};
    uint8_t argument_count{};
    VtolFollowRef arguments[13]{};
    VtolFollowRef result{};
};
inline constexpr VtolFollowCall vtol_follow_calls[] = {
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_destroy, 1, {{vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 1}},
    {vtol_follow_calls_span_point, 4, {{-2, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 1}}, {-1, 3141552}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967294}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 1}},
    {vtol_follow_calls_span_point, 4, {{-2, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 1}}, {-1, 3141552}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967294}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 1}},
    {vtol_follow_calls_span_point, 4, {{-2, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 1}}, {-1, 3141552}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967294}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 1}},
    {vtol_follow_calls_span_point, 4, {{-2, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 1}}, {-1, 3141552}},
    {vtol_follow_calls_release_formation, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_drop_pieces, 2, {{vtol_follow_unit, 0}, {-1, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 1}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141488}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_ensure_parked, 2, {{vtol_follow_unit, 0}, {vtol_follow_order, 0}}, {-1, 0}},
    {vtol_follow_calls_begin_flight, 4, {{vtol_follow_unit, 0}, {vtol_follow_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_follow_calls_weapons, 2, {{vtol_follow_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_ensure_parked, 2, {{vtol_follow_unit, 0}, {vtol_follow_order, 0}}, {-1, 0}},
    {vtol_follow_calls_begin_flight, 4, {{vtol_follow_unit, 0}, {vtol_follow_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_follow_calls_weapons, 2, {{vtol_follow_unit, 0}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 4660}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 190}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 80}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 272}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 192}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 200}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 288}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_heading, 2, {{vtol_follow_unit, 104}, {vtol_follow_order, 34}}, {-1, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 54}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_goal_at_point, 3, {{vtol_follow_goal, 0}, {vtol_follow_order, 0}, {-2, 0}}, {vtol_follow_goal, 0}},
    {vtol_follow_calls_set_arrival, 2, {{vtol_follow_goal, 0}, {-1, 200}}, {-1, 0}},
    {vtol_follow_calls_replace_goal, 2, {{vtol_follow_order, 0}, {vtol_follow_goal, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_choose, 6, {{-2, 0}, {-1, 8}, {vtol_follow_unit, 0}, {vtol_follow_visit_unit, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_scriptbyte, 0}},
    {vtol_follow_calls_alloc, 1, {{-1, 114}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_construct, 13, {{vtol_follow_made, 0}, {-1, 4}, {vtol_follow_visit_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 10}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_made, 0}},
    {vtol_follow_calls_queue, 2, {{vtol_follow_unit, 0}, {vtol_follow_made, 0}}, {-1, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_visited, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_choose, 6, {{-2, 0}, {-1, 8}, {vtol_follow_unit, 0}, {vtol_follow_visit_unit, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_scriptbyte, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_visited, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_choose, 6, {{-2, 0}, {-1, 8}, {vtol_follow_unit, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_scriptbyte, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_visited, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_choose, 6, {{-2, 0}, {-1, 8}, {vtol_follow_unit, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_scriptbyte, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_visited, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {vtol_follow_calls_pick, 1, {{vtol_follow_unit, 0}}, {-1, 0}},
    {vtol_follow_calls_visit, 4, {{-2, 0}, {vtol_follow_unit, 104}, {-1, 655360}, {-2, 0}}, {-1, 0}},
    {vtol_follow_calls_choose, 6, {{-2, 0}, {-1, 8}, {vtol_follow_unit, 0}, {vtol_follow_unit, 0}, {-1, 0}, {-1, 0}}, {vtol_follow_scriptbyte, 0}},
    {vtol_follow_calls_free, 1, {{vtol_follow_visited, 0}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 1}, {-1, 3}}, {-1, 0}},
    {vtol_follow_calls_within_span, 3, {{vtol_follow_unit, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases yxjssxsjmr.
// clang-format on

// clang-format off
// Reference cases, generated: set yxgvzqtmjz, 34 cases. Do not edit by hand.
enum VtolLandingBuffer : int8_t { vtol_landing_unit, vtol_landing_order, vtol_landing_cargo, vtol_landing_definition, vtol_landing_cargo_def, vtol_landing_node, vtol_landing_goal, vtol_landing_made, vtol_landing_game, vtol_landing_seat, vtol_landing_candidate, vtol_landing_motion, vtol_landing_list };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolLandingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolLandingCase {
    const char* name{};
    VtolLandingRef unit_ref{};
    VtolLandingRef order_ref{};
    uint32_t events{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int32_t unit_altitude{};
    uint16_t unit_heading{};
    int16_t unit_footprint_x{};
    uint8_t unit_stage{};
    VtolLandingRef unit_motion{};
    uint32_t unit_flags{};
    VtolLandingRef unit_def_ref{};
    VtolLandingRef unit_seat_ref{};
    VtolLandingRef unit_carrier{};
    VtolLandingRef unit_chain{};
    uint32_t unit_script{};
    uint32_t unit_build_remaining{};
    uint32_t unit_occupy_follow{};
    uint32_t unit_dirty_bits{};
    uint16_t unit_slot_index{};
    VtolLandingRef unit_node_ref{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    VtolLandingRef order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_tail_a{};
    int32_t cargo_pos_x{};
    int32_t cargo_pos_y{};
    int32_t cargo_pos_z{};
    int32_t cargo_altitude{};
    uint16_t cargo_heading{};
    int16_t cargo_footprint_x{};
    uint8_t cargo_stage{};
    VtolLandingRef cargo_motion{};
    uint32_t cargo_flags{};
    VtolLandingRef cargo_def_ref{};
    VtolLandingRef cargo_seat_ref{};
    VtolLandingRef cargo_carrier{};
    VtolLandingRef cargo_chain{};
    uint32_t cargo_script{};
    uint32_t cargo_build_remaining{};
    uint32_t cargo_occupy_follow{};
    uint32_t cargo_dirty_bits{};
    uint16_t cargo_slot_index{};
    VtolLandingRef cargo_node_ref{};
    int16_t definition_footprint_x{};
    int16_t definition_footprint_z{};
    int32_t definition_extent_or_model{};
    int32_t definition_max_velocity{};
    int16_t definition_sight_distance{};
    uint16_t definition_transport_distance{};
    uint32_t definition_trait_flags{};
    uint32_t definition_capability_flags{};
    int16_t cargo_def_footprint_x{};
    int16_t cargo_def_footprint_z{};
    int32_t cargo_def_extent_or_model{};
    int32_t cargo_def_max_velocity{};
    int16_t cargo_def_sight_distance{};
    uint16_t cargo_def_transport_distance{};
    uint32_t cargo_def_trait_flags{};
    uint32_t cargo_def_capability_flags{};
    uint8_t node_kind{};
    VtolLandingRef node_target{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    uint8_t game_sea_level{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    uint32_t game_fx_mindspin{};
    uint32_t game_fx_transswirl{};
    uint32_t seat_occupied{};
    VtolLandingRef seat_units_begin{};
    VtolLandingRef seat_units_end{};
    int32_t candidate_pos_x{};
    int32_t candidate_pos_y{};
    int32_t candidate_pos_z{};
    int32_t candidate_altitude{};
    uint16_t candidate_heading{};
    int16_t candidate_footprint_x{};
    uint8_t candidate_stage{};
    VtolLandingRef candidate_motion{};
    uint32_t candidate_flags{};
    VtolLandingRef candidate_def_ref{};
    VtolLandingRef candidate_seat_ref{};
    VtolLandingRef candidate_carrier{};
    VtolLandingRef candidate_chain{};
    uint32_t candidate_script{};
    uint32_t candidate_build_remaining{};
    uint32_t candidate_occupy_follow{};
    uint32_t candidate_dirty_bits{};
    uint16_t candidate_slot_index{};
    VtolLandingRef candidate_node_ref{};
    int32_t motion_word{};
    VtolLandingRef list_unit_ptr{};
    VtolLandingRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into vtol_landing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_landing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolLandingCase vtol_landing_cases[] = {
    {"landing no target", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 0, 0, 0, 1},
    {"landing cargo is dead", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 0, 0, 1, 1},
    {"landing cargo is withheld", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16781312u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 0, 0, 2, 1},
    {"landing caller refuses", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 8u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 0, 0, 3, 1},
    {"landing cargo is under the sea", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 0, 0, 4, 1},
    {"landing pull", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 50, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, false, 0, 0, 1, 5, 5},
    {"landing cargo already aboard", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 5, false, 0, 1, 0, 10, 0},
    {"landing cargo aboard another", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_candidate, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 10, 0},
    {"landing cargo has no node", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 10, 1},
    {"landing node is another kind", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 9u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 11, 1},
    {"landing node names another transport", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_candidate, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 12, 1},
    {"landing cannot carry", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 13, 3},
    {"landing phase past the last", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 7, false, 0, 1, 0, 16, 2},
    {"landing phase 0 without motion", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 7, false, 0, 1, 0, 18, 2},
    {"landing phase 0 without flight", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 7, false, 0, 1, 0, 20, 2},
    {"landing phase 0 distance below 16", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 8u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 1, 0, 22, 2},
    {"landing phase 0 starts flight", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 1, false, 0, 1, 2, 24, 3},
    {"landing phase 1 steps out", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 3, 5u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 9u, 2, true, 151263u, 3, 2, 27, 6},
    {"landing phase 1 step out without the script", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 5u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 0u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 9u, 8, true, 151263u, 5, 0, 33, 7},
    {"landing phase 1 far, no candidate", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {vtol_landing_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 15794176, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, true, 16807u, 5, 3, 40, 9},
    {"landing phase 1 far, one candidate", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {vtol_landing_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 15794176, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_candidate, 0}, {vtol_landing_candidate, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 0, false, 0, 8, 0, 49, 11},
    {"landing phase 1 far, pickup script missing", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {vtol_landing_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 15794176, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 0u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_candidate, 0}, {vtol_landing_candidate, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, true, 16807u, 8, 3, 60, 14},
    {"landing phase 1 closes", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 51u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 1, false, 0, 11, 3, 74, 6},
    {"landing phase 1 distance equal is close", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 15728640, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 1, false, 0, 14, 3, 80, 6},
    {"landing phase 2 approaches spent", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 4, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {vtol_landing_motion, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 17, 0, 86, 2},
    {"landing phase 2 motion still moving", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 1, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {vtol_landing_motion, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, false, 0, 17, 3, 88, 2},
    {"landing phase 2 hover finished", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 15, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {vtol_landing_motion, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 1, false, 0, 20, 0, 90, 2},
    {"landing phase 2 first hover", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {vtol_landing_motion, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, false, 0, 20, 3, 92, 5},
    {"landing phase 2 later hover", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 3, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {vtol_landing_motion, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 2, false, 0, 23, 3, 97, 2},
    {"landing phase 3 cargo was taken", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_candidate, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 26, 0, 99, 0},
    {"landing phase 3 links the carry", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 5, false, 0, 26, 0, 99, 3},
    {"landing cargo top below waterline", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 3735551, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 131072, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 59u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 26, 0, 102, 1},
    {"landing cargo top at waterline", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 3735552, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 131072, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 59u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 8, false, 0, 26, 0, 103, 1},
    {"landing cargo top above waterline", {vtol_landing_unit, 0}, {vtol_landing_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {vtol_landing_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 13631488, 3735553, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_landing_cargo_def, 0}, {-1, 0}, {vtol_landing_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {vtol_landing_node, 0}, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 2, 2, 131072, 0, 10, 32u, 0u, 0u, 1u, {vtol_landing_unit, 0}, 448, 448, 59u, 50, 10u, 3u, 4u, 1u, {vtol_landing_unit, 0}, {vtol_landing_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_landing_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {vtol_landing_candidate, 0}, {vtol_landing_game, 0}, 1u, 5, false, 0, 26, 0, 104, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolLandingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolLandingChange vtol_landing_changes[] = {
    {vtol_landing_order, 7, 0x07},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_order, 6, 0x29},
    {vtol_landing_order, 7, 0x07},
    {vtol_landing_order, 10, 0x11},
    {vtol_landing_order, 6, 0x29},
    {vtol_landing_order, 7, 0x07},
    {vtol_landing_order, 10, 0x11},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_cargo, 208, 0x80},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_cargo, 208, 0x80},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x10},
    {vtol_landing_order, 78, 0x02},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_order, 82, 0x01},
    {vtol_landing_order, 6, 0x01},
    {vtol_landing_order, 10, 0x0b},
    {vtol_landing_order, 82, 0x04},
};
enum VtolLandingCalled : uint8_t { vtol_landing_calls_heading, vtol_landing_calls_alloc, vtol_landing_calls_goal_at_point, vtol_landing_calls_goal_seek, vtol_landing_calls_set_arrival, vtol_landing_calls_replace_goal, vtol_landing_calls_script, vtol_landing_calls_construct, vtol_landing_calls_queue, vtol_landing_calls_destroy, vtol_landing_calls_free, vtol_landing_calls_chat, vtol_landing_calls_can_carry, vtol_landing_calls_begin_flight, vtol_landing_calls_cob, vtol_landing_calls_effect, vtol_landing_calls_carry_link, vtol_landing_calls_vec_prepare, vtol_landing_calls_vec_bind, vtol_landing_calls_vec_push };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolLandingCall {
    VtolLandingCalled called{};
    uint8_t argument_count{};
    VtolLandingRef arguments[13]{};
    VtolLandingRef result{};
};
inline constexpr VtolLandingCall vtol_landing_calls[] = {
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_heading, 2, {{vtol_landing_unit, 104}, {-2, 0}}, {-1, 0}},
    {vtol_landing_calls_alloc, 1, {{-1, 54}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_goal_at_point, 3, {{vtol_landing_goal, 0}, {vtol_landing_order, 0}, {-2, 0}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_set_arrival, 2, {{vtol_landing_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_landing_calls_replace_goal, 2, {{vtol_landing_order, 0}, {vtol_landing_goal, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_begin_flight, 4, {{vtol_landing_unit, 0}, {vtol_landing_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_alloc, 1, {{-1, 114}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141500}},
    {vtol_landing_calls_construct, 13, {{vtol_landing_made, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_queue, 2, {{vtol_landing_unit, 0}, {vtol_landing_made, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_alloc, 1, {{-1, 114}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141500}},
    {vtol_landing_calls_construct, 13, {{vtol_landing_made, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_destroy, 1, {{vtol_landing_made, 0}}, {-1, 0}},
    {vtol_landing_calls_free, 1, {{vtol_landing_made, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_alloc, 1, {{-1, 54}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_goal_seek, 3, {{vtol_landing_goal, 0}, {vtol_landing_order, 0}, {vtol_landing_cargo, 0}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_set_arrival, 2, {{vtol_landing_goal, 0}, {-1, 31}}, {-1, 0}},
    {vtol_landing_calls_replace_goal, 2, {{vtol_landing_order, 0}, {vtol_landing_goal, 0}}, {-1, 0}},
    {vtol_landing_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_candidate, 0}}, {-1, 1}},
    {vtol_landing_calls_vec_push, 4, {{-2, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {vtol_landing_calls_alloc, 1, {{-1, 114}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141500}},
    {vtol_landing_calls_construct, 13, {{vtol_landing_made, 0}, {-2, 0}, {vtol_landing_candidate, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_queue, 2, {{vtol_landing_unit, 0}, {vtol_landing_made, 0}}, {-1, 0}},
    {vtol_landing_calls_free, 1, {{vtol_landing_list, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_candidate, 0}}, {-1, 1}},
    {vtol_landing_calls_vec_push, 4, {{-2, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {vtol_landing_calls_alloc, 1, {{-1, 114}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141500}},
    {vtol_landing_calls_construct, 13, {{vtol_landing_made, 0}, {-2, 0}, {vtol_landing_candidate, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_landing_made, 0}},
    {vtol_landing_calls_alloc, 1, {{-1, 54}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_goal_seek, 3, {{vtol_landing_goal, 0}, {vtol_landing_order, 0}, {vtol_landing_cargo, 0}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_set_arrival, 2, {{vtol_landing_goal, 0}, {-1, 31}}, {-1, 0}},
    {vtol_landing_calls_replace_goal, 2, {{vtol_landing_order, 0}, {vtol_landing_goal, 0}}, {-1, 0}},
    {vtol_landing_calls_free, 1, {{vtol_landing_list, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_alloc, 1, {{-1, 54}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_goal_at_point, 3, {{vtol_landing_goal, 0}, {vtol_landing_order, 0}, {-2, 0}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_set_arrival, 2, {{vtol_landing_goal, 0}, {-1, 16}}, {-1, 0}},
    {vtol_landing_calls_replace_goal, 2, {{vtol_landing_order, 0}, {vtol_landing_goal, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_alloc, 1, {{-1, 54}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_goal_at_point, 3, {{vtol_landing_goal, 0}, {vtol_landing_order, 0}, {-2, 0}}, {vtol_landing_goal, 0}},
    {vtol_landing_calls_set_arrival, 2, {{vtol_landing_goal, 0}, {-1, 16}}, {-1, 0}},
    {vtol_landing_calls_replace_goal, 2, {{vtol_landing_order, 0}, {vtol_landing_goal, 0}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_cob, 3, {{-3, 0}, {-1, 4}, {vtol_landing_cargo, 104}}, {-1, 0}},
    {vtol_landing_calls_effect, 2, {{vtol_landing_cargo, 104}, {-1, 3}}, {-1, 0}},
    {vtol_landing_calls_effect, 2, {{vtol_landing_unit, 104}, {-1, 4}}, {-1, 0}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141628}},
    {vtol_landing_calls_can_carry, 2, {{vtol_landing_unit, 0}, {vtol_landing_cargo, 0}}, {-1, 1}},
    {vtol_landing_calls_carry_link, 5, {{vtol_landing_cargo, 0}, {vtol_landing_unit, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_landing_calls_chat, 2, {{vtol_landing_unit, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases yxgvzqtmjz.
// clang-format on

// clang-format off
// Reference cases, generated: set mgzsqpmyyx, 31 cases. Do not edit by hand.
enum GroundPickupBuffer : int8_t { ground_pickup_unit, ground_pickup_order, ground_pickup_cargo, ground_pickup_definition, ground_pickup_cargo_def, ground_pickup_node, ground_pickup_goal, ground_pickup_made, ground_pickup_game, ground_pickup_seat, ground_pickup_candidate, ground_pickup_motion, ground_pickup_list };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundPickupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundPickupCase {
    const char* name{};
    GroundPickupRef unit_ref{};
    GroundPickupRef order_ref{};
    uint32_t events{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int32_t unit_altitude{};
    uint16_t unit_heading{};
    int16_t unit_footprint_x{};
    uint8_t unit_stage{};
    GroundPickupRef unit_motion{};
    uint32_t unit_flags{};
    GroundPickupRef unit_def_ref{};
    GroundPickupRef unit_seat_ref{};
    GroundPickupRef unit_carrier{};
    GroundPickupRef unit_chain{};
    uint32_t unit_script{};
    uint32_t unit_build_remaining{};
    uint32_t unit_occupy_follow{};
    uint32_t unit_dirty_bits{};
    uint16_t unit_slot_index{};
    GroundPickupRef unit_node_ref{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    GroundPickupRef order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_tail_a{};
    GroundPickupRef order_bound{};
    int32_t cargo_pos_x{};
    int32_t cargo_pos_y{};
    int32_t cargo_pos_z{};
    int32_t cargo_altitude{};
    uint16_t cargo_heading{};
    int16_t cargo_footprint_x{};
    uint8_t cargo_stage{};
    GroundPickupRef cargo_motion{};
    uint32_t cargo_flags{};
    GroundPickupRef cargo_def_ref{};
    GroundPickupRef cargo_seat_ref{};
    GroundPickupRef cargo_carrier{};
    GroundPickupRef cargo_chain{};
    uint32_t cargo_script{};
    uint32_t cargo_build_remaining{};
    uint32_t cargo_occupy_follow{};
    uint32_t cargo_dirty_bits{};
    uint16_t cargo_slot_index{};
    GroundPickupRef cargo_node_ref{};
    int16_t definition_footprint_x{};
    int16_t definition_footprint_z{};
    int32_t definition_extent_or_model{};
    int32_t definition_max_velocity{};
    int16_t definition_sight_distance{};
    uint16_t definition_transport_distance{};
    uint32_t definition_trait_flags{};
    uint32_t definition_capability_flags{};
    int16_t cargo_def_footprint_x{};
    int16_t cargo_def_footprint_z{};
    int32_t cargo_def_extent_or_model{};
    int32_t cargo_def_max_velocity{};
    int16_t cargo_def_sight_distance{};
    uint16_t cargo_def_transport_distance{};
    uint32_t cargo_def_trait_flags{};
    uint32_t cargo_def_capability_flags{};
    uint8_t node_kind{};
    GroundPickupRef node_target{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    uint8_t game_sea_level{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    uint32_t game_fx_mindspin{};
    uint32_t game_fx_transswirl{};
    uint32_t seat_occupied{};
    GroundPickupRef seat_units_begin{};
    GroundPickupRef seat_units_end{};
    int32_t candidate_pos_x{};
    int32_t candidate_pos_y{};
    int32_t candidate_pos_z{};
    int32_t candidate_altitude{};
    uint16_t candidate_heading{};
    int16_t candidate_footprint_x{};
    uint8_t candidate_stage{};
    GroundPickupRef candidate_motion{};
    uint32_t candidate_flags{};
    GroundPickupRef candidate_def_ref{};
    GroundPickupRef candidate_seat_ref{};
    GroundPickupRef candidate_carrier{};
    GroundPickupRef candidate_chain{};
    uint32_t candidate_script{};
    uint32_t candidate_build_remaining{};
    uint32_t candidate_occupy_follow{};
    uint32_t candidate_dirty_bits{};
    uint16_t candidate_slot_index{};
    GroundPickupRef candidate_node_ref{};
    int32_t motion_word{};
    GroundPickupRef list_unit_ptr{};
    GroundPickupRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into ground_pickup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_pickup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroundPickupCase ground_pickup_cases[] = {
    {"ship no target", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 0, 1},
    {"ship cargo is dead", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 0u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 1, 1},
    {"ship cargo is withheld", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16781312u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 2, 1},
    {"ship caller refuses", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 8u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 3, 1},
    {"ship cargo already aboard", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {ground_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 5, false, 0, 0, 0, 4, 0},
    {"ship cargo aboard another", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {ground_pickup_candidate, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 4, 0},
    {"ship cargo has no node", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 4, 1},
    {"ship node is another kind", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 9u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 5, 1},
    {"ship node names another transport", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_candidate, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 6, 1},
    {"ship cannot carry", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 7, 3},
    {"ship phase past the last", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 7, false, 0, 0, 0, 10, 2},
    {"ship start at distance 0", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 0u, 0u, 1536u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 12, 2},
    {"ship start at distance 50", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 50u, 0u, 1536u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 0, 0, 14, 2},
    {"ship start at distance 51", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 51u, 0u, 1536u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 1, false, 0, 0, 2, 16, 2},
    {"ship start at distance 65535", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 65535u, 0u, 1536u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 1, false, 0, 2, 2, 18, 2},
    {"ship phase 1 far, no candidate", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 15794176, 0, 17891328, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 4, 3, 20, 8},
    {"ship phase 1 far, one candidate", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 15794176, 0, 17891328, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_candidate, 0}, {ground_pickup_candidate, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 0, false, 0, 7, 0, 28, 11},
    {"ship phase 1 far, pickup script missing", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 15794176, 0, 17891328, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 0u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_candidate, 0}, {ground_pickup_candidate, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 7, 3, 39, 13},
    {"ship approach motion 0 event 0 speed 0", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 17891328, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 10, 0, 52, 2},
    {"ship approach motion 0 event 0 speed -1", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 17891328, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, -1, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 10, 2, 54, 5},
    {"ship approach motion 1 event 512 speed 0", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 512u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 17891328, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 12, 0, 59, 2},
    {"ship approach motion 1 event 512 speed 1", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 512u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 17891328, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 12, 3, 61, 8},
    {"ship approach motion 1 event 256 speed 0", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 256u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {ground_pickup_seat, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 17891328, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 15, 3, 69, 8},
    {"ship within reach 63", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 51u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 5, 2, 0, 0u, 0u, {ground_pickup_unit, 0}, 17760256, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 4u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 1, false, 0, 18, 5, 77, 3},
    {"ship within reach 64", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 51u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 5, 2, 0, 0u, 0u, {ground_pickup_unit, 0}, 17825792, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 4u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 1, false, 0, 23, 5, 80, 3},
    {"ship moving retry 9", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 9, 3, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 28, 4, 83, 2},
    {"ship moving retry 10", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 10, 3, 0, 0u, 0u, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 8, false, 0, 32, 0, 85, 2},
    {"ship phase 2 hover finished", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 15, 0, 0u, 0u, {ground_pickup_unit, 0}, 14221312, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 1, false, 0, 32, 0, 87, 2},
    {"ship phase 2 first hover", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 14221312, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 32, 3, 89, 5},
    {"ship phase 2 later hover", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 14, 0, 0u, 0u, {ground_pickup_unit, 0}, 14221312, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 2, false, 0, 35, 3, 94, 2},
    {"ship phase 3 links the carry", {ground_pickup_unit, 0}, {ground_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {ground_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, {ground_pickup_unit, 0}, 14221312, 0, 13631488, 0, 0u, 1, 0u, {ground_pickup_motion, 0}, 16777216u, {ground_pickup_cargo_def, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {ground_pickup_node, 0}, 2, 2, 0, 0, 10, 64u, 0u, 1536u, 2, 2, 1, 0, 10, 32u, 0u, 0u, 1u, {ground_pickup_unit, 0}, 448, 448, 0u, 50, 10u, 3u, 4u, 1u, {ground_pickup_unit, 0}, {ground_pickup_unit, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0, {ground_pickup_candidate, 0}, {ground_pickup_game, 0}, 1u, 5, false, 0, 38, 0, 96, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundPickupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GroundPickupChange ground_pickup_changes[] = {
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 6, 0x09},
    {ground_pickup_order, 7, 0x07},
    {ground_pickup_order, 10, 0x19},
    {ground_pickup_order, 6, 0x09},
    {ground_pickup_order, 7, 0x07},
    {ground_pickup_order, 10, 0x19},
    {ground_pickup_order, 6, 0x09},
    {ground_pickup_order, 10, 0x19},
    {ground_pickup_order, 6, 0x09},
    {ground_pickup_order, 7, 0x07},
    {ground_pickup_order, 10, 0x19},
    {ground_pickup_order, 6, 0x09},
    {ground_pickup_order, 7, 0x07},
    {ground_pickup_order, 10, 0x19},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 78, 0x00},
    {ground_pickup_order, 82, 0x00},
    {ground_pickup_cargo, 208, 0x84},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 78, 0x00},
    {ground_pickup_order, 82, 0x00},
    {ground_pickup_cargo, 208, 0x84},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x10},
    {ground_pickup_order, 78, 0x0a},
    {ground_pickup_order, 82, 0x00},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 82, 0x01},
    {ground_pickup_order, 6, 0x01},
    {ground_pickup_order, 10, 0x0b},
    {ground_pickup_order, 82, 0x0f},
};
enum GroundPickupCalled : uint8_t { ground_pickup_calls_heading, ground_pickup_calls_alloc, ground_pickup_calls_goal_at_point, ground_pickup_calls_goal_seek, ground_pickup_calls_set_arrival, ground_pickup_calls_replace_goal, ground_pickup_calls_script, ground_pickup_calls_construct, ground_pickup_calls_queue, ground_pickup_calls_destroy, ground_pickup_calls_free, ground_pickup_calls_chat, ground_pickup_calls_can_carry, ground_pickup_calls_begin_flight, ground_pickup_calls_cob, ground_pickup_calls_effect, ground_pickup_calls_carry_link, ground_pickup_calls_vec_prepare, ground_pickup_calls_vec_bind, ground_pickup_calls_vec_push, ground_pickup_calls_circle };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundPickupCall {
    GroundPickupCalled called{};
    uint8_t argument_count{};
    GroundPickupRef arguments[13]{};
    GroundPickupRef result{};
};
inline constexpr GroundPickupCall ground_pickup_calls[] = {
    {ground_pickup_calls_chat, 2, {{ground_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_pickup_calls_chat, 2, {{ground_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_pickup_calls_chat, 2, {{ground_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_pickup_calls_chat, 2, {{ground_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 0}},
    {ground_pickup_calls_chat, 2, {{ground_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 20}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_circle, 5, {{ground_pickup_goal, 0}, {ground_pickup_order, 0}, {-1, 15794176}, {-1, 17891328}, {-1, 48}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {ground_pickup_goal, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_candidate, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_push, 4, {{-2, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 114}}, {ground_pickup_made, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141520}},
    {ground_pickup_calls_construct, 13, {{ground_pickup_made, 0}, {-2, 0}, {ground_pickup_candidate, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_pickup_made, 0}},
    {ground_pickup_calls_queue, 2, {{ground_pickup_unit, 0}, {ground_pickup_made, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{ground_pickup_list, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_candidate, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_push, 4, {{-2, 0}, {-1, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 114}}, {ground_pickup_made, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141520}},
    {ground_pickup_calls_construct, 13, {{ground_pickup_made, 0}, {-2, 0}, {ground_pickup_candidate, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {ground_pickup_made, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 20}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_circle, 5, {{ground_pickup_goal, 0}, {ground_pickup_order, 0}, {-1, 15794176}, {-1, 17891328}, {-1, 48}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {ground_pickup_goal, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{ground_pickup_list, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 20}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_circle, 5, {{ground_pickup_goal, 0}, {ground_pickup_order, 0}, {-1, 17891328}, {-1, 13631488}, {-1, 48}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {ground_pickup_goal, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_vec_prepare, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_vec_bind, 3, {{-2, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_alloc, 1, {{-1, 20}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_circle, 5, {{ground_pickup_goal, 0}, {ground_pickup_order, 0}, {-1, 17891328}, {-1, 13631488}, {-1, 48}}, {ground_pickup_goal, 0}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {ground_pickup_goal, 0}}, {-1, 0}},
    {ground_pickup_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_replace_goal, 2, {{ground_pickup_order, 0}, {-1, 0}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_cob, 3, {{-3, 0}, {-1, 4}, {ground_pickup_cargo, 104}}, {-1, 0}},
    {ground_pickup_calls_effect, 2, {{ground_pickup_cargo, 104}, {-1, 3}}, {-1, 0}},
    {ground_pickup_calls_effect, 2, {{ground_pickup_unit, 104}, {-1, 4}}, {-1, 0}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141620}},
    {ground_pickup_calls_can_carry, 2, {{ground_pickup_unit, 0}, {ground_pickup_cargo, 0}}, {-1, 1}},
    {ground_pickup_calls_carry_link, 5, {{ground_pickup_cargo, 0}, {ground_pickup_unit, 0}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases mgzsqpmyyx.

// Reference cases, generated: set xpqgrxkhnh, 31 cases. Do not edit by hand.
enum VtolPickupBuffer : int8_t { vtol_pickup_unit, vtol_pickup_order, vtol_pickup_definition, vtol_pickup_cargo, vtol_pickup_child, vtol_pickup_child_def, vtol_pickup_goal, vtol_pickup_made, vtol_pickup_game, vtol_pickup_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VtolPickupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VtolPickupCase {
    const char* name{};
    VtolPickupRef unit_ref{};
    VtolPickupRef order_ref{};
    uint32_t events{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int32_t unit_altitude{};
    uint16_t unit_heading{};
    int16_t unit_footprint_x{};
    uint8_t unit_stage{};
    VtolPickupRef unit_motion{};
    uint32_t unit_flags{};
    VtolPickupRef unit_def_ref{};
    VtolPickupRef unit_seat_ref{};
    VtolPickupRef unit_carrier{};
    VtolPickupRef unit_chain{};
    uint32_t unit_script{};
    uint32_t unit_build_remaining{};
    uint32_t unit_occupy_follow{};
    uint32_t unit_dirty_bits{};
    uint16_t unit_slot_index{};
    VtolPickupRef unit_node_ref{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    VtolPickupRef order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_tail_a{};
    int16_t definition_footprint_x{};
    int16_t definition_footprint_z{};
    int32_t definition_extent_or_model{};
    int32_t definition_max_velocity{};
    int16_t definition_sight_distance{};
    uint16_t definition_transport_distance{};
    uint32_t definition_trait_flags{};
    uint32_t definition_capability_flags{};
    int32_t cargo_pos_x{};
    int32_t cargo_pos_y{};
    int32_t cargo_pos_z{};
    int32_t cargo_altitude{};
    uint16_t cargo_heading{};
    int16_t cargo_footprint_x{};
    uint8_t cargo_stage{};
    VtolPickupRef cargo_motion{};
    uint32_t cargo_flags{};
    VtolPickupRef cargo_def_ref{};
    VtolPickupRef cargo_seat_ref{};
    VtolPickupRef cargo_carrier{};
    VtolPickupRef cargo_chain{};
    uint32_t cargo_script{};
    uint32_t cargo_build_remaining{};
    uint32_t cargo_occupy_follow{};
    uint32_t cargo_dirty_bits{};
    uint16_t cargo_slot_index{};
    VtolPickupRef cargo_node_ref{};
    int32_t child_pos_x{};
    int32_t child_pos_y{};
    int32_t child_pos_z{};
    int32_t child_altitude{};
    uint16_t child_heading{};
    int16_t child_footprint_x{};
    uint8_t child_stage{};
    VtolPickupRef child_motion{};
    uint32_t child_flags{};
    VtolPickupRef child_def_ref{};
    VtolPickupRef child_seat_ref{};
    VtolPickupRef child_carrier{};
    VtolPickupRef child_chain{};
    uint32_t child_script{};
    uint32_t child_build_remaining{};
    uint32_t child_occupy_follow{};
    uint32_t child_dirty_bits{};
    uint16_t child_slot_index{};
    VtolPickupRef child_node_ref{};
    VtolPickupRef child_next0{};
    VtolPickupRef child_owner1{};
    VtolPickupRef child_next1{};
    VtolPickupRef child_owner2{};
    VtolPickupRef child_next2{};
    VtolPickupRef child_owner3{};
    VtolPickupRef child_next3{};
    VtolPickupRef child_owner4{};
    VtolPickupRef child_next4{};
    VtolPickupRef child_owner5{};
    VtolPickupRef child_next5{};
    VtolPickupRef child_owner6{};
    int16_t child_def_footprint_x{};
    int16_t child_def_footprint_z{};
    int32_t child_def_extent_or_model{};
    int32_t child_def_max_velocity{};
    int16_t child_def_sight_distance{};
    uint16_t child_def_transport_distance{};
    uint32_t child_def_trait_flags{};
    uint32_t child_def_capability_flags{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    uint8_t game_sea_level{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    uint32_t game_fx_mindspin{};
    uint32_t game_fx_transswirl{};
    int32_t motion_word{};
    VtolPickupRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into vtol_pickup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vtol_pickup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VtolPickupCase vtol_pickup_cases[] = {
    {"pickup pull", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 50, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 2, false, 0, 0, 1, 0, 5},
    {"pickup cannot transport", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 7, false, 0, 1, 0, 5, 0},
    {"pickup no chain", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 5, false, 0, 1, 0, 5, 0},
    {"pickup phase past the last", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 5u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 7, false, 0, 1, 0, 5, 0},
    {"pickup phase 0 without motion", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 7, false, 0, 1, 0, 5, 0},
    {"pickup phase 0 without flight", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 7, false, 0, 1, 0, 5, 0},
    {"pickup phase 0 starts flight", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 1}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 4, 2, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 1, false, 0, 1, 4, 5, 1},
    {"pickup phase 1 steps out", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 3, 5u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 9u, 2, true, 151263u, 5, 2, 6, 4},
    {"pickup phase 1 step out without the script", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 5u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 9u, 8, true, 151263u, 7, 0, 10, 5},
    {"pickup phase 1 chain is not alive", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 5, false, 0, 7, 0, 15, 1},
    {"pickup phase 1 cargo is dead", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, false, 0, 7, 2, 16, 1},
    {"pickup phase 1 cargo is withheld", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16781312u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, false, 0, 9, 2, 17, 1},
    {"pickup phase 1 far", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_pickup_cargo, 0}, 15794176, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 4u, 2, true, 67228u, 11, 3, 18, 5},
    {"pickup phase 1 closes", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 51u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 1, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 1, false, 0, 14, 3, 23, 5},
    {"pickup phase 2 no target", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, false, 0, 17, 2, 28, 0},
    {"pickup phase 2 cargo is dead", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, false, 0, 19, 2, 28, 0},
    {"pickup phase 2 wrong carrier", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, false, 0, 21, 2, 28, 0},
    {"pickup phase 2 hover spent", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 15, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 4, false, 0, 23, 1, 28, 1},
    {"pickup phase 2 first hover", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 2, false, 0, 24, 3, 29, 4},
    {"pickup phase 2 later hover", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 2, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 2, false, 0, 27, 3, 33, 1},
    {"pickup phase 2 second cells", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 1, false, 0, 30, 2, 34, 2},
    {"pickup phase 2 blocked", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 8, false, 0, 32, 0, 36, 3},
    {"pickup phase 3 approaches spent", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {-1, 0}, 13631488, 0, 13631488, 6, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 9, false, 0, 32, 0, 39, 0},
    {"pickup phase 3 waits", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {-1, 0}, 13631488, 0, 13631488, 2, 4, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 4, false, 0, 32, 4, 39, 0},
    {"pickup phase 4 flag 0x21", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 36, 2, 39, 4},
    {"pickup phase 4 flag 0x20", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777248u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 38, 2, 43, 4},
    {"pickup phase 4 not ready", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 40, 2, 47, 4},
    {"pickup phase 4 still carried", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 7, false, 0, 42, 0, 51, 2},
    {"pickup phase 4 six children", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_child, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_child_def, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_pickup_child, 312}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 624}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 936}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 1248}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 1560}, {vtol_pickup_unit, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 42, 2, 53, 4},
    {"pickup phase 4 seven children", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_child, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_child_def, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_pickup_child, 312}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 624}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 936}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 1248}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 1560}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 1872}, {vtol_pickup_unit, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 44, 2, 57, 4},
    {"pickup phase 4 four children", {vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {vtol_pickup_child, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {vtol_pickup_cargo, 0}, 13631488, 387, -807, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 2048u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {vtol_pickup_child_def, 0}, {-1, 0}, {vtol_pickup_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {vtol_pickup_child, 312}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 624}, {vtol_pickup_unit, 0}, {vtol_pickup_child, 936}, {vtol_pickup_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {vtol_pickup_game, 0}, 1u, 0, true, 282475249u, 46, 2, 61, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VtolPickupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VtolPickupChange vtol_pickup_changes[] = {
    {vtol_pickup_order, 7, 0x07},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 78, 0x00},
    {vtol_pickup_order, 82, 0x00},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 7, 0x07},
    {vtol_pickup_order, 10, 0x14},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 78, 0x02},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 5, 0x04},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 82, 0x01},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 82, 0x03},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 5, 0x01},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x14},
    {vtol_pickup_order, 82, 0x00},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
    {vtol_pickup_order, 6, 0x01},
    {vtol_pickup_order, 10, 0x0b},
};
enum VtolPickupCalled : uint8_t { vtol_pickup_calls_heading, vtol_pickup_calls_alloc, vtol_pickup_calls_goal_at_point, vtol_pickup_calls_set_arrival, vtol_pickup_calls_replace_goal, vtol_pickup_calls_script, vtol_pickup_calls_construct, vtol_pickup_calls_queue, vtol_pickup_calls_destroy, vtol_pickup_calls_free, vtol_pickup_calls_rebind, vtol_pickup_calls_cells, vtol_pickup_calls_cob, vtol_pickup_calls_effect, vtol_pickup_calls_chat, vtol_pickup_calls_send_position, vtol_pickup_calls_carry_link, vtol_pickup_calls_begin_flight, vtol_pickup_calls_issue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VtolPickupCall {
    VtolPickupCalled called{};
    uint8_t argument_count{};
    VtolPickupRef arguments[13]{};
    VtolPickupRef result{};
};
inline constexpr VtolPickupCall vtol_pickup_calls[] = {
    {vtol_pickup_calls_heading, 2, {{vtol_pickup_unit, 104}, {-2, 0}}, {-1, 0}},
    {vtol_pickup_calls_alloc, 1, {{-1, 54}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_goal_at_point, 3, {{vtol_pickup_goal, 0}, {vtol_pickup_order, 0}, {-2, 0}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_set_arrival, 2, {{vtol_pickup_goal, 0}, {-1, 128}}, {-1, 0}},
    {vtol_pickup_calls_replace_goal, 2, {{vtol_pickup_order, 0}, {vtol_pickup_goal, 0}}, {-1, 0}},
    {vtol_pickup_calls_begin_flight, 4, {{vtol_pickup_unit, 0}, {vtol_pickup_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_alloc, 1, {{-1, 114}}, {vtol_pickup_made, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {vtol_pickup_calls_construct, 13, {{vtol_pickup_made, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 96}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_pickup_made, 0}},
    {vtol_pickup_calls_queue, 2, {{vtol_pickup_unit, 0}, {vtol_pickup_made, 0}}, {-1, 0}},
    {vtol_pickup_calls_alloc, 1, {{-1, 114}}, {vtol_pickup_made, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141504}},
    {vtol_pickup_calls_construct, 13, {{vtol_pickup_made, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {vtol_pickup_made, 0}},
    {vtol_pickup_calls_destroy, 1, {{vtol_pickup_made, 0}}, {-1, 0}},
    {vtol_pickup_calls_free, 1, {{vtol_pickup_made, 0}}, {-1, 0}},
    {vtol_pickup_calls_rebind, 2, {{vtol_pickup_order, 18}, {vtol_pickup_cargo, 0}}, {-1, 0}},
    {vtol_pickup_calls_rebind, 2, {{vtol_pickup_order, 18}, {vtol_pickup_cargo, 0}}, {-1, 0}},
    {vtol_pickup_calls_rebind, 2, {{vtol_pickup_order, 18}, {vtol_pickup_cargo, 0}}, {-1, 0}},
    {vtol_pickup_calls_rebind, 2, {{vtol_pickup_order, 18}, {vtol_pickup_cargo, 0}}, {-1, 0}},
    {vtol_pickup_calls_alloc, 1, {{-1, 54}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_goal_at_point, 3, {{vtol_pickup_goal, 0}, {vtol_pickup_order, 0}, {vtol_pickup_order, 34}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_set_arrival, 2, {{vtol_pickup_goal, 0}, {-1, 4294967294}}, {-1, 0}},
    {vtol_pickup_calls_replace_goal, 2, {{vtol_pickup_order, 0}, {vtol_pickup_goal, 0}}, {-1, 0}},
    {vtol_pickup_calls_rebind, 2, {{vtol_pickup_order, 18}, {vtol_pickup_cargo, 0}}, {-1, 0}},
    {vtol_pickup_calls_alloc, 1, {{-1, 54}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_goal_at_point, 3, {{vtol_pickup_goal, 0}, {vtol_pickup_order, 0}, {-2, 0}}, {vtol_pickup_goal, 0}},
    {vtol_pickup_calls_set_arrival, 2, {{vtol_pickup_goal, 0}, {-1, 16}}, {-1, 0}},
    {vtol_pickup_calls_replace_goal, 2, {{vtol_pickup_order, 0}, {vtol_pickup_goal, 0}}, {-1, 0}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {vtol_pickup_calls_cob, 3, {{-3, 0}, {-1, 4}, {vtol_pickup_order, 34}}, {-1, 0}},
    {vtol_pickup_calls_effect, 2, {{vtol_pickup_order, 34}, {-1, 3}}, {-1, 0}},
    {vtol_pickup_calls_effect, 2, {{vtol_pickup_unit, 104}, {-1, 4}}, {-1, 0}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_cells, 5, {{vtol_pickup_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_chat, 2, {{vtol_pickup_unit, 0}, {-3, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 288}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 288}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {vtol_pickup_calls_send_position, 4, {{vtol_pickup_cargo, 0}, {-1, 13631488}, {-1, 387}, {-1, 4294966489}}, {-1, 0}},
    {vtol_pickup_calls_carry_link, 5, {{vtol_pickup_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {vtol_pickup_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141508}},
    {vtol_pickup_calls_issue, 11, {{-1, 3}, {-1, 1}, {vtol_pickup_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 208}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xpqgrxkhnh.

// Reference cases, generated: set hsppzhvvzm, 24 cases. Do not edit by hand.
enum GroundDropBuffer : int8_t { ground_drop_unit, ground_drop_order, ground_drop_definition, ground_drop_cargo, ground_drop_child, ground_drop_child_def, ground_drop_goal, ground_drop_made, ground_drop_game, ground_drop_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundDropRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundDropCase {
    const char* name{};
    GroundDropRef unit_ref{};
    GroundDropRef order_ref{};
    uint32_t events{};
    int32_t unit_pos_x{};
    int32_t unit_pos_y{};
    int32_t unit_pos_z{};
    int32_t unit_altitude{};
    uint16_t unit_heading{};
    int16_t unit_footprint_x{};
    uint8_t unit_stage{};
    GroundDropRef unit_motion{};
    uint32_t unit_flags{};
    GroundDropRef unit_def_ref{};
    GroundDropRef unit_seat_ref{};
    GroundDropRef unit_carrier{};
    GroundDropRef unit_chain{};
    uint32_t unit_script{};
    uint32_t unit_build_remaining{};
    uint32_t unit_occupy_follow{};
    uint32_t unit_dirty_bits{};
    uint16_t unit_slot_index{};
    GroundDropRef unit_node_ref{};
    uint8_t order_kind{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    GroundDropRef order_target{};
    int32_t order_pos_x{};
    int32_t order_pos_y{};
    int32_t order_pos_z{};
    int32_t order_count{};
    int32_t order_extra{};
    int32_t order_limit{};
    uint32_t order_marks{};
    uint32_t order_tail_a{};
    int16_t definition_footprint_x{};
    int16_t definition_footprint_z{};
    int32_t definition_extent_or_model{};
    int32_t definition_max_velocity{};
    int16_t definition_sight_distance{};
    uint16_t definition_transport_distance{};
    uint32_t definition_trait_flags{};
    uint32_t definition_capability_flags{};
    int32_t cargo_pos_x{};
    int32_t cargo_pos_y{};
    int32_t cargo_pos_z{};
    int32_t cargo_altitude{};
    uint16_t cargo_heading{};
    int16_t cargo_footprint_x{};
    uint8_t cargo_stage{};
    GroundDropRef cargo_motion{};
    uint32_t cargo_flags{};
    GroundDropRef cargo_def_ref{};
    GroundDropRef cargo_seat_ref{};
    GroundDropRef cargo_carrier{};
    GroundDropRef cargo_chain{};
    uint32_t cargo_script{};
    uint32_t cargo_build_remaining{};
    uint32_t cargo_occupy_follow{};
    uint32_t cargo_dirty_bits{};
    uint16_t cargo_slot_index{};
    GroundDropRef cargo_node_ref{};
    int32_t child_pos_x{};
    int32_t child_pos_y{};
    int32_t child_pos_z{};
    int32_t child_altitude{};
    uint16_t child_heading{};
    int16_t child_footprint_x{};
    uint8_t child_stage{};
    GroundDropRef child_motion{};
    uint32_t child_flags{};
    GroundDropRef child_def_ref{};
    GroundDropRef child_seat_ref{};
    GroundDropRef child_carrier{};
    GroundDropRef child_chain{};
    uint32_t child_script{};
    uint32_t child_build_remaining{};
    uint32_t child_occupy_follow{};
    uint32_t child_dirty_bits{};
    uint16_t child_slot_index{};
    GroundDropRef child_node_ref{};
    GroundDropRef child_next0{};
    GroundDropRef child_owner1{};
    GroundDropRef child_next1{};
    GroundDropRef child_owner2{};
    GroundDropRef child_next2{};
    GroundDropRef child_owner3{};
    GroundDropRef child_next3{};
    GroundDropRef child_owner4{};
    GroundDropRef child_next4{};
    GroundDropRef child_owner5{};
    GroundDropRef child_next5{};
    GroundDropRef child_owner6{};
    int16_t child_def_footprint_x{};
    int16_t child_def_footprint_z{};
    int32_t child_def_extent_or_model{};
    int32_t child_def_max_velocity{};
    int16_t child_def_sight_distance{};
    uint16_t child_def_transport_distance{};
    uint32_t child_def_trait_flags{};
    uint32_t child_def_capability_flags{};
    int32_t game_screen_div_x{};
    int32_t game_screen_div_y{};
    uint8_t game_sea_level{};
    int32_t game_altitude_limit{};
    uint32_t game_sim_tick{};
    uint32_t game_fx_mindspin{};
    uint32_t game_fx_transswirl{};
    int32_t motion_word{};
    GroundDropRef game_pointer{};
    uint32_t random_state{};
    int32_t result{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into ground_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroundDropCase ground_drop_cases[] = {
    {"ground cannot transport", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"ground phase past the last", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 5u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"ground phase 0 reset counters", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 1, false, 0, 0, 0, 0, 0},
    {"ground phase 1 chain is not alive", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 5, false, 0, 0, 0, 0, 1},
    {"ground phase 1 cargo is dead", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, false, 0, 0, 2, 1, 1},
    {"ground phase 1 cargo is withheld", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16781312u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, false, 0, 2, 2, 2, 1},
    {"ground phase 1 far", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_drop_cargo, 0}, 15794176, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 4u, 8, false, 0, 4, 0, 3, 1},
    {"ground phase 1 closes", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 51u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 1u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 1, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 1, false, 0, 4, 3, 4, 1},
    {"ground phase 2 no target", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {-1, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, false, 0, 7, 2, 5, 0},
    {"ground phase 2 cargo is dead", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, false, 0, 9, 2, 5, 0},
    {"ground phase 2 wrong carrier", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, false, 0, 11, 2, 5, 0},
    {"ground phase 2 hover spent", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 15, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 4, false, 0, 13, 1, 5, 1},
    {"ground phase 2 first hover", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 2, false, 0, 14, 3, 6, 4},
    {"ground phase 2 later hover", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 2, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 2, false, 0, 17, 3, 10, 1},
    {"ground phase 2 second cells", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 1, false, 0, 20, 2, 11, 2},
    {"ground phase 2 blocked", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 2u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 8, false, 0, 22, 0, 13, 3},
    {"ground phase 3 approaches spent", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {-1, 0}, 13631488, 0, 13631488, 6, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 9, false, 0, 22, 0, 16, 0},
    {"ground phase 3 waits", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 3u, 0u, {-1, 0}, 13631488, 0, 13631488, 2, 4, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 4, false, 0, 22, 4, 16, 0},
    {"ground phase 4 flag 0x21", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, true, 282475249u, 26, 2, 16, 4},
    {"ground phase 4 flag 0x20", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777248u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, true, 282475249u, 28, 2, 20, 4},
    {"ground phase 4 not ready", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, true, 282475249u, 30, 2, 24, 4},
    {"ground phase 4 still carried", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_cargo, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 0u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 7, false, 0, 32, 0, 28, 2},
    {"ground phase 4 six children", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_child, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_child_def, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {ground_drop_child, 312}, {ground_drop_unit, 0}, {ground_drop_child, 624}, {ground_drop_unit, 0}, {ground_drop_child, 936}, {ground_drop_unit, 0}, {ground_drop_child, 1248}, {ground_drop_unit, 0}, {ground_drop_child, 1560}, {ground_drop_unit, 0}, {-1, 0}, {-1, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, true, 282475249u, 32, 2, 30, 4},
    {"ground phase 4 seven children", {ground_drop_unit, 0}, {ground_drop_order, 0}, 0u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777249u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {ground_drop_child, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 1u, 4u, 0u, {ground_drop_cargo, 0}, 13631488, 0, 13631488, 0, 0, 0, 0u, 0u, 2, 2, 0, 0, 10, 32u, 0u, 1536u, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_definition, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 13631488, 0, 13631488, 0, 0u, 1, 0u, {-1, 0}, 16777216u, {ground_drop_child_def, 0}, {-1, 0}, {ground_drop_unit, 0}, {-1, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, {ground_drop_child, 312}, {ground_drop_unit, 0}, {ground_drop_child, 624}, {ground_drop_unit, 0}, {ground_drop_child, 936}, {ground_drop_unit, 0}, {ground_drop_child, 1248}, {ground_drop_unit, 0}, {ground_drop_child, 1560}, {ground_drop_unit, 0}, {ground_drop_child, 1872}, {ground_drop_unit, 0}, 3, 4, 0, 0, 10, 32u, 0u, 0u, 448, 448, 0u, 50, 10u, 3u, 4u, 0, {ground_drop_game, 0}, 1u, 0, true, 282475249u, 34, 2, 34, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundDropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GroundDropChange ground_drop_changes[] = {
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 78, 0x02},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 5, 0x04},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 82, 0x01},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 82, 0x03},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 5, 0x01},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x14},
    {ground_drop_order, 82, 0x00},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
    {ground_drop_order, 6, 0x01},
    {ground_drop_order, 10, 0x0b},
};
enum GroundDropCalled : uint8_t { ground_drop_calls_heading, ground_drop_calls_alloc, ground_drop_calls_goal_at_point, ground_drop_calls_set_arrival, ground_drop_calls_replace_goal, ground_drop_calls_script, ground_drop_calls_construct, ground_drop_calls_queue, ground_drop_calls_destroy, ground_drop_calls_free, ground_drop_calls_rebind, ground_drop_calls_cells, ground_drop_calls_cob, ground_drop_calls_effect, ground_drop_calls_chat, ground_drop_calls_send_position, ground_drop_calls_carry_link, ground_drop_calls_begin_flight, ground_drop_calls_issue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundDropCall {
    GroundDropCalled called{};
    uint8_t argument_count{};
    GroundDropRef arguments[11]{};
    GroundDropRef result{};
};
inline constexpr GroundDropCall ground_drop_calls[] = {
    {ground_drop_calls_rebind, 2, {{ground_drop_order, 18}, {ground_drop_cargo, 0}}, {-1, 0}},
    {ground_drop_calls_rebind, 2, {{ground_drop_order, 18}, {ground_drop_cargo, 0}}, {-1, 0}},
    {ground_drop_calls_rebind, 2, {{ground_drop_order, 18}, {ground_drop_cargo, 0}}, {-1, 0}},
    {ground_drop_calls_rebind, 2, {{ground_drop_order, 18}, {ground_drop_cargo, 0}}, {-1, 0}},
    {ground_drop_calls_rebind, 2, {{ground_drop_order, 18}, {ground_drop_cargo, 0}}, {-1, 0}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {ground_drop_calls_cob, 3, {{-3, 0}, {-1, 4}, {ground_drop_order, 34}}, {-1, 0}},
    {ground_drop_calls_effect, 2, {{ground_drop_order, 34}, {-1, 3}}, {-1, 0}},
    {ground_drop_calls_effect, 2, {{ground_drop_unit, 104}, {-1, 4}}, {-1, 0}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 1}}, {-1, 1}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_cells, 5, {{ground_drop_definition, 0}, {-1, 1}, {-1, 851981}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_chat, 2, {{ground_drop_unit, 0}, {-3, 0}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141544}},
    {ground_drop_calls_issue, 11, {{-1, 3}, {-1, 1}, {ground_drop_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141544}},
    {ground_drop_calls_issue, 11, {{-1, 3}, {-1, 1}, {ground_drop_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141544}},
    {ground_drop_calls_issue, 11, {{-1, 3}, {-1, 1}, {ground_drop_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 48}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141544}},
    {ground_drop_calls_issue, 11, {{-1, 3}, {-1, 1}, {ground_drop_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 288}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {ground_drop_calls_send_position, 4, {{ground_drop_cargo, 0}, {-1, 13631488}, {-1, 0}, {-1, 13631488}}, {-1, 0}},
    {ground_drop_calls_carry_link, 5, {{ground_drop_cargo, 0}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {ground_drop_calls_script, 2, {{-2, 0}, {-3, 0}}, {-1, 3141544}},
    {ground_drop_calls_issue, 11, {{-1, 3}, {-1, 1}, {ground_drop_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 288}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases hsppzhvvzm.

// clang-format on

// clang-format off
// Reference cases, generated: set ynrkhsxtnt, 6 cases. Do not edit by hand.
enum QueryLandingPadBuffer : int8_t { query_landing_pad_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueryLandingPadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct QueryLandingPadCase {
    const char* name{};
    QueryLandingPadRef unit_ref{};
    uint32_t piece{};
    uint32_t unit_script{};
    int32_t result{};
    /// Index into query_landing_pad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr QueryLandingPadCase query_landing_pad_cases[] = {
    {"pad returns the piece", {query_landing_pad_unit, 0}, 7u, 4660u, 7, 0, 1},
    {"pad piece is already used", {query_landing_pad_unit, 0}, 3u, 4660u, 5, 1, 3},
    {"pad first free", {query_landing_pad_unit, 0}, 4294967295u, 4660u, 4, 4, 2},
    {"pad skips a used pad", {query_landing_pad_unit, 0}, 4294967295u, 4660u, 5, 6, 3},
    {"pad none free", {query_landing_pad_unit, 0}, 4294967295u, 4660u, -1, 9, 5},
    {"pad all empty", {query_landing_pad_unit, 0}, 4294967295u, 4660u, -1, 14, 1},
};
enum QueryLandingPadCalled : uint8_t { query_landing_pad_calls_chain, query_landing_pad_calls_query };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueryLandingPadCall {
    QueryLandingPadCalled called{};
    uint8_t argument_count{};
    QueryLandingPadRef arguments[6]{};
    QueryLandingPadRef result{};
};
inline constexpr QueryLandingPadCall query_landing_pad_calls[] = {
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 7}}, {-1, 1}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 3}}, {-1, 0}},
    {query_landing_pad_calls_query, 6, {{-1, 4660}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 5}}, {-1, 1}},
    {query_landing_pad_calls_query, 6, {{-1, 4660}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 4}}, {-1, 1}},
    {query_landing_pad_calls_query, 6, {{-1, 4660}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 2}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 5}}, {-1, 1}},
    {query_landing_pad_calls_query, 6, {{-1, 4660}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 1}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 2}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 3}}, {-1, 0}},
    {query_landing_pad_calls_chain, 2, {{query_landing_pad_unit, 0}, {-1, 4}}, {-1, 0}},
    {query_landing_pad_calls_query, 6, {{-1, 4660}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases ynrkhsxtnt.
// clang-format on

inline constexpr PointRow follow_points[] = {
    {0, 0, 13631488, 0, 13631488},        {0, 1, 13631488, 0, 13631488},
    {2, 2, 13631488, 0, -38797312},       {5, 0, 16777216, 0, 16777216},
    {5, 1, 16777216, 0, 16777216},        {7, 2, 16777216, 0, -35651584},
    {10, 0, 12582912, 0, 12582912},       {10, 1, 12582912, 0, 12582912},
    {12, 2, 12582912, 0, -39845888},      {26, 0, 13631488, 0, 13631488},
    {26, 1, 13631488, 0, 13631488},       {28, 2, 13631488, 0, 13631488},
    {32, 8, 13631488, 0, 13631488},       {38, 8, 13631488, 0, 16777216},
    {44, 8, 13631488, 3145728, 13631488}, {50, 8, 13631488, 0, 16777216},
    {75, 0, 16777216, 0, 13631488},       {75, 1, 13631488, 0, 13631488},
    {77, 2, 13631488, 0, 13631488},       {82, 0, 47185920, 0, 30408704},
    {82, 1, 13631488, 0, 13631488},       {84, 2, 8204800, 0, 6026240},
    {89, 0, 1892679680, 0, 1892679680},   {89, 1, 13631488, 0, 13631488},
    {91, 2, 13631488, 0, 13631488},       {96, 0, 16777216, 0, 13631488},
    {96, 1, 13631488, 0, 13631488},       {98, 2, 13631488, 0, 4194304},
    {103, 0, 16777216, 0, 13631488},      {103, 1, 13631488, 0, 13631488},
    {105, 2, 13631488, 0, 4194304},       {110, 0, 29360128, 0, 13631488},
    {110, 1, 13631488, 0, 13631488},      {112, 2, 13298432, 0, 2123776},
    {117, 0, 45088768, 0, 13631488},      {117, 1, 13631488, 0, 13631488},
    {119, 2, 14079872, 0, 2197888},       {124, 0, 52953088, 0, 13631488},
    {124, 1, 13631488, 0, 13631488},      {126, 2, 17354752, 0, 5077504},
    {131, 0, 52953088, 0, 13631488},      {131, 1, 13631488, 0, 13631488},
    {133, 2, 16776832, 0, 5204096},       {138, 0, 52953088, 0, 13631488},
    {138, 1, 13631488, 0, 13631488},      {140, 2, 13006848, 0, 206336},
    {145, 0, 52953088, 0, 13631488},      {145, 1, 13631488, 0, 13631488},
    {147, 2, 17354752, 0, 5077504},
};
inline constexpr std::size_t follow_point_count = 49;

inline constexpr PointRow landing_points[] = {
    {5, 0, 13631488, 0, 13631488},
    {5, 1, 13631488, 0, 13631488},
    {7, 2, 13631488, 0, -38797312},
    {77, 2, 13631488, 0, -42991616},
    {83, 2, 13631488, 0, -42991616},
    {94, 2, 13631488, 0, 13631488},
};
inline constexpr std::size_t landing_point_count = 6;

inline constexpr PointRow pickup_points[] = {
    {0, 0, 13631488, 0, 13631488},
    {0, 1, 13631488, 0, 13631488},
    {2, 2, 13631488, 0, -38797312},
    {20, 2, 15794176, 0, 13631488},
    {25, 2, 13631488, 0, -42991616},
    {30, 2, 13631488, 0, 13631488},
};
inline constexpr std::size_t pickup_point_count = 6;

inline constexpr PointRow pad_points[] = {{0, 0, 0, 0, 0}};
inline constexpr std::size_t pad_point_count = 0;

// The routines under test call the order queue for real. Those calls are the rows this driver
// skips: a new order, the queue, the release, the parked order, the issued order, the nearby
// builder, the script choice, and the pad chain. The test checks the orders and the goals those
// calls leave. Every other call is answered from the case and checked argument by argument.

constexpr uint32_t first_unit_token = 0x1000;
constexpr uint32_t unit_stride = 0x138;
constexpr uint32_t slot_order = 1;
constexpr uint32_t slot_node = 2;
constexpr uint32_t slot_queued = 3;
constexpr uint32_t first_free_slot = 4;
constexpr uint32_t order_capacity = 8;
constexpr uint32_t goal_slots = 4;
constexpr uint32_t unit_slots = 9;
constexpr int max_rows = 64;
constexpr int k_none = -9;

uint32_t token_of(int index) {
    return first_unit_token + static_cast<uint32_t>(index) * unit_stride;
}

struct Val {
    int buffer{};
    int64_t offset{};
};

struct Row {
    int routine{};
    int argument_count{};
    Val argument[13]{};
    Val result{};
    uint32_t index{};
};

struct Buf {
    int unit = k_none;
    int order = k_none;
    int definition = k_none;
    int goal = k_none;
    int made = k_none;
    int cargo = k_none;
    int cargo_def = k_none;
    int node = k_none;
    int seat = k_none;
    int visit_seat = k_none;
    int visit_unit = k_none;
    int candidate = k_none;
    int child = k_none;
    int child_def = k_none;
};

struct Id {
    int heading = -1;
    int alloc = -1;
    int goal_at = -1;
    int goal_seek = -1;
    int arrival = -1;
    int replace = -1;
    int script = -1;
    int construct = -1;
    int queue = -1;
    int destroy = -1;
    int free_call = -1;
    int drop = -1;
    int within = -1;
    int span = -1;
    int release = -1;
    int ensure = -1;
    int begin = -1;
    int weapons = -1;
    int pick = -1;
    int chosen = -1;
    int visit = -1;
    int choose = -1;
    int chat = -1;
    int carry_ok = -1;
    int cob = -1;
    int effect = -1;
    int carry = -1;
    int vec_prepare = -1;
    int vec_bind = -1;
    int vec_push = -1;
    int rebind = -1;
    int cells = -1;
    int send_pos = -1;
    int issue = -1;
    int chain = -1;
    int query = -1;
};

struct World {
    KingdomsGame game{};
    KingdomsUnit units[unit_slots]{};
    KingdomsUnitDef defs[3]{};
    KingdomsOrder orders[order_capacity]{};
    orders::OrderStore store{};
    uint8_t order_in_use[order_capacity]{};
    uint8_t goal_bytes[goal_slots * orders::goal_slot_bytes]{};
    uint8_t goal_in_use[goal_slots]{};
    orders::GoalStore goals{};
    ScriptKind script{};
    KingdomsPlayer player{};
    KingdomsPlayer visit_player{};
    OrderPieceEnv pieces{};
    OrderQueueEnv env{};
    OrderChoiceHooks choice{};
    OrderChoiceView view{};
    orders::LandingHooks hooks{};
    uint32_t random_state = 1;
    uint32_t held = 0;
    uint32_t visit_token = 0;
    int32_t altitude = 0;
    int32_t motion_word = 0;
    int script_byte = 1;
    int help_kind = 0;
    /// Quiet answers. Zero keeps the recorded cases on the path they record.
    int32_t span_answer = 0;
    int32_t carry_answer = 0;
    bool clear_pieces = false;
    bool shrink_goals = false;
    bool pin_visit = false;
    bool fill_visits = false;
    bool quiet = false;
    bool bad = false;
    const char* name = "";
    Buf buf{};
    Id id{};
    Row rows[max_rows]{};
    int row_count = 0;
    int cursor = 0;
    int deferred[max_rows]{};
    int deferred_count = 0;
};

World* g = nullptr;
const PointRow* g_points = nullptr;
std::size_t g_point_count = 0;

void fail(const char* what) {
    if (!g->bad)
        std::fprintf(stderr, "case \"%s\": %s\n", g->name, what);
    g->bad = true;
    OA_CHECK(false);
}

bool is_deferred(int routine) {
    const Id& id = g->id;
    return routine == id.alloc || routine == id.free_call || routine == id.construct ||
           routine == id.queue || routine == id.destroy || routine == id.drop ||
           routine == id.ensure || routine == id.pick || routine == id.chosen ||
           routine == id.choose || routine == id.vec_prepare || routine == id.vec_bind ||
           routine == id.vec_push || routine == id.chain || routine == id.issue;
}

void drain_deferred() {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
}

const Row* take(int routine) {
    while (g->cursor < g->row_count && is_deferred(g->rows[g->cursor].routine))
        g->deferred[g->deferred_count++] = g->cursor++;
    if (g->cursor >= g->row_count || g->rows[g->cursor].routine != routine) {
        const int have = g->cursor < g->row_count ? g->rows[g->cursor].routine : -1;
        std::fprintf(
            stderr, "case \"%s\": call %d where the record has %d\n", g->name, routine, have
        );
        fail("a call the program did not make, or made out of order");
        return nullptr;
    }
    return &g->rows[g->cursor++];
}

bool in_range(const void* pointer, const void* base, std::size_t size) {
    const auto* at = static_cast<const char*>(pointer);
    const auto* begin = static_cast<const char*>(base);
    return at >= begin && at < begin + size;
}

Val val_of(const void* pointer) {
    if (pointer == nullptr)
        return {-1, 0};
    if (pointer == &g->units[0])
        return {g->buf.unit, 0};
    if (pointer == &g->units[1])
        return {g->buf.cargo != k_none ? g->buf.cargo : g->buf.visit_unit, 0};
    if (pointer == &g->units[2])
        return {g->buf.candidate != k_none ? g->buf.candidate : g->buf.child, 0};
    if (pointer == &g->orders[slot_order])
        return {g->buf.order, 0};
    if (pointer == &g->orders[slot_node])
        return {g->buf.node, 0};
    if (pointer == &g->defs[0])
        return {g->buf.definition, 0};
    if (pointer == &g->defs[1])
        return {g->buf.cargo_def, 0};
    if (pointer == &g->defs[2])
        return {g->buf.child_def, 0};
    if (pointer == &g->player)
        return {g->buf.seat, 0};
    if (pointer == &g->visit_player)
        return {g->buf.visit_seat, 0};
    for (uint32_t slot = first_free_slot; slot < order_capacity; ++slot) {
        if (pointer == &g->orders[slot])
            return {g->buf.made, 0};
    }
    if (in_range(pointer, g->goal_bytes, sizeof g->goal_bytes))
        return {g->buf.goal, 0};
    return {k_none, 0};
}

Val number(uint32_t value) {
    return {-1, static_cast<int64_t>(value)};
}

Val number(int32_t value) {
    return number(static_cast<uint32_t>(value));
}

int32_t as_i32(int64_t value) {
    return static_cast<int32_t>(static_cast<uint32_t>(value));
}

bool same(const Val& expected, const Val& actual) {
    if (expected.buffer == -2 || expected.buffer == -3)
        return true;
    return expected.buffer == actual.buffer && expected.offset == actual.offset;
}

void check_argument(const Row& row, int index, const Val& actual) {
    if (index >= row.argument_count || !same(row.argument[index], actual)) {
        std::fprintf(stderr, "case \"%s\": argument %d differs\n", g->name, index);
        fail("an argument differs from the recorded call");
    }
}

bool point_from_row(const Row& row, int index, CellPoint& out) {
    for (std::size_t at = 0; at < g_point_count; ++at) {
        if (g_points[at].call == row.index && g_points[at].argument == index) {
            out = CellPoint{g_points[at].x, g_points[at].y, g_points[at].z};
            return true;
        }
    }
    return false;
}

bool object_point(const Val& ref, CellPoint& out) {
    if (ref.buffer == g->buf.unit && ref.offset == 104) {
        out = CellPoint{g->units[0].pos_x, g->units[0].pos_y, g->units[0].pos_z};
        return true;
    }
    if ((ref.buffer == g->buf.cargo || ref.buffer == g->buf.visit_unit) && ref.offset == 104) {
        out = CellPoint{g->units[1].pos_x, g->units[1].pos_y, g->units[1].pos_z};
        return true;
    }
    if ((ref.buffer == g->buf.candidate || ref.buffer == g->buf.child) && ref.offset == 104) {
        out = CellPoint{g->units[2].pos_x, g->units[2].pos_y, g->units[2].pos_z};
        return true;
    }
    if (ref.buffer == g->buf.order && ref.offset == 34) {
        const KingdomsOrder& order = g->orders[slot_order];
        out = CellPoint{order.pos_x, order.pos_y, order.pos_z};
        return true;
    }
    return false;
}

void check_point(const Row& row, int index, const CellPoint& point) {
    CellPoint recorded{};
    if (point_from_row(row, index, recorded) ||
        (index < row.argument_count && object_point(row.argument[index], recorded))) {
        if (recorded.x != point.x || recorded.y != point.y || recorded.z != point.z) {
            std::fprintf(
                stderr,
                "case \"%s\": position %d is %d,%d,%d, record %d,%d,%d\n",
                g->name,
                index,
                point.x,
                point.y,
                point.z,
                recorded.x,
                recorded.y,
                recorded.z
            );
            fail("a position differs from the recorded call");
        }
        return;
    }
    if (index < row.argument_count && row.argument[index].buffer == -2)
        return;
    fail("a recorded call has no position to compare with");
}

bool order_receiver(const Val& expected) {
    return expected.buffer == g->buf.order;
}

KingdomsUnit* unit_from(uint32_t token) {
    if (token < g->game.unit_array_begin)
        return nullptr;
    const uint32_t delta = token - g->game.unit_array_begin;
    if (delta % unit_stride != 0)
        return nullptr;
    const uint32_t index = delta / unit_stride;
    if (index >= unit_slots)
        return nullptr;
    return &g->units[index];
}

Val token_val(uint32_t token) {
    if (token == 0)
        return {-1, 0};
    KingdomsUnit* unit = unit_from(token);
    if (unit == nullptr)
        return {k_none, 0};
    return val_of(unit);
}

int32_t result_of(const Row* row) {
    if (row == nullptr)
        return 0;
    return as_i32(row->result.offset);
}

void keep_goal(uint32_t token) {
    if (g->held != 0)
        orders::goal_store_release(g->goals, g->held);
    g->held = token;
}

int32_t on_altitude(void*, const KingdomsUnit&) {
    return g->altitude;
}

int32_t on_motion(void*, uint32_t) {
    return g->motion_word;
}

const KingdomsUnitDef* on_definition(void*, oa_ref32 ref) {
    if (ref < 3)
        return &g->defs[ref];
    return &g->defs[0];
}

KingdomsPlayer* on_player(void*, oa_ref32 ref) {
    if (ref == 2)
        return &g->visit_player;
    return &g->player;
}

const ScriptKind* on_script_at(void*, uint8_t) {
    return &g->script;
}

uint8_t on_kind(void*, const char*) {
    if (g->quiet)
        return static_cast<uint8_t>(g->script_byte);
    const Row* row = take(g->id.script);
    if (row != nullptr) {
        check_argument(*row, 0, number(0));
        check_argument(*row, 1, number(0));
    }
    return static_cast<uint8_t>(g->script_byte);
}

void on_replace(void*, KingdomsOrder& order, uint32_t token) {
    if (!g->quiet) {
        const Row* row = take(g->id.replace);
        if (row != nullptr) {
            check_argument(*row, 0, val_of(&order));
            uint8_t* bytes = nullptr;
            if (token >= 1 && token <= goal_slots)
                bytes = g->goal_bytes + (token - 1) * orders::goal_slot_bytes;
            check_argument(*row, 1, val_of(bytes));
        }
    }
    keep_goal(token);
}

uint8_t on_script_index(void*, const char*) {
    return static_cast<uint8_t>(g->help_kind);
}

const KingdomsUnitDef* on_choice_def(void*, const KingdomsUnit& unit) {
    return on_definition(nullptr, unit.def);
}

KingdomsPlayer* on_choice_seat(void*, const KingdomsUnit& unit) {
    return on_player(nullptr, unit.seat);
}

int32_t on_help(void*, const KingdomsUnit&, const KingdomsUnit&) {
    return 1;
}

uint32_t on_heading(void*, const CellPoint& from, const CellPoint& to) {
    if (g->quiet)
        return 0;
    const Row* row = take(g->id.heading);
    if (row == nullptr)
        return 0;
    check_point(*row, 0, from);
    check_point(*row, 1, to);
    return static_cast<uint32_t>(result_of(row));
}

void on_goal_at(void*, orders::AirGoal* goal, KingdomsOrder& order, const CellPoint& position) {
    if (g->shrink_goals)
        g->goals.slot_count = 0;
    if (g->quiet)
        return;
    const Row* row = take(g->id.goal_at);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(goal));
    check_argument(*row, 1, val_of(&order));
    check_point(*row, 2, position);
}

void on_goal_seek(void*, orders::AirGoal* goal, KingdomsOrder& order, uint32_t target) {
    if (g->clear_pieces)
        order.pieces = 0;
    if (g->quiet)
        return;
    const Row* row = take(g->id.goal_seek);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(goal));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, token_val(target));
}

void on_arrival(void*, orders::AirGoal* goal, int32_t radius) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.arrival);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(goal));
    check_argument(*row, 1, number(radius));
}

int32_t on_within(void*, KingdomsUnit& unit, int32_t flag, int32_t mode) {
    if (g->quiet)
        return g->span_answer;
    const Row* row = take(g->id.within);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(flag));
    check_argument(*row, 2, number(mode));
    return result_of(row);
}

map::CellPoint* on_span(void*, CellPoint& out, KingdomsUnit& unit, int32_t second, int32_t first) {
    out = CellPoint{};
    if (g->quiet)
        return &out;
    const Row* row = take(g->id.span);
    if (row == nullptr)
        return &out;
    check_argument(*row, 0, number(0));
    check_argument(*row, 1, val_of(&unit));
    check_argument(*row, 2, number(second));
    check_argument(*row, 3, number(first));
    CellPoint written{};
    if (!point_from_row(*row, 8, written))
        fail("a span point has no recorded write");
    out = written;
    return &out;
}

void on_release(void*, KingdomsUnit& unit) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.release);
    if (row != nullptr)
        check_argument(*row, 0, val_of(&unit));
}

void on_flight(void*, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.begin);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, val_of(&order));
    check_argument(*row, 2, number(third));
    check_argument(*row, 3, number(fourth));
}

void on_weapons(void*, KingdomsUnit& unit, int32_t code) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.weapons);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&unit));
    check_argument(*row, 1, number(code));
}

void on_visit(
    void*,
    const CellPoint& position,
    int32_t sight,
    KingdomsUnit&,
    KingdomsPlayer&,
    void (*sink)(void*, uint32_t),
    void* sink_context
) {
    if (g->quiet) {
        if (g->pin_visit && sink != nullptr && g->fill_visits) {
            for (int step = 0; step < orders::k_nearby_unit_limit; ++step)
                sink(sink_context, g->visit_token);
            sink(sink_context, 0);
        } else if (g->pin_visit && g->visit_token != 0 && sink != nullptr)
            sink(sink_context, g->visit_token);
        return;
    }
    const Row* row = take(g->id.visit);
    if (row != nullptr) {
        check_argument(*row, 0, number(0));
        check_point(*row, 1, position);
        check_argument(*row, 2, number(sight));
        check_argument(*row, 3, number(0));
    }
    if (g->visit_token != 0 && sink != nullptr)
        sink(sink_context, g->visit_token);
}

int32_t on_carry(void*, KingdomsUnit& transport, KingdomsUnit& cargo) {
    if (g->quiet)
        return g->carry_answer;
    const Row* row = take(g->id.carry_ok);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(&transport));
    check_argument(*row, 1, val_of(&cargo));
    return result_of(row);
}

void on_chat(void*, KingdomsUnit& unit, const char* name) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.chat);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(&unit));
        check_argument(*row, 1, number(0));
    }
    const bool known =
        name != nullptr && (std::strcmp(name, "UNITCHATTER_TRANSPORTFAILED") == 0 ||
                            std::strcmp(name, "UNITCHATTER_CANNOTTRANSPORTTARGET") == 0 ||
                            std::strcmp(name, "UNITCHATTER_TARGETBLOCKED") == 0);
    if (!known)
        fail("the chatter name differs");
}

void on_rebind(void*, KingdomsOrder&, uint32_t chain) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.rebind);
    if (row == nullptr)
        return;
    if (row->argument_count < 1 || !order_receiver(row->argument[0]))
        fail("the rebind receiver differs");
    check_argument(*row, 1, token_val(chain));
}

int32_t on_cells(
    void*,
    const KingdomsUnitDef* definition,
    uint16_t slot,
    uint32_t packed,
    int32_t flag_a,
    int32_t flag_b
) {
    if (g->quiet)
        return 0;
    const Row* row = take(g->id.cells);
    if (row == nullptr)
        return 0;
    check_argument(*row, 0, val_of(definition));
    check_argument(*row, 1, number(static_cast<uint32_t>(slot)));
    check_argument(*row, 2, number(packed));
    check_argument(*row, 3, number(flag_a));
    check_argument(*row, 4, number(flag_b));
    return result_of(row);
}

void on_cob(void*, const char* name, int32_t code, const CellPoint& position) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.cob);
    if (row != nullptr) {
        check_argument(*row, 0, number(0));
        check_argument(*row, 1, number(code));
        check_point(*row, 2, position);
    }
    const bool known =
        name != nullptr && (std::strcmp(name, "load") == 0 || std::strcmp(name, "unload") == 0);
    if (!known)
        fail("the cob name differs");
}

void on_effect(void*, const CellPoint& position, uint32_t effect) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.effect);
    if (row == nullptr)
        return;
    check_point(*row, 0, position);
    check_argument(*row, 1, number(effect));
}

void on_send(void*, uint32_t unit, const CellPoint& position) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.send_pos);
    if (row == nullptr)
        return;
    check_argument(*row, 0, token_val(unit));
    check_argument(*row, 1, number(position.x));
    check_argument(*row, 2, number(position.y));
    check_argument(*row, 3, number(position.z));
}

void on_link(
    const oa::kingdoms::sim::movement::CarryLinks&,
    KingdomsUnit& cargo,
    KingdomsUnit* transport,
    int32_t third,
    int32_t fourth,
    int32_t fifth
) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.carry);
    if (row == nullptr)
        return;
    check_argument(*row, 0, val_of(&cargo));
    check_argument(*row, 1, val_of(transport));
    check_argument(*row, 2, number(third));
    check_argument(*row, 3, number(fourth));
    check_argument(*row, 4, number(fifth));
}

void on_query(
    void*,
    uint32_t script,
    const char* name,
    int32_t* pad_0,
    int32_t* pad_1,
    int32_t* pad_2,
    int32_t* pad_3
) {
    if (g->quiet)
        return;
    const Row* row = take(g->id.query);
    if (row != nullptr) {
        check_argument(*row, 0, number(script));
        check_argument(*row, 1, number(0));
        check_argument(*row, 2, number(0));
        check_argument(*row, 3, number(0));
        check_argument(*row, 4, number(0));
        check_argument(*row, 5, number(0));
    }
    if (name == nullptr || std::strcmp(name, "QueryLandingPad") != 0)
        fail("the pad query name differs");
    int32_t pads[4] = {-1, -1, -1, -1};
    int filled = 0;
    for (int at = g->cursor; at < g->row_count && filled < 4; ++at) {
        if (g->rows[at].routine == g->id.chain)
            pads[filled++] = as_i32(g->rows[at].argument[1].offset);
    }
    *pad_0 = pads[0];
    *pad_1 = pads[1];
    *pad_2 = pads[2];
    *pad_3 = pads[3];
}

void bind_hooks(World& world) {
    world.hooks.context = &world;
    world.hooks.held_altitude = on_altitude;
    world.hooks.heading_between = on_heading;
    world.hooks.goal_at_point = on_goal_at;
    world.hooks.goal_seek = on_goal_seek;
    world.hooks.set_arrival = on_arrival;
    world.hooks.within_span = on_within;
    world.hooks.span_point = on_span;
    world.hooks.release_formation = on_release;
    world.hooks.begin_flight = on_flight;
    world.hooks.signal_weapons = on_weapons;
    world.hooks.visit_area = on_visit;
    world.hooks.can_carry = on_carry;
    world.hooks.send_chat = on_chat;
    world.hooks.rebind_subject = on_rebind;
    world.hooks.test_cells = on_cells;
    world.hooks.signal_cob = on_cob;
    world.hooks.spawn_effect = on_effect;
    world.hooks.send_position = on_send;
    world.hooks.send_carry_link = on_link;
    world.hooks.motion_word = on_motion;
    world.hooks.query_pads = on_query;
    world.choice.context = &world;
    world.choice.script_index = on_script_index;
    world.choice.definition_of = on_choice_def;
    world.choice.seat_of = on_choice_seat;
    world.choice.can_help_build = on_help;
}

void reset(World& world) {
    world.game = KingdomsGame{};
    world.game.unit_array_begin = first_unit_token;
    for (uint32_t index = 0; index < unit_slots; ++index)
        world.units[index] = KingdomsUnit{};
    for (int index = 0; index < 3; ++index)
        world.defs[index] = KingdomsUnitDef{};
    for (uint32_t slot = 0; slot < order_capacity; ++slot)
        world.orders[slot] = KingdomsOrder{};
    std::memset(world.goal_bytes, 0, sizeof world.goal_bytes);
    std::memset(world.order_in_use, 0, sizeof world.order_in_use);
    std::memset(world.goal_in_use, 0, sizeof world.goal_in_use);
    for (uint32_t slot = slot_order; slot <= slot_queued; ++slot)
        world.order_in_use[slot] = 1;
    world.store.orders = world.orders;
    world.store.in_use = world.order_in_use;
    world.store.capacity = order_capacity;
    world.store.cursor = slot_queued;
    world.goals.bytes = world.goal_bytes;
    world.goals.in_use = world.goal_in_use;
    world.goals.slot_count = goal_slots;
    world.goals.cursor = goal_slots - 1;
    world.script = ScriptKind{};
    world.player = KingdomsPlayer{};
    world.visit_player = KingdomsPlayer{};
    world.player.occupied = 1;
    world.player.status = 1;
    world.visit_player.occupied = 1;
    world.visit_player.status = 1;
    world.pieces = OrderPieceEnv{};
    world.pieces.queue = &world.env;
    world.pieces.draw_state = &world.random_state;
    world.env = OrderQueueEnv{};
    world.env.game = &world.game;
    world.env.units = world.units;
    world.env.unit_count = unit_slots;
    world.env.unit_defs = world.defs;
    world.env.orders = &world.store;
    world.env.goals = &world.goals;
    world.env.choice_hooks = &world.choice;
    world.env.choice_view = &world.view;
    world.env.hooks.context = &world;
    world.env.hooks.player_from_ref = on_player;
    world.env.hooks.unit_definition = on_definition;
    world.env.hooks.script_at = on_script_at;
    world.env.hooks.kind_for_name = on_kind;
    world.env.hooks.replace_goal = on_replace;
    world.random_state = 1;
    world.held = 0;
    world.visit_token = 0;
    world.altitude = 0;
    world.motion_word = 0;
    world.script_byte = 1;
    world.help_kind = 0;
    world.span_answer = 0;
    world.carry_answer = 0;
    world.clear_pieces = false;
    world.shrink_goals = false;
    world.pin_visit = false;
    world.fill_visits = false;
    world.quiet = false;
    world.bad = false;
    world.row_count = 0;
    world.cursor = 0;
    world.deferred_count = 0;
    for (uint32_t index = 0; index < unit_slots; ++index) {
        world.units[index].slot_index = static_cast<uint16_t>(index);
        world.units[index].seat = 1;
    }
}

void set_float_bits(float& slot, uint32_t bits) {
    std::memcpy(&slot, &bits, sizeof slot);
}

uint32_t motion_of(int buffer, int64_t offset) {
    if (buffer < 0)
        return offset == 0 ? 0u : static_cast<uint32_t>(offset);
    return 1u;
}

int def_index(int buffer) {
    if (buffer == g->buf.cargo_def)
        return 1;
    if (buffer == g->buf.child_def)
        return 2;
    return 0;
}

uint32_t buffer_token(int buffer) {
    if (buffer == g->buf.unit)
        return token_of(0);
    if (buffer == g->buf.cargo || buffer == g->buf.visit_unit)
        return token_of(1);
    if (buffer == g->buf.candidate || buffer == g->buf.child)
        return token_of(2);
    return 0;
}

uint32_t node_of(int buffer) {
    if (buffer == g->buf.node)
        return slot_node;
    return 0;
}

void fill_def(
    KingdomsUnitDef& def,
    int16_t footprint_x,
    int16_t footprint_z,
    int32_t extent,
    int32_t velocity,
    int16_t sight,
    uint16_t distance,
    uint32_t traits,
    uint32_t capability
) {
    def.footprint_x = footprint_x;
    def.footprint_z = footprint_z;
    def.extent_or_model = extent;
    def.max_velocity = velocity;
    def.sight_distance = sight;
    def.transport_distance = distance;
    def.trait_flags = traits;
    def.capability_flags = capability;
}

void fill_game(
    int32_t div_x,
    int32_t div_y,
    uint8_t sea,
    int32_t altitude,
    uint32_t tick,
    uint32_t mind,
    uint32_t swirl
) {
    g->game.screen_div_x = div_x;
    g->game.screen_div_y = div_y;
    g->game.sea_level = sea;
    g->game.altitude_limit = altitude;
    g->game.sim_tick = tick;
    g->game.fx_mindspin = mind;
    g->game.fx_transswirl = swirl;
    g->game.unit_array_begin = first_unit_token;
}

template <typename Call>
void load_rows(const Call* calls, uint32_t first, uint32_t count) {
    g->row_count = static_cast<int>(count);
    for (uint32_t at = 0; at < count; ++at) {
        const Call& call = calls[first + at];
        Row& row = g->rows[at];
        row.routine = static_cast<int>(call.called);
        row.argument_count = call.argument_count;
        for (int index = 0; index < call.argument_count && index < 13; ++index)
            row.argument[index] = Val{call.arguments[index].buffer, call.arguments[index].offset};
        row.result = Val{call.result.buffer, call.result.offset};
        row.index = first + at;
    }
}

void derive_script(const char* name) {
    int byte = 1;
    bool numbered = false;
    bool stacked = false;
    bool chose = false;
    bool issued = false;
    int issued_kind = 1;
    for (int at = 0; at < g->row_count; ++at) {
        const Row& row = g->rows[at];
        if (row.routine == g->id.construct && row.argument_count > 1) {
            if (row.argument[1].buffer == -1) {
                byte = as_i32(row.argument[1].offset);
                numbered = true;
            } else {
                stacked = true;
            }
        } else if (row.routine == g->id.issue && row.argument_count > 0) {
            issued = true;
            issued_kind = as_i32(row.argument[0].offset);
        } else if (row.routine == g->id.choose) {
            chose = true;
        }
    }
    if (!numbered && issued)
        byte = issued_kind;
    else if (!numbered && stacked && chose)
        byte = g->help_kind;
    else if (
        !numbered && stacked &&
        (std::strstr(name, "missing") != nullptr || std::strstr(name, "without") != nullptr)
    )
        byte = 0;
    else if (!numbered && stacked)
        byte = 1;
    g->script_byte = byte;
}

void place_order_common(
    uint8_t kind,
    uint8_t state,
    uint32_t pieces,
    int target_buffer,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t count,
    int32_t extra,
    int32_t limit,
    uint32_t marks,
    uint32_t tail
) {
    KingdomsOrder& order = g->orders[slot_order];
    order.kind = kind;
    order.state = state;
    order.pieces = pieces;
    order.target = buffer_token(target_buffer);
    order.pos_x = x;
    order.pos_y = y;
    order.pos_z = z;
    order.count = count;
    order.extra = extra;
    order.limit = limit;
    order.marks = marks;
    order.tail_a = tail;
}

void place_follow(const VtolFollowCase& c) {
    KingdomsUnit& unit = g->units[0];
    unit.pos_x = c.unit_pos_x;
    unit.pos_y = c.unit_pos_y;
    unit.pos_z = c.unit_pos_z;
    unit.heading = c.unit_heading;
    unit.footprint_x = c.unit_footprint_x;
    unit.stage = static_cast<int8_t>(c.unit_stage);
    unit.motion = motion_of(c.unit_motion.buffer, c.unit_motion.offset);
    unit.flags = c.unit_flags;
    unit.def = 0;
    unit.seat = 1;
    unit.carrier = buffer_token(c.unit_carrier.buffer);
    unit.chain = buffer_token(c.unit_chain.buffer);
    unit.script = c.unit_script;
    set_float_bits(unit.build_remaining, c.unit_build_remaining);
    unit.occupy_follow = c.unit_occupy_follow;
    unit.dirty_bits = c.unit_dirty_bits;
    unit.slot_index = c.unit_slot_index;
    unit.node_list = node_of(c.unit_node_ref.buffer);
    g->altitude = c.unit_altitude;
    place_order_common(
        c.order_kind,
        c.order_state,
        c.order_pieces,
        c.order_target.buffer,
        c.order_pos_x,
        c.order_pos_y,
        c.order_pos_z,
        c.order_count,
        c.order_extra,
        c.order_limit,
        c.order_marks,
        c.order_tail_a
    );
    fill_def(
        g->defs[0],
        c.definition_footprint_x,
        c.definition_footprint_z,
        c.definition_extent_or_model,
        c.definition_max_velocity,
        c.definition_sight_distance,
        c.definition_transport_distance,
        c.definition_trait_flags,
        c.definition_capability_flags
    );
    fill_game(
        c.game_screen_div_x,
        c.game_screen_div_y,
        c.game_sea_level,
        c.game_altitude_limit,
        c.game_sim_tick,
        c.game_fx_mindspin,
        c.game_fx_transswirl
    );
    g->player.occupied = c.seat_occupied;
    g->player.status = c.seat_status;
    if (c.seat_occupied == 0 && c.seat_status == 0) {
        g->player.occupied = 1;
        g->player.status = 1;
    }
    g->player.index = c.seat_index;
    g->player.allied[0] = c.seat_allied0;
    g->player.allied[1] = c.seat_allied1;
    g->player.units_live = c.seat_units_live;
    g->visit_player.index = c.visit_seat_index;
    g->visit_player.units_live = c.seat_units_live;
    g->visit_player.allied[0] = c.seat_allied0;
    g->visit_player.allied[1] = c.seat_allied1;
    KingdomsUnit& visit = g->units[1];
    visit.pos_x = c.visit_unit_pos_x;
    visit.pos_y = c.visit_unit_pos_y;
    visit.pos_z = c.visit_unit_pos_z;
    visit.heading = c.visit_unit_heading;
    visit.footprint_x = c.visit_unit_footprint_x;
    visit.stage = static_cast<int8_t>(c.visit_unit_stage);
    visit.motion = motion_of(c.visit_unit_motion.buffer, c.visit_unit_motion.offset);
    visit.flags = c.visit_unit_flags;
    visit.def = 0;
    visit.seat = c.visit_unit_seat_ref.buffer == g->buf.visit_seat ? 2u : 1u;
    visit.script = c.visit_unit_script;
    set_float_bits(visit.build_remaining, c.visit_unit_build_remaining);
    visit.occupy_follow = c.visit_unit_occupy_follow;
    visit.dirty_bits = c.visit_unit_dirty_bits;
    visit.slot_index = c.visit_unit_slot_index;
    g->visit_token = c.visited_unit_ptr.buffer == g->buf.visit_unit ? token_of(1) : 0u;
    g->help_kind = c.scriptbyte_kind;
    g->random_state = c.random_state;
}

void window_of(int begin_buffer, int end_buffer) {
    if (begin_buffer < 0 || end_buffer < 0) {
        g->player.units_begin = 1;
        g->player.units_end = 0;
        return;
    }
    const auto endpoint = [](int buffer) {
        const auto token = buffer_token(buffer);
        if (!g->hooks.seat_units)
            return token;
        const auto* unit = unit_from(token);
        if (!unit) {
            fail("missing seat unit");
            return uint32_t{};
        }
        return static_cast<uint32_t>(unit - g->units);
    };
    g->player.units_begin = endpoint(begin_buffer);
    g->player.units_end = endpoint(end_buffer);
}

template <typename Case>
void place_landing(const Case& c) {
    KingdomsUnit& unit = g->units[0];
    unit.pos_x = c.unit_pos_x;
    unit.pos_y = c.unit_pos_y;
    unit.pos_z = c.unit_pos_z;
    unit.heading = c.unit_heading;
    unit.footprint_x = c.unit_footprint_x;
    unit.stage = static_cast<int8_t>(c.unit_stage);
    unit.motion = motion_of(c.unit_motion.buffer, c.unit_motion.offset);
    unit.flags = c.unit_flags;
    unit.def = 0;
    unit.seat = 1;
    unit.carrier = buffer_token(c.unit_carrier.buffer);
    unit.chain = buffer_token(c.unit_chain.buffer);
    unit.script = c.unit_script;
    set_float_bits(unit.build_remaining, c.unit_build_remaining);
    unit.occupy_follow = c.unit_occupy_follow;
    unit.dirty_bits = c.unit_dirty_bits;
    unit.slot_index = c.unit_slot_index;
    unit.node_list = node_of(c.unit_node_ref.buffer);
    g->altitude = c.unit_altitude;
    place_order_common(
        c.order_kind,
        c.order_state,
        c.order_pieces,
        c.order_target.buffer,
        c.order_pos_x,
        c.order_pos_y,
        c.order_pos_z,
        c.order_count,
        c.order_extra,
        c.order_limit,
        c.order_marks,
        c.order_tail_a
    );
    fill_def(
        g->defs[0],
        c.definition_footprint_x,
        c.definition_footprint_z,
        c.definition_extent_or_model,
        c.definition_max_velocity,
        c.definition_sight_distance,
        c.definition_transport_distance,
        c.definition_trait_flags,
        c.definition_capability_flags
    );
    fill_def(
        g->defs[1],
        c.cargo_def_footprint_x,
        c.cargo_def_footprint_z,
        c.cargo_def_extent_or_model,
        c.cargo_def_max_velocity,
        c.cargo_def_sight_distance,
        c.cargo_def_transport_distance,
        c.cargo_def_trait_flags,
        c.cargo_def_capability_flags
    );
    KingdomsUnit& cargo = g->units[1];
    cargo.pos_x = c.cargo_pos_x;
    cargo.pos_y = c.cargo_pos_y;
    cargo.pos_z = c.cargo_pos_z;
    cargo.heading = c.cargo_heading;
    cargo.footprint_x = c.cargo_footprint_x;
    cargo.stage = static_cast<int8_t>(c.cargo_stage);
    cargo.motion = motion_of(c.cargo_motion.buffer, c.cargo_motion.offset);
    cargo.flags = c.cargo_flags;
    cargo.def = static_cast<oa_ref32>(def_index(c.cargo_def_ref.buffer));
    cargo.seat = 1;
    cargo.carrier = buffer_token(c.cargo_carrier.buffer);
    cargo.chain = buffer_token(c.cargo_chain.buffer);
    cargo.script = c.cargo_script;
    set_float_bits(cargo.build_remaining, c.cargo_build_remaining);
    cargo.occupy_follow = c.cargo_occupy_follow;
    cargo.dirty_bits = c.cargo_dirty_bits;
    cargo.slot_index = c.cargo_slot_index;
    cargo.node_list = node_of(c.cargo_node_ref.buffer);
    KingdomsUnit& candidate = g->units[2];
    candidate.pos_x = c.candidate_pos_x;
    candidate.pos_y = c.candidate_pos_y;
    candidate.pos_z = c.candidate_pos_z;
    candidate.heading = c.candidate_heading;
    candidate.footprint_x = c.candidate_footprint_x;
    candidate.stage = static_cast<int8_t>(c.candidate_stage);
    candidate.motion = motion_of(c.candidate_motion.buffer, c.candidate_motion.offset);
    candidate.flags = c.candidate_flags;
    candidate.def = static_cast<oa_ref32>(def_index(c.candidate_def_ref.buffer));
    candidate.seat = 1;
    candidate.carrier = buffer_token(c.candidate_carrier.buffer);
    candidate.chain = buffer_token(c.candidate_chain.buffer);
    candidate.script = c.candidate_script;
    set_float_bits(candidate.build_remaining, c.candidate_build_remaining);
    candidate.occupy_follow = c.candidate_occupy_follow;
    candidate.dirty_bits = c.candidate_dirty_bits;
    candidate.slot_index = c.candidate_slot_index;
    candidate.node_list = node_of(c.candidate_node_ref.buffer);
    g->orders[slot_node].kind = c.node_kind;
    g->orders[slot_node].target = buffer_token(c.node_target.buffer);
    fill_game(
        c.game_screen_div_x,
        c.game_screen_div_y,
        c.game_sea_level,
        c.game_altitude_limit,
        c.game_sim_tick,
        c.game_fx_mindspin,
        c.game_fx_transswirl
    );
    g->player.occupied = c.seat_occupied == 0 ? 1u : c.seat_occupied;
    g->player.status = 1;
    window_of(c.seat_units_begin.buffer, c.seat_units_end.buffer);
    g->motion_word = c.motion_word;
    g->random_state = c.random_state;
}

template <typename Case>
void place_pickup(const Case& c) {
    KingdomsUnit& unit = g->units[0];
    unit.pos_x = c.unit_pos_x;
    unit.pos_y = c.unit_pos_y;
    unit.pos_z = c.unit_pos_z;
    unit.heading = c.unit_heading;
    unit.footprint_x = c.unit_footprint_x;
    unit.stage = static_cast<int8_t>(c.unit_stage);
    unit.motion = motion_of(c.unit_motion.buffer, c.unit_motion.offset);
    unit.flags = c.unit_flags;
    unit.def = 0;
    unit.seat = 1;
    unit.carrier = buffer_token(c.unit_carrier.buffer);
    unit.chain = buffer_token(c.unit_chain.buffer);
    unit.script = c.unit_script;
    set_float_bits(unit.build_remaining, c.unit_build_remaining);
    unit.occupy_follow = c.unit_occupy_follow;
    unit.dirty_bits = c.unit_dirty_bits;
    unit.slot_index = c.unit_slot_index;
    unit.node_list = node_of(c.unit_node_ref.buffer);
    g->altitude = c.unit_altitude;
    place_order_common(
        c.order_kind,
        c.order_state,
        c.order_pieces,
        c.order_target.buffer,
        c.order_pos_x,
        c.order_pos_y,
        c.order_pos_z,
        c.order_count,
        c.order_extra,
        c.order_limit,
        c.order_marks,
        c.order_tail_a
    );
    fill_def(
        g->defs[0],
        c.definition_footprint_x,
        c.definition_footprint_z,
        c.definition_extent_or_model,
        c.definition_max_velocity,
        c.definition_sight_distance,
        c.definition_transport_distance,
        c.definition_trait_flags,
        c.definition_capability_flags
    );
    fill_def(
        g->defs[2],
        c.child_def_footprint_x,
        c.child_def_footprint_z,
        c.child_def_extent_or_model,
        c.child_def_max_velocity,
        c.child_def_sight_distance,
        c.child_def_transport_distance,
        c.child_def_trait_flags,
        c.child_def_capability_flags
    );
    KingdomsUnit& cargo = g->units[1];
    cargo.pos_x = c.cargo_pos_x;
    cargo.pos_y = c.cargo_pos_y;
    cargo.pos_z = c.cargo_pos_z;
    cargo.heading = c.cargo_heading;
    cargo.footprint_x = c.cargo_footprint_x;
    cargo.stage = static_cast<int8_t>(c.cargo_stage);
    cargo.motion = motion_of(c.cargo_motion.buffer, c.cargo_motion.offset);
    cargo.flags = c.cargo_flags;
    cargo.def = static_cast<oa_ref32>(def_index(c.cargo_def_ref.buffer));
    cargo.seat = 1;
    cargo.carrier = buffer_token(c.cargo_carrier.buffer);
    cargo.chain = buffer_token(c.cargo_chain.buffer);
    cargo.script = c.cargo_script;
    set_float_bits(cargo.build_remaining, c.cargo_build_remaining);
    cargo.occupy_follow = c.cargo_occupy_follow;
    cargo.dirty_bits = c.cargo_dirty_bits;
    cargo.slot_index = c.cargo_slot_index;
    cargo.node_list = node_of(c.cargo_node_ref.buffer);
    KingdomsUnit& child = g->units[2];
    child.pos_x = c.child_pos_x;
    child.pos_y = c.child_pos_y;
    child.pos_z = c.child_pos_z;
    child.heading = c.child_heading;
    child.footprint_x = c.child_footprint_x;
    child.stage = static_cast<int8_t>(c.child_stage);
    child.motion = motion_of(c.child_motion.buffer, c.child_motion.offset);
    child.flags = c.child_flags;
    child.def = static_cast<oa_ref32>(def_index(c.child_def_ref.buffer));
    child.seat = 1;
    child.carrier = buffer_token(c.child_carrier.buffer);
    child.chain = buffer_token(c.child_chain.buffer);
    const decltype(c.child_next0) siblings[] = {
        c.child_next0, c.child_next1, c.child_next2, c.child_next3, c.child_next4, c.child_next5
    };
    const decltype(c.child_owner1) carriers[] = {
        c.child_owner1,
        c.child_owner2,
        c.child_owner3,
        c.child_owner4,
        c.child_owner5,
        c.child_owner6
    };
    for (int i = 0; i < 6; ++i) {
        const auto sibling = siblings[i];
        g->units[2 + i].chain_next =
            sibling.buffer == vtol_pickup_child
                ? token_of(2 + static_cast<int>(sibling.offset / unit_stride))
                : 0;
        g->units[3 + i].carrier = buffer_token(carriers[i].buffer);
    }
    child.script = c.child_script;
    set_float_bits(child.build_remaining, c.child_build_remaining);
    child.occupy_follow = c.child_occupy_follow;
    child.dirty_bits = c.child_dirty_bits;
    child.slot_index = c.child_slot_index;
    child.node_list = node_of(c.child_node_ref.buffer);
    fill_game(
        c.game_screen_div_x,
        c.game_screen_div_y,
        c.game_sea_level,
        c.game_altitude_limit,
        c.game_sim_tick,
        c.game_fx_mindspin,
        c.game_fx_transswirl
    );
    g->player.occupied = 1;
    g->player.status = 1;
    g->motion_word = c.motion_word;
    g->random_state = c.random_state;
}

void seed_issue() {
    bool issued = false;
    for (int at = 0; at < g->row_count; ++at) {
        if (g->rows[at].routine == g->id.issue)
            issued = true;
    }
    if (!issued)
        return;
    g->units[1].node_list = slot_queued;
    g->orders[slot_queued].kind = 1;
    g->orders[slot_queued].marks = 0x1000u;
    g->orders[slot_queued].next = 0;
    g->order_in_use[slot_queued] = 1;
}

bool skipped_unit(std::size_t offset) {
    const std::size_t fields[] = {
        offsetof(KingdomsUnit, node_list),
        offsetof(KingdomsUnit, flagged_node_list),
        offsetof(KingdomsUnit, callback_list),
    };
    for (const std::size_t field : fields) {
        if (offset >= field && offset < field + sizeof(uint32_t))
            return true;
    }
    return false;
}

void compare_bytes(
    const char* label, const uint8_t* actual, const uint8_t* expected, std::size_t size, bool unit
) {
    for (std::size_t offset = 0; offset < size; ++offset) {
        if (unit && skipped_unit(offset))
            continue;
        if (actual[offset] != expected[offset]) {
            std::fprintf(
                stderr,
                "case \"%s\": %s byte %zu is %u, record %u\n",
                g->name,
                label,
                offset,
                actual[offset],
                expected[offset]
            );
            fail("a recorded byte differs");
            return;
        }
    }
}

bool row_later(int from, int routine) {
    for (int at = from + 1; at < g->deferred_count; ++at) {
        if (g->rows[g->deferred[at]].routine == routine)
            return true;
    }
    return false;
}

void check_order_numbers(
    const KingdomsOrder& order, uint8_t kind, int32_t count, int32_t extra, int32_t limit
) {
    if (order.kind != kind || order.count != count || order.extra != extra || order.limit != limit)
        fail("an order was built with other numbers");
}

void check_made_orders() {
    uint32_t goals = 0;
    uint32_t takes = 0;
    bool ensured = false;
    int construct_at = -1;
    int issue_at = -1;
    for (int at = 0; at < g->deferred_count; ++at) {
        const Row& row = g->rows[g->deferred[at]];
        if (row.routine == g->id.alloc) {
            if (row.argument[0].offset == 0x72)
                ++takes;
            else if (row.argument[0].offset == 54 || row.argument[0].offset == 20)
                ++goals;
            else
                fail("an allocation of another size");
        } else if (row.routine == g->id.construct) {
            construct_at = at;
        } else if (row.routine == g->id.ensure) {
            ensured = true;
        } else if (row.routine == g->id.issue) {
            issue_at = at;
        }
    }
    if (ensured && g->orders[slot_order].kind != 0)
        ++takes;
    if (issue_at >= 0 && as_i32(g->rows[g->deferred[issue_at]].argument[0].offset) != 0)
        ++takes;
    if (g->store.cursor != slot_queued + takes)
        fail("the store handed out another number of orders");
    uint32_t held = 0;
    for (const uint8_t used : g->goal_in_use)
        held += used != 0 ? 1u : 0u;
    if (held != goals)
        fail("the goal store holds another number of goals");
    if (construct_at >= 0) {
        const Row& row = g->rows[g->deferred[construct_at]];
        const KingdomsOrder& made = g->orders[first_free_slot];
        const bool destroyed = row_later(construct_at, g->id.destroy);
        const bool queued = row_later(construct_at, g->id.queue);
        const uint8_t kind = row.argument[1].buffer == -1
                                 ? static_cast<uint8_t>(as_i32(row.argument[1].offset))
                                 : static_cast<uint8_t>(g->script_byte);
        if (destroyed) {
            if (g->order_in_use[first_free_slot] != 0)
                fail("an order of no kind was kept");
        } else if (queued) {
            check_order_numbers(
                made,
                kind,
                as_i32(row.argument[4].offset),
                as_i32(row.argument[5].offset),
                as_i32(row.argument[6].offset)
            );
            if (g->order_in_use[first_free_slot] == 0 || g->units[0].node_list != first_free_slot ||
                made.next != 0 || made.bound != token_of(0))
                fail("an order was not queued");
        } else if (
            g->order_in_use[first_free_slot] == 0 || g->units[0].node_list == first_free_slot
        )
            fail("a rejected order was released or queued");
    }
    if (ensured && g->orders[slot_order].kind != 0) {
        const KingdomsOrder& parked = g->orders[first_free_slot];
        const KingdomsUnit& unit = g->units[0];
        if (parked.kind != g->orders[slot_order].kind || parked.count != 0 || parked.extra != 0 ||
            parked.limit != 0 || parked.marks != 0 || parked.pos_x != unit.pos_x ||
            parked.pos_y != unit.pos_y || parked.pos_z != unit.pos_z ||
            g->order_in_use[first_free_slot] == 0 || unit.node_list != first_free_slot ||
            parked.bound != token_of(0))
            fail("the parked order differs");
    }
    if (issue_at >= 0) {
        const Row& row = g->rows[g->deferred[issue_at]];
        const KingdomsOrder& made = g->orders[first_free_slot];
        const int32_t mode = as_i32(row.argument[7].offset);
        check_order_numbers(
            made,
            static_cast<uint8_t>(as_i32(row.argument[0].offset)),
            as_i32(row.argument[5].offset),
            as_i32(row.argument[6].offset),
            0
        );
        if (g->order_in_use[first_free_slot] == 0 || made.bound != token_of(1))
            fail("the issued order was not kept");
        if (mode == 0) {
            if (g->units[1].node_list != slot_queued ||
                g->orders[slot_queued].next != first_free_slot ||
                g->orders[slot_queued].marks != 0 || made.next != 0 || made.marks != 0x1001u)
                fail("the issued order was not inserted");
        } else if (
            g->units[1].node_list != first_free_slot || made.next != slot_queued || made.marks != 1u
        )
            fail("the issued order was not queued at the head");
    }
}

template <typename Case, typename Change>
void expect_bytes(
    const Case& c,
    const Change* changes,
    bool ensured,
    uint8_t* order_image,
    uint8_t unit_image[][sizeof(KingdomsUnit)]
) {
    std::memcpy(order_image, &g->orders[slot_order], sizeof(KingdomsOrder));
    for (uint32_t index = 0; index < 3; ++index)
        std::memcpy(unit_image[index], &g->units[index], sizeof(KingdomsUnit));
    for (uint32_t at = 0; at < c.change_count; ++at) {
        const Change& change = changes[c.first_change + at];
        uint8_t* image = nullptr;
        std::size_t size = 0;
        if (change.buffer == g->buf.order) {
            image = order_image;
            size = sizeof(KingdomsOrder);
        } else if (change.buffer == g->buf.unit) {
            image = unit_image[0];
            size = sizeof(KingdomsUnit);
        } else if (change.buffer == g->buf.cargo || change.buffer == g->buf.visit_unit) {
            image = unit_image[1];
            size = sizeof(KingdomsUnit);
        } else if (change.buffer == g->buf.candidate || change.buffer == g->buf.child) {
            image = unit_image[2];
            size = sizeof(KingdomsUnit);
        } else {
            fail("a change outside the recorded buffers");
            return;
        }
        if (change.offset >= size) {
            fail("a change past the end of a buffer");
            return;
        }
        image[change.offset] = change.value;
    }
    if (ensured && g->orders[slot_order].kind != 0) {
        uint32_t marks = 0;
        std::memcpy(&marks, order_image + offsetof(KingdomsOrder, marks), sizeof marks);
        marks |= 0x4000u;
        std::memcpy(order_image + offsetof(KingdomsOrder, marks), &marks, sizeof marks);
    }
}

template <typename Case, typename Change, typename Call, typename Entry>
void run_block(
    const Case* cases,
    std::size_t case_count,
    const Change* changes,
    const Call* calls,
    const PointRow* points,
    std::size_t point_count,
    Entry entry
) {
    g_points = points;
    g_point_count = point_count;
    for (std::size_t index = 0; index < case_count; ++index) {
        const Case& c = cases[index];
        reset(*g);
        g->name = c.name;
        entry.place(c);
        load_rows(calls, c.first_call, c.call_count);
        derive_script(c.name);
        seed_issue();
        bool ensured = false;
        for (int at = 0; at < g->row_count; ++at) {
            if (g->rows[at].routine == g->id.ensure)
                ensured = true;
        }
        uint8_t order_image[sizeof(KingdomsOrder)];
        uint8_t unit_image[3][sizeof(KingdomsUnit)];
        expect_bytes(c, changes, ensured, order_image, unit_image);
        KingdomsUnit siblings[unit_slots - 3]{};
        std::memcpy(siblings, g->units + 3, sizeof siblings);
        const int32_t result = entry.call(c);
        OA_CHECK(std::memcmp(siblings, g->units + 3, sizeof siblings) == 0);
        drain_deferred();
        if (g->cursor < g->row_count)
            fail("the program made calls this routine did not");
        if (result != c.result) {
            std::fprintf(stderr, "case \"%s\": result %d, record %d\n", c.name, result, c.result);
            fail("the result differs");
        }
        uint8_t actual_order[sizeof(KingdomsOrder)];
        std::memcpy(actual_order, &g->orders[slot_order], sizeof actual_order);
        compare_bytes("order", actual_order, order_image, sizeof actual_order, false);
        for (int unit = 0; unit < 3; ++unit) {
            uint8_t actual_unit[sizeof(KingdomsUnit)];
            std::memcpy(actual_unit, &g->units[unit], sizeof actual_unit);
            compare_bytes("unit", actual_unit, unit_image[unit], sizeof actual_unit, true);
        }
        const uint32_t state_after = c.random_state_written ? c.random_state_after : c.random_state;
        if (g->random_state != state_after) {
            std::fprintf(
                stderr,
                "case \"%s\": generator %u, record %u\n",
                c.name,
                g->random_state,
                state_after
            );
            fail("the generator state differs");
        }
        check_made_orders();
    }
}

struct FollowEntry {
    void place(const VtolFollowCase& c) const { place_follow(c); }

    int32_t call(const VtolFollowCase& c) const {
        return orders::sim_order_vtol_follow(
            g->units[0],
            g->orders[slot_order],
            c.events,
            g->random_state,
            g->env,
            g->pieces,
            g->hooks
        );
    }
};

struct LandingEntry {
    void place(const VtolLandingCase& c) const { place_landing(c); }

    int32_t call(const VtolLandingCase& c) const {
        return orders::sim_order_vtol_landing(
            g->units[0], g->orders[slot_order], c.events, g->random_state, g->env, g->hooks
        );
    }
};

uint32_t
make_circle(void*, uint32_t storage, KingdomsOrder& order, int32_t x, int32_t z, uint32_t radius) {
    const Row* row = take(ground_pickup_calls_circle);
    if (row != nullptr) {
        check_argument(*row, 0, val_of(g->goal_bytes + (storage - 1) * orders::goal_slot_bytes));
        check_argument(*row, 1, val_of(&order));
        check_argument(*row, 2, number(x));
        check_argument(*row, 3, number(z));
        check_argument(*row, 4, number(radius));
    }
    return storage;
}

struct SurfacePickupEntry {
    void place(const GroundPickupCase& c) const {
        place_landing(c);
        g->orders[slot_order].bound = buffer_token(c.order_bound.buffer);
        g->env.hooks.make_circle = make_circle;
    }

    int32_t call(const GroundPickupCase& c) const {
        return orders::sim_order_vtol_landing(
            g->units[0],
            g->orders[slot_order],
            c.events,
            g->random_state,
            g->env,
            g->hooks,
            orders::DropApproach::surface
        );
    }
};

struct PickupEntry {
    void place(const VtolPickupCase& c) const { place_pickup(c); }

    int32_t call(const VtolPickupCase& c) const {
        return orders::sim_order_vtol_pickup(
            g->units[0], g->orders[slot_order], c.events, g->random_state, g->env, g->hooks
        );
    }
};

struct SurfaceDropEntry {
    void place(const GroundDropCase& c) const { place_pickup(c); }

    int32_t call(const GroundDropCase& c) const {
        return orders::sim_order_vtol_pickup(
            g->units[0],
            g->orders[slot_order],
            c.events,
            g->random_state,
            g->env,
            g->hooks,
            orders::DropApproach::surface
        );
    }
};

void plant_pad_chain() {
    int marks[4]{};
    int count = 0;
    for (int at = 0; at < g->row_count; ++at) {
        const Row& row = g->rows[at];
        if (row.routine == g->id.chain && row.result.offset == 0 && count < 4)
            marks[count++] = as_i32(row.argument[1].offset);
    }
    g->units[0].carrier = 0;
    g->units[0].chain = count == 0 ? 0u : 1u;
    for (int index = 0; index < count; ++index) {
        KingdomsUnit& child = g->units[index + 1];
        child.attach_piece = static_cast<int8_t>(marks[index]);
        child.chain_next = index + 1 < count ? static_cast<uint32_t>(index + 2) : 0u;
        child.carrier = 0;
    }
}

void bind_follow() {
    g->id = Id{};
    g->id.within = vtol_follow_calls_within_span;
    g->id.span = vtol_follow_calls_span_point;
    g->id.heading = vtol_follow_calls_heading;
    g->id.alloc = vtol_follow_calls_alloc;
    g->id.goal_at = vtol_follow_calls_goal_at_point;
    g->id.arrival = vtol_follow_calls_set_arrival;
    g->id.replace = vtol_follow_calls_replace_goal;
    g->id.script = vtol_follow_calls_script;
    g->id.construct = vtol_follow_calls_construct;
    g->id.queue = vtol_follow_calls_queue;
    g->id.destroy = vtol_follow_calls_destroy;
    g->id.free_call = vtol_follow_calls_free;
    g->id.drop = vtol_follow_calls_drop_pieces;
    g->id.release = vtol_follow_calls_release_formation;
    g->id.ensure = vtol_follow_calls_ensure_parked;
    g->id.begin = vtol_follow_calls_begin_flight;
    g->id.weapons = vtol_follow_calls_weapons;
    g->id.pick = vtol_follow_calls_pick;
    g->id.chosen = vtol_follow_calls_chosen;
    g->id.visit = vtol_follow_calls_visit;
    g->id.choose = vtol_follow_calls_choose;
    g->buf = Buf{};
    g->buf.unit = vtol_follow_unit;
    g->buf.order = vtol_follow_order;
    g->buf.definition = vtol_follow_definition;
    g->buf.goal = vtol_follow_goal;
    g->buf.made = vtol_follow_made;
    g->buf.seat = vtol_follow_seat;
    g->buf.visit_seat = vtol_follow_visit_seat;
    g->buf.visit_unit = vtol_follow_visit_unit;
    g->buf.cargo = vtol_follow_visit_unit;
}

void bind_landing() {
    g->id = Id{};
    g->id.heading = vtol_landing_calls_heading;
    g->id.alloc = vtol_landing_calls_alloc;
    g->id.goal_at = vtol_landing_calls_goal_at_point;
    g->id.goal_seek = vtol_landing_calls_goal_seek;
    g->id.arrival = vtol_landing_calls_set_arrival;
    g->id.replace = vtol_landing_calls_replace_goal;
    g->id.script = vtol_landing_calls_script;
    g->id.construct = vtol_landing_calls_construct;
    g->id.queue = vtol_landing_calls_queue;
    g->id.destroy = vtol_landing_calls_destroy;
    g->id.free_call = vtol_landing_calls_free;
    g->id.chat = vtol_landing_calls_chat;
    g->id.carry_ok = vtol_landing_calls_can_carry;
    g->id.begin = vtol_landing_calls_begin_flight;
    g->id.cob = vtol_landing_calls_cob;
    g->id.effect = vtol_landing_calls_effect;
    g->id.carry = vtol_landing_calls_carry_link;
    g->id.vec_prepare = vtol_landing_calls_vec_prepare;
    g->id.vec_bind = vtol_landing_calls_vec_bind;
    g->id.vec_push = vtol_landing_calls_vec_push;
    g->buf = Buf{};
    g->buf.unit = vtol_landing_unit;
    g->buf.order = vtol_landing_order;
    g->buf.cargo = vtol_landing_cargo;
    g->buf.definition = vtol_landing_definition;
    g->buf.cargo_def = vtol_landing_cargo_def;
    g->buf.node = vtol_landing_node;
    g->buf.goal = vtol_landing_goal;
    g->buf.made = vtol_landing_made;
    g->buf.seat = vtol_landing_seat;
    g->buf.candidate = vtol_landing_candidate;
}

void bind_pickup() {
    g->id = Id{};
    g->id.heading = vtol_pickup_calls_heading;
    g->id.alloc = vtol_pickup_calls_alloc;
    g->id.goal_at = vtol_pickup_calls_goal_at_point;
    g->id.arrival = vtol_pickup_calls_set_arrival;
    g->id.replace = vtol_pickup_calls_replace_goal;
    g->id.script = vtol_pickup_calls_script;
    g->id.construct = vtol_pickup_calls_construct;
    g->id.queue = vtol_pickup_calls_queue;
    g->id.destroy = vtol_pickup_calls_destroy;
    g->id.free_call = vtol_pickup_calls_free;
    g->id.rebind = vtol_pickup_calls_rebind;
    g->id.cells = vtol_pickup_calls_cells;
    g->id.cob = vtol_pickup_calls_cob;
    g->id.effect = vtol_pickup_calls_effect;
    g->id.chat = vtol_pickup_calls_chat;
    g->id.send_pos = vtol_pickup_calls_send_position;
    g->id.carry = vtol_pickup_calls_carry_link;
    g->id.begin = vtol_pickup_calls_begin_flight;
    g->id.issue = vtol_pickup_calls_issue;
    g->buf = Buf{};
    g->buf.unit = vtol_pickup_unit;
    g->buf.order = vtol_pickup_order;
    g->buf.definition = vtol_pickup_definition;
    g->buf.cargo = vtol_pickup_cargo;
    g->buf.child = vtol_pickup_child;
    g->buf.child_def = vtol_pickup_child_def;
    g->buf.goal = vtol_pickup_goal;
    g->buf.made = vtol_pickup_made;
}

void bind_pad() {
    g->id = Id{};
    g->id.chain = query_landing_pad_calls_chain;
    g->id.query = query_landing_pad_calls_query;
    g->buf = Buf{};
    g->buf.unit = query_landing_pad_unit;
}

void run_pad(const PointRow* points, std::size_t point_count) {
    bind_pad();
    g_points = points;
    g_point_count = point_count;
    const std::size_t count = sizeof query_landing_pad_cases / sizeof query_landing_pad_cases[0];
    for (std::size_t index = 0; index < count; ++index) {
        const QueryLandingPadCase& c = query_landing_pad_cases[index];
        reset(*g);
        g->name = c.name;
        g->units[0].script = c.unit_script;
        g->units[0].carrier = 0;
        load_rows(query_landing_pad_calls, c.first_call, c.call_count);
        plant_pad_chain();
        const int32_t result = orders::sim_query_landing_pad(
            g->units[0], static_cast<int32_t>(c.piece), g->env, g->hooks
        );
        drain_deferred();
        if (g->cursor < g->row_count)
            fail("the program made calls this routine did not");
        if (result != c.result) {
            std::fprintf(stderr, "case \"%s\": result %d, record %d\n", c.name, result, c.result);
            fail("the result differs");
        }
    }
}

void orbit_twenty() {
    reset(*g);
    g->name = "twenty orbits";
    g->quiet = true;
    g->altitude = 0;
    g->game.altitude_limit = 50;
    g->units[0].flags = 0x01000000u;
    g->units[0].seat = 1;
    g->units[0].def = 0;
    g->orders[slot_order].kind = 1;
    g->orders[slot_order].state = 1;
    g->player.occupied = 1;
    g->player.status = 1;
    uint32_t state = 1;
    for (int step = 0; step < 20; ++step) {
        const int32_t result = orders::sim_order_vtol_follow(
            g->units[0], g->orders[slot_order], 0, state, g->env, g->pieces, g->hooks
        );
        if (result != 1)
            fail("an orbit step returned another result");
        uint32_t held = 0;
        for (const uint8_t used : g->goal_in_use)
            held += used != 0 ? 1u : 0u;
        if (held != 1)
            fail("an orbit step kept another number of goals");
    }
}

#ifndef _WIN32
enum class ChildEnd { clean, aborted, other };

/// Runs `body` in a child so a guard that stops the program does not stop the
/// test. The child is cut off after two seconds. `quiet_err` hides the stop
/// message the program prints on purpose.
template <typename Fn>
ChildEnd run_child(Fn&& body, bool quiet_err) {
    std::fflush(nullptr);
    const pid_t pid = ::fork();
    if (pid < 0)
        return ChildEnd::other;
    if (pid == 0) {
        if (quiet_err) {
            const int sink = ::open("/dev/null", O_WRONLY);
            if (sink >= 0) {
                ::dup2(sink, STDERR_FILENO);
                ::close(sink);
            }
        }
        ::alarm(2);
        const bool ok = body();
        ::_exit(ok ? 0 : 2);
    }
    int status = 0;
    if (::waitpid(pid, &status, 0) < 0)
        return ChildEnd::other;
    if (WIFEXITED(status) != 0 && WEXITSTATUS(status) == 0)
        return ChildEnd::clean;
    if (WIFSIGNALED(status) != 0 && WTERMSIG(status) == SIGABRT)
        return ChildEnd::aborted;
    return ChildEnd::other;
}

template <typename Fn>
void want_abort(const char* name, Fn&& body) {
    g->name = name;
    if (run_child(body, true) != ChildEnd::aborted)
        fail("the program continued");
}

template <typename Fn>
void want_live(const char* name, Fn&& body) {
    g->name = name;
    if (run_child(body, false) != ChildEnd::clean)
        fail("the program stopped");
}

void pin_ready() {
    reset(*g);
    g->quiet = true;
    g->altitude = 0;
    g->game.altitude_limit = 50;
    g->script_byte = 3;
    g->units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
    g->units[0].seat = 1;
    g->units[0].def = 0;
}

int32_t call_follow(KingdomsUnit& unit, KingdomsOrder& order) {
    uint32_t state = 1;
    return orders::sim_order_vtol_follow(unit, order, 0, state, g->env, g->pieces, g->hooks);
}

int32_t call_landing(KingdomsUnit& unit, KingdomsOrder& order) {
    uint32_t state = 1;
    return orders::sim_order_vtol_landing(unit, order, 0, state, g->env, g->hooks);
}

/// The guards below are not on a recorded path. Each one is the line a mutation
/// still left alive: a full store, a token outside the table, a bound that
/// meets the limit, and the bits a later call would hide.
void pin_edges() {
    want_abort("goal list full", [] {
        pin_ready();
        g->orders[slot_order].state = 1;
        for (uint8_t& used : g->goal_in_use)
            used = 1;
        call_follow(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_abort("visit list full", [] {
        pin_ready();
        g->orders[slot_order].state = 2;
        g->defs[0].capability_flags = OA_KINGDOMS_CAP_BUILDER;
        g->help_kind = 4;
        g->pin_visit = true;
        g->fill_visits = true;
        g->visit_token = token_of(1);
        g->units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->player.allied[0] = 1;
        g->player.units_live = 1;
        call_follow(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_abort("unit base is zero", [] {
        pin_ready();
        g->game.unit_array_begin = 0;
        g->orders[slot_order].target = unit_stride;
        g->units[1].flags = 0;
        call_landing(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_abort("unit index at the count", [] {
        pin_ready();
        g->env.unit_count = 1;
        g->defs[1].extent_or_model = 1;
        g->units[0].def = 1;
        g->units[0].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->orders[slot_order].target = token_of(0);
        g->units[0].carrier = first_unit_token + unit_stride;
        call_landing(g->units[1], g->orders[slot_order]);
        return true;
    });

    want_abort("order store has no slot", [] {
        pin_ready();
        g->orders[slot_order].state = 1;
        g->units[0].stage = 5;
        g->store.capacity = 0;
        call_follow(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_live("order store of two", [] {
        pin_ready();
        g->orders[0].state = 1;
        g->units[0].stage = 5;
        g->store.capacity = 2;
        g->order_in_use[1] = 0;
        g->script_byte = 1;
        return call_follow(g->units[0], g->orders[0]) == 2;
    });

    want_abort("goal bytes missing", [] {
        pin_ready();
        g->orders[slot_order].state = 1;
        g->goals.bytes = nullptr;
        call_follow(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_live("one goal slot", [] {
        pin_ready();
        g->orders[slot_order].state = 1;
        g->goals.slot_count = 1;
        return call_follow(g->units[0], g->orders[slot_order]) == 1;
    });

    want_abort("goal token past the store", [] {
        pin_ready();
        g->altitude = 50;
        g->shrink_goals = true;
        call_follow(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_live("built order spans", [] {
        pin_ready();
        g->orders[slot_order].state = 2;
        g->defs[0].capability_flags = OA_KINGDOMS_CAP_BUILDER;
        g->help_kind = 4;
        g->pin_visit = true;
        g->visit_token = token_of(1);
        g->units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->player.allied[0] = 1;
        g->player.units_live = 1;
        if (call_follow(g->units[0], g->orders[slot_order]) != 3)
            return false;
        const KingdomsOrder& made = g->orders[first_free_slot];
        return made.span_a == 0 && made.span_b == 0 && made.span_c == 0 && made.span_d == 0 &&
               made.span_e == 0 && made.span_f == 0;
    });

    want_live("formation kind missing", [] {
        pin_ready();
        g->span_answer = 1;
        g->script_byte = 0;
        g->orders[slot_order].state = 0;
        if (call_follow(g->units[0], g->orders[slot_order]) != 7)
            return false;
        return g->order_in_use[first_free_slot] == 0;
    });

    // The far-slot release drops orders even when the primary list is empty.
    const auto release_without = [](bool missing_queue) {
        pin_ready();
        g->span_answer = 1;
        KingdomsOrder& order = g->orders[slot_order];
        order.marks = 0x08000000;
        order.pos_x = 0x10000;
        g->units[0].pos_x = order.pos_x;
        if (missing_queue)
            g->pieces.queue = nullptr;
        else
            g->env.orders = nullptr;
        uint32_t state = 4;
        return orders::sim_order_vtol_follow(
                   g->units[0], order, 0, state, g->env, g->pieces, g->hooks
               ) == 2;
    };
    want_abort("formation release without a queue", [&] { return release_without(true); });
    want_abort("formation release without an order store", [&] { return release_without(false); });

    want_abort("queued slot at the capacity", [] {
        pin_ready();
        g->carry_answer = 1;
        g->store.capacity = 2;
        g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        g->defs[0].transport_distance = 32;
        g->defs[1].extent_or_model = 1;
        g->units[0].motion = 1;
        g->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->units[2].def = 1;
        g->units[2].node_list = 2;
        g->orders[slot_order].target = token_of(2);
        g->orders[2].kind = static_cast<uint8_t>(g->script_byte);
        g->orders[2].target = token_of(0);
        call_landing(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_abort("order store missing", [] {
        pin_ready();
        g->carry_answer = 1;
        g->defs[1].extent_or_model = 1;
        g->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->units[2].def = 1;
        g->units[2].node_list = 1;
        g->orders[slot_order].target = token_of(2);
        g->env.orders = nullptr;
        call_landing(g->units[0], g->orders[slot_order]);
        return true;
    });

    want_live("no unit table", [] {
        pin_ready();
        g->env.units = nullptr;
        g->env.unit_count = 0;
        g->units[0].carrier = 0;
        g->units[0].chain = 0;
        return orders::sim_query_landing_pad(g->units[0], -1, g->env, g->hooks) == -1;
    });

    want_live("transport distance at the floor", [] {
        pin_ready();
        g->carry_answer = 1;
        g->units[0].motion = 1;
        g->defs[0].trait_flags = OA_KINGDOMS_TRAIT_CAN_FLY;
        g->defs[0].transport_distance = 16;
        g->defs[1].extent_or_model = 1;
        g->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->units[2].def = 1;
        g->units[2].node_list = slot_node;
        g->orders[slot_node].kind = static_cast<uint8_t>(g->script_byte);
        g->orders[slot_node].target = token_of(0);
        g->orders[slot_order].target = token_of(2);
        g->orders[slot_order].state = 0;
        return call_landing(g->units[0], g->orders[slot_order]) == 1;
    });

    want_live("dead candidate", [] {
        pin_ready();
        g->carry_answer = 1;
        g->orders[slot_order].state = 1;
        g->defs[0].transport_distance = 32;
        g->defs[1].extent_or_model = 1;
        g->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->units[2].def = 1;
        g->units[2].pos_x = 0x01000000;
        g->units[2].node_list = slot_node;
        g->units[1].flags = 0;
        g->units[1].node_list = slot_node;
        g->orders[slot_node].kind = static_cast<uint8_t>(g->script_byte);
        g->orders[slot_node].target = token_of(0);
        g->orders[slot_order].target = token_of(2);
        g->player.units_begin = token_of(1);
        g->player.units_end = token_of(1);
        return call_landing(g->units[0], g->orders[slot_order]) == 2;
    });

    want_live("seek bits", [] {
        pin_ready();
        g->carry_answer = 1;
        g->clear_pieces = true;
        g->orders[slot_order].state = 1;
        g->defs[0].transport_distance = 32;
        g->defs[1].extent_or_model = 1;
        g->units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
        g->units[2].def = 1;
        g->units[2].pos_x = 0x01000000;
        g->units[2].node_list = slot_node;
        g->orders[slot_node].kind = static_cast<uint8_t>(g->script_byte);
        g->orders[slot_node].target = token_of(0);
        g->orders[slot_order].target = token_of(2);
        g->player.units_begin = 2;
        g->player.units_end = 1;
        if (call_landing(g->units[0], g->orders[slot_order]) != 2)
            return false;
        return (g->orders[slot_order].pieces & 0x8u) != 0;
    });

    want_live("third pad unset", [] {
        pin_ready();
        g->units[0].carrier = 0;
        g->units[0].chain = 0;
        return orders::sim_query_landing_pad(g->units[0], -1, g->env, g->hooks) == -1;
    });
}

#endif

} // namespace

int main() {
    static World world;
    g = &world;
    bind_hooks(world);
    bind_follow();
    run_block(
        vtol_follow_cases,
        sizeof vtol_follow_cases / sizeof vtol_follow_cases[0],
        vtol_follow_changes,
        vtol_follow_calls,
        follow_points,
        follow_point_count,
        FollowEntry{}
    );
    bind_landing();
    // The live match stores inclusive slot numbers. The same calls and changes
    // must occur with those endpoints as with a pair of unit references.
    const auto check_landing = [] {
        run_block(
            vtol_landing_cases,
            sizeof vtol_landing_cases / sizeof vtol_landing_cases[0],
            vtol_landing_changes,
            vtol_landing_calls,
            landing_points,
            landing_point_count,
            LandingEntry{}
        );
        run_block(
            ground_pickup_cases,
            sizeof ground_pickup_cases / sizeof ground_pickup_cases[0],
            ground_pickup_changes,
            ground_pickup_calls,
            nullptr,
            0,
            SurfacePickupEntry{}
        );
    };
    check_landing();
    world.hooks.seat_units = [](void*, const KingdomsPlayer& player) {
        if (player.units_begin > player.units_end || player.units_end >= unit_slots) {
            fail("invalid seat slots");
            return map::UnitWindow{};
        }
        return map::UnitWindow{g->units + player.units_begin, g->units + player.units_end};
    };
    check_landing();
    world.hooks.seat_units = nullptr;
    bind_pickup();
    run_block(
        vtol_pickup_cases,
        sizeof vtol_pickup_cases / sizeof vtol_pickup_cases[0],
        vtol_pickup_changes,
        vtol_pickup_calls,
        pickup_points,
        pickup_point_count,
        PickupEntry{}
    );
    run_block(
        ground_drop_cases,
        sizeof ground_drop_cases / sizeof ground_drop_cases[0],
        ground_drop_changes,
        ground_drop_calls,
        nullptr,
        0,
        SurfaceDropEntry{}
    );
    run_pad(pad_points, pad_point_count);
    orbit_twenty();
#ifndef _WIN32
    pin_edges();
#endif
    return oa::test::check_exit_status();
}
